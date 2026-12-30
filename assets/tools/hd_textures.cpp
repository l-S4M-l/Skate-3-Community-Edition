// SPDX-License-Identifier: GPL-3.0-only
// skate3_hd_textures: the builder of HD texture packs (research/modding/HD_TEXTURES.md, assets/hd_textures.hpp).
//
//   skate3_hd_textures list <out dir> <game files>...           every texture of the game files, once by content:
//                                                               <out>/textures.tsv (counts and kinds, no game bytes)
//   skate3_hd_textures dump <out dir> <ids.txt> <game files>... level 0 of the listed ids as <out>/<id>.rgba (u32 width, height,
//                                                               RGBA8, rows as stored): the upscaler's input, kept on this PC only
//   skate3_hd_textures worn <out dir> <Skate 3's createacharacter.big> <Skate 1 / Skate 2 disc image or data folder>
//                                                               the same for that game's clothes, as the game puts them on Skate 3's skater
//   skate3_hd_textures pack <out.s3hd> <dir> <game files>...    the pack of <dir>/<id>.rgba (the upscaled pictures, same form): BC1,
//                                                               or BC3 where it has alpha, with every mip, each locked to its
//                                                               original (which is why the game files are read again)
// Game files: a .big, a folder of them, a disc image (Skate 1's with its loose world streams), Skate It's decrypted image or its folder
// (its maps alone); for `pack` also the folder of `worn`.
#include "skate3/assets/bc_encode.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/game_volume.hpp"
#include "skate3/assets/hd_textures.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate_it_world.hpp"
#include "skate3/assets/world_district.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace skate3::assets;
namespace tas = skate3::tas;
namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) { for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; }
bool is_rx2(std::span<const std::uint8_t> b) { return b.size() > 0x60 && std::memcmp(b.data(), "\x89RW4", 4) == 0; }

// The .big archives of the inputs; of Skate 1's disc also its loose RX2 files and world streams (.xsf); of Skate It each
// map's stream (_Pres.wst); a folder's pictures of `worn`.
std::vector<fs::path> bigs(int argc, char** argv, int first) {
    std::vector<fs::path> out;
    for (int i = first; i < argc; ++i) {
        const fs::path in = argv[i];
        if (const auto skate_it = resolve_skate_it_data(in)) {
            for (const auto& w : skate_it_worlds(*skate_it)) out.push_back(*skate_it / "level" / w.stream / (std::string(w.stream) + "_Pres.wst"));
        } else if (fs::is_directory(in)) {
            for (const auto& e : fs::recursive_directory_iterator(in))
                if (const auto type = lower(e.path().extension().string()); type == ".big" || type == ".rgba") out.push_back(e.path());
        } else if (identify_container(in) == ContainerKind::disc_image) {
            mount_container(in);
            const bool skate1 = resolve_skate1_data(in).has_value();
            for (const auto& f : container_files(in))
                if (const auto type = lower(fs::path(f).extension().string()); type == ".big" || (skate1 && (type == ".rx2" || type == ".xsf"))) out.push_back(in / f);
        } else out.push_back(in);
    }
    std::sort(out.begin(), out.end());
    return out;
}

Rx2Layout layout_of(const fs::path& path) { return lower(path.extension().string()) == ".big" ? Rx2Layout::retail : Rx2Layout::skate1; }

