#pragma once
// ==== demo files ==== HOST (Community Edition, research/DEMO_FILES.md): a recorded run that plays back by re-running it.
//
// A demo is everything the simulation took from outside itself, from a fresh load of the map on:
//   - where the map was loaded (--spawn / --spawn-yaw, as the very text the game was started with), the map, the play mode,
//     the skater (his Create-A-Skater profile text: the look and the stats) and the build that recorded it;
//   - one row per game tick (60 Hz): the pad the tick read, the push / steer / brake the host controls gave it, and the camera
//     basis the control code read that tick (off the board, and in a bail, the left stick is camera-relative, and the camera
//     moves per rendered frame, not per tick: measured, the one thing that broke a plain input replay);
//   - the teleports asked for from outside a tick (the session marker, a menu's "go there", the debug camera), with the tick
//     they were asked before;
//   - a checksum per tick of every physical body's words (the board's bodies and the skater's parts).
// Playing it back feeds the rows to the same simulation and compares the checksum every tick: equal to the end = the run is
// reproduced exactly ("verified"); the first tick that differs is reported otherwise.
//
// The file is text, one line per item. Floats are written as their 32-bit pattern in hex, so they come back exactly.
//   S3DEMO 1
//   build <id>                     the recording build ("dev" for a developer build)
//   map <file name>                University.skate, a custom map's .blend name ...
//   physics easy|normal|hardcore
//   living_world 0|1               pedestrians / traffic / ambient skaters were on (they do not replay: research/DEMO_FILES.md)
//   spawn <x,y,z>                  --spawn text
//   yaw <degrees>                  --spawn-yaw text
//   set <key> <value>              the set-up the recording applied and a playback must apply again instead of its own:
//                                  the skater's record (record, truck, wheel, custom, stance, style, animation_style,
//                                  posture, gestures) and the host settings that change physics (v10_bounce_pop,
//                                  speed_wobble_strength, speed_wobble_start). Floats as hex words. mod_options <key,key|-> (since
//                                  2026-12-22): the Mods > Other switches that were on (mod_options.hpp). scoring 2 (since
//                                  2026-12-30): a revert counts as it ends; no line: on every tick of it
//   profile <n>                    then n lines "| <text>": the skater's profile text (may be 0)
//   ticks
//   t <buttons hex> <lt> <rt> <lx> <ly> <rx> <ry> <subtype 0|1> <push> <steer> <brake> <camera> <hash hex>
//                                  camera: "-" none yet, "=" the previous row's, else nine hex floats (right, up, at)
//   e <tick> teleport <16 hex floats> <stance> <offboard 0|1> <score hex float> <on_board 0|1>
//                                  asked before that tick ran (ticks count from 0, the rows in order)
//   end <ticks>                    written when the recording was closed (a file without it was cut short)
//
// Version 2 (Community Edition demo files v2, research/DEMO_FILES.md "Version 2"): the game records every map load's run
// (its HISTORY) from its first tick, always; a CLIP is that history up to its end and the range it shows. The header has the
// same lines plus
//   clip <from> <to>               the ticks the clip shows, [from, to) (playback runs the ticks before `from` unseen)
//   checks <n>                     outside the clip a tick's checksum is kept every n ticks (inside: every tick)
//   unverifiable <reason>          something in the run a re-run cannot repeat (the clip still plays from its track)
//   thumb <hex>                    (since 2026-12-19, optional) a JPEG of the clip, 320 x 180: skate.Reel's picture (main.cpp
//                                  reel_thumbnail; older builds skip the line)
//   owner <hex>                    (since 2026-12-21, optional) who recorded the run (the online name and the machine's hardware IDs)
//                                  sealed to the moderators' key (online/demo_owner.hpp; read with tools/demo_id); a re-saved demo
//                                  keeps its recorder's line
// then the events ("e" lines: the teleports, and since 2026-12-06 the round events "e <tick> <kind> <value>": hold 1|0,
// bail_limit <hex float>|-, round_set <challenge>|<hull,hull...> or -, bounds <place>|-, online 1|0, mod_options <key,key|->, and a party's frame events
// party_start, party_ready skip|a, party_ready_1up 0|1, party_skip_nis, party_reset, party_restart_challenge, party_end_challenge, party_choice <n>;
// the score feed's rules score_rules <manuals 0|1> <multiplier 0|1>, the spot spot <mode>|<challenge>|<kind>|<title>|<revert> or -;
// and the HUD the run showed, hud_dpo / hud_board / hud_timer / hud_central / hud_modified / hud_team / hud_count / hud_letters / hud_banner / hud_hom /
// hud_trickhide / hud_fade / hud_trick (tools/deck_viewer/demo_hud.hpp); since 2027-01-01 beat <ms> <ms> [1], about one a second
// (History::frame_time); see Note), and the ticks in binary,
// packed with LZMS (Windows' Compression API):
//   data lzms <raw bytes> <packed bytes>, a newline, the packed bytes, a newline
//   track lzms <raw bytes> <packed bytes> ...   (optional) the clip's presentation track (replay_track.hpp)
//   sound <bytes>                  (since 2026-12-24, optional) what the clip sounded like, as the game packs it (main.cpp demo_sound_bytes), in one
//                                  line (one_line below): older builds skip it
//   end <ticks>
//   seal <64 hex digits>           (an official build's live recording only: see "Seals" below)
// Version 3 (2026-12-23, ==== skate 1 / 2 physics ====) is version 1 or 2 for a run on another game's physics ("set physics_set
// skate2|skate1"; no such line = Skate 3's). Only such a run is written so: a build from before it says it cannot read the file
// instead of playing it on Skate 3's physics, and every other demo's bytes stay as they were.
// A tick in binary: a flags byte, then only what changed since the tick before (buttons, triggers, sticks, push / steer /
// brake), the camera basis only on a tick that read it (the off-board and bail stick remap), the checksum only where kept
// (demo_file.cpp encode_rows). Version 1 files (text ticks) are still read.
#include "skate3/io/long_path.hpp"
#include "skate3/io/plain_name.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::replay::demo {

