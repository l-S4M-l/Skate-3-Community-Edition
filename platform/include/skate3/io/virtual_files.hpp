#pragma once
// ==== iso playtest ==== Files inside the player's Skate 3 disc image and DLC packages, seen as ordinary folders.
//
// The game reads the retail files straight out of the Xbox 360 ISO and the DLC packages (research/ISO_PLAYTEST.md): a
// mounted container's files appear under "<container path>\<path inside it>", e.g. "...\gamedata\skate 3.iso\data\big\db.big"
// or "...\gamedata\DLC\E8CB22B7...\dway_park_00000000.big", and the container itself looks like a folder. Every open, test
// and listing in skate3::io (long_path.hpp) asks the installed VirtualFiles first; paths outside every container go to the
// real file system unchanged. Nothing is extracted or converted.
//
// The implementation (disc image and STFS readers, the mount table) is skate3::assets::mount_container
// (assets/include/skate3/assets/game_volume.hpp); this header is only the hook, so skate3::io stays header-only and a
// program that mounts nothing pays one pointer test per call.
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <streambuf>
#include <unordered_map>
#include <utility>
#include <vector>

namespace skate3::io {

struct VirtualEntry {
    std::filesystem::path name;  // the entry's own name (no folder)
    bool directory = false;
    std::uint64_t size = 0;
};

class VirtualFiles {
public:
    struct Stat {
        bool exists = false, directory = false;
        std::uint64_t size = 0;
        std::filesystem::file_time_type time{};  // the container's own time
    };
    virtual ~VirtualFiles() = default;
    // `path` is long_path() form. Each returns false when `path` is not a mounted container or inside one: the real file
    // system answers then. Otherwise it answers itself (stat: exists = false when nothing is there; list: found = false
    // when there is no such folder; open: out = nullptr when there is no such file).
    virtual bool stat(const std::filesystem::path& path, Stat& out) const = 0;
    virtual bool list(const std::filesystem::path& dir, std::vector<VirtualEntry>& out, bool& found) const = 0;
    virtual bool open(const std::filesystem::path& path, std::unique_ptr<std::streambuf>& out) const = 0;
};

// The installed layer (nullptr = none). Set once at startup, before any other thread reads files; never cleared.
inline const VirtualFiles*& virtual_files() {
    static const VirtualFiles* layer = nullptr;
    return layer;
}

// ==== files in memory ==== (HOST, user 2026-12-25) Files that skate3::io opens and tests by a path although nothing is on disk:
// another player's cosmetics (tools/deck_viewer/online_items.hpp), which must not lie in a folder to be copied from. Added while the
// game runs, from any thread, and kept for the process; a folder's listing does not show them.
class MemoryFiles {
public:
    using Bytes = std::shared_ptr<const std::vector<std::uint8_t>>;
    void add(const std::filesystem::path& path, std::vector<std::uint8_t> bytes) { // `path` is long_path() form
        const std::unique_lock lock(mutex_);
        files_[path.native()] = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
        any_.store(true, std::memory_order_release);
    }
    bool any() const { return any_.load(std::memory_order_acquire); }
    Bytes find(const std::filesystem::path& path) const { // null: none
        const std::shared_lock lock(mutex_);
        const auto it = files_.find(path.native());
        return it == files_.end() ? nullptr : it->second;
    }

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<std::filesystem::path::string_type, Bytes> files_;
    std::atomic<bool> any_{false};
};
inline MemoryFiles& memory_files() {
    static MemoryFiles files;
    return files;
}
class MemoryStreamBuf final : public std::streambuf {
public:
    explicit MemoryStreamBuf(MemoryFiles::Bytes bytes) : bytes_(std::move(bytes)) {
        char* p = const_cast<char*>(reinterpret_cast<const char*>(bytes_->data())); // (read only: no put area)
        setg(p, p, p + bytes_->size());
    }

protected:
    pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
        const off_type size = egptr() - eback();
        const off_type at = off + (dir == std::ios_base::beg ? 0 : dir == std::ios_base::cur ? off_type(gptr() - eback()) : size);
        if (!(which & std::ios_base::in) || at < 0 || at > size) return pos_type(off_type(-1));
        setg(eback(), eback() + at, egptr());
        return pos_type(at);
    }
    pos_type seekpos(pos_type pos, std::ios_base::openmode which) override { return seekoff(off_type(pos), std::ios_base::beg, which); }

private:
    MemoryFiles::Bytes bytes_;
};

} // namespace skate3::io