// Every RX2 of an archive: its own .rx2 entries and the assets inside its world-stream cells (each asset id once).
// `visit` is called from several threads.
void walk(const fs::path& path, const std::function<void(const std::string& where, std::uint64_t asset, std::span<const std::uint8_t>)>& visit,
          std::map<std::string, std::size_t>& skipped) {
    if (const auto type = lower(path.extension().string()); type == ".xsf") {
        const auto data = path.parent_path().parent_path().parent_path().parent_path(); // <data>/content/world/stream/BAM.xsf
        visit_skate1_world(data, [&](const AtocRecord& r, std::span<const std::uint8_t> b) { if (is_rx2(b)) visit(path.filename().string(), r.asset_id, b); },
                           false, nullptr, path.stem().string()); // (not what only its far cells hold)
        return;
    } else if (type == ".wst") { // <data>/level/<world>/<world>_Pres.wst
        const auto world = path.parent_path();
        visit_skate_it_stream(world.parent_path().parent_path(), world.filename().string(), "Pres",
                              [&](const AtocRecord& r, const std::string& cell, std::span<const std::uint8_t> b) { if (is_skate_it_arena(b)) visit(cell, r.asset_id, b); });
        return;
    } else if (type == ".rx2") {
        skate3::io::ifstream in(path, std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (is_rx2(bytes)) visit(path.filename().string(), 0, bytes);
        return;
    }
    const BigArchive big(path);
    std::unordered_map<std::uint32_t, std::unordered_map<std::uint64_t, std::uint32_t>> tables; // ATOC table id -> asset -> total size
    for (const auto& e : big.entries())
        if (lower(e.path).ends_with(".xst")) {
            const auto t = parse_atoc(big.read(e));
            auto& m = tables[t.table_id];
            for (const auto& r : t.records) m.emplace(r.asset_id, r.total_size);
        }
    std::mutex mutex;
    std::unordered_map<std::uint32_t, std::unordered_set<std::uint64_t>> seen;
    std::atomic<std::size_t> next{0};
    const auto work = [&] {
        for (std::size_t i; (i = next++) < big.entries().size();) {
            const auto& e = big.entries()[i];
            const auto name = lower(e.path);
            const auto skip = [&](const char* why) { std::lock_guard l(mutex); ++skipped[why + fs::path(name).extension().string()]; };
            try {
                if (name.ends_with(".xst")) continue;
                const auto bytes = big.read(e);
                if (is_rx2(bytes)) { visit(e.path, 0, bytes); continue; }
                if (!name.ends_with(".xsf")) { skip("not a texture file "); continue; }
                const auto cell = parse_sfil(bytes);
                const auto table = tables.find(cell.table_id);
                if (table == tables.end()) { skip("no table "); continue; }
                for (const auto& slot : cell.entries) {
                    const auto size = table->second.find(slot.asset_id);
                    if (size == table->second.end()) continue;
                    { std::lock_guard l(mutex); if (!seen[cell.table_id].insert(slot.asset_id).second) continue; }
                    const auto data = decode_sfil_asset(bytes, slot, size->second);
                    if (is_rx2(data)) visit(e.path, slot.asset_id, data);
                }
            } catch (const std::exception& x) { skip("unreadable "); std::fprintf(stderr, "%s: %s\n", e.path.c_str(), x.what()); }
        }
    };
    std::vector<std::thread> pool;
    for (unsigned k = 0; k < 8; ++k) pool.emplace_back(work);
    for (auto& t : pool) t.join();
}

struct Found {
    std::uint32_t width{}, height{}, faces{}, levels{};
    GpuTextureFormat format{};
    std::size_t bytes{}, copies{};
    std::set<std::string> bigs, names;
    std::string where;
};

std::string guid_name(std::uint64_t guid) {
    char t[32];
    std::snprintf(t, sizeof t, "guid:%016llx", static_cast<unsigned long long>(guid));
    return t;
}

int list(int argc, char** argv) {
    const fs::path out = argv[2];
    fs::create_directories(out);
    std::map<std::string, Found> found;                          // by content id
    std::map<std::string, std::set<std::string>> roles, shaders; // by texture name ("0x...") and "guid:<hex>"
    std::map<std::string, std::size_t> skipped, failed;
    std::mutex mutex;
    for (const auto& path : bigs(argc, argv, 3)) {
        const auto file = path.filename().string();
        const auto before = found.size();
        if (layout_of(path) == Rx2Layout::retail) { // the skater's clothes: which map a texture is, from the archive's cas_db
            const BigArchive big(path);
            for (const auto& e : big.entries())
                if (const auto name = lower(e.path); name.ends_with(".xml") && name.find("cas_db") != std::string::npos) {
                    const auto bytes = big.read(e);
                    try {
                        for (const auto& [id, m] : parse_cas_db({reinterpret_cast<const char*>(bytes.data()), bytes.size()}).materials)
                            for (const auto& [channel, texture] : m.textures) {
                                const auto n = fs::path(cas_texture_path(texture)).stem().string();
                                roles[n].insert(channel), shaders[n].insert(m.shader);
                            }
                    } catch (const std::exception& x) { ++failed[std::string("cas_db: ") + x.what()]; }
                }
        }
        const auto met = [&](const std::string& id, const GpuTexture& g, const std::string& where) -> Found& { // (under the mutex)
            auto& f = found[id];
            if (!f.copies++) f = {g.width, g.height, g.faces, std::uint32_t(g.levels.size()), g.format, g.data.size(), 1, {}, {}, where};
            f.bigs.insert(file);
            return f;
        };
        walk(path, [&](const std::string& where, std::uint64_t asset, std::span<const std::uint8_t> data) {
            if (is_skate_it_arena(data)) {
                std::lock_guard l(mutex);
                for (const auto& mesh : read_skate_it_meshes(data))
                    for (const auto& [role, guid] : mesh.material.textures) roles[guid_name(guid)].insert(role), shaders[guid_name(guid)].insert(mesh.material.material_class);
                for (const auto& t : read_skate_it_textures(data)) met(hd::id_text(hd::texture_key(t.texture)), t.texture, where).names.insert(guid_name(t.guid));
                return;
            }
            Rx2Arena arena;
            try { arena = parse_rx2(data, {}, layout_of(path)); } catch (const std::exception& e) { std::lock_guard l(mutex); ++failed[std::string("arena: ") + e.what()]; return; }
            for (const auto& m : arena.materials) {
                std::lock_guard l(mutex);
                for (const auto& p : m.params) {
                    if (const auto n = converter_material_texture(p.string_value); !n.empty()) { roles[n].insert(p.name); shaders[n].insert(m.attributor_material); }
                }
                for (const auto& [role, guid] : m.texture_refs) roles[guid_name(guid)].insert(role), shaders[guid_name(guid)].insert(m.attributor_material);
            }
            for (std::size_t i = 0; i < arena.textures.size(); ++i) {
                const auto& t = arena.textures[i];
                try {
                    const auto g = extract_xenos_texture(data, t);
                    const auto id = hd::id_text(hd::texture_key(g));
                    std::string name = lower(t.name);
                    if (name.ends_with(".texture")) name.resize(name.size() - 8);
                    std::lock_guard l(mutex);
                    auto& f = met(id, g, where);
                    if (!name.empty()) f.names.insert(name);
                    if (t.guid) f.names.insert(guid_name(*t.guid));
                    f.names.insert(converter_texture_name(data, asset, i));
                } catch (const std::exception& e) { std::lock_guard l(mutex); ++failed["texture format " + std::to_string(t.format) + (t.tiled ? " tiled: " : " linear: ") + e.what()]; }
            }
        }, skipped);
        std::printf("%-40s %zu new textures\n", file.c_str(), found.size() - before);
        std::fflush(stdout);
    }
    std::ofstream tsv(out / "textures.tsv", std::ios::binary);
    tsv << "id\twidth\theight\tfaces\tlevels\tformat\tbytes\tcopies\troles\tshaders\tbigs\tnames\twhere\n";
    const auto join = [](const std::set<std::string>& s) { std::string r; for (const auto& x : s) { if (!r.empty()) r += ','; r += x; } return r.empty() ? std::string("-") : r; };
    for (const auto& [id, f] : found) {
        std::set<std::string> r, s;
        for (const auto& n : f.names) {
            if (const auto it = roles.find(n); it != roles.end()) r.insert(it->second.begin(), it->second.end());
            if (const auto it = shaders.find(n); it != shaders.end()) s.insert(it->second.begin(), it->second.end());
        }
        tsv << id << '\t' << f.width << '\t' << f.height << '\t' << f.faces << '\t' << f.levels << '\t' << gpu_format_name(f.format) << '\t' << f.bytes << '\t'
            << f.copies << '\t' << join(r) << '\t' << join(s) << '\t' << join(f.bigs) << '\t' << join(f.names) << '\t' << f.where << '\n';
    }
    std::printf("%zu different textures\n", found.size());
    for (const auto& [k, n] : skipped) std::printf("  %s: %zu\n", k.c_str(), n);
    for (const auto& [k, n] : failed) std::printf("  FAILED %s: %zu\n", k.c_str(), n);
    return 0;
}

// Calls `use` with each texture whose id `wanted` has, once, from several threads. Returns the ids not met.
std::set<std::string> each(std::set<std::string> wanted, const std::vector<fs::path>& files,
                           const std::function<void(const std::string& id, const tas::Key&, const GpuTexture&)>& use) {
    std::mutex mutex;
    std::map<std::string, std::size_t> skipped;
    for (const auto& path : files) {
        if (wanted.empty()) break;
        if (path.extension() == ".rgba") { // written by `worn`: the picture itself is what its key is of
            if (!wanted.contains(path.stem().string())) continue;
            std::ifstream in(path, std::ios::binary);
            GpuTexture g;
            in.read(reinterpret_cast<char*>(&g.width), 4).read(reinterpret_cast<char*>(&g.height), 4);
            g.data.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            const auto key = hd::picture_key(g.width, g.height, g.data);
            if (const auto id = hd::id_text(key); wanted.erase(id)) use(id, key, g);
            continue;
        }
        const auto met = [&](const GpuTexture& g) {
            const auto key = hd::texture_key(g);
            const auto id = hd::id_text(key);
            { std::lock_guard l(mutex); if (!wanted.erase(id)) return; }
            use(id, key, g);
        };
        walk(path, [&](const std::string&, std::uint64_t, std::span<const std::uint8_t> data) {
            if (is_skate_it_arena(data)) {
                for (const auto& t : read_skate_it_textures(data)) met(t.texture);
                return;
            }
            for (const auto& t : parse_rx2(data, {}, layout_of(path)).textures) {
                GpuTexture g;
                try { g = extract_xenos_texture(data, t); } catch (const std::exception&) { continue; } // (a format `list` counts as failed)
                met(g);
            }
        }, skipped);
    }
    return wanted;
}

void write_picture(const fs::path& path, std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(&width), 4).write(reinterpret_cast<const char*>(&height), 4);
    file.write(reinterpret_cast<const char*>(rgba.data()), static_cast<std::streamsize>(rgba.size()));
}