inline constexpr int format_version = 2;      // what save() writes
inline constexpr int text_format_version = 1; // what Writer writes (the ticks as text lines)
inline constexpr int physics_format_version = 3; // what both write for a run with a "physics_set" line
// What a file can ask for (it can come from anybody, and a few bytes must not take all the memory there is): well past what the game saves.
inline constexpr std::size_t most_settings = 1000;               // "set" lines (the game writes about 30)
inline constexpr std::size_t most_ticks = 2 * 24 * 60 * 60 * 60; // two days
inline constexpr std::uint64_t most_unpacked = 1ull << 30;       // a packed part (five minutes with twenty people around: 0.6 GB)
using Basis = std::array<std::array<float, 3>, 3>; // the camera's right, up, at

struct Row {
    std::uint16_t buttons{};
    std::uint8_t left_trigger{}, right_trigger{};
    std::int16_t left_x{}, left_y{}, right_x{}, right_y{};
    bool subtype_7{};
    float push{}, steer{}, brake{};
    std::optional<Basis> camera;
    std::uint64_t hash{};
    bool checked = true; // the checksum is kept for this tick (a v2 file keeps it inside the clip and every `checks` ticks)
    bool operator==(const Row&) const = default;
};
struct Teleport {
    std::uint64_t tick{};               // asked before this tick ran
    std::array<float, 16> transform{};  // columns Ri, Up, At, translation (rows of four)
    std::uint32_t stance{};
    bool offboard{};
    float score{};
    bool on_board{};                    // the host's manual on-board request that goes with it
    bool operator==(const Teleport&) const = default;
};
// v2: a fact from outside the simulation that changes the run from a tick on, as a teleport does: an online round's hold on the
// skater ("hold 1" / "hold 0"), its wipeout limit, its set pieces, its play area (research/DEMO_FILES.md "Round events"). A
// playback applies each before its tick runs. "e <tick> <kind> <value>" (the value is the rest of the line; a build that does
// not know the kind skips it).
struct Note {
    std::uint64_t tick{};
    std::string kind, value;
    bool operator==(const Note&) const = default;
};
struct Header {
    std::string build = "dev", map, physics = "easy", spawn, yaw, profile;
    bool living_world = false;
    std::optional<std::pair<std::uint64_t, std::uint64_t>> clip; // v2: the ticks shown, [from, to)
    std::uint64_t checks_every = 60;                              // v2: a kept checksum every n ticks outside the clip
    std::string unverifiable;                                     // v2: why a re-run cannot check it (empty: it can)
    std::vector<std::string> world;                               // v2: "world <text>" lines: the props the run started with, what its player had built (main.cpp)
    std::vector<std::pair<std::string, std::string>> settings; // the "set" lines, in order
    std::vector<std::uint8_t> thumb;                              // ==== skate.Reel ==== "thumb <hex>": a JPEG of the clip (empty: none)
    std::vector<std::uint8_t> owner;                              // ==== demo owner ==== "owner <hex>": who recorded it, sealed (online/demo_owner.hpp)
    const std::string* setting(std::string_view key) const {
        for (const auto& [k, v] : settings) if (k == key) return &v;
        return nullptr;
    }
    void set(std::string key, std::string value) {
        for (auto& [k, v] : settings) if (k == key) { v = std::move(value); return; }
        settings.emplace_back(std::move(key), std::move(value));
    }
    bool operator==(const Header&) const = default;
};
struct File {
    Header header;
    std::vector<Row> rows;
    std::vector<Teleport> teleports;
    std::vector<Note> notes; // v2: the round events (Note), in tick order
    bool complete = false; // the "end" line was there
    std::vector<std::uint8_t> track; // v2: the clip's presentation track (unpacked), empty when the file has none
    int version = format_version;    // the file's format (1: text ticks, every row with its camera basis)
    std::vector<std::uint8_t> sound; // v2: what the clip sounded like (main.cpp demo_sound_bytes), empty when the file has none
};

