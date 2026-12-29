// ==== fast compile ==== renderer/src/spirv_trim.hpp: a shader cut down for its constants keeps the blocks that can run, loses the others, and
// what is left holds together (every branch goes to a block that is there, every phi names exactly the blocks that come to it).
// The files: the test's own shader, then the game's map shaders where this build has them (cut for many masks; the shape alone).
#include "spirv_trim.hpp"

#include <bit>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <string>

using Words = std::vector<std::uint32_t>;
using Constants = std::vector<std::pair<std::uint32_t, std::uint32_t>>;

static Words read(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    Words words(static_cast<std::size_t>(file.tellg()) / 4);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(words.size() * 4));
    return words;
}

static std::string wrong_shape(const Words& w) { // "" = it holds together
    std::map<std::uint32_t, std::set<std::uint32_t>> from; // a block -> the blocks that go to it
    std::set<std::uint32_t> labels;
    std::vector<std::pair<std::uint32_t, std::set<std::uint32_t>>> phis;
    std::uint32_t block = 0;
    for (std::size_t i = 5; i < w.size(); i += w[i] >> 16) {
        const std::uint32_t op = w[i] & 0xffffu, count = w[i] >> 16;
        if (!count || i + count > w.size()) return "a broken instruction";
        if (op == 248) { if (block) return "a block without an end"; block = w[i + 1]; if (!labels.insert(block).second) return "a block twice"; }
        else if (op == 246 || op == 247) { from[w[i + 1]]; if (op == 246) from[w[i + 2]]; } // merge blocks must be there too
        else if (op == 245) { std::set<std::uint32_t> parents; for (std::uint32_t k = 4; k < count; k += 2) parents.insert(w[i + k]); phis.push_back({block, parents}); }
        else if (op == 249) from[w[i + 1]].insert(block);
        else if (op == 250) from[w[i + 2]].insert(block), from[w[i + 3]].insert(block);
        else if (op == 251) { from[w[i + 2]].insert(block); for (std::uint32_t k = 4; k < count; k += 2) from[w[i + k]].insert(block); }
        if (op >= 249 && op <= 255) block = 0;
    }
    for (const auto& [to, parents] : from) if (!labels.count(to)) return "a branch to a block that is gone";
    for (const auto& [at, parents] : phis) if (parents != from[at]) return "a phi that names other blocks than come to it";
    return "";
}

static bool uses(const Words& w, float number) { // in an add, a multiply, a phi, a select or an extended instruction
    std::set<std::uint32_t> ids;
    for (std::size_t i = 5; i < w.size(); i += w[i] >> 16) {
        const std::uint32_t op = w[i] & 0xffffu, count = w[i] >> 16;
        if (op == 43 && count == 4 && w[i + 3] == std::bit_cast<std::uint32_t>(number)) ids.insert(w[i + 2]);
        if (op == 129 || op == 133 || op == 245 || op == 169 || op == 12)
            for (std::uint32_t k = 3; k < count; ++k) if (ids.count(w[i + k])) return true;
    }
    return false;
}

int main(int count, char** paths) {
    int failures = 0;
    const auto check = [&](bool ok, const std::string& what) { if (!ok) ++failures, std::printf("FAILED: %s\n", what.c_str()); };
    const Words shader = count > 1 ? read(paths[1]) : Words{};
    check(!shader.empty(), "the test shader is there");
    struct Case { std::uint32_t off, only; std::set<int> left; };
    for (const auto& c : {Case{0, 0, {11, 22, 33, 44, 45, 55}}, Case{1, 0, {22, 33, 44, 45, 55}}, Case{2, 0, {11, 33, 44, 45, 55}}, Case{3, 0, {33, 44, 45, 55}},
                          Case{0, 1, {11, 22, 33}}, Case{0, 2, {11, 22, 44, 45}}, Case{3, 9, {55}}}) {
        const Constants constants{{1, c.off}, {2, c.only}, {99, 5}}; // (one the shader does not have)
        const auto cut = skate3::render::trim_spirv(shader, constants);
        const std::string name = "off " + std::to_string(c.off) + " only " + std::to_string(c.only) + ": ";
        check(wrong_shape(cut) == "", name + wrong_shape(cut));
        for (const int n : {11, 22, 33, 44, 45, 55}) check(uses(cut, static_cast<float>(n)) == (c.left.count(n) != 0), name + std::to_string(n) + (c.left.count(n) ? " is gone" : " is still there"));
    }
    Words torn(shader.begin(), shader.begin() + static_cast<std::ptrdiff_t>(shader.size() / 2));
    torn.back() = 0x00ff0000u; // an instruction past the end
    check(skate3::render::trim_spirv(torn, Constants{{1, 3}}) == torn, "a file that is not whole comes back as it was");
    check(skate3::render::trim_spirv(Words{}, Constants{}).empty(), "and an empty one");
    std::mt19937 random(7);
    for (int i = 2; i < count; ++i) {
        const Words map = read(paths[i]);
        std::size_t smallest = map.size();
        for (int n = 0; n < 24 && !map.empty(); ++n) {
            Constants constants{{1, n % 3 ? random() | random() : random() & random()}, {11, n % 4}};
            for (std::uint32_t k = 3; k <= 10; ++k) constants.push_back({k, random() & random() & random()});
            const auto cut = skate3::render::trim_spirv(map, constants);
            smallest = std::min(smallest, cut.size());
            const auto wrong = wrong_shape(cut);
            check(wrong.empty(), std::string(paths[i]) + " try " + std::to_string(n) + ": " + wrong);
        }
        std::printf("%s: %zu words, cut to %zu at the least\n", paths[i], map.size(), smallest);
        if (map.empty()) continue;
        // ==== chowder ==== its lookups are gone from the shader the game runs without the mod, and there with it
        const auto lookups = [&](const Words& w) {
            int n = 0;
            for (std::size_t k = 5; k < w.size(); k += w[k] >> 16) n += (w[k] & 0xffffu) == 87 || (w[k] & 0xffffu) == 88;
            return n;
        };
        const auto without = skate3::render::trim_spirv(map, Constants{}), with = skate3::render::trim_spirv(skate3::render::spirv_with_constant_on(map, 12), Constants{});
        check(wrong_shape(with).empty(), std::string(paths[i]) + " Chowder: " + wrong_shape(with));
        check(lookups(without) < lookups(with), std::string(paths[i]) + ": Chowder's lookups are not switched");
        std::printf("%s: %d texture lookups, %d with Chowder\n", paths[i], lookups(without), lookups(with));
        // ==== ray tracing ==== likewise what reads the rays' pictures
        const auto rays = skate3::render::trim_spirv(skate3::render::spirv_with_constant_on(map, 13), Constants{});
        const auto fetches = [](const Words& w) {
            int n = 0;
            for (std::size_t k = 5; k < w.size(); k += w[k] >> 16) n += (w[k] & 0xffffu) == 95; // OpImageFetch
            return n;
        };
        check(wrong_shape(rays).empty(), std::string(paths[i]) + " Ray Tracing: " + wrong_shape(rays));
        check(fetches(without) < fetches(rays), std::string(paths[i]) + ": the rays' pictures are not switched");
    }
    if (failures) { std::printf("%d shader cut checks failed\n", failures); return 1; }
    std::printf("shader cuts: all checks passed\n");
    return 0;
}
