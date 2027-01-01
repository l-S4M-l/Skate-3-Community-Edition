// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== demo files v2 ==== THE RUN'S HISTORY (research/DEMO_FILES.md "Version 2"): every tick since this map's load, kept always.
// F9 / F10 cut clips from it: a clip = the history up to its end + the range it shows, so verifying it re-runs the whole run from
// the load. The game says how the run started (the header: map, spawn, the skater's set-up, the pinned settings, the props), hands
// over each tick's row and each teleport asked from outside a tick, and says when the run did something a re-run cannot repeat
// yet (taint): a clip that reaches that tick is saved "unverifiable" with the reason. Every map load starts a new history.
#include "skate3/io/plain_name.hpp"
#include "skate3/replay/demo_file.hpp"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace skate3::replay::demo {

class History {
public:
    static constexpr std::uint64_t buffer_ticks = 120 * 60; // F10: the last two minutes of 60 Hz ticks

    // The run's first tick: how it started. Whatever was kept before goes. `seal`: its clips are sealed (demo_file.hpp "seals": a
    // run played live on a pad, not a scripted, test or TAS run).
    void begin(Header header, bool seal = false) {
        header_ = std::move(header);
        seal_ = seal;
        rows_.clear();
        events_.clear();
        notes_.clear();
        taint_.reset();
        world_changes_.clear();
        clip_from_.reset();
        last_tick_ms_.reset();
        on_ = true;
    }
    bool on() const { return on_; }
    const Header& header() const { return header_; }
    std::uint64_t ticks() const { return rows_.size(); }
    // The time of the frame whose ticks come next: record() puts it into the "beat" events (demo_file.hpp).
    void frame_time(std::chrono::steady_clock::time_point steady, std::chrono::system_clock::time_point system) {
        const auto ms = [](auto t) { return static_cast<std::int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count()); };
        frame_ms_ = std::make_pair(ms(steady), ms(system));
    }
    // A beat every `beat_every` ticks. Past a frame with more than 120 ms since the last one with a tick (a pause, a menu, a load, or a PC too slow
    // for the 8 ticks a frame runs at most) they start afresh: " 1".
    void record(const Row& row) {
        if (frame_ms_) {
            const auto [steady, system] = *frame_ms_;
            const bool fresh = !last_tick_ms_ || steady - *last_tick_ms_ > 120;
            if (fresh || rows_.size() - beat_tick_ >= beat_every) {
                beat_tick_ = rows_.size();
                notes_.push_back({beat_tick_, "beat", std::to_string(steady) + ' ' + std::to_string(system) + (fresh ? " 1" : "")});
            }
            last_tick_ms_ = steady;
        }
        rows_.push_back(row);
    }
    // The row of a tick (nullptr past the end): the controller cam shows a tick's inputs.
    const Row* row(std::uint64_t tick) const { return tick < rows_.size() ? &rows_[static_cast<std::size_t>(tick)] : nullptr; }
    void note(const Teleport& event) { events_.push_back(event); }
    // `to`, or the first teleport in [from, to): a tail recorded past a run stops where the skater is moved.
    std::uint64_t until_teleport(std::uint64_t from, std::uint64_t to) const {
        for (const auto& e : events_)
            if (e.tick >= from && e.tick < to) to = e.tick;
        return to;
    }
    // A round event (Note) of this tick: an online round's hold, wipeout limit, set, play area.
    void note(Note event) { notes_.push_back(std::move(event)); }
    const std::vector<Note>& notes() const { return notes_; }
    // A "set" line of the header changed during the run (the Realistic Mod's "realistic_changes": each change with its tick, so a
    // clip that crosses it plays back with it).
    void set_setting(std::string key, std::string value) { header_.set(std::move(key), std::move(value)); }

    // The first tick a re-run cannot repeat, and why; a later one changes nothing. True when this call set it.
    bool taint(std::uint64_t tick, std::string why) {
        if (taint_) return false;
        taint_ = std::make_pair(tick, std::move(why));
        return true;
    }
    const std::optional<std::pair<std::uint64_t, std::string>>& tainted() const { return taint_; }

    // ==== city layer ==== The player changed what is built on the map: the header's "world" lines as they are from this tick on. A clip that
    // reaches it takes them, so that the Replay Editor shows the map he skated (a re-run from the load cannot: the caller taints the run).
    void change_world(std::uint64_t tick, std::vector<std::string> lines) { world_changes_.emplace_back(tick, std::move(lines)); }
    const std::vector<std::string>& world() const { return world_changes_.empty() ? header_.world : world_changes_.back().second; }

    // F9's clip: open from a tick (--demo-record: from the first), and closed once saved.
    void open_clip(std::uint64_t from) { clip_from_ = from; }
    void close_clip() { clip_from_.reset(); }
    const std::optional<std::uint64_t>& clip_from() const { return clip_from_; }

    // A clip [from, to) written as a demo file: the header with the clip's range (and "unverifiable" when the run did something
    // a re-run cannot repeat before `to`), the ticks up to `to`, the events. Written to `file`.part, then renamed.
    struct Saved {
        bool ok = false, sealed = false;
        std::uintmax_t bytes = 0;
        double milliseconds = 0.0;
        std::string error, unverifiable;
    };
    // The clip [from, to) copied out of the history, to be written on another thread (the history goes on growing meanwhile; packing
    // a clip's recorded frames takes seconds). nullopt: no such clip in this run.
    struct ClipCopy {
        Header header;
        std::vector<Row> rows;
        std::vector<Teleport> events;
        std::vector<Note> notes;
        bool seal = false;
    };
    std::optional<ClipCopy> copy_clip(std::uint64_t from, std::uint64_t to) const {
        if (!on_ || to <= from || to > rows_.size()) return std::nullopt;
        ClipCopy c{header_, std::vector<Row>(rows_.begin(), rows_.begin() + static_cast<std::ptrdiff_t>(to)), events_, {}, seal_};
        // The HUD's notes ("hud_*", the HUD a demo keeps) before the clip: only what its first tick still shows, per kind from the
        // last full value on (a value starting '+' changes the one before it). The other notes all (a re-run needs them).
        std::map<std::string, std::size_t> hud_from;
        for (std::size_t i = 0; i < notes_.size(); ++i)
            if (notes_[i].tick < from && notes_[i].kind.starts_with("hud_") && !notes_[i].value.starts_with('+')) hud_from[notes_[i].kind] = i;
        c.notes.reserve(notes_.size());
        for (std::size_t i = 0; i < notes_.size(); ++i) {
            const auto& n = notes_[i];
            if (n.kind == "beat" && n.tick + beat_every < from) continue; // (the clip's own, and the one its first tick follows)
            if (n.tick < from && n.kind.starts_with("hud_")) {
                const auto at = hud_from.find(n.kind);
                if (at == hud_from.end() || i < at->second) continue;
            }
            c.notes.push_back(n);
        }
        c.header.clip = std::make_pair(from, to);
        if (taint_ && taint_->first < to) c.header.unverifiable = taint_->second;
        for (const auto& [tick, lines] : world_changes_) if (tick < to) c.header.world = lines;
        return c;
    }
    // `track`: the clip's recorded frames (track.hpp), for the Replay Editor to play it at once; `sound`: what they sounded like (File::sound).
    static Saved write_clip(const ClipCopy& c, const std::filesystem::path& file, std::span<const std::uint8_t> track = {}, std::span<const std::uint8_t> sound = {}) {
        Saved out;
        out.unverifiable = c.header.unverifiable;
        const auto began = std::chrono::steady_clock::now();
        out.ok = demo::save(file, c.header, c.rows, c.events, c.notes, track, &out.error, c.seal, sound);
        out.sealed = out.ok && c.seal && can_seal();
        std::error_code size_error;
        if (out.ok) out.bytes = skate3::io::file_size(file, size_error);
        out.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        return out;
    }
    Saved save(std::uint64_t from, std::uint64_t to, const std::filesystem::path& file, std::span<const std::uint8_t> track = {},
               std::span<const std::uint8_t> sound = {}) const {
        const auto c = copy_clip(from, to);
        if (!c) {
            Saved out;
            out.error = "no such clip in this run's history";
            return out;
        }
        return write_clip(*c, file, track, sound);
    }

    // <folder>\<map>-<date>-<time><suffix>.s3demo, numbered (-2, -3, ...) rather than over a file already there.
    static std::filesystem::path clip_file(const std::filesystem::path& folder, const std::string& map, std::string_view suffix) {
        const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm tm{};
        localtime_s(&tm, &now);
        char stamp[32];
        std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &tm);
        const std::string stem = map + "-" + stamp + std::string(suffix);
        auto file = folder / (stem + ".s3demo");
        for (int n = 2; skate3::io::exists(file) && n < 100; ++n) file = folder / (stem + "-" + std::to_string(n) + ".s3demo");
        return file;
    }

    // ==== demo names ==== (Rename Demo, user 2026-12-09) a typed name as a demo file's name (without ".s3demo"): spaces and dots
    // trimmed from both ends (Windows drops trailing ones), then refused (nullopt, `why` says it) if empty, if it holds a character
    // Windows does not allow in a file name (\ / : * ? " < > | or a control character), or if it is a device name (CON, NUL, COM1 ...).
    static std::optional<std::string> clean_name(std::string_view typed, std::string* why = nullptr) {
        const auto say = [&](std::string text) { if (why) *why = std::move(text); return std::nullopt; };
        std::size_t a = 0, b = typed.size();
        while (a < b && (typed[a] == ' ' || typed[a] == '.')) ++a;
        while (b > a && (typed[b - 1] == ' ' || typed[b - 1] == '.')) --b;
        std::string name(typed.substr(a, b - a));
        if (name.empty()) return say("the name is empty");
        for (const char c : name)
            if (static_cast<unsigned char>(c) < 0x20 || std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos)
                return say(std::string("a file name cannot hold ") + c);
        std::string upper = name.substr(0, name.find('.'));
        for (auto& c : upper) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        const bool device = upper == "CON" || upper == "PRN" || upper == "AUX" || upper == "NUL" ||
                            (upper.size() == 4 && (upper.starts_with("COM") || upper.starts_with("LPT")) && upper[3] >= '1' && upper[3] <= '9');
        if (device) return say(name + " is a name Windows keeps for itself");
        return name;
    }

    // A demo (Rename Demo, Save Demo) or `what` else (a video: Quick Export's Name Video) renamed as typed, its ending kept, never over
    // another: the file it is now, and why it kept its name ("" = none).
    static std::pair<std::filesystem::path, std::string> rename_clip(const std::filesystem::path& file, std::string_view typed, const std::string& what = "demo") {
        std::string why;
        auto name = clean_name(typed, &why);
        if (!name) return {file, "Name not changed: " + why};
        const std::string stem = skate3::io::name_text(file.stem()), ending = skate3::io::name_text(file.extension());
        const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); return s; };
        if (name->size() > ending.size() && lower(*name).ends_with(lower(ending))) name->resize(name->size() - ending.size()); // (typed with its ending)
        if (*name == stem) return {file, {}};
        const auto to = file.parent_path() / (*name + ending);
        std::error_code ec;
        if (lower(*name) != lower(stem) && skate3::io::exists(to, ec)) return {file, "A " + what + " named " + *name + " already exists"}; // (only the case changed: the same file)
        skate3::io::rename(file, to, ec);
        if (ec) return {file, "The " + what + " could not be renamed"};
        return {to, {}};
    }

private:
    bool on_ = false, seal_ = false;
    Header header_;
    std::vector<Row> rows_;
    std::vector<Teleport> events_;
    std::vector<Note> notes_;
    std::optional<std::pair<std::uint64_t, std::string>> taint_;
    std::vector<std::pair<std::uint64_t, std::vector<std::string>>> world_changes_; // in tick order
    std::optional<std::uint64_t> clip_from_;
    std::optional<std::pair<std::int64_t, std::int64_t>> frame_ms_; // frame_time
    std::optional<std::int64_t> last_tick_ms_;                      // the steady time of the last tick's frame
    std::uint64_t beat_tick_ = 0;                                      // the last beat's tick
};

} // namespace skate3::replay::demo
