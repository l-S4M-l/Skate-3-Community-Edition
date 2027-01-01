// SPDX-License-Identifier: GPL-3.0-only
// ==== HD textures ==== see hd_textures.hpp.
#include "skate3/assets/hd_textures.hpp"

#include "skate3/assets/bc_encode.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/io/plain_name.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <iostream>
#include <mutex>
#include <set>
#include <span>
#include <stdexcept>
#include <vector>

namespace skate3::assets::hd {
namespace {

constexpr char kMagic[8] = {'S', '3', 'H', 'D', 'T', 'E', 'X', '1'};
struct Head { char magic[8]; std::uint32_t count, zero; std::uint64_t list; };
struct Entry { tas::KeyId id; std::uint64_t offset, size; };
static_assert(sizeof(Head) == 24 && sizeof(Entry) == 24);

struct Pack { std::filesystem::path path; std::vector<Entry> entries; };
std::vector<Pack> packs;

[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string("HD textures: ") + what); }

std::shared_ptr<GpuTexture> open_texture(const tas::Key& key, std::span<const std::uint8_t> sealed) {
    std::vector<std::uint8_t> plain;
    if (tas::open_sealed(key, sealed, plain) != tas::OpenResult::ok) fail("a picture does not open");
    std::uint32_t head[4];
    if (plain.size() < sizeof head) fail("a picture is cut short");
    std::memcpy(head, plain.data(), sizeof head);
    auto g = std::make_shared<GpuTexture>(blank(static_cast<GpuTextureFormat>(head[0]), head[1], head[2], head[3]));
    if (plain.size() != sizeof head + g->data.size()) fail("a picture has another size than its header says");
    std::memcpy(g->data.data(), plain.data() + sizeof head, g->data.size());
    return g;
}

} // namespace

tas::Key texture_key(const GpuTexture& g) {
    if (g.rows_flipped) fail("the key is of the texture as stored");
    static constexpr char domain[] = "skate 3 community edition hd textures"; // with its closing 0
    const std::uint32_t shape[5] = {std::uint32_t(g.format), g.width, g.height, g.faces, std::uint32_t(g.levels.size())};
    std::vector<std::uint8_t> text(sizeof domain + sizeof shape + g.data.size());
    std::memcpy(text.data(), domain, sizeof domain);
    std::memcpy(text.data() + sizeof domain, shape, sizeof shape);
    std::memcpy(text.data() + sizeof domain + sizeof shape, g.data.data(), g.data.size());
    return tas::sha256(text);
}

tas::Key picture_key(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba) {
    GpuTexture g;
    g.format = GpuTextureFormat::b8g8r8a8;
    g.width = width;
    g.height = height;
    g.levels.push_back({width, height, 0, rgba.size()});
    g.data.assign(rgba.begin(), rgba.end());
    return texture_key(g);
}

std::string id_text(const tas::Key& key) { return tas::key_id_text(tas::key_id(key)); }

GpuTexture blank(GpuTextureFormat format, std::uint32_t width, std::uint32_t height, std::uint32_t levels) {
    if (format != GpuTextureFormat::bc1 && format != GpuTextureFormat::bc3) fail("a picture is neither BC1 nor BC3");
    if (!width || !height || width > 8192 || height > 8192 || !levels || levels > 14 || (std::max(width, height) >> (levels - 1)) == 0) fail("a picture has a bad size");
    GpuTexture g;
    g.format = format;
    g.width = width;
    g.height = height;
    std::size_t total = 0;
    for (std::uint32_t l = 0; l < levels; ++l) { // as extract_xenos_texture lays them out
        GpuTextureLevel L;
        L.width = std::max(width >> l, 1u);
        L.height = std::max(height >> l, 1u);
        L.offset = total;
        L.face_size = std::size_t((L.width + 3) / 4) * ((L.height + 3) / 4) * gpu_format_block_bytes(format);
        total = (total + L.face_size + 15) & ~std::size_t{15};
        g.levels.push_back(L);
    }
    g.data.assign(total, 0);
    return g;
}

GpuTexture encode_picture(std::vector<std::uint8_t> rgba, std::uint32_t w, std::uint32_t h) {
    bool alpha = false;
    for (std::size_t i = 3; i < rgba.size() && !alpha; i += 4) alpha = rgba[i] != 255;
    std::uint32_t levels = 1;
    while (std::max(w, h) >> levels) ++levels;
    auto g = blank(alpha ? GpuTextureFormat::bc3 : GpuTextureFormat::bc1, w, h, levels);
    for (std::uint32_t l = 0; l < levels; ++l) {
        const auto blocks = bc::encode(rgba.data(), w, h, alpha);
        std::memcpy(g.data.data() + g.levels[l].offset, blocks.data(), std::min(blocks.size(), g.levels[l].face_size));
        if (l + 1 < levels) { std::uint32_t nw, nh; rgba = bc::half(rgba.data(), w, h, nw, nh); w = nw, h = nh; }
    }
    return g;
}

struct PackWriter::State {
    skate3::io::ofstream out;
    std::mutex mutex;
    std::vector<Entry> entries;
    std::set<tas::KeyId> ids;
    std::uint64_t at = sizeof(Head);
};