// The colour maps of Skate 1's / Skate 2's items as CasLiveSkater::material (cas_live_skater.hpp) hands them to the built skater's file,
// where cas_originals.cpp looks for a larger copy. Not the ones it lays out anew: Skate 1's hair and the marquee decks.
int worn(char** argv) {
    const fs::path out = argv[2], game = argv[4];
    fs::create_directories(out);
    ForeignCasPaths paths;
    const auto skate1 = resolve_skate1_data(game);
    if (skate1) paths.skate1_data = *skate1;
    else if (fs::is_directory(game)) paths.skate2_data = fs::is_directory(game / "data") ? game / "data" : game;
    else mount_container(game), paths.skate2_data = game / "data";
    const auto source = skate1 ? CosmeticSource::skate1 : CosmeticSource::skate2;
    const auto from = open_cas_sources(argv[3], {}, &paths);
    std::set<std::string> written;
    std::map<std::string, std::size_t> slots;
    std::size_t failed = 0;
    std::set<std::uint64_t> done;
    for (const auto& [asset, model] : from->db->models) {
        const bool marquee = !model.attribute("Marquee").empty();
        if (foreign_model_source(asset) != source || (skate1 && model.slot == "Hair") || (marquee && model.slot == "SkateBoard")) continue;
        for (const auto& loop : model.material_loops)
            for (const auto id : loop) {
                const auto m = from->db->materials.find(id);
                if (m == from->db->materials.end() || !done.insert(id).second) continue;
                std::map<std::string, SkateTexture> maps;
                for (const auto& [channel, texture] : m->second.textures)
                    if (channel == "diffuse" || channel == "decal" || (skate1 && channel == "specular")) try {
                        if (const auto bytes = from->read(cas_texture_path(texture))) maps.emplace(channel, decode_cas_texture(*bytes));
                    } catch (const std::exception&) { ++failed; }
                if (skate1 && maps.contains("diffuse")) skate1_cloth_gloss(maps["diffuse"], maps.contains("specular") ? &maps["specular"] : nullptr);
                for (const auto& [channel, t] : maps) {
                    if (channel == "specular" || std::size_t{t.width} * t.height < 32 * 32) continue;
                    const auto name = hd::id_text(hd::picture_key(t.width, t.height, t.rgba));
                    if (!written.insert(name).second) continue;
                    write_picture(out / (name + ".rgba"), t.width, t.height, t.rgba);
                    ++slots[model.slot + " " + channel];
                }
            }
    }
    for (const auto& [slot, n] : slots) std::printf("  %s: %zu\n", slot.c_str(), n);
    std::printf("%zu pictures written, %zu textures unreadable\n", written.size(), failed);
    return written.empty() ? 1 : 0;
}

