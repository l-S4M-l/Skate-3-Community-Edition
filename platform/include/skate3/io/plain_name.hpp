#pragma once
// ==== names from abroad ==== A file name can hold letters this PC's code page lacks (a map, a demo or a font named in another alphabet),
// and std::filesystem::path::string() throws on them. The game's own text is narrow, so one such file in a folder it lists closed the
// game, or kept it from starting. A listing leaves the file out (plain_name) or writes its name with name_text.
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>

namespace skate3::io {

// Whether this PC can write the path as plain text.
inline bool plain_name(const std::filesystem::path& p) {
    try { (void)p.string(); return true; } catch (const std::exception&) { return false; }
}
// The path as text for a list, a message or a log: as this PC writes it, else its UTF-8 bytes.
inline std::string name_text(const std::filesystem::path& p) {
    if (plain_name(p)) return p.string();
    const auto u = p.u8string();
    return {u.begin(), u.end()};
}

// ==== shared files ==== names and paths out of a file somebody else may have made (a demo, a replay, a challenge pack, a config):
// Whether a name is one name, which stays in the folder it is looked up in.
inline bool single_name(std::string_view name) {
    return name.find_first_of("\\/:") == std::string_view::npos && name.find_first_not_of(". ") != std::string_view::npos;
}
// Whether a path (std::string or std::wstring) is on another computer, or a device: \\server\share. Only looking for such a file makes
// Windows sign in there. \\?\C:\... is this PC.
template <class Text>
bool on_another_pc(const Text& path) {
    const auto slash = [&](std::size_t i) { return i < path.size() && (path[i] == '\\' || path[i] == '/'); };
    if (slash(0) && slash(1)) return !(path.size() > 5 && path[2] == '?' && slash(3) && path[5] == ':');
    return slash(0) && path.size() > 2 && path[1] == '?' && path[2] == '?';
}

} // namespace skate3::io