// ==== older demos ==== (user 2026-12-31: "if its on a older build say was on older build version x") the version that recorded a demo, for
// the verdict of one that plays differently here: "an older version, V.0.3.4 (build 372339)"; "" when it was this build (`mine`).
// Words only: it never makes a demo pass. A build's number is drawn at random, so the releases (GitHub's tags) are listed.
// shortcut: a new release needs its line here; until then its demos say "another version (build N)".
inline std::string other_version(const Header& header, std::string_view mine) {
    static constexpr std::pair<std::string_view, std::string_view> releases[]{
        {"547358", "v.0.1.9"}, {"619025", "v.0.2.0"}, {"323881", "v.0.2.1"}, {"234582", "v.0.2.2"}, {"307530", "v.0.2.3"}, {"645622", "v.0.2.5"}, {"875419", "v.0.2.7"},
        {"245557", "V0.2.9"}, {"844859", "v.0.3.0"}, {"280748", "v.0.3.1"}, {"997639", "V.0.3.2"}, {"372339", "V.0.3.4"}, {"665924", "v.0.4.0"}, {"125727", "v.0.4.1"},
        {"563566", "v.0.5.0"}, {"552564", "v.0.5.1"}, {"931377", "V.0.5.2"}, {"463451", "v.0.5.2"}, {"373976", "V.0.5.3"}, {"951463", "V.0.5.4"}, {"825969", "V.0.5.5"}};
    if (header.build == mine) return {};
    const std::string number = "build " + header.build;
    for (const auto& [build, tag] : releases) if (header.build == build) return "an older version, " + std::string(tag) + " (" + number + ")";
    return (header.setting("scoring") ? "another version (" : "an older version (") + number + ")"; // (every build since 2026-12-30 writes "set scoring")
}

