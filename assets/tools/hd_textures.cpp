// SPDX-License-Identifier: GPL-3.0-only
// skate3_hd_textures: the builder of HD texture packs (research/modding/HD_TEXTURES.md, assets/hd_textures.hpp).
//
//   skate3_hd_textures list <out dir> <.big or folder>...           every texture of the game files, once by content:
//                                                                   <out>/textures.tsv (counts and kinds, no game bytes)
//   skate3_hd_textures dump <out dir> <ids.txt> <.big or folder>... level 0 of the listed ids as <out>/<id>.rgba (u32 width, height,
//                                                                   RGBA8, rows as stored): the upscaler's input, kept on this PC only
//   skate3_hd_textures pack <out.s3hd> <dir> <.big or folder>...    the pack of <dir>/<id>.rgba (the upscaled pictures, same form): BC1,
//                                                                   or BC3 where it has alpha, with every mip, each locked to its
//                                                                   original (which is why the game files are read again)
#include "skate3/assets/bc_encode.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/hd_textures.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/world_district.hpp"
#include "skate3/assets/xenos_texture.hpp"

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

std::vector<fs::path> bigs(int argc, char** argv, int first) {
    std::vector<fs::path> out;
    for (int i = first; i < argc; ++i) {
        if (fs::is_directory(argv[i])) {
            for (const auto& e : fs::recursive_directory_iterator(argv[i])) if (lower(e.path().extension().string()) == ".big") out.push_back(e.path());
        } else out.emplace_back(argv[i]);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Every RX2 of an archive: its own .rx2 entries and the assets inside its world-stream cells (each asset id once).
// `visit` is called from several threads.
void walk(const fs::path& path, const std::function<void(const std::string& where, std::uint64_t asset, std::span<const std::uint8_t>)>& visit,
          std::map<std::string, std::size_t>& skipped) {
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
        { // the skater's clothes: which map a texture is, from the archive's cas_db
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
        walk(path, [&](const std::string& where, std::uint64_t asset, std::span<const std::uint8_t> data) {
            Rx2Arena arena;
            try { arena = parse_rx2(data); } catch (const std::exception& e) { std::lock_guard l(mutex); ++failed[std::string("arena: ") + e.what()]; return; }
            for (const auto& m : arena.materials) {
                std::lock_guard l(mutex);
                for (const auto& p : m.params) {
                    if (const auto n = converter_material_texture(p.string_value); !n.empty()) { roles[n].insert(p.name); shaders[n].insert(m.attributor_material); }
                }
                for (const auto& [role, guid] : m.texture_refs) {
                    char t[32];
                    std::snprintf(t, sizeof t, "guid:%016llx", static_cast<unsigned long long>(guid));
                    roles[t].insert(role), shaders[t].insert(m.attributor_material);
                }
            }
            for (std::size_t i = 0; i < arena.textures.size(); ++i) {
                const auto& t = arena.textures[i];
                try {
                    const auto g = extract_xenos_texture(data, t);
                    const auto id = hd::id_text(hd::texture_key(g));
                    std::string name = lower(t.name);
                    if (name.ends_with(".texture")) name.resize(name.size() - 8);
                    char guid[32];
                    std::snprintf(guid, sizeof guid, "guid:%016llx", static_cast<unsigned long long>(t.guid.value_or(0)));
                    std::lock_guard l(mutex);
                    auto& f = found[id];
                    if (!f.copies++) f = {g.width, g.height, g.faces, std::uint32_t(g.levels.size()), g.format, g.data.size(), 1, {}, {}, where};
                    f.bigs.insert(file);
                    if (!name.empty()) f.names.insert(name);
                    if (t.guid) f.names.insert(guid);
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
        walk(path, [&](const std::string&, std::uint64_t, std::span<const std::uint8_t> data) {
            for (const auto& t : parse_rx2(data).textures) {
                GpuTexture g;
                try { g = extract_xenos_texture(data, t); } catch (const std::exception&) { continue; } // (a format `list` counts as failed)
                const auto key = hd::texture_key(g);
                const auto id = hd::id_text(key);
                { std::lock_guard l(mutex); if (!wanted.erase(id)) continue; }
                use(id, key, g);
            }
        }, skipped);
    }
    return wanted;
}

int dump(int argc, char** argv) {
    const fs::path out = argv[2];
    fs::create_directories(out);
    std::set<std::string> ids;
    std::ifstream in(argv[3]);
    for (std::string id; in >> id;) ids.insert(id);
    const auto n = ids.size();
    const auto missing = each(std::move(ids), bigs(argc, argv, 4), [&](const std::string& id, const tas::Key&, const GpuTexture& g) {
        const auto rgba = decode_texture_level(g, 0);
        std::ofstream file(out / (id + ".rgba"), std::ios::binary);
        file.write(reinterpret_cast<const char*>(&g.width), 4).write(reinterpret_cast<const char*>(&g.height), 4);
        file.write(reinterpret_cast<const char*>(rgba.data()), static_cast<std::streamsize>(rgba.size()));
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
    if (command == "pack" && argc > 4) return pack(argc, argv);
    std::fprintf(stderr, "usage: skate3_hd_textures list <out dir> <.big or folder>...\n"
                         "       skate3_hd_textures dump <out dir> <ids.txt> <.big or folder>...\n"
                         "       skate3_hd_textures pack <out.s3hd> <dir> <.big or folder>...\n");
    return 2;
} catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
}