PackWriter::PackWriter(const std::filesystem::path& path) : s_(std::make_unique<State>()) {
    s_->out.open(path, std::ios::binary | std::ios::trunc);
    const Head head{}; // no magic: not a pack yet
    s_->out.write(reinterpret_cast<const char*>(&head), sizeof head);
}
PackWriter::~PackWriter() = default;

void PackWriter::add(const tas::Key& key, const GpuTexture& g) {
    const std::uint32_t head[4] = {std::uint32_t(g.format), g.width, g.height, std::uint32_t(g.levels.size())};
    std::vector<std::uint8_t> plain(sizeof head + g.data.size());
    std::memcpy(plain.data(), head, sizeof head);
    std::memcpy(plain.data() + sizeof head, g.data.data(), g.data.size());
    const auto sealed = tas::seal(key, plain, 1);
    if (sealed.empty()) fail("a picture could not be sealed");
    std::lock_guard lock(s_->mutex);
    const auto id = tas::key_id(key);
    if (!s_->ids.insert(id).second) return;
    s_->entries.push_back({id, s_->at, sealed.size()});
    s_->out.write(reinterpret_cast<const char*>(sealed.data()), static_cast<std::streamsize>(sealed.size()));
    s_->at += sealed.size();
}

std::size_t PackWriter::finish() {
    auto& e = s_->entries;
    std::sort(e.begin(), e.end(), [](const Entry& a, const Entry& b) { return a.id < b.id; });
    s_->out.write(reinterpret_cast<const char*>(e.data()), static_cast<std::streamsize>(e.size() * sizeof(Entry)));
    Head head{{}, static_cast<std::uint32_t>(e.size()), 0, s_->at};
    std::memcpy(head.magic, kMagic, sizeof kMagic);
    s_->out.seekp(0);
    s_->out.write(reinterpret_cast<const char*>(&head), sizeof head);
    s_->out.close();
    if (!s_->out) fail("the pack file could not be written");
    return e.size();
}

void open_packs(const std::filesystem::path& dir) {
    packs.clear();
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    if (!skate3::io::is_directory(dir, ec)) return;
    for (const auto& mod : skate3::io::directory_iterator(dir, ec))
        if (std::error_code none; skate3::io::is_directory(mod.path() / "mod", none))
            for (const auto& f : skate3::io::directory_iterator(mod.path() / "mod", none))
                if (f.path().extension() == ".s3hd") files.push_back(f.path());
    std::sort(files.begin(), files.end());
    for (const auto& path : files) {
        try {
            skate3::io::ifstream in(path, std::ios::binary);
            const std::uint64_t size = skate3::io::file_size(path);
            Head head{};
            if (!in.read(reinterpret_cast<char*>(&head), sizeof head) || std::memcmp(head.magic, kMagic, sizeof kMagic) != 0) fail("not a pack file");
            if (head.list < sizeof head || head.list > size || size - head.list != std::uint64_t{head.count} * sizeof(Entry)) fail("its list is cut short");
            Pack p{path, std::vector<Entry>(head.count)};
            if (!in.seekg(static_cast<std::streamoff>(head.list)) || !in.read(reinterpret_cast<char*>(p.entries.data()), static_cast<std::streamsize>(p.entries.size() * sizeof(Entry)))) fail("its list is cut short");
            for (std::size_t i = 0; i < p.entries.size(); ++i) {
                const auto& e = p.entries[i];
                if (e.offset < sizeof head || e.offset > head.list || e.size > head.list - e.offset || e.size > (128u << 20) || (i && e.id < p.entries[i - 1].id)) fail("its list is damaged");
            }
            std::cout << "HD_TEXTURES " << skate3::io::name_text(path) << ": " << p.entries.size() << " pictures\n";
            packs.push_back(std::move(p));
        } catch (const std::exception& e) { std::cout << "HD_TEXTURES " << skate3::io::name_text(path) << " left out: " << e.what() << '\n'; }
    }
}

// The packs' picture under `key`, else null.
static std::shared_ptr<GpuTexture> in_packs(const tas::Key& key) {
    const auto id = tas::key_id(key);
    for (const auto& p : packs) {
        const auto e = std::lower_bound(p.entries.begin(), p.entries.end(), id, [](const Entry& x, const tas::KeyId& y) { return x.id < y; });
        if (e == p.entries.end() || e->id != id) continue;
        try {
            std::vector<std::uint8_t> sealed(static_cast<std::size_t>(e->size));
            skate3::io::ifstream in(p.path, std::ios::binary);
            if (!in.seekg(static_cast<std::streamoff>(e->offset)) || !in.read(reinterpret_cast<char*>(sealed.data()), static_cast<std::streamsize>(sealed.size()))) fail("a picture cannot be read");
            return open_texture(key, sealed);
        } catch (const std::exception& x) {
            static std::atomic<int> said{0};
            if (said++ < 5) std::cout << x.what() << " (" << skate3::io::name_text(p.path) << "): the game's own texture is used\n";
        }
    }
    return nullptr;
}

std::shared_ptr<GpuTexture> best(GpuTexture original) {
    if (!packs.empty() && original.faces == 1)
        if (auto larger = in_packs(texture_key(original))) return larger;
    return std::make_shared<GpuTexture>(std::move(original));
}

std::shared_ptr<GpuTexture> best_picture(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba) {
    return packs.empty() ? nullptr : in_packs(picture_key(width, height, rgba));
}

} // namespace skate3::assets::hd
