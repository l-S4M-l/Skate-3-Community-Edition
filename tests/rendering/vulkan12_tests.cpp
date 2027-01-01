// ==== vulkan 1.2 ==== render/vulkan_mode.hpp (which Vulkan, which card), src/vulkan_compat.hpp's Vulkan 1.0 flags and
// src/spirv_vulkan12.hpp: every shader of this build as a Vulkan 1.2 card gets it, checked with the SDK's spirv-val.
// usage: skate3_vulkan12_tests <folder for the rewritten shaders> <spirv-val or ""> <shader folder>...
#include "vulkan_compat.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace skate3::render;

namespace {
int failures = 0;
void expect(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); }
}
// a .spv, or glslc's "{0x07230203,...}" text (.spv.inc)
std::vector<std::uint32_t> read_shader(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(file), {}};
    std::vector<std::uint32_t> words;
    if (path.extension() == ".spv") {
        words.resize(bytes.size() / 4);
        std::memcpy(words.data(), bytes.data(), words.size() * 4);
    } else
        for (std::size_t at = bytes.find("0x"); at != std::string::npos; at = bytes.find("0x", at + 2)) words.push_back(static_cast<std::uint32_t>(std::strtoul(bytes.c_str() + at, nullptr, 16)));
    return words;
}
std::size_t count_op(const std::vector<std::uint32_t>& code, std::uint32_t op) {
    std::size_t n = 0;
    for (std::size_t at = 5; at < code.size() && (code[at] >> 16); at += code[at] >> 16) n += (code[at] & 0xFFFFu) == op;
    return n;
}
} // namespace

int main(int argc, char** argv) {
    constexpr std::uint32_t v14 = (1u << 22) | (4u << 12);
    expect(vulkan_mode("auto") == VulkanMode::automatic && vulkan_mode("vulkan_1_3") == VulkanMode::v1_3 && vulkan_mode("vulkan_1_2") == VulkanMode::v1_2 && !vulkan_mode("vulkan_1_1") && !vulkan_mode(""), "the setting's words");
    const std::string_view kepler[] = {"VK_KHR_synchronization2", "VK_EXT_extended_dynamic_state", "VK_EXT_shader_demote_to_helper_invocation", "VK_EXT_pipeline_creation_cache_control"};
    for (const VulkanMode mode : {VulkanMode::automatic, VulkanMode::v1_3}) {
        expect(pick_vulkan_parts(mode, vulkan_api_1_3, {}).core && pick_vulkan_parts(mode, v14, kepler).core, "a card with 1.3 plays with it");
        expect(!pick_vulkan_parts(mode, vulkan_api_1_2, kepler).core, "a card without 1.3 plays with 1.2");
        expect(vulkan_card_score(mode, vulkan_api_1_3, 2) > vulkan_card_score(mode, vulkan_api_1_2, 3), "a card with 1.3 goes first");
        expect(vulkan_card_score(mode, vulkan_api_1_3, 1) < vulkan_card_score(mode, vulkan_api_1_2, 2), "a real card with 1.2 goes before a program with 1.3");
    }
    const VulkanParts old = pick_vulkan_parts(VulkanMode::automatic, vulkan_api_1_2 + 175, kepler);
    expect(!old.core && !old.rendering && old.sync && old.dynamic_state && old.demote && old.cache_control, "each part from its own extension");
    const VulkanParts bare = pick_vulkan_parts(VulkanMode::v1_2, v14, {});
    expect(!bare.core && !bare.rendering && !bare.sync && !bare.dynamic_state && !bare.demote && !bare.cache_control, "1.2 asked for on a new card, no extension");
    expect(dynamic_rendering_crashes(true, 1656899) && dynamic_rendering_crashes(true, (100u << 14) | 9316) && !dynamic_rendering_crashes(true, (101u << 14) | 6129) && !dynamic_rendering_crashes(false, 1656899),
           "issue 41's Intel driver (101.2115) and older ones: no dynamic rendering; newer ones and other makers' as before");
    expect(vulkan_card_score(VulkanMode::v1_2, vulkan_api_1_2, 3) > vulkan_card_score(VulkanMode::v1_2, v14, 2), "1.2 asked for: the graphics card before the processor's chip");

    expect(stages_1_0(VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT) == (VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT) && stages_1_0(VK_PIPELINE_STAGE_2_NONE) == 0 &&
               stages_1_0(VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT) == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, "stages in Vulkan 1.0's flags");
    expect(access_1_0(VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT) == (VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT) &&
               access_1_0(VK_ACCESS_2_SHADER_STORAGE_READ_BIT) == VK_ACCESS_SHADER_READ_BIT, "accesses in Vulkan 1.0's flags");

    if (argc < 4) { std::printf("no shader folder given\n"); return 1; }
    const std::filesystem::path out = argv[1];
    std::filesystem::create_directories(out);
    std::size_t shaders = 0, discards = 0;
    std::string checked;
    for (int i = 3; i < argc; ++i)
        for (const auto& entry : std::filesystem::directory_iterator(argv[i])) {
            const std::string name = entry.path().filename().string();
            if (!name.ends_with(".spv") && !name.ends_with(".spv.inc")) continue;
            const auto code = read_shader(entry.path());
            ++shaders;
            std::vector<std::uint32_t> before;
            for (const bool demote : {true, false}) {
                std::vector<std::uint32_t> made;
                try { made = spirv_for_vulkan12(code, demote); } catch (const std::exception& e) { expect(false, name + ": " + e.what()); continue; }
                expect(made[1] <= 0x00010500u, name + ": SPIR-V 1.5");
                expect(count_op(made, 5380) == (demote ? count_op(code, 5380) : 0) && count_op(made, 252) >= (demote ? 0 : count_op(code, 5380)), name + ": its discards");
                if (demote) discards += count_op(code, 5380);
                if (made == before) continue; // (no discard in it: the same code again)
                before = made;
                const auto file = out / (name + (demote ? ".demote.spv" : ".kill.spv"));
                std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(made.data()), static_cast<std::streamsize>(made.size() * 4));
                if (*argv[2]) expect(std::system(("\"\"" + std::string(argv[2]) + "\" --target-env vulkan1.2 \"" + file.string() + "\"\"").c_str()) == 0, file.filename().string() + ": spirv-val");
            }
        }
    expect(shaders > 0 && discards > 0, "shaders with a discard among them");
    std::printf("%zu shaders, %zu discards, spirv-val %s, %d failures\n", shaders, discards, *argv[2] ? "run" : "not found: the rewritten shaders were not checked", failures);
    return failures != 0;
}
