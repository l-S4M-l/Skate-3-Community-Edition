#pragma once

#include "skate3/io/long_path.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace skate3::render {

// ==== shader safety ==== (vk_renderer.cpp shader_guard_enter) While the driver compiles, <folder>/shader-compile-running-<process>.txt is
// there. A start that finds one whose process is gone knows that game ended inside a compile, but not why: a driver that crashed, and a
// player who closed a game that looked stuck, left the same file, and both put this card and driver on the slow, safe compiles until the
// next driver (2026-12-23: the slower compile then looked stuck again). Now:
//  - the crash handler marks the file (mark_compile_fault) when the fault is outside the game's own code: safe mode at the next start;
//  - an unmarked one (Task Manager, a power cut, a driver that ends the process with no fault to catch) counts when it happens twice
//    in a row, with no compile that finished between (compile_finished).
inline constexpr std::string_view kCompileGuardPrefix = "shader-compile-running-";
inline std::filesystem::path compile_guard_file(const std::filesystem::path& folder, unsigned long process) {
    return folder / (std::string(kCompileGuardPrefix) + std::to_string(process) + ".txt");
}
inline std::filesystem::path shader_safe_file(const std::filesystem::path& folder) { return folder / "shader-safe-mode.txt"; }
inline std::filesystem::path compile_ended_file(const std::filesystem::path& folder) { return folder / "shader-compile-ended.txt"; }

inline void compile_finished(const std::filesystem::path& folder) {
    std::error_code ec;
    skate3::io::remove(compile_ended_file(folder), ec);
}

struct ShaderSafeMode {
    bool on = false;
    std::string note; // for the log ("": nothing to say)
};

// At the device pick. `key`: this card and driver; `running(process)`: is that game still there?
template <class Running>
ShaderSafeMode read_shader_safe_mode(const std::filesystem::path& folder, const std::string& key, Running running) {
    ShaderSafeMode mode;
    std::error_code ec;
    std::string what;
    bool fault = false;
    for (const auto& entry : skate3::io::directory_iterator(folder, ec)) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with(kCompileGuardPrefix) || !name.ends_with(".txt")) continue;
        if (running(std::strtoul(name.c_str() + kCompileGuardPrefix.size(), nullptr, 10))) continue;
        const auto guard = folder / name;
        {
            skate3::io::ifstream file(guard);
            std::getline(file, what);
            for (std::string line; std::getline(file, line);) fault = fault || line.starts_with("fault");
        }
        if (what.empty()) what = "the driver's work";
        skate3::io::remove(guard, ec);
    }
    const auto first_line = [](const std::filesystem::path& file) { std::string line; skate3::io::ifstream in(file); std::getline(in, line); return line; };
    if (!what.empty()) {
        const bool again = first_line(compile_ended_file(folder)) == key;
        if (fault || again) {
            skate3::io::ofstream(shader_safe_file(folder)) << key << '\n' << (fault ? "the driver crashed during: " : "the game ended twice in a row during: ") << what << '\n';
            compile_finished(folder);
            mode.note = std::string(fault ? "the driver crashed during \"" : "the game ended twice in a row during \"") + what + "\": safe compiles from now on with this driver";
        } else {
            skate3::io::ofstream(compile_ended_file(folder)) << key << '\n' << "the game ended during: " << what << '\n';
            mode.note = "a game ended during \"" + what + "\" (closed from outside, or a crash that left no trace): once more in a row and the compiles get safe";
        }
    }
    if (skate3::io::exists(shader_safe_file(folder), ec)) {
        if (first_line(shader_safe_file(folder)) == key) mode.on = true;
        else {
            skate3::io::remove(shader_safe_file(folder), ec);
            mode.note = "dropped: it was for another graphics card or driver, or from a build that could not tell a crash from a closed game";
        }
    }
    return mode;
}

// From the crash handler (main.cpp): the running compile's file says that a fault ended it (vk_renderer.cpp; nothing is
// allocated or opened: the heap may be locked).
void mark_compile_fault() noexcept;

} // namespace skate3::render