int dump(int argc, char** argv) {
    const fs::path out = argv[2];
    fs::create_directories(out);
    std::set<std::string> ids;
    std::ifstream in(argv[3]);
    for (std::string id; in >> id;) ids.insert(id);
    const auto n = ids.size();
    const auto missing = each(std::move(ids), bigs(argc, argv, 4), [&](const std::string& id, const tas::Key&, const GpuTexture& g) {
        write_picture(out / (id + ".rgba"), g.width, g.height, decode_texture_level(g, 0));
    });
    std::printf("%zu of %zu textures written\n", n - missing.size(), n);
    return missing.empty() ? 0 : 1;
}

int pack(int argc, char** argv) {
    const fs::path out = argv[2], dir = argv[3];
    std::set<std::string> ids;
    for (const auto& e : fs::directory_iterator(dir)) if (e.path().extension() == ".rgba") ids.insert(e.path().stem().string());
    hd::PackWriter writer(out);
    std::atomic<std::size_t> bad{0};
    const auto missing = each(ids, bigs(argc, argv, 4), [&](const std::string& id, const tas::Key& key, const GpuTexture& original) {
        std::ifstream file(dir / (id + ".rgba"), std::ios::binary);
        std::uint32_t size[2]{};
        file.read(reinterpret_cast<char*>(size), sizeof size);
        if (!file || size[0] % original.width || size[1] % original.height || size[0] > 8192 || size[1] > 8192) { ++bad; std::fprintf(stderr, "%s: a bad size\n", id.c_str()); return; }
        std::vector<std::uint8_t> rgba(std::size_t{size[0]} * size[1] * 4);
        if (!file.read(reinterpret_cast<char*>(rgba.data()), static_cast<std::streamsize>(rgba.size()))) { ++bad; std::fprintf(stderr, "%s: cut short\n", id.c_str()); return; }
        bool alpha = false;
        for (std::size_t i = 3; i < rgba.size() && !alpha; i += 4) alpha = rgba[i] != 255;
        std::uint32_t w = size[0], h = size[1], levels = 1;
        while (std::max(w, h) >> levels) ++levels;
        auto g = hd::blank(alpha ? GpuTextureFormat::bc3 : GpuTextureFormat::bc1, w, h, levels);
        for (std::uint32_t l = 0; l < levels; ++l) {
            const auto blocks = bc::encode(rgba.data(), w, h, alpha);
            std::memcpy(g.data.data() + g.levels[l].offset, blocks.data(), std::min(blocks.size(), g.levels[l].face_size));
            if (l + 1 < levels) { std::uint32_t nw, nh; rgba = bc::half(rgba.data(), w, h, nw, nh); w = nw, h = nh; }
        }
        writer.add(key, g);
    });
    std::printf("%zu pictures, %.1f MB\n", writer.finish(), double(fs::file_size(out)) / 1e6);
    for (const auto& id : missing) std::fprintf(stderr, "%s: not in these game files\n", id.c_str());
    return missing.empty() && !bad ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) try {
    const std::string command = argc > 3 ? argv[1] : "";
    if (command == "list") return list(argc, argv);
    if (command == "dump" && argc > 4) return dump(argc, argv);
    if (command == "worn" && argc == 5) return worn(argv);
    if (command == "pack" && argc > 4) return pack(argc, argv);
    std::fprintf(stderr, "usage: skate3_hd_textures list <out dir> <game files>...\n"
                         "       skate3_hd_textures dump <out dir> <ids.txt> <game files>...\n"
                         "       skate3_hd_textures worn <out dir> <Skate 3's createacharacter.big> <Skate 1 / Skate 2 disc image or data folder>\n"
                         "       skate3_hd_textures pack <out.s3hd> <dir> <game files>... [the folder of worn]\n");
    return 2;
} catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
}
