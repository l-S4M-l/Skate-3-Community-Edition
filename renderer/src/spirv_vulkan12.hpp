#pragma once
// ==== vulkan 1.2 ==== The game's shaders are built for Vulkan 1.3 (SPIR-V 1.6), which a Vulkan 1.2 card does not take. What they use
// of it is one instruction: glslc writes `discard` as OpDemoteToHelperInvocation. So a 1.2 device gets the same module as SPIR-V 1.5,
// rewritten as it is loaded, instead of a second set of shaders in the exe (11 MB more, and another Weather pack).
// tests/rendering/spirv_vulkan12_tests.cpp runs every shader of the build through this and spirv-val.
#include <cstdint>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace skate3::render {

// `demote`: the device has VK_EXT_shader_demote_to_helper_invocation. Without it a discarded pixel ends there (OpKill), as `discard`
// did before Vulkan 1.3. shortcut: its neighbours' texture mips are then the driver's guess at a cut-out's edge, to be looked at if a
// card without the extension turns up (the Kepler and Radeon R9 drivers have it).
inline std::vector<std::uint32_t> spirv_for_vulkan12(std::span<const std::uint32_t> code, bool demote) {
    constexpr std::uint32_t op_extension = 10, op_capability = 17, op_phi = 245, op_label = 248, op_branch = 249, op_kill = 252, op_return = 253,
                            op_demote = 5380, demote_capability = 5379;
    const auto op = [&](std::size_t at) { return code[at] & 0xFFFFu; };
    const auto next = [&](std::size_t at) {
        const std::size_t words = code[at] >> 16;
        if (words == 0 || at + words > code.size()) throw std::runtime_error("SPIR-V: an instruction runs past the end of its shader");
        return at + words;
    };
    if (code.size() < 5 || code[0] != 0x07230203u) throw std::runtime_error("SPIR-V: not a shader");

    std::set<std::pair<std::uint32_t, std::uint32_t>> cut; // (block, the block it no longer reaches)
    if (!demote)
        for (std::size_t at = 5, block = 0; at < code.size(); at = next(at)) {
            if (op(at) == op_label) block = code[at + 1];
            if (op(at) != op_demote) continue;
            const std::size_t end = next(at);
            if (end >= code.size() || (op(end) != op_branch && op(end) != op_return)) throw std::runtime_error("SPIR-V: work after a discard");
            if (op(end) == op_branch) cut.insert({static_cast<std::uint32_t>(block), code[end + 1]});
        }

    std::vector<std::uint32_t> out(code.begin(), code.begin() + 5);
    out.reserve(code.size() + 10);
    if (out[1] > 0x00010500u) out[1] = 0x00010500u;
    bool demotes = false, named = false;
    std::uint32_t block = 0;
    for (std::size_t at = 5; at < code.size(); at = next(at)) {
        const auto words = code.subspan(at, next(at) - at);
        if (op(at) == op_capability && words[1] == demote_capability) {
            demotes = true;
            if (!demote) continue;
        }
        if (demotes && demote && !named && op(at) != op_capability) { // after the capabilities: the extension SPIR-V 1.6 has built in
            named = true;
            out.insert(out.end(), {(10u << 16) | op_extension, 0x5F565053u, 0x5F545845u, 0x6F6D6564u, 0x745F6574u, 0x65685F6Fu, 0x7265706Cu, 0x766E695Fu,
                                   0x7461636Fu, 0x006E6F69u}); // "SPV_EXT_demote_to_helper_invocation"
        }
        if (op(at) == op_label) block = words[1];
        if (op(at) == op_demote && !demote) {
            out.push_back((1u << 16) | op_kill);
            at = next(at); // and the branch it replaces
            continue;
        }
        if (op(at) == op_phi && !cut.empty()) {
            const std::size_t start = out.size();
            out.insert(out.end(), words.begin(), words.begin() + 3);
            for (std::size_t i = 3; i + 1 < words.size(); i += 2)
                if (!cut.contains({words[i + 1], block})) out.insert(out.end(), {words[i], words[i + 1]});
            out[start] = (static_cast<std::uint32_t>(out.size() - start) << 16) | op_phi;
            continue;
        }
        out.insert(out.end(), words.begin(), words.end());
    }
    return out;
}

} // namespace skate3::render