// ==== demo start ==== (user 2026-12-24: "when rendering we start from the last teleport") the tick a render can begin from instead of the
// map load: the last teleport with a "start" event (the game wiped what the run before it left behind) that has `start_settle` ticks to
// put the skater down and let the trick text of the run before it go before the clip. nullopt: none, the whole run-up it is.
// `party`: a Party Play video, which shows the party's own screens: the last one that is an LB + Up reset too. That restarts the whole
// event, so a party started afresh goes on from there as the recorded one did. shortcut: the whole run-up for 1-Up, whose reset is the
// player's run alone (its rounds, best score and letters stay), and for two or more players, whose first is drawn at random; keep those in
// the file if such videos take too long.
constexpr std::uint64_t start_warm = 60;    // the pad's second before the teleport: held buttons and flicks under way
constexpr std::uint64_t start_settle = 300;
inline std::optional<std::uint64_t> clean_start(const File& file, bool party = false) {
    const auto reset = [&](std::uint64_t tick) { return std::any_of(file.notes.begin(), file.notes.end(), [&](const auto& n) { return n.tick == tick && n.kind == "party_reset"; }); };
    const auto *spot = file.header.setting("spot"), *players = file.header.setting("party_play"); // "party|<challenge>|<kind>|<title>|"; "<challenge>:<player>,<player>"
    std::optional<std::uint64_t> at;
    if (file.header.clip && (!party || (spot && players && spot->find("|1-Up|") == std::string::npos && players->find(',') == std::string::npos)))
        for (const auto& n : file.notes)
            if (n.kind == "start" && n.tick > start_warm && n.tick + start_settle <= file.header.clip->first && (!party || reset(n.tick))) at = n.tick;
    return at;
}
// The street props the run had moved by a start: locator id -> its place, as the header's "record" lines write them (a "start_prop"
// event before the start's own for each one moved since the last start).
inline std::map<std::string, std::string> start_props(const File& file, std::uint64_t start) {
    std::map<std::string, std::string> out;
    for (const auto& n : file.notes)
        if (n.kind == "start_prop" && n.tick <= start)
            if (const auto space = n.value.find(' '); space != std::string::npos) out[n.value.substr(0, space)] = n.value.substr(space + 1);
    return out;
}

// ==== skate.Reel ==== bytes as lowercase hex and back (the header's thumb, a saved replay's manifest "thumb"); bad text: empty.
inline std::string to_hex(std::span<const std::uint8_t> bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out(bytes.size() * 2, '0');
    for (std::size_t i = 0; i < bytes.size(); ++i) { out[2 * i] = digits[bytes[i] >> 4]; out[2 * i + 1] = digits[bytes[i] & 15]; }
    return out;
}
inline std::vector<std::uint8_t> from_hex(std::string_view text) {
    const auto nibble = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::vector<std::uint8_t> out(text.size() / 2);
    if (text.size() % 2) return {};
    for (std::size_t i = 0; i < out.size(); ++i) {
        const int hi = nibble(text[2 * i]), lo = nibble(text[2 * i + 1]);
        if (hi < 0 || lo < 0) return {};
        out[i] = static_cast<std::uint8_t>(hi << 4 | lo);
    }
    return out;
}

// Bytes as one line of the file (a newline, a return and a backslash as \n, \r and \\; 1 % longer), so that a build that does not know the line
// skips it whole; and back.
inline std::string one_line(std::span<const std::uint8_t> bytes) {
    std::string out;
    out.reserve(bytes.size() + bytes.size() / 32);
    for (const auto b : bytes) {
        if (b == '\n' || b == '\r' || b == '\\') out += '\\';
        out += b == '\n' ? 'n' : b == '\r' ? 'r' : static_cast<char>(b);
    }
    return out;
}
inline std::vector<std::uint8_t> from_one_line(std::string_view text) {
    std::vector<std::uint8_t> out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const bool escaped = text[i] == '\\' && i + 1 < text.size();
        const char c = text[escaped ? ++i : i];
        out.push_back(static_cast<std::uint8_t>(escaped && c == 'n' ? '\n' : escaped && c == 'r' ? '\r' : c));
    }
    return out;
}

