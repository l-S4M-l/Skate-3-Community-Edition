#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace skate3::render {

// ==== compile budget ==== (research/SHADER_LEAN.md 39) How many of the driver's shader compiles run at once: as many as the PC has threads for and
// the free memory holds, one at least. Free means physical memory (Windows' "available": what it can hand out without paging) and
// commit, whichever is shorter.
struct CompileMemory {
    std::uint64_t free = 0, commit_free = 0; // bytes
};
struct CompileCost {
    std::uint64_t job = 0;   // what one compile takes at its peak
    std::uint64_t spare = 0; // left alone for the game and the rest of the PC
};
// A map shader cut to what its set needs, as a fragment library (NVIDIA): measured, section 39.
inline constexpr CompileCost kTrimmedCompile{std::uint64_t{384} << 20, std::uint64_t{1536} << 20};
// Whole pipelines (AMD, Intel, shader safe mode: another compiler, never measured), or the shader uncut: as before section 39.
inline constexpr CompileCost kWholeCompile{std::uint64_t{1} << 30, std::uint64_t{4} << 30};

inline std::size_t compile_workers(std::size_t threads, CompileMemory memory, CompileCost cost) {
    const std::uint64_t free = std::min(memory.free, memory.commit_free);
    const std::uint64_t held = free > cost.spare ? (free - cost.spare) / cost.job : 0;
    return std::clamp<std::size_t>(static_cast<std::size_t>(std::min<std::uint64_t>(held, threads)), 1, std::max<std::size_t>(1, threads));
}

} // namespace skate3::render
