#pragma once
// Whether the game's code in memory is still what was loaded: a piece a tick, the whole of it every few seconds.
#include <windows.h>

#include <cstddef>
#include <cstring>
#include <functional>
#include <string_view>
#include <vector>

namespace skate3::viewer {

class CodeWatch {
public:
    explicit CodeWatch(std::string_view code) : code_(code) {
        for (std::size_t at = 0; at < code_.size(); at += piece) sums_.push_back(sum(at));
    }
    // Looks at the next piece; false once one differs from what was loaded.
    bool step() {
        if (!sums_.empty()) {
            same_ = same_ && sum(next_ * piece) == sums_[next_];
            next_ = (next_ + 1) % sums_.size();
        }
        return same_;
    }
    void restart() { same_ = true; }
    std::size_t pieces() const { return sums_.size(); }

    static constexpr std::size_t piece = 64 * 1024;

private:
    std::size_t sum(std::size_t at) const { return std::hash<std::string_view>{}(code_.substr(at, piece)); }
    std::string_view code_;
    std::vector<std::size_t> sums_;
    std::size_t next_ = 0;
    bool same_ = true;
};

// This exe's code section.
inline std::string_view own_code() {
    const auto* base = reinterpret_cast<const char*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
        if (std::memcmp(section->Name, ".text", 6) == 0) return {base + section->VirtualAddress, section->Misc.VirtualSize};
    return {};
}
inline CodeWatch& code_watch() {
    static CodeWatch watch(own_code());
    return watch;
}

} // namespace skate3::viewer
