// ==== demo files ==== demo_file.hpp: what is written comes back exactly (every float by its bits), a file cut short is
// read but marked incomplete, and a damaged or foreign file is refused.
#include "skate3/replay/demo_file.hpp"
#include "skate3/io/plain_name.hpp"
#include "skate3/replay/history.hpp"
#include "skate3/replay/live_stick.hpp"
#include "skate3/replay/mod_options.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::cout << (ok ? "  ok   " : "  FAIL ") << what << '\n';
    if (!ok) ++failures;
}
bool throws(const std::filesystem::path& path) {
    try { (void)skate3::replay::demo::read(path); } catch (const std::runtime_error&) { return true; }
    return false;
}
} // namespace

int main() {
    namespace demo = skate3::replay::demo;
    namespace fs = std::filesystem;
    { // live_stick: every value comes back, within 511 and on its own side; rest and full tilt are kept; another seed, tick or axis gives another
        using skate3::replay::live_stick;
        bool back = true, near = true, kept = true;
        int moved = 0, same = 0;
        for (int v = -32768; v <= 32767; ++v) {
            const auto in = static_cast<std::int16_t>(v), out = live_stick(in, 77, 1234, 1);
            back &= live_stick(out, 77, 1234, 1) == in;
            near &= std::abs(out - v) < 512 && (v < 0) == (out < 0);
            if (std::abs(v) < 512 || std::abs(v) >= 32256) kept &= out == in;
            else { moved += out != in; same += (live_stick(in, 78, 1234, 1) == out) + (live_stick(in, 77, 1235, 1) == out) + (live_stick(in, 77, 1234, 0) == out); }
            kept &= live_stick(in, 0, 1234, 1) == in;
        }
        check(back && near && kept && moved > 60000 && same < 1000, "live_stick");
    }
    const fs::path dir = fs::temp_directory_path() / "skate3_demo_file_tests";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    try {
        demo::Header header;
        header.build = "776197";
        header.map = "University.skate";
        header.physics = "hardcore";
        header.living_world = true;
        header.spawn = "294.640991,74.1171036,-432.601013";
        header.yaw = "114.540504";
        header.set("truck", "3e99999a");
        header.set("gestures", "18 7 12 10");
        header.set("stance", "regular");
        header.set("stance", "goofy"); // a key set twice keeps its place and the last value
        header.profile = "select\tArm\te58daa03f74c4aa1\t000053f903e38817\nscalar\ttruck\t0.7\nmale\t1\n";

        { // ==== older demos ==== the version a verdict names
            const auto version = [](std::string build, bool scoring, std::string_view mine) {
                demo::Header h;
                h.build = std::move(build);
                if (scoring) h.set("scoring", "2");
                return demo::other_version(h, mine);
            };
            check(version("372339", false, "111111") == "an older version, V.0.3.4 (build 372339)", "an older release is named");
            check(version("276649", false, "111111") == "an older version (build 276649)", "an older playtest build has its number");
            check(version("222222", true, "111111") == "another version (build 222222)", "a build that may be newer is not called older");
            check(version("111111", true, "111111").empty() && version("dev", true, "dev").empty(), "this build's own demo names none");
        }

        // a demo can come from anybody: its map is a name in the maps folder
        for (const auto& [name, single] : {std::pair<std::string, bool>{"University.skate", true}, {"Zen Plaza.s3map", true}, {"..map", true}, {"\\\\server\\share\\x.s3map", false},
                                           {"//server/x.blend", false}, {"..\\x.s3map", false}, {"C:x.s3map", false}, {"..", false}, {".. .", false}, {"", false}})
            check(skate3::io::single_name(name) == single, "a map's name: \"" + name + "\"");
        for (const auto& [path, away] : {std::pair<std::string, bool>{"\\\\server\\share\\a.hdr", true}, {"//server/a.hdr", true}, {"/\\server\\a.hdr", true}, {"\\\\?\\UNC\\server\\a.hdr", true},
                                         {"\\\\.\\pipe\\a", true}, {"\\??\\UNC\\server\\a.hdr", true}, {"\\\\?\\C:\\skies\\a.hdr", false}, {"C:\\skies\\a.hdr", false}, {"/skies/a.hdr", false}, {"a.hdr", false}, {"", false}})
            check(skate3::io::on_another_pc(path) == away && skate3::io::on_another_pc(std::wstring(path.begin(), path.end())) == away, "on another PC: \"" + path + "\"");
        for (const std::string map : {"\\\\server\\share\\x.s3map", "../x.skate"}) {
            std::ofstream(dir / "elsewhere.s3demo", std::ios::binary) << "S3DEMO 1\nbuild 1\nmap " << map << "\nphysics easy\nticks\n";
            check(throws(dir / "elsewhere.s3demo"), "a demo with a map elsewhere is refused");
        }

        std::vector<demo::Row> rows;
        const demo::Basis a{{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}};
        const demo::Basis b{{{0.70710678f, 0.f, -0.70710678f}, {1e-9f, 0.99999994f, -0.f}, {0.70710678f, 3.4e-38f, 0.70710678f}}};
        for (int i = 0; i < 300; ++i) {
            demo::Row r;
            r.buttons = static_cast<std::uint16_t>(i * 257);
            r.left_trigger = static_cast<std::uint8_t>(i);
            r.right_trigger = static_cast<std::uint8_t>(255 - i % 256);
            r.left_x = static_cast<std::int16_t>(-32768 + i * 200);
            r.left_y = static_cast<std::int16_t>(32767 - i * 100);
            r.right_x = static_cast<std::int16_t>(i % 2 ? -1 : 1);
            r.right_y = static_cast<std::int16_t>(i * 7 - 1000);
            r.subtype_7 = i % 5 == 0;
            r.push = i % 3 ? 0.f : 1.f;
            r.steer = std::nextafter(static_cast<float>(i) / 300.f, 2.f);
            r.brake = i == 17 ? -0.f : i == 18 ? std::numeric_limits<float>::denorm_min() : 0.25f;
            if (i >= 2) r.camera = i < 100 || i % 4 ? a : b; // none for two ticks, then runs of the same basis and changes
            r.hash = 0x9e3779b97f4a7c15ull * static_cast<std::uint64_t>(i + 1);
            rows.push_back(r);
        }
        demo::Teleport first;
        first.tick = 0;
        for (std::size_t i = 0; i < 16; ++i) first.transform[i] = static_cast<float>(i) * 1.1f - 3.f;
        first.stance = 1;
        first.offboard = true;
        first.score = 100.f;
        demo::Teleport second = first;
        second.tick = 250;
        second.transform[13] = 74.1525f;
        second.stance = 0;
        second.offboard = false;
        second.on_board = true;

        const fs::path whole = dir / "whole.s3demo";
        {
            demo::Writer w;
            check(w.open(whole, header), "a demo file opens for writing");
            w.teleport(first);
            for (std::size_t i = 0; i < rows.size(); ++i) {
                if (i == 250) w.teleport(second);
                w.row(rows[i]);
            }
            check(w.ticks() == 300, "the writer counts its ticks");
        } // closed here: the end line
        const demo::File back = demo::read(whole);
        check(back.header == header, "the header comes back: build, map, play mode, living world, spawn text, set-up, profile text");
        check(back.header.settings.size() == 3 && back.header.setting("stance") && *back.header.setting("stance") == "goofy" &&
              *back.header.setting("gestures") == "18 7 12 10" && !back.header.setting("wheel"), "the set-up lines: by key, values with spaces");
        check(back.rows.size() == rows.size() && back.rows == rows, "all 300 tick rows come back bit for bit (pad, push / steer / brake, camera, checksum)");
        check(back.rows[0].camera == std::nullopt && back.rows[2].camera == a && back.rows[100].camera == b, "the camera basis: none, repeated and changed");
        check(demo::bits(back.rows[17].brake) == 0x80000000u && demo::bits(back.rows[18].brake) == 1u, "minus zero and the smallest float keep their bits");
        check(back.teleports.size() == 2 && back.teleports[0] == first && back.teleports[1] == second, "both teleports come back with their ticks");
        check(back.complete, "a closed recording is complete");
        check(demo::read(whole, true).rows.empty() && demo::read(whole, true).header == header, "header only: no rows are read");

        // cut short (the game closed mid-recording): readable, not complete
        std::string text;
        {
            std::ifstream in(whole, std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(in), {});
        }
        const auto cut_at = text.rfind("\nt ", text.size() / 2);
        const fs::path cut = dir / "cut.s3demo";
        std::ofstream(cut, std::ios::binary) << text.substr(0, cut_at + 1);
        const demo::File partial = demo::read(cut);
        check(!partial.complete && !partial.rows.empty() && partial.rows.size() < rows.size() && partial.rows.back() == rows[partial.rows.size() - 1],
              "a recording cut short reads up to its last whole row and is marked incomplete (" + std::to_string(partial.rows.size()) + " rows)");

        // refused
        std::ofstream(dir / "foreign.s3demo", std::ios::binary) << "# Skate 3 native pad recording\n0 pad 0 0 0 0 0 0 0\n";
        check(throws(dir / "foreign.s3demo"), "a file that is not a demo is refused");
        std::ofstream(dir / "newer.s3demo", std::ios::binary) << "S3DEMO 4\nticks\nend 0\n";
        check(throws(dir / "newer.s3demo"), "another format version is refused");
        std::string damaged = text;
        damaged.replace(damaged.find("\nt ") + 3, 4, "zz q");
        std::ofstream(dir / "damaged.s3demo", std::ios::binary) << damaged;
        check(throws(dir / "damaged.s3demo"), "a damaged tick row is refused");
        std::string short_end = text;
        short_end.replace(short_end.rfind("end 300"), 7, "end 299");
        std::ofstream(dir / "count.s3demo", std::ios::binary) << short_end;
        check(throws(dir / "count.s3demo"), "an end line that disagrees with the rows is refused");
        check(throws(dir / "missing.s3demo"), "a missing file is refused");

        check(demo::length_text(59) == "0 s" && demo::length_text(60 * 83) == "1 min 23 s", "length text");
        check(demo::text_identity("a") != demo::text_identity("b") && demo::text_identity(header.profile) == demo::text_identity(back.header.profile), "the profile identity");

        { // ==== Realistic Mod ==== a "set" line changed during the run (its realistic_changes) is in every clip the history gives
            demo::History h;
            demo::Header start = header;
            start.set("realistic", "on,gravity=3fa00000");
            h.begin(start);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            h.set_setting("realistic_changes", "5=off");
            const auto clip = h.copy_clip(0, 10);
            check(clip && clip->header.setting("realistic") && *clip->header.setting("realistic") == "on,gravity=3fa00000" &&
                      clip->header.setting("realistic_changes") && *clip->header.setting("realistic_changes") == "5=off",
                  "a history's changed set line (the Realistic Mod's changes) is in its clips, the start's line kept");
            for (const std::uint64_t tick : {3, 7, 9}) { demo::Teleport t; t.tick = tick; h.note(t); }
            check(h.until_teleport(4, 10) == 7 && h.until_teleport(4, 7) == 7 && h.until_teleport(4, 6) == 6, "a run's tail ends where the skater is moved");
        }

        // ---- version 2: a clip of a history (binary ticks, packed) ----
        demo::Header clip_header = header;
        clip_header.clip = std::make_pair(std::uint64_t{120}, std::uint64_t{240});
        clip_header.checks_every = 60;
        clip_header.unverifiable = "a challenge ran";
        clip_header.owner = {0x01, 0xab, 0x00, 0xff}; // ==== demo owner ==== the sealed box's bytes, as hex
        std::vector<std::uint8_t> track(5000);
        for (std::size_t i = 0; i < track.size(); ++i) track[i] = static_cast<std::uint8_t>(i * 7 % 251);
        const std::vector<demo::Teleport> events{first, second};
        // ==== round events ==== an online round's hold, wipeout limit, set and play area (and a kind this build does not know)
        const std::vector<demo::Note> notes{{3, "hold", "1"}, {40, "bail_limit", "40a00000"}, {41, "round_set", "c_2a_02_jam_branded|c_2a_02_jam_branded_props"},
                                            {42, "bounds", "online_fs_svm_waterfront"}, {50, "hold", "0"}, {60, "some_newer_kind", "with  spaces kept"},
                                            {300, "hold", "1"}};
        const fs::path v2 = dir / "clip.s3demo";
        std::string error;
        check(demo::save(v2, clip_header, rows, events, notes, track, &error), "a v2 clip is written (" + error + ")");
        check(!fs::exists(dir / "clip.s3demo.part"), "no part file is left");
        { // ==== skate 1 / 2 physics ==== a run on another game's physics: its line comes back, and an older build refuses the file by
          // its format; a Skate 3 run has no line, the format it always had, and not a byte of another run's in it
            const auto first_line = [](const fs::path& p) { std::ifstream in(p, std::ios::binary); std::string l; std::getline(in, l); return l; };
            auto other = clip_header;
            other.set("physics_set", "skate2");
            const fs::path file = dir / "skate2.s3demo";
            check(demo::save(file, other, rows, events, notes, track, &error) && first_line(file) == "S3DEMO 3", "a Skate 2 run is written as format 3");
            const auto saved = demo::read(file);
            check(saved.header == other && *saved.header.setting("physics_set") == "skate2" && saved.rows.size() == rows.size() && saved.track == track, "it comes back whole");
            { demo::Writer w; w.open(file, other); w.row(rows[0]); }
            const auto recorded = demo::read(file);
            check(first_line(file) == "S3DEMO 3" && recorded.header == other && recorded.rows.size() == 1 && recorded.rows[0] == rows[0] && first_line(whole) == "S3DEMO 1", "so is one recorded as it is skated, a Skate 3 one as before");
            check(first_line(v2) == "S3DEMO 2" && !demo::read(v2, true).header.setting("physics_set"), "a Skate 3 run: format 2 and no line, as before");
        }
        const demo::File clip = demo::read(v2);
        check(clip.header == clip_header, "the v2 header comes back: clip range, checks, why it cannot be verified, the owner line");
        check(clip.rows.size() == rows.size() && clip.complete, "every tick of the history comes back, complete");
        bool same = true, kept = true;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const auto& r = rows[i];
            const auto& c = clip.rows[i];
            same = same && c.buttons == r.buttons && c.left_trigger == r.left_trigger && c.right_trigger == r.right_trigger && c.left_x == r.left_x &&
                   c.left_y == r.left_y && c.right_x == r.right_x && c.right_y == r.right_y && c.subtype_7 == r.subtype_7 && demo::bits(c.push) == demo::bits(r.push) &&
                   demo::bits(c.steer) == demo::bits(r.steer) && demo::bits(c.brake) == demo::bits(r.brake) && c.camera == r.camera;
            const bool want = (i >= 120 && i < 240) || (i + 1) % 60 == 0 || i + 1 == rows.size();
            kept = kept && c.checked == want && (!want || c.hash == r.hash);
        }
        check(same, "the pads, controls and camera bases come back bit for bit");
        check(kept, "checksums: every tick inside the clip, every 60th and the last outside it");
        check(clip.teleports.size() == 2 && clip.teleports[0] == first && clip.teleports[1] == second, "the events come back");
        check(clip.notes.size() == notes.size() - 1 && std::equal(clip.notes.begin(), clip.notes.end(), notes.begin()),
              "the round events come back in order, values with their spaces; one past the last row is not written");
        { // ==== demo seals ==== a build without the key makes and checks none; with it a live run's clips are sealed, and a changed
          // byte, another build's key or a missing seal line fail
            check(!demo::can_seal() && demo::check_seal(v2) == demo::Seal::no_key, "a build without the seal key checks no seal");
            demo::SealKey key{};
            for (std::size_t i = 0; i < key.size(); ++i) key[i] = static_cast<std::uint8_t>(i * 13 + 1);
            demo::set_seal_key(key);
            check(demo::check_seal(v2) == demo::Seal::none, "a file saved without a seal is not sealed");
            const fs::path sealed = dir / "sealed.s3demo";
            check(demo::save(sealed, clip_header, rows, events, notes, track, &error, true), "a sealed clip is written (" + error + ")");
            check(demo::check_seal(sealed) == demo::Seal::valid, "its seal holds");
            const auto reread = demo::read(sealed);
            check(reread.header == clip_header && reread.rows.size() == rows.size() && reread.complete, "a sealed file reads as before (the seal line is skipped)");
            std::string bytes;
            { std::ifstream in(sealed, std::ios::binary); bytes.assign(std::istreambuf_iterator<char>(in), {}); }
            const auto write = [](const fs::path& p, const std::string& b) { std::ofstream out(p, std::ios::binary | std::ios::trunc); out << b; };
            auto changed = bytes;
            changed[changed.find("hardcore") + 7] = 'f';
            write(dir / "changed.s3demo", changed);
            check(demo::check_seal(dir / "changed.s3demo") == demo::Seal::broken, "one byte changed breaks the seal");
            write(dir / "stripped.s3demo", bytes.substr(0, bytes.size() - 70)); // "seal " + 64 hex digits + newline
            check(demo::check_seal(dir / "stripped.s3demo") == demo::Seal::none, "the seal line taken off: not sealed");
            auto other = key;
            other[0] ^= 1;
            demo::set_seal_key(other);
            check(demo::check_seal(sealed) == demo::Seal::broken, "another build's key does not hold it");
            demo::set_seal_key(key);
            demo::History h;
            h.begin(header, true);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const auto live = demo::History::write_clip(*h.copy_clip(0, 10), dir / "live.s3demo");
            check(live.ok && live.sealed && demo::check_seal(dir / "live.s3demo") == demo::Seal::valid, "a live run's clip is sealed");
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const auto scripted = demo::History::write_clip(*h.copy_clip(0, 10), dir / "scripted.s3demo");
            check(scripted.ok && !scripted.sealed && demo::check_seal(dir / "scripted.s3demo") == demo::Seal::none, "a run not begun sealable writes no seal");
            demo::set_seal_key({});
        }
        { // ==== beats ==== one a second of a run, afresh (" 1") past a break; a clip keeps its own and the one before it
            demo::History h;
            h.begin(header);
            std::int64_t ms = 1000;
            const auto frame = [&](int ticks, int after) {
                ms += after;
                h.frame_time(std::chrono::steady_clock::time_point(std::chrono::milliseconds(ms)), std::chrono::system_clock::time_point(std::chrono::milliseconds(ms + 5)));
                for (int i = 0; i < ticks; ++i) h.record(rows[h.ticks() % rows.size()]);
            };
            for (int i = 0; i < 130; ++i) frame(1, 16);
            frame(1, 121);
            for (int i = 0; i < 60; ++i) frame(1, 16);
            check(h.notes() == std::vector<demo::Note>{{0, "beat", "1016 1021 1"}, {60, "beat", "1976 1981"}, {120, "beat", "2936 2941"}, {130, "beat", "3201 3206 1"}, {190, "beat", "4161 4166"}},
                  "a beat on the first tick, then every 60 ticks, afresh after a break");
            const fs::path file = dir / "beats.s3demo";
            check(demo::History::write_clip(*h.copy_clip(125, h.ticks()), file).ok && demo::read(file).notes == std::vector<demo::Note>(h.notes().begin() + 2, h.notes().end()),
                  "a clip has its own beats and the one before it");
            h.begin(header);
            frame(1, 16);
            check(h.notes().size() == 1 && h.notes()[0].value.ends_with(" 1"), "a new run starts them afresh");
            auto tas = header;
            tas.set("tas", "1");
            demo::File made;
            made.header = tas;
            check(demo::run_text(made).starts_with("Tool-assisted") && demo::run_text(back).empty(), "a TAS export says so, another demo nothing");
        }
        { // a history keeps its round events and gives them to every clip; a new run starts without them
            demo::History h;
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            h.note(demo::Note{2, "hold", "1"});
            h.note(demo::Note{8, "hold", "0"});
            const auto c = h.copy_clip(5, 10);
            check(c && c->notes.size() == 2 && c->notes[1] == demo::Note{8, "hold", "0"}, "a clip carries the history's round events");
            h.begin(header);
            check(h.notes().empty(), "a new run's history has no round events");
        }
        { // the HUD's notes before a clip: per kind only from its last full value on (a '+' value changes the one before it)
            demo::History h;
            h.begin(header);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const std::vector<demo::Note> all{{0, "hud_dpo", "1|0|0|#|0|1"}, {1, "hold", "1"}, {1, "hud_trick", "k 1,2"}, {2, "hud_dpo", "-"},
                                              {3, "hud_trick", "+0=5"}, {4, "hud_trick", "k 7,8"}, {4, "hud_trick", "+1=9"}, {6, "hud_dpo", "1|5|0|#|0|1"},
                                              {7, "hud_trick", "+0=6"}};
            for (const auto& n : all) h.note(n);
            const auto c = h.copy_clip(5, 10);
            const std::vector<demo::Note> hud_kept{{1, "hold", "1"}, {2, "hud_dpo", "-"}, {4, "hud_trick", "k 7,8"}, {4, "hud_trick", "+1=9"},
                                               {6, "hud_dpo", "1|5|0|#|0|1"}, {7, "hud_trick", "+0=6"}};
            check(c && c->notes == hud_kept, "a clip keeps of the HUD notes before it only what its first tick shows, the round events all");
            check(h.notes().size() == all.size(), "the history itself keeps them all");
        }
        check(clip.track == track, "the presentation track comes back");
        { // ==== replay sound ==== (user 2026-12-24: "can you PLLLEASASE pack the sound into the replays") the clip's sound is one line of the file whatever
          // its bytes are, so a build older than it skips it and finds the end line; sealed with the rest
            check(clip.sound.empty(), "a clip written without a sound has none");
            std::vector<std::uint8_t> sound{'\r', '\n', '\\', 'n'};
            for (int i = 0; i < 512; ++i) sound.push_back(static_cast<std::uint8_t>(i));
            sound.insert(sound.end(), {'\\', 'r', '\\', '\n', '\r'});
            demo::set_seal_key({1, 2, 3});
            demo::History h;
            h.begin(header, true);
            for (int i = 0; i < 10; ++i) h.record(rows[static_cast<std::size_t>(i)]);
            const fs::path heard = dir / "heard.s3demo";
            check(demo::History::write_clip(*h.copy_clip(0, 10), heard, track, sound).ok && demo::check_seal(heard) == demo::Seal::valid, "a clip with its sound is written and sealed");
            demo::set_seal_key({});
            const auto reread = demo::read(heard);
            check(reread.sound == sound && reread.track == track && reread.rows.size() == 10 && reread.complete, "its sound comes back byte for byte, the rest with it");
            std::string bytes;
            { std::ifstream in(heard, std::ios::binary); bytes.assign(std::istreambuf_iterator<char>(in), {}); }
            const auto at = bytes.find("\nsound ");
            check(at != std::string::npos && bytes.compare(bytes.find('\n', at + 1) + 1, 7, "end 10\n") == 0, "it is one line, the end line right after it");
        }
        check(demo::read(v2, true).rows.empty() && demo::read(v2, true).header == clip_header, "v2 header only: no rows");
        const auto raw_ticks = demo::encode_rows(rows, clip_header.clip, 60);
        check(demo::decode_rows(raw_ticks).size() == rows.size(), "the binary ticks decode to as many rows");
        // a long quiet history (the pad still, no camera reads): a tick is a byte or so, and packs to almost nothing
        std::vector<demo::Row> quiet(216000);
        for (std::size_t i = 0; i < quiet.size(); ++i) quiet[i].hash = 0x9e3779b97f4a7c15ull * i;
        const auto quiet_raw = demo::encode_rows(quiet, std::make_pair(std::uint64_t{208800}, std::uint64_t{216000}), 60);
        const auto quiet_packed = demo::pack(quiet_raw);
        std::cout << "  an hour of a still pad: " << quiet_raw.size() << " bytes raw, " << quiet_packed.size() << " packed\n";
        check(quiet_raw.size() < 216000 * 2 + 7200 * 8 + 3600 * 8 + 64 && quiet_packed.size() < quiet_raw.size(), "an hour of a still pad is small");
        check(demo::unpack(quiet_packed, quiet_raw.size()) == quiet_raw, "LZMS round trip");
        check(demo::unpack(demo::pack(quiet_raw, true), quiet_raw.size(), true) == quiet_raw, "the fast packing's round trip (a saved replay's sound)");
        std::string v2text;
        { std::ifstream in(v2, std::ios::binary); v2text.assign(std::istreambuf_iterator<char>(in), {}); }
        std::string broken = v2text;
        const auto data_at = broken.find("data lzms ");
        broken[broken.find('\n', data_at) + 20] ^= 0x5A;
        std::ofstream(dir / "broken.s3demo", std::ios::binary) << broken;
        check(throws(dir / "broken.s3demo"), "damaged packed ticks are refused");
        std::ofstream(dir / "cutv2.s3demo", std::ios::binary) << v2text.substr(0, v2text.find('\n', data_at) + 40);
        check(throws(dir / "cutv2.s3demo"), "a v2 file cut inside its ticks is refused");
        const auto sized = [&](const std::string& sizes) { // the same file with other sizes for its ticks
            std::ofstream(dir / "sizes.s3demo", std::ios::binary) << v2text.substr(0, data_at) << "data lzms " << sizes << v2text.substr(v2text.find('\n', data_at));
            return throws(dir / "sizes.s3demo");
        };
        check(sized("1000000000 100") && sized("100 18446744073709551615"), "sizes no recording has are refused");
        std::ofstream(dir / "settings.s3demo", std::ios::binary) << [] {
            std::string text = "S3DEMO 1\nbuild 1\nmap University.skate\nphysics easy\n";
            for (std::size_t i = 0; i <= demo::most_settings; ++i) text += "set key" + std::to_string(i) + " 1\n";
            return text + "ticks\n";
        }();
        check(throws(dir / "settings.s3demo"), "more settings than any recording has are refused");

        { // ==== demo mod options ==== the Mods > Other switches a run had on, and the search for an older file's
            namespace mo = demo::mod_option;
            const unsigned edge = mo::out_of_bounds | mo::no_walls;
            bool round_trip = true;
            for (unsigned set = 0; set < 8; ++set) round_trip = round_trip && mo::from_text(mo::text(set)) == set;
            check(round_trip && mo::text(0) == "-" && mo::text(edge) == "skate_out_of_bounds,no_invisible_walls", "a set of options comes back from its text");
            check(mo::from_text("moon_gravity,no_board_magnetism") == mo::no_magnetism, "an option this build does not know is left out");
            check(mo::with_text(edge) == ", with Skate Out of Bounds, No Invisible Walls on" && mo::with_text(0).empty(), "the player reads the rows' names");
            mo::list.push_back({64, "low_gravity", "Low Gravity", true}); // ==== skater tags ==== one with a tag, as a pack of the PC's own adds it
            mo::list.push_back({128, "big_pop", "Big Pop", true});
            check(mo::from_text(mo::text(64 | edge)) == (64 | edge) && mo::tagged(~0u) == 192 && mo::tagged(edge) == 0, "an added option is kept, and only it has a tag");
            check(mo::tag_text(192 | edge) == "LOW GRAVITY + BIG POP" && mo::tag_text(edge).empty(), "the tag's words");
            demo::OptionSearch plain;
            check(plain.options() == 0 && !plain.again(500, 0) && plain.options() == 0, "a difference no option explains: no other play");
            demo::OptionSearch both;
            check(both.again(20939, edge) && both.options() == mo::no_walls && both.again(21059, mo::out_of_bounds) && both.options() == edge,
                  "at a map's edge: without the wall, then with the ground past it too");
            demo::OptionSearch ground;
            check(ground.again(500, edge) && ground.again(500, edge) && ground.options() == mo::out_of_bounds,
                  "a wall that was only near is not kept: the other option alone comes before both");
            demo::OptionSearch none; // every set fails: each is played once, then the one that matched longest again, to its end
            std::vector<unsigned> played{none.options()};
            const auto differs = [](unsigned set) { return set == mo::no_walls ? 900u : 300u; };
            while (none.again(differs(none.options()), 7) && played.size() < 20) played.push_back(none.options());
            auto sets = played;
            std::sort(sets.begin(), sets.end());
            check(sets == std::vector<unsigned>{0, 1, 2, 2, 3, 4, 5, 6, 7} && played.back() == mo::no_walls && none.options() == mo::no_walls,
                  "every set is played once, the best one again at the end");
        }

        { // ==== city layer ==== the player built during the run: a clip shows the map its last tick was skated on
            using Lines = std::vector<std::string>;
            demo::Header start;
            start.world = {"prop\tbin", "city\t01"};
            demo::History h;
            h.begin(start);
            for (int i = 0; i < 30; ++i) h.record(demo::Row{});
            const auto world = [&](std::uint64_t from, std::uint64_t to) { return h.copy_clip(from, to)->header.world; };
            check(world(0, 30) == start.world && h.world() == start.world, "nothing built since the load: the header's lines");
            h.change_world(10, {"city\t02"});
            h.change_world(20, {});
            check(world(0, 10) == start.world && world(0, 11) == Lines{"city\t02"} && world(15, 20) == Lines{"city\t02"}, "from the tick of a change on, its lines");
            check(world(5, 21).empty() && h.world().empty() && h.header().world == start.world, "the last change counts, and the run's own start is kept");
            h.begin(start);
            h.record(demo::Row{});
            check(world(0, 1) == start.world, "a new run starts without the last one's changes");
        }

        { // ==== demo start ==== the last marked teleport that leaves the skater time to land before the clip
            demo::File f;
            f.notes = {{40, "start", "1"}, {100, "start_prop", "a 1,2"}, {100, "start", "1"}, {100, "hold", "1"}, {500, "start_prop", "b 3"}, {500, "start", "1"},
                       {900, "start_prop", "a 4"}, {900, "start", "1"}, {2000, "start", "1"}};
            check(!demo::clean_start(f), "no clip: a render starts from the load");
            const auto from = [&](std::uint64_t first) { f.header.clip = std::make_pair(first, std::uint64_t{3000}); return demo::clean_start(f); };
            check(from(1300) == 900u && from(1200) == 900u && from(1199) == 500u, "the last start with 5 s before the clip");
            check(!from(399) && from(400) == 100u, "none early enough, or none with a second of pad before it: from the load");
            const auto party = [&](std::string spot, std::string players = "c:player") { f.header.set("spot", std::move(spot)); f.header.set("party_play", std::move(players)); f.header.clip = std::make_pair(std::uint64_t{1300}, std::uint64_t{3000}); return demo::clean_start(f, true); };
            check(!party("party|c|Session Spot|Pit|"), "a Party Play video: a start that is no LB + Up reset is none");
            f.notes.push_back({500, "party_reset", ""}), f.notes.push_back({1250, "party_reset", ""});
            check(party("party|c|Session Spot|Pit|") == 500u && demo::clean_start(f) == 900u, "the last reset with 5 s before the clip; the check's start stays the last of all");
            check(!party("party|c|1-Up|Pit|"), "a 1-Up reset keeps the rounds before it: from the load");
            check(!party("party|c|Spot Battle|Pit|", "c:player,default"), "two players: who begins is drawn at random: from the load");
            using Props = std::map<std::string, std::string>;
            check(demo::start_props(f, 40).empty() && demo::start_props(f, 500) == Props{{"a", "1,2"}, {"b", "3"}} && demo::start_props(f, 900) == Props{{"a", "4"}, {"b", "3"}},
                  "a start's moved props: where each was last");
        }

        // ==== names from abroad ==== a name this PC's code page cannot hold: its UTF-8 bytes, no throw
        check(skate3::io::plain_name("my line") && skate3::io::name_text("my line") == "my line", "a plain name is itself");
        const fs::path abroad(u8"\u043b\u0438\u043d\u0438\u044f \u30ad\u30c3\u30af \u0e01"); // Russian, Japanese, Thai
        const auto bytes_of = abroad.u8string();
        check(skate3::io::name_text(abroad) == std::string(bytes_of.begin(), bytes_of.end()), "letters from three alphabets: its UTF-8 bytes");

        // ==== demo names ==== Rename Demo's typed name as a file name
        std::string why;
        check(demo::History::clean_name("  My Best Line  ") == std::string("My Best Line"), "a typed name keeps its words, trimmed");
        check(demo::History::clean_name("kickflip.") == std::string("kickflip") && demo::History::clean_name("v1.2 line") == std::string("v1.2 line"),
              "trailing dots go (Windows drops them), dots inside stay");
        check(!demo::History::clean_name("   ", &why) && why == "the name is empty", "an empty name is refused");
        check(!demo::History::clean_name("a/b", &why) && why == "a file name cannot hold /" && !demo::History::clean_name("what?"),
              "characters a file name cannot hold are refused");
        check(!demo::History::clean_name("con") && !demo::History::clean_name("COM3") && !demo::History::clean_name("nul.txt") &&
                  demo::History::clean_name("COM10") && demo::History::clean_name("console"),
              "Windows device names are refused, longer names that start like them are not");

        // ==== save demo ==== the rename itself: never over another demo, a change of case is the same file
        const auto one = dir / "one.s3demo", two = dir / "two.s3demo";
        { skate3::io::ofstream(one) << "1"; skate3::io::ofstream(two) << "2"; }
        check(demo::History::rename_clip(one, "two") == std::pair(one, std::string("A demo named two already exists")) && fs::exists(one),
              "a name another demo has is refused");
        check(demo::History::rename_clip(one, "a?b").first == one, "a name no file can have is refused");
        const auto named = demo::History::rename_clip(one, "My Line");
        check(named == std::pair(dir / "My Line.s3demo", std::string()) && fs::exists(named.first) && !fs::exists(one), "renamed");
        check(demo::History::rename_clip(named.first, "my line").second.empty() && fs::exists(dir / "my line.s3demo"), "only the case changed");
        check(demo::History::rename_clip(two, "My Other.S3DEMO") == std::pair(dir / "My Other.s3demo", std::string()) && fs::exists(dir / "My Other.s3demo"),
              "its ending kept, typed or not");
    } catch (const std::exception& e) {
        std::cout << "  FAIL exception: " << e.what() << '\n';
        ++failures;
    }
    fs::remove_all(dir, ec);
    std::cout << (failures ? "demo_file_tests FAILED\n" : "demo_file_tests passed\n");
    return failures ? 1 : 0;
}
