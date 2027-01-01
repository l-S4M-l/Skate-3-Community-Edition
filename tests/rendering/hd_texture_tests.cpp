// SPDX-License-Identifier: GPL-3.0-only
// HD texture packs (assets/hd_textures.hpp), no game data needed: the texture a picture was made for opens it, one changed byte or
// another shape does not, and with no pack, a damaged picture or a damaged pack file the game's own texture is used.
#include "skate3/assets/cas_originals.hpp"
#include "skate3/assets/hd_textures.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3::assets;
namespace fs = std::filesystem;

namespace {
unsigned checks = 0;
void require(bool condition, const std::string& label) { ++checks; if (!condition) throw std::runtime_error(label); }

GpuTexture filled(std::uint32_t w, std::uint32_t h, std::uint32_t levels, std::uint32_t seed) {
    auto g = hd::blank(GpuTextureFormat::bc1, w, h, levels);
    for (auto& b : g.data) b = static_cast<std::uint8_t>((seed = seed * 1664525u + 1013904223u) >> 24);
    return g;
}
bool same(const GpuTexture& a, const GpuTexture& b) { return a.width == b.width && a.height == b.height && a.levels.size() == b.levels.size() && a.data == b.data; }
std::vector<char> read(const fs::path& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
void write(const fs::path& p, const std::vector<char>& b) { std::ofstream(p, std::ios::binary).write(b.data(), static_cast<std::streamsize>(b.size())); }

void run(const fs::path& root) {
    const auto own = filled(64, 32, 7, 1), other = filled(64, 32, 7, 2), large = filled(256, 128, 9, 3), other_large = filled(256, 128, 9, 4);
    const auto file = root / "pack" / "mod" / "test.s3hd";
    fs::create_directories(file.parent_path());
    require(same(*hd::best(own), own), "no pack: the game's own");
    const std::vector<std::uint8_t> clothes(64 * 32 * 4, 7); // (a picture the game laid out: Skate 1's / Skate 2's clothes)
    require(!hd::best_picture(64, 32, clothes), "no pack: no larger picture");
    SkateTexture deck{"deck", 64, 32, 0, std::vector<std::uint8_t>(64 * 32 * 4), nullptr}; // a Skate 1 deck's map, and its larger copy: green, one end of the graphic red
    for (std::size_t i = 0; i < deck.rgba.size(); ++i) deck.rgba[i] = static_cast<std::uint8_t>(i * 7);
    std::vector<std::uint8_t> large_deck(128 * 64 * 4);
    for (std::size_t i = 0; i < 128 * 64; ++i) large_deck[i * 4 + (i >= 128 * 32 && i % 128 < 32 ? 0 : 1)] = large_deck[i * 4 + 3] = 255;
    {
        hd::PackWriter w(file);
        w.add(hd::texture_key(own), large);
        w.add(hd::texture_key(other), other_large);
        w.add(hd::texture_key(own), other_large); // (the first one stays)
        w.add(hd::picture_key(64, 32, clothes), other_large);
        w.add(hd::picture_key(64, 32, deck.rgba), hd::encode_picture(large_deck, 128, 64));
        require(w.finish() == 4, "four pictures");
    }
    hd::open_packs(root);
    require(same(*hd::best(own), large) && same(*hd::best(other), other_large), "the right texture opens its picture");

    const auto worn = hd::best_picture(64, 32, clothes);
    auto changed_clothes = clothes;
    changed_clothes.back() ^= 1;
    require(worn && same(*worn, other_large) && !hd::best_picture(64, 32, changed_clothes) && !hd::best_picture(32, 64, clothes), "a picture opens its own only");

    require(!hd_skate1_deck(deck), "a deck as Skate 1 has it is not one the game turned");
    turn_skate1_deck(deck);
    const auto board = hd_skate1_deck(deck);
    require(board && board->width == 128 && board->levels.size() == 8, "the game's turned deck finds the pack's picture");
    const auto shown = decode_texture_level(*board, 0);
    const auto red = [&](std::size_t x, std::size_t y) { return shown[(y * 128 + x) * 4] > 200 && shown[(y * 128 + x) * 4 + 1] < 50; };
    require(red(108, 40) && red(90, 60) && !red(8, 40) && !red(120, 40) && !red(108, 20), "turned as the map is: the red end at the other end, the ply and the grip as they were");

    for (const std::size_t at : {std::size_t{0}, own.data.size() / 2, own.data.size() - 1}) {
        auto changed = own;
        changed.data[at] ^= 1;
        require(same(*hd::best(changed), changed), "one changed byte: the game's own");
    }
    auto shape = own;
    std::swap(shape.width, shape.height);
    require(same(*hd::best(shape), shape), "the same bytes in another shape: the game's own");
    const auto pack = read(file);
    for (const auto* original : {&own, &other}) { // the pack holds nothing of the original in the clear
        const std::vector<char> part(original->data.begin(), original->data.begin() + 32);
        require(std::search(pack.begin(), pack.end(), part.begin(), part.end()) == pack.end(), "an original in the pack");
    }

    auto damaged = pack; // every picture's bytes: neither opens, both fall back
    for (std::size_t i = 200; i + 100 < damaged.size(); i += 500) damaged[i] ^= 1;
    write(file, damaged);
    hd::open_packs(root);
    require(same(*hd::best(own), own) && same(*hd::best(other), other), "a damaged picture: the game's own");
    for (const std::size_t keep : {std::size_t{0}, std::size_t{10}, pack.size() / 2, pack.size() - 1}) {
        write(file, {pack.begin(), pack.begin() + static_cast<std::ptrdiff_t>(keep)});
        hd::open_packs(root);
        require(same(*hd::best(own), own), "a pack file cut short: the game's own");
    }
    write(file, pack);
    hd::open_packs(root);
    require(same(*hd::best(own), large), "the pack again");
    fs::remove_all(root / "pack");
    require(same(*hd::best(own), own), "the pack file gone while playing: the game's own");
    hd::open_packs(root);
    require(same(*hd::best(own), own), "switched off: the game's own");
}
} // namespace

int main() {
    const auto root = fs::temp_directory_path() / "skate3-hd-texture-tests";
    fs::remove_all(root);
    try {
        run(root);
        fs::remove_all(root);
        std::printf("hd_textures: %u checks passed\n", checks);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
