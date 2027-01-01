#pragma once
// ==== online ==== Which skater each puppet shows (research/ONLINE.md "Other players' skaters").
// Every player of an online game sends its look in the Recipe message (online/remote_look.hpp). The puppets (the extra
// actors main.cpp reserves, a skater and a board each) start as copies of this game's own character; this is the
// bookkeeping that gives each one the look of the player on it: a look key per slot, one build at a time on a worker,
// the finished builds handed to DebugViewer::begin_extra_actor_swap, which puts them in while the game goes on (`swapping`; research/ONLINE.md
// "The skater swap in the background"). A scene that cannot takes them in one frame, together (DebugViewer::replace_extra_actors).
// The builds themselves are main.cpp's (they use its character loaders).
#include "skate3/online/remote_look.hpp"
#include "skate3/viewer/debug_viewer.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <future>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace online_looks {

namespace net = skate3::online;

// Equal keys = the same skater on screen. A look this game cannot use (empty, refused, a format it does not know) is
// the stock skater, as a Skate 2 game shows its default skater for one.
inline std::string key_of(const net::DecodedLook& look, net::ByteSpan bytes) {
    using Format = net::DecodedLook::Format;
    if (look.format == Format::Skate3) {
        if (look.skate3.kind == net::Skate3Look::Kind::Marquee) return "marquee:" + look.skate3.text;
        if (look.skate3.kind == net::Skate3Look::Kind::Created) return "created:" + look.skate3.text;
        return "default";
    }
    if (look.format == Format::Skate2) {
        std::uint64_t h = 0xcbf29ce484222325ull; // FNV-1a of the whole blob
        for (const auto b : bytes) h = (h ^ b) * 0x100000001b3ull;
        return "skate2:" + look.skate2.category + ":" + look.skate2.schema + ":" + std::to_string(h);
    }
    return "default";
}

// A look built for one puppet.
struct Built {
    int puppet = -1;
    std::uint64_t user = 0, serial = 0;
    std::string key;                       // the key it was asked for
    std::string shown;                     // the key of what was built (the stock skater's when the asked one failed)
    std::string what;                      // for the log
    std::optional<skate3::assets::SkaterModel> model;
    std::vector<skate3::assets::MaterialMap> maps;
    // ==== custom pictures online ==== the player's own board (a created skater's: its deck, trucks, wheels, graphic and grip; a pro's), or the
    // stock board again (`board_stock`) for a puppet whose last look had its own; none: the board instance stays as it is
    std::optional<skate3::assets::SkaterModel> board;
    std::vector<skate3::assets::MaterialMap> board_maps;
    bool board_stock = false;
    std::string error;
    double ms = 0.0;
};

struct Slot {
    std::string shown;                     // the look key of the bundle the instance holds
    std::uint64_t user = 0, serial = 0;    // the player on it and the recipe it was last taken up for
    bool own_board = false;                // ==== custom pictures online ==== its board instance holds a player's own board
    bool settled = true;                   // nothing in work for it: the puppet may be drawn
    double since = 0.0;                    // when the player took the slot / the recipe was taken up
};

// A look on its way into the scene: until it lands its puppet keeps what it shows and takes up no other recipe.
struct Swapping {
    int puppet = -1;
    std::uint64_t user = 0, serial = 0;    // the player and the recipe it was built for
    std::string shown;                     // Slot::shown once it is in
    std::optional<bool> own_board;         // Slot::own_board then (none: its board instance stays as it is)
};

class Board {
public:
    // `local_key`: the look of the bundle every slot starts with (this game's own character).
    void reset(std::size_t slots, std::string local_key) {
        slots_.assign(slots, Slot{});
        for (auto& slot : slots_) slot.shown = local_key;
        ready_.clear();
        swapping_.clear();
        // a build still running belongs to the scene that ended: its result is dropped when it comes
        stale_ = job_.valid();
    }
    std::size_t size() const { return slots_.size(); }
    Slot& slot(std::size_t k) { return slots_[k]; }
    bool busy() const { return job_.valid(); }
    void start(std::future<Built> job) { job_ = std::move(job); stale_ = false; }
    // The finished build, once.
    std::optional<Built> take() {
        if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
        std::optional<Built> out;
        try { out = job_.get(); } catch (const std::exception& e) { out = Built{}; out->error = e.what(); }
        if (std::exchange(stale_, false)) return std::nullopt;
        return out;
    }
    std::vector<Built>& ready() { return ready_; }
    const std::vector<Swapping>& swapping() const { return swapping_; }
    bool swapping(std::size_t k) const {
        return std::any_of(swapping_.begin(), swapping_.end(), [&](const Swapping& s) { return static_cast<std::size_t>(s.puppet) == k; });
    }
    void swap_begun(std::vector<Swapping> looks) { swapping_ = std::move(looks); }
    // The swap is over (`ok`: the scene shows its looks). A slot whose player or recipe changed meanwhile stays as that change left it: only what
    // it shows is new.
    std::vector<Swapping> swap_landed(bool ok) {
        for (const auto& s : swapping_) {
            Slot& slot = slots_[static_cast<std::size_t>(s.puppet)];
            if (ok) {
                slot.shown = s.shown;
                if (s.own_board) slot.own_board = *s.own_board;
            }
            if (slot.user == s.user && slot.serial == s.serial) slot.settled = true;
        }
        return std::exchange(swapping_, {});
    }
    // Whether the puppet of slot k may be drawn now: not while its player's look is awaited (three seconds from the
    // player's arrival) or being built (eight seconds at most: a build that hangs must not hide a player for good).
    bool visible(std::size_t k, double now) const {
        const Slot& slot = slots_[k];
        if (slot.serial == 0) return now - slot.since >= 3.0;
        return slot.settled || now - slot.since >= 8.0;
    }

private:
    std::vector<Slot> slots_;
    std::future<Built> job_;
    bool stale_ = false;
    std::vector<Built> ready_;
    std::vector<Swapping> swapping_;
};

// ==== replay editor online ==== The looks as they were taken up while the game ran, for the Replay Editor: its recording holds the other
// players' poses, and each look belongs to the ticks it was worn in.
struct Worn {
    std::uint64_t tick = 0;                // the game's tick from which the puppet has it
    int puppet = -1;
    std::uint64_t user_id = 0, look_serial = 0;
    std::string name;
    net::Bytes bytes;                      // the player's recipe
};
class WornLog {
public:
    void put(Worn worn) {
        log_.push_back(std::move(worn));
        if (log_.size() > 256) log_.pop_front(); // shortcut: a minute and a half with more changes than these shows the oldest kept, count by the recording's ticks if it ever does
    }
    // What the puppet had on at `tick`; before its first one that one (none: nobody was on it).
    const Worn* at(int puppet, std::uint64_t tick) const {
        const Worn* found = nullptr;
        for (const auto& w : log_)
            if (w.puppet == puppet && (!found || w.tick <= tick)) found = &w;
        return found;
    }

private:
    std::deque<Worn> log_;
};

} // namespace online_looks
