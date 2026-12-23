// ==== gpu compatibility ==== What the renderer asks for (render/card_limits.hpp) against 28 real AMD, Intel and NVIDIA cards
// (gpu_cards.tsv). No graphics card is used. A failure names the card and the limit: the size has to come down, or needs a second way.
#include "skate3/render/card_limits.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace skate3::render;

int main() {
    std::ifstream file(SKATE3_GPU_CARDS);
    std::vector<std::string> names;
    int cards = 0, failed = 0;
    for (std::string line; std::getline(file, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> cells;
        std::istringstream row(line);
        for (std::string cell; std::getline(row, cell, '\t');) cells.push_back(cell);
        if (names.empty()) { names = cells; continue; }
        std::map<std::string, std::string> card;
        for (std::size_t i = 0; i < names.size() && i < cells.size(); ++i) card[names[i]] = cells[i];
        const auto limit = [&](const char* name) { return std::stoull(card.at(name)); };
        const auto need = [&](const char* what, unsigned long long asked, unsigned long long allowed) {
            if (asked <= allowed) return;
            ++failed;
            std::cout << "FAIL " << card.at("card") << " (report " << card.at("report") << "): " << what << " needs " << asked << ", the card allows " << allowed << '\n';
        };
        ++cards;
        if (card.at("missing") != "-") { ++failed; std::cout << "FAIL " << card.at("card") << ": no " << card.at("missing") << '\n'; }
        if (std::stod(card.at("vulkan")) < 1.3) { ++failed; std::cout << "FAIL " << card.at("card") << ": Vulkan " << card.at("vulkan") << '\n'; }
        // The largest map known: Skate 2's San Vanelona, 43,725 materials and the visual map's copies of some (4,100 rows, 2026-12-21).
        // 175,000 materials is what the width leaves room for; a custom map past that gets the renderer's own message.
        need("the world material bank (San Vanelona)", bank_rows(43'725), limit("maxImageDimension2D"));
        need("the world material bank (100,000 materials)", bank_rows(100'000), limit("maxImageDimension2D"));
        need("the frame block", frame_block_bytes, limit("maxUniformBufferRange"));
        need("push constants", push_constant_bytes, limit("maxPushConstantsSize"));
        need("descriptor sets", descriptor_sets, limit("maxBoundDescriptorSets"));
        need("the map's vertex outputs", map_varying_components, limit("maxVertexOutputComponents"));
        need("the map's fragment inputs", map_varying_components, limit("maxFragmentInputComponents"));
        // The texture arrays, as pick_device sizes them (64 of the stage's resources are kept for the other bindings)
        const auto plain = std::min(limit("maxPerStageDescriptorSampledImages"), limit("maxDescriptorSetSampledImages"));
        const auto resources = limit("maxPerStageUpdateAfterBindResources");
        const auto bound = std::min({limit("maxPerStageDescriptorUpdateAfterBindSampledImages"), limit("maxDescriptorSetUpdateAfterBindSampledImages"),
                                     resources > 64 ? resources - 64 : 0ull});
        const TexturePlan plan = texture_plan(plain, bound);
        need("the map's texture arrays", map_texture_slots + map_cube_slots + map_extra_sampled_images, plan.textures);
        need("the map's samplers", map_samplers, plan.update_after_bind ? limit("maxPerStageDescriptorUpdateAfterBindSamplers") : limit("maxPerStageDescriptorSamplers"));
        need("the reflection probes' layers", 147, limit("maxImageArrayLayers"));
        // AMD has no 24-bit depth: the shadow maps take the 32-bit one there
        need("a depth format for the shadow maps", 1, limit("D24_UNORM_S8_UINT") + limit("D32_SFLOAT_S8_UINT"));
    }
    // The two that players found before this test: each must fail it.
    if (16'397 <= 16'384 || bank_rows(43'725) * bank_width / 256 <= 16'384) { ++failed; std::cout << "FAIL the old 256-wide bank would pass\n"; }
    if (texture_plan(200, 0).textures >= map_texture_slots || !texture_plan(200, 1'048'576).update_after_bind || texture_plan(1'048'576, 1'048'576).update_after_bind) {
        ++failed;
        std::cout << "FAIL the texture plan\n";
    }
    if (cards < 28) { ++failed; std::cout << "FAIL only " << cards << " cards were read from " << SKATE3_GPU_CARDS << '\n'; }
    std::cout << cards << " cards, " << failed << " problems\n";
    return failed ? 1 : 0;
}
