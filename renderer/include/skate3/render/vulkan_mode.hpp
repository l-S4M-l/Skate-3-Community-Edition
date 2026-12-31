#pragma once
// ==== vulkan 1.2 ==== (user 2026-12-22: "have it as a render option default vk 1.3 but have it so yk older pcs can play it") Which
// Vulkan the game draws with: config.ini `vulkan` (the launcher's Settings > Game). The rules alone, no Vulkan call:
// src/vulkan_compat.hpp acts on them, tests/rendering/vulkan12_tests.cpp checks them.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace skate3::render {

enum class VulkanMode : std::uint8_t { automatic, v1_3, v1_2 }; // automatic: 1.3 on a card that has it, else 1.2

inline std::optional<VulkanMode> vulkan_mode(std::string_view word) {
    if (word == "auto") return VulkanMode::automatic;
    if (word == "vulkan_1_3") return VulkanMode::v1_3;
    if (word == "vulkan_1_2") return VulkanMode::v1_2;
    return std::nullopt;
}

constexpr std::uint32_t vulkan_api_1_2 = (1u << 22) | (2u << 12), vulkan_api_1_3 = (1u << 22) | (3u << 12); // VK_API_VERSION_1_2 / _1_3

// Intel's Windows drivers before 101.3000 (the last ones for its 6th to 10th generation chips) crash inside vkCmdBeginRendering
// (GitHub issue 41: HD 530, driver 101.2115): such a chip is drawn as a Vulkan 1.2 card without dynamic rendering, whatever was asked.
constexpr bool dynamic_rendering_crashes(bool intel_windows_driver, std::uint32_t driver_version) {
    return intel_windows_driver && driver_version < ((101u << 14) | 3000u); // (Intel's packing: 101.2115 = 101 << 14 | 2115)
}

// How the work of Vulkan 1.3 is done on the picked card. core: its own Vulkan 1.3. Else each part comes from an extension, or
// (false) is done with what every Vulkan 1.2 card has.
struct VulkanParts {
    bool core = false;
    bool rendering = false;     // VK_KHR_dynamic_rendering; else render passes and framebuffers
    bool sync = false;          // VK_KHR_synchronization2; else Vulkan 1.0 barriers, submits and timestamps
    bool dynamic_state = false; // VK_EXT_extended_dynamic_state; else the states are the pipelines' own
    bool demote = false;        // VK_EXT_shader_demote_to_helper_invocation; else discard ends the pixel
    bool cache_control = false; // VK_EXT_pipeline_creation_cache_control; else a remembered pipeline is compiled, not looked up
};

// `usable`: the card's extensions whose feature is on. A card without 1.3 that is asked for it plays with 1.2.
inline VulkanParts pick_vulkan_parts(VulkanMode mode, std::uint32_t api, std::span<const std::string_view> usable) {
    if (mode != VulkanMode::v1_2 && api >= vulkan_api_1_3) return {.core = true};
    const auto has = [&](std::string_view name) { return std::find(usable.begin(), usable.end(), name) != usable.end(); };
    return {.core = false,
            .rendering = has("VK_KHR_dynamic_rendering"),
            .sync = has("VK_KHR_synchronization2"),
            .dynamic_state = has("VK_EXT_extended_dynamic_state"),
            .demote = has("VK_EXT_shader_demote_to_helper_invocation"),
            .cache_control = has("VK_EXT_pipeline_creation_cache_control")};
}

// The card with the highest score draws the game. `kind`: 3 a graphics card, 2 a chip inside the processor, 1 another (a program that
// draws on the processor), 0 Mesa's Dozen. A card or chip with 1.3 goes before every one without it, as when the game needed 1.3, but
// not a mere program before a real card that has 1.2; asked for 1.2, the kind alone decides (an old graphics card next to a new
// processor's own chip).
inline int vulkan_card_score(VulkanMode mode, std::uint32_t api, int kind) {
    return kind + (kind >= 2 && mode != VulkanMode::v1_2 && api >= vulkan_api_1_3 ? 2 : 0);
}

} // namespace skate3::render