// The header's lines (after "S3DEMO n") and one event line: shared by Writer and save.
inline void write_header_lines(std::ostream& out, const Header& header) {
    std::size_t lines = 0;
    for (const char c : header.profile) lines += c == '\n';
    if (!header.profile.empty() && header.profile.back() != '\n') ++lines;
    out << "build " << header.build << '\n' << "map " << header.map << '\n' << "physics " << header.physics << '\n'
        << "living_world " << (header.living_world ? 1 : 0) << '\n' << "spawn " << header.spawn << '\n' << "yaw " << header.yaw << '\n';
    for (const auto& [key, value] : header.settings) out << "set " << key << ' ' << value << '\n';
    if (header.clip) out << "clip " << header.clip->first << ' ' << header.clip->second << '\n' << "checks " << header.checks_every << '\n';
    if (!header.unverifiable.empty()) out << "unverifiable " << header.unverifiable << '\n';
    for (const auto& line : header.world) out << "world " << line << '\n';
    if (!header.thumb.empty()) out << "thumb " << to_hex(header.thumb) << '\n';
    if (!header.owner.empty()) out << "owner " << to_hex(header.owner) << '\n';
    out << "profile " << lines << '\n';
    std::istringstream profile(header.profile);
    for (std::string line; std::getline(profile, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out << "| " << line << '\n';
    }
}
inline std::uint32_t bits(float v);
inline void write_teleport(std::ostream& out, const Teleport& t);

// demo_file.cpp: the ticks' binary form (only what changed), LZMS packing (Windows' Compression API), and a whole v2 file.
std::vector<std::uint8_t> encode_rows(std::span<const Row> rows, const std::optional<std::pair<std::uint64_t, std::uint64_t>>& clip, std::uint64_t checks_every);
std::vector<Row> decode_rows(std::span<const std::uint8_t> raw);
// `fast`: XPRESS with Huffman instead of LZMS, for a saved replay's sound (two minutes, 23 MB: 13 MB in 0.1 s; LZMS 11 MB in 5 s).
std::vector<std::uint8_t> pack(std::span<const std::uint8_t> raw, bool fast = false);
std::vector<std::uint8_t> unpack(std::span<const std::uint8_t> packed, std::size_t raw_size, bool fast = false);
// A v2 file: the header (its clip, checks and unverifiable lines included), the events before the last row, the ticks, the
// presentation track (may be empty). Written to <path>.part and renamed: a file appears whole or not at all.
// `seal`: end it with the seal line (only when this build has the key). `sound`: File::sound (may be empty).
bool save(const std::filesystem::path& path, const Header& header, std::span<const Row> rows, std::span<const Teleport> teleports,
          std::span<const Note> notes, std::span<const std::uint8_t> track, std::string* error = nullptr, bool seal = false,
          std::span<const std::uint8_t> sound = {});

// ==== seals ==== (user 2026-12-17: "they should be sealed, with checksums so if someone makes a custom build it cant be verified on
// ours") An official build ends a run it recorded live with "seal <hex>": HMAC-SHA256 of every byte before that line, keyed with
// online::demo_seal_secret() (derived from the release key at build time, as the map pack key; never in the repo). Only a build that
// holds the key can make or check one. A seal that does not match (a file changed after it was saved, another build's key) makes a
// demo not verifiable; a demo with no seal (saved before seals, a custom build's, a TAS export, a scripted / test run) still verifies
// for now, with a warning (main.cpp demo_seal_warning; user 2026-12-17). Older builds read the line as a newer build's and skip it.
using SealKey = std::array<std::uint8_t, 32>;
void set_seal_key(const SealKey& key); // once at start; all zero (a build without the release key): no seals made or checked
bool can_seal();
enum class Seal { valid, none, broken, no_key };
Seal check_seal(const std::filesystem::path& path);
// What is wrong with a demo's seal, for the player (empty: Seal::valid).
std::string seal_problem(Seal seal);

inline std::uint32_t bits(float v) { return std::bit_cast<std::uint32_t>(v); }
inline float from_bits(std::uint32_t v) { return std::bit_cast<float>(v); }
inline void write_teleport(std::ostream& out, const Teleport& t) {
    out << "e " << t.tick << " teleport" << std::hex;
    for (const float v : t.transform) out << ' ' << bits(v);
    out << std::dec << ' ' << t.stance << ' ' << (t.offboard ? 1 : 0) << ' ' << std::hex << bits(t.score) << std::dec << ' ' << (t.on_board ? 1 : 0) << '\n';
}
inline void write_note(std::ostream& out, const Note& n) {
    out << "e " << n.tick << ' ' << n.kind;
    if (!n.value.empty()) out << ' ' << n.value;
    out << '\n';
}

// FNV-1a 64 over 32-bit words: the per-tick checksum's mix, and the profile text's identity.
struct Checksum {
    std::uint64_t value = 1469598103934665603ull;
    void word(std::uint32_t w) { value = (value ^ w) * 1099511628211ull; }
};
inline std::uint64_t text_identity(std::string_view text) {
    Checksum c;
    for (const unsigned char ch : text) c.word(ch);
    return c.value;
}

class Writer {
public:
    bool open(const std::filesystem::path& path, const Header& header) {
        std::error_code ec;
        if (const auto dir = path.parent_path(); !dir.empty()) skate3::io::create_directories(dir, ec);
        out_.open(path, std::ios::binary);
        if (!out_) return false;
        path_ = path;
        out_ << "S3DEMO " << (header.setting("physics_set") ? physics_format_version : text_format_version) << '\n';
        write_header_lines(out_, header);
        out_ << "ticks\n" << std::flush;
        return static_cast<bool>(out_);
    }
    bool is_open() const { return out_.is_open(); }
    const std::filesystem::path& path() const { return path_; }
    std::uint64_t ticks() const { return ticks_; }
    void row(const Row& r) {
        out_ << "t " << std::hex << r.buttons << std::dec << ' ' << int(r.left_trigger) << ' ' << int(r.right_trigger) << ' ' << r.left_x << ' ' << r.left_y << ' '
             << r.right_x << ' ' << r.right_y << ' ' << (r.subtype_7 ? 1 : 0) << std::hex << ' ' << bits(r.push) << ' ' << bits(r.steer) << ' ' << bits(r.brake) << ' ';
        if (!r.camera) out_ << '-';
        else if (last_camera_ && *last_camera_ == *r.camera) out_ << '=';
        else
            for (std::size_t a = 0; a < 3; ++a)
                for (std::size_t c = 0; c < 3; ++c) out_ << (a + c ? "," : "") << bits((*r.camera)[a][c]);
        out_ << ' ' << r.hash << std::dec << '\n';
        last_camera_ = r.camera;
        if (++ticks_ % 120 == 0) out_.flush(); // a crash keeps all but the last two seconds
    }
    void teleport(const Teleport& t) { write_teleport(out_, t); }
    void close() {
        if (!out_.is_open()) return;
        out_ << "end " << ticks_ << '\n';
        out_.close();
    }
    ~Writer() { close(); }

private:
    skate3::io::ofstream out_;
    std::filesystem::path path_;
    std::uint64_t ticks_ = 0;
    std::optional<Basis> last_camera_;
};

// Throws std::runtime_error ("demo file: ...") on a file that is not a demo or is damaged. `header_only`: stop at "ticks".
inline File read(const std::filesystem::path& path, bool header_only = false) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("demo file: cannot open " + path.string());
    const auto fail = [&](std::size_t line, const std::string& what) -> void { throw std::runtime_error("demo file: " + path.filename().string() + " line " + std::to_string(line) + ": " + what); };
    File file;
    std::string line;
    std::size_t number = 0;
    const auto next = [&]() -> bool {
        if (!std::getline(in, line)) return false;
        ++number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        return true;
    };
    if (!next() || line.rfind("S3DEMO ", 0) != 0) throw std::runtime_error("demo file: " + path.filename().string() + " is not a demo file");
    const int version = std::stoi(line.substr(7));
    if (version != text_format_version && version != format_version && version != physics_format_version)
        throw std::runtime_error("demo file: " + path.filename().string() + " is format " + line.substr(7) + ", this build reads " + std::to_string(text_format_version) + " to " + std::to_string(physics_format_version));
    file.version = version;
    bool in_ticks = false;
    std::optional<std::pair<std::uint64_t, std::uint64_t>> packed_ticks; // v2: the "data" line's raw and packed sizes
    std::vector<std::string> v2_events;
    std::size_t settings = 0;
    while (!in_ticks && next()) {
        const auto space = line.find(' ');
        const std::string key = line.substr(0, space), value = space == std::string::npos ? std::string() : line.substr(space + 1);
        if (key == "ticks") in_ticks = true;
        else if (key == "data" && version >= 2) {
            std::istringstream sizes(value);
            std::string algorithm;
            std::uint64_t raw_size = 0, packed_size = 0;
            sizes >> algorithm >> raw_size >> packed_size;
            if (!sizes || algorithm != "lzms") fail(number, "the ticks are packed in a way this build does not read");
            packed_ticks = std::make_pair(raw_size, packed_size);
            in_ticks = true;
        }
        else if (key == "e" && version >= 2) v2_events.push_back(line);
        else if (key == "clip") { std::istringstream range(value); std::uint64_t from = 0, to = 0; range >> from >> to; if (range) file.header.clip = std::make_pair(from, to); }
        else if (key == "checks") file.header.checks_every = std::stoull(value);
        else if (key == "unverifiable") file.header.unverifiable = value;
        else if (key == "world") file.header.world.push_back(value);
        else if (key == "thumb") file.header.thumb = from_hex(value);
        else if (key == "owner") file.header.owner = from_hex(value);
        else if (key == "build") file.header.build = value;
        else if (key == "map") {
            if (!skate3::io::single_name(value)) fail(number, "its map is not a map's name");
            file.header.map = value;
        }
        else if (key == "physics") file.header.physics = value;
        else if (key == "living_world") file.header.living_world = value == "1";
        else if (key == "spawn") file.header.spawn = value;
        else if (key == "yaw") file.header.yaw = value;
        else if (key == "set") {
            if (++settings > most_settings) fail(number, "it has too many settings");
            const auto split = value.find(' ');
            file.header.set(value.substr(0, split), split == std::string::npos ? std::string() : value.substr(split + 1));
        }
        else if (key == "profile") {
            const auto lines = std::stoull(value);
            for (std::uint64_t i = 0; i < lines; ++i) {
                if (!next() || line.rfind("| ", 0) != 0) fail(number, "the skater profile is cut short");
                file.header.profile += line.substr(2);
                file.header.profile += '\n';
            }
        } // an unknown header line is from a newer build: skipped
    }
    if (!in_ticks) fail(number, "no ticks section");
    if (header_only) return file;
    const auto read_blob = [&](std::uint64_t raw_size, std::uint64_t packed_size) {
        const auto here = in.tellg();
        const auto left = static_cast<std::uint64_t>(in.seekg(0, std::ios::end).tellg() - here);
        in.seekg(here);
        if (packed_size > left) fail(number, "the file is cut short");
        if (raw_size > std::min(most_unpacked, (packed_size << 10) + (64u << 20))) fail(number, "a part is larger than any recording"); // (no recording packs to a 1000th)
        std::vector<std::uint8_t> packed(static_cast<std::size_t>(packed_size));
        in.read(reinterpret_cast<char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
        if (static_cast<std::uint64_t>(in.gcount()) != packed_size) fail(number, "the file is cut short");
        std::string rest;
        std::getline(in, rest); // the newline after the bytes
        return unpack(packed, static_cast<std::size_t>(raw_size));
    };
    if (packed_ticks) file.rows = decode_rows(read_blob(packed_ticks->first, packed_ticks->second));
    std::optional<Basis> last_camera;
    std::size_t pending_event = 0; // v2: the events from the header first, then the lines after the ticks
    const auto next_line = [&]() -> bool { if (pending_event < v2_events.size()) { line = v2_events[pending_event++]; return true; } return next(); };
    while (next_line()) {
        if (line.rfind("track ", 0) == 0) {
            std::istringstream sizes(line.substr(6));
            std::string algorithm;
            std::uint64_t raw_size = 0, packed_size = 0;
            sizes >> algorithm >> raw_size >> packed_size;
            if (!sizes || algorithm != "lzms") fail(number, "the presentation track is packed in a way this build does not read");
            file.track = read_blob(raw_size, packed_size);
            continue;
        }
        if (line.rfind("sound ", 0) == 0) {
            file.sound = from_one_line(std::string_view(line).substr(6));
            continue;
        }
        if (line.empty()) continue;
        std::istringstream row(line);
        std::string kind;
        row >> kind;
        if (kind == "t") {
            Row r;
            unsigned buttons{}, lt{}, rt{}, subtype{};
            int lx{}, ly{}, rx{}, ry{};
            std::uint32_t push{}, steer{}, brake{};
            std::string camera;
            row >> std::hex >> buttons >> std::dec >> lt >> rt >> lx >> ly >> rx >> ry >> subtype >> std::hex >> push >> steer >> brake >> camera >> r.hash;
            if (!row) fail(number, "a tick row is damaged");
            r.buttons = static_cast<std::uint16_t>(buttons);
            r.left_trigger = static_cast<std::uint8_t>(lt);
            r.right_trigger = static_cast<std::uint8_t>(rt);
            r.left_x = static_cast<std::int16_t>(lx);
            r.left_y = static_cast<std::int16_t>(ly);
            r.right_x = static_cast<std::int16_t>(rx);
            r.right_y = static_cast<std::int16_t>(ry);
            r.subtype_7 = subtype != 0;
            r.push = from_bits(push);
            r.steer = from_bits(steer);
            r.brake = from_bits(brake);
            if (camera == "=") r.camera = last_camera;
            else if (camera != "-") {
                Basis b{};
                std::istringstream words(camera);
                for (std::size_t i = 0; i < 9; ++i) {
                    std::string word;
                    if (!std::getline(words, word, ',')) fail(number, "a camera basis is damaged");
                    b[i / 3][i % 3] = from_bits(static_cast<std::uint32_t>(std::stoul(word, nullptr, 16)));
                }
                r.camera = b;
            }
            last_camera = r.camera;
            file.rows.push_back(r);
        } else if (kind == "e") {
            Teleport t;
            std::string what;
            row >> t.tick >> what;
            if (!row) fail(number, "an event is damaged");
            if (what != "teleport") { // a round event (Note); the playback applies the kinds it knows
                Note n{t.tick, what, {}};
                std::getline(row >> std::ws, n.value);
                file.notes.push_back(std::move(n));
                continue;
            }
            row >> std::hex;
            for (float& v : t.transform) {
                std::uint32_t w{};
                row >> w;
                v = from_bits(w);
            }
            unsigned offboard{}, on_board{};
            std::uint32_t score{};
            row >> std::dec >> t.stance >> offboard >> std::hex >> score >> std::dec >> on_board;
            if (!row) fail(number, "a teleport event is damaged");
            t.offboard = offboard != 0;
            t.score = from_bits(score);
            t.on_board = on_board != 0;
            file.teleports.push_back(t);
        } else if (kind == "end") {
            std::uint64_t ticks{};
            row >> ticks;
            if (!row || ticks != file.rows.size()) fail(number, "the end line says " + std::to_string(ticks) + " ticks, the file has " + std::to_string(file.rows.size()));
            file.complete = true;
        } // anything else: a newer build's line
    }
    return file;
}

// "1 min 23 s" for the log and the on-screen notice.
inline std::string length_text(std::uint64_t ticks) {
    const std::uint64_t seconds = ticks / 60;
    return seconds >= 60 ? std::to_string(seconds / 60) + " min " + std::to_string(seconds % 60) + " s" : std::to_string(seconds) + " s";
}

inline constexpr std::uint64_t beat_every = 60; // ticks from one "beat" event to the next (History::record)
// What the check says of a run besides its verdict ("": nothing).
inline std::string run_text(const File& file) {
    const auto* tas = file.header.setting("tas");
    return tas && *tas == "1" ? "Tool-assisted (made with the TAS tools)" : "";
}

} // namespace skate3::replay::demo
