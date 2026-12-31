// ==== replay sound ==== viewer/src/replay_sound.hpp's recording (ReplaySoundTrack), on made-up times: a producer that keeps eight
// 256-frame buffers queued (as the game's streams), the game's frames marked at 60 Hz. Checked: the sound at a tick's place is the
// block rendered at that tick's time (within 15 ms, once the queue has settled); the blocks go in back to back however unevenly they
// are written; a hold stops the clock and drops what is written meanwhile, and the sound after any number of them is in its place; a
// new scene's history starts it afresh; outside the recording reads silence; the pace and the slider a tick was recorded at. A loaded
// ride's sound: through its file and back (a demo's at 4 bits a sample), played at the editor's speed (slow motion slower and deeper), silent when the editor stands,
// and Render Video's sound track, each sound at its video frame.
#include "../../viewer/src/replay_sound.hpp"

#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace audio = skate3::viewer::audio;

static int failures = 0;
static void expect(bool ok, const std::string& what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what.c_str()); }
}

int main() {
    audio::ReplaySoundTrack track(48000u * 30u);
    constexpr std::size_t kBlock = 256, kQueue = 8;
    constexpr double kBlockSeconds = kBlock / 48000.0;
    std::vector<double> rendered_at; // block k (value k + 1) was rendered at rendered_at[k]
    std::vector<std::int16_t> pcm(kBlock * 2);
    const auto produce = [&](double now) {
        std::fill(pcm.begin(), pcm.end(), static_cast<std::int16_t>(rendered_at.size() + 1));
        rendered_at.push_back(now);
        track.feed(&pcm, pcm.data(), kBlock, 2, now);
    };
    // 10 s of play: frames marked at 60 Hz (history ticks 0..599), the producer's queue filled at once, then a block each time one plays out
    double next_block = 0.0;
    std::uint64_t tick = 0;
    for (double t = 0.0; t < 10.0; t += 0.0005) {
        if (t >= tick / 60.0) track.mark(tick++, t);
        if (rendered_at.empty()) for (std::size_t i = 0; i < kQueue; ++i) produce(t);
        else if (t >= next_block) { produce(t); next_block += kBlockSeconds; }
        if (next_block == 0.0) next_block = kBlockSeconds;
    }
    for (const double at_tick : {300.0, 450.5, 590.0}) {
        const auto at = track.clock_at(at_tick);
        expect(at.has_value(), "tick " + std::to_string(at_tick) + " is on the clock");
        if (!at) continue;
        std::int16_t lr[2]{};
        track.read(std::floor(*at), 1.0, 1.f, lr, 1);
        const double heard = lr[0] > 0 ? rendered_at[static_cast<std::size_t>(lr[0] - 1)] : -1.0;
        expect(std::abs(heard - at_tick / 60.0) <= 0.015,
               "tick " + std::to_string(at_tick) + " plays the block rendered at its time (got one from " + std::to_string(heard) + " s)");
    }
    // a hold of 3 s: nothing marked, a block written then is dropped; the clock goes on one frame, not three seconds
    const auto before = track.clock_at(599.0);
    produce(12.0);
    track.mark(600, 13.0);
    const auto after = track.clock_at(600.0);
    expect(before && after && *after - *before < 48000.0 / 30.0, "a hold costs the clock a frame, not its length");
    std::int16_t lr[4]{};
    track.read(*after + 48000.0, 1.0, 1.f, lr, 2);
    expect(lr[0] == 0 && lr[1] == 0 && lr[2] == 0, "past the recording reads silence");
    expect(!track.clock_at(700.0) && !track.clock_at(-1.0), "ticks outside the marks are not on the clock");
    // a new scene: its history starts at 0 again
    track.mark(0, 20.0);
    expect(!track.clock_at(300.0), "a new history clears the old one");
    // Two menus over the held game, a producer that writes its blocks up to 4 ms late, 61.5 ticks a second (Online Speed), a counter
    // for its sound: every sample follows the one before it, the menus are not in it, and the sound is at its tick after them too.
    {
        audio::ReplaySoundTrack rec(48000u * 60u);
        std::uint64_t marked = 0, blocks = 0;
        double clock = 0.0, block_due = 0.0, mark_due = 0.0;
        const auto run = [&](double seconds, bool menu) {
            mark_due = clock;
            for (const double end = clock + seconds; clock < end; clock += 0.0005) {
                if (!menu && clock >= mark_due) { rec.mark(marked++, clock, 0.5f); mark_due += 1.0 / 61.5; }
                if (clock < block_due + 0.001 * static_cast<double>(blocks * 7 % 5)) continue;
                std::vector<std::int16_t> b(kBlock * 2, std::int16_t{-5}); // the menu's sound
                if (!menu) for (std::size_t i = 0; i < kBlock * 2; ++i) b[i] = static_cast<std::int16_t>(1 + (blocks * kBlock + i / 2) % 30000);
                if (!menu) ++blocks;
                rec.feed(&rec, b.data(), kBlock, 2, clock);
                block_due += kBlockSeconds;
            }
        };
        run(6.0, false); run(2.0, true); run(3.0, false); run(2.0, true); run(4.0, false);
        const double from = std::floor(*rec.clock_at(40.0)), to = *rec.clock_at(static_cast<double>(marked - 30));
        std::vector<std::int16_t> all(static_cast<std::size_t>(to - from) * 2);
        rec.read(from, 1.0, 1.f, all.data(), all.size() / 2);
        int breaks = 0, menu_samples = 0;
        for (std::size_t i = 2; i < all.size(); i += 2) {
            breaks += all[i] == all[i - 2] || all[i] == all[i - 2] % 30000 + 1 ? 0 : 1;
            menu_samples += all[i] < 0;
        }
        expect(breaks <= 2 * 3, "the blocks are back to back, but for the two menus (" + std::to_string(breaks) + " breaks)");
        expect(menu_samples <= 2 * 1100, "a menu leaves a frame of its sound at most (" + std::to_string(menu_samples) + " samples)");
        const double rendered = (static_cast<double>(blocks) - 30.0 / 61.5 / kBlockSeconds) * kBlock; // the sample made at that tick's time
        const double off = std::remainder(static_cast<double>(all[all.size() - 2]) - rendered, 30000.0);
        expect(std::abs(off) <= 0.02 * 48000.0, "after two menus the sound is still at its tick (" + std::to_string(off) + " samples off)");
        const auto around = rec.around(static_cast<double>(marked - 100));
        expect(std::abs(around.pace - 60.0 / 61.5) < 0.004 && around.sfx == 0.5f, "61.5 ticks a second play at a pace of 0.976 (got " + std::to_string(around.pace) + ")");
        std::int16_t half[2]{}, none[2]{1, 1};
        rec.read(from, 1.0, 0.5f, half, 1);
        rec.read(from, 1.0, 0.f, none, 1);
        expect(std::abs(half[0] * 2 - all[0]) <= 1 && none[0] == 0 && none[1] == 0, "the gain is on it");
    }
    {   // a loaded ride: 10 s of a 1 kHz tone, ticks 100..700, one click in the silence at tick 550 (the tone stops at 500)
        audio::ReplaySoundTrack made(48000u * 12u);
        std::vector<std::int16_t> frame(800 * 2);
        for (std::uint64_t n = 0; n <= 600; ++n) {
            for (std::size_t i = 0; i < 800; ++i)
                frame[i * 2] = frame[i * 2 + 1] = n == 450 && i < 8 ? 20000 : n < 400 ? static_cast<std::int16_t>(std::lround(8000.0 * std::sin(6.283185307179586 * static_cast<double>(n * 800 + i) / 48.0))) : std::int16_t{0};
            made.mark_at(100 + n, static_cast<double>(n * 800), 1.f);
            made.append(frame.data(), 800);
        }
        std::stringstream file(std::ios::in | std::ios::out | std::ios::binary);
        made.save(file);
        expect(static_cast<bool>(file), "the ride's sound is written");
        const auto bytes = file.str();
        std::istringstream cut(bytes.substr(0, bytes.size() - 5), std::ios::binary);
        expect(!audio::ReplaySoundTrack::load(cut), "a file cut short is refused");
        auto back = audio::ReplaySoundTrack::load(file);
        expect(back && back->clock_at(400.0) == made.clock_at(400.0), "and read back, its ticks in place");
        if (!back) return 1;
        // the part of it a saved replay carries: ticks 200..300, each sound still at its tick; a file with its marks out of order is refused
        const auto piece = made.cut(200, 300);
        expect(piece && piece->clock_at(200.0) == 0.0 && !piece->clock_at(199.0) && !piece->clock_at(301.0) && piece->clock_at(300.0) == 80000.0, "a cut holds its own ticks, from its own start");
        if (piece) {
            std::int16_t from_whole[64]{}, from_piece[64]{};
            made.read(*made.clock_at(250.0), 1.0, 1.f, from_whole, 32);
            piece->read(*piece->clock_at(250.0), 1.0, 1.f, from_piece, 32);
            expect(std::equal(std::begin(from_whole), std::end(from_whole), std::begin(from_piece)), "and sounds the same at a tick");
        }
        expect(!made.cut(5000, 6000) && !audio::ReplaySoundTrack().cut(0, 100), "no sound there, no cut");
        auto wrong = bytes;
        std::swap_ranges(wrong.begin() + 16, wrong.begin() + 24, wrong.begin() + 36); // the first two marks' ticks
        std::istringstream mixed(wrong, std::ios::binary);
        expect(!audio::ReplaySoundTrack::load(mixed), "marks out of order are refused");
        // a demo file's: 4 bits a sample, its ticks where they were, the tone 25 dB and more over what changed; cut short it is refused
        std::stringstream demo_file(std::ios::in | std::ios::out | std::ios::binary);
        made.save(demo_file, true);
        const auto demo_bytes = demo_file.str();
        const auto close = audio::ReplaySoundTrack::load(demo_file);
        expect(demo_bytes.size() * 3 < bytes.size() && close && close->clock_at(400.0) == made.clock_at(400.0), "a demo's sound is a quarter the size, its ticks in place");
        if (close) {
            std::vector<std::int16_t> was(96000), is(was.size()); // 1 s of the tone
            made.read(80000.0, 1.0, 1.f, was.data(), was.size() / 2);
            close->read(80000.0, 1.0, 1.f, is.data(), is.size() / 2);
            double loud_sum = 0.0, off_sum = 0.0;
            for (std::size_t i = 0; i < was.size(); ++i) { loud_sum += static_cast<double>(was[i]) * was[i]; const double off = was[i] - is[i]; off_sum += off * off; }
            expect(off_sum * 316.0 < loud_sum, "and sounds as it did (" + std::to_string(10.0 * std::log10(loud_sum / off_sum)) + " dB)");
        }
        std::istringstream demo_cut(demo_bytes.substr(0, demo_bytes.size() - 5), std::ios::binary);
        expect(!audio::ReplaySoundTrack::load(demo_cut), "a demo's cut short is refused");
        expect(!made.cut(560, 600), "silence is no sound: no cut");
        // out of a ring that has gone round: the cut is what is played there, silent where the ring is past it
        audio::ReplaySoundTrack ring(48000u * 2u);
        std::vector<std::int16_t> steps(48000u * 5u * 2u);
        for (std::size_t i = 0; i < steps.size(); ++i) steps[i] = static_cast<std::int16_t>(i % 30011 + 1);
        ring.append(steps.data(), steps.size() / 2);
        for (std::uint64_t t = 0; t < 300; ++t) ring.mark_at(t, static_cast<double>(t) * 800.0, 1.f);
        for (const std::uint64_t from : {150u, 200u}) {
            const auto part = ring.cut(from, 298);
            std::vector<std::int16_t> whole((299 - from) * 1600), piece_of(whole.size());
            ring.read(static_cast<double>(from) * 800.0, 1.0, 1.f, whole.data(), whole.size() / 2);
            if (part) part->read(0.0, 1.0, 1.f, piece_of.data(), piece_of.size() / 2);
            expect(part && whole == piece_of && (piece_of[0] == 0) == (from == 150), "a cut from tick " + std::to_string(from) + " out of a ring gone round");
        }
        auto& sound = audio::ReplaySound::get();
        const auto rises = [](const std::vector<std::int16_t>& v) { int n = 0; for (std::size_t i = 2; i < v.size(); i += 2) n += v[i - 2] < 0 && v[i] >= 0; return n; };
        const auto loud = [](const std::vector<std::int16_t>& v) { for (const auto s : v) if (s) return true; return false; };
        std::vector<std::int16_t> out(4800 * 2); // 0.1 s
        sound.follow(200.0, 1.0, true);
        sound.pull(out.data(), 4800);
        expect(!loud(out), "a loaded ride without its sound yet is silent");
        sound.set_loaded(std::move(back));
        for (const auto [speed, hz] : {std::pair{1.0, 1000}, std::pair{0.5, 500}, std::pair{0.1, 100}, std::pair{2.0, 2000}}) {
            sound.follow(200.0 + speed, speed, true);
            sound.pull(out.data(), 4800);
            expect(std::abs(rises(out) * 10 - hz) <= 20, "at " + std::to_string(speed) + " x the 1000 Hz tone is heard at " + std::to_string(hz) + " Hz (got " + std::to_string(rises(out) * 10) + ")");
        }
        sound.follow(210.0, 0.0, true);
        sound.pull(out.data(), 4800);
        expect(!loud(out), "paused or scrubbing: silence");
        sound.follow(211.0, 1.0, true);
        sound.follow(211.0, 1.0, true);
        sound.pull(out.data(), 4800);
        expect(!loud(out), "playing but held where it is (a popup): silence");
        sound.follow(212.0, 1.0, false);
        sound.pull(out.data(), 4800);
        expect(!loud(out), "the game's own recording does not play the loaded ride's sound");
        // Render Video at 24, 30 and 60 frames a second, as recorded and at a quarter: the click is at its tick's time in the video, the tone steady
        sound.follow(std::nullopt, 0.0, true);
        for (const int fps : {24, 30, 60})
            for (const double speed : {1.0, 0.25}) {
                std::vector<std::int16_t> video;
                bool heard = true;
                double playhead = 440.0;
                for (std::uint64_t n = 0; playhead < 600.0; ++n, playhead += 60.0 * speed / fps) {
                    const auto f = static_cast<std::uint64_t>(fps);
                    std::vector<std::int16_t> part(static_cast<std::size_t>((n + 1) * 48000 / f - n * 48000 / f) * 2);
                    heard &= sound.between(playhead, playhead + 60.0 * speed / fps, 1.f, part.data(), part.size() / 2);
                    video.insert(video.end(), part.begin(), part.end());
                }
                std::size_t click = 0;
                while (click * 2 < video.size() && video[click * 2] < 9000) ++click;
                const double at = static_cast<double>(click) / 48000.0, want = (550.0 - 440.0) / 60.0 / speed;
                const std::string what = std::to_string(fps) + " fps, " + std::to_string(speed) + " x";
                expect(heard && std::abs(at - want) < 0.002, "exported at " + what + ": the click is at " + std::to_string(want) + " s (got " + std::to_string(at) + ")");
                video.resize(static_cast<std::size_t>(48000.0 * 0.9) * 2);
                expect(std::abs(rises(video) / 0.9 - 1000.0 * speed) < 6.0, "exported at " + what + ": a steady tone (" + std::to_string(rises(video) / 0.9) + " Hz)");
            }
        { // a ride recorded with the SFX slider at 20 % is exported as loud as one at 100 %; the same for Render Video's samples
            audio::ReplaySoundTrack quiet(48000u * 2u);
            const std::vector<std::int16_t> soft(48000u * 2u, 200);
            quiet.append(soft.data(), soft.size() / 2);
            for (std::uint64_t t = 0; t <= 60; ++t) quiet.mark_at(t, static_cast<double>(t) * 800.0, 0.2f);
            sound.set_loaded(std::move(quiet));
            sound.follow(std::nullopt, 0.0, true);
            std::int16_t at_full[2]{}, muted[2]{1, 1};
            expect(sound.between(20.0, 21.0, 1.f, at_full, 1) && std::abs(at_full[0] - 1000) <= 1, "20 % is exported at full volume (got " + std::to_string(at_full[0]) + " of 1000)");
            sound.between(20.0, 21.0, 0.f, muted, 1);
            expect(muted[0] == 0, "a slider at 0 exports silence");
            std::vector<std::int16_t> render{200, -200, 20000, -20000}, same = render;
            audio::full_volume(render, 0.2f);
            expect(render == std::vector<std::int16_t>{1000, -1000, 32767, -32768}, "a render's samples at full volume, never over the top");
            audio::full_volume(same, 1.f);
            audio::full_volume(same, 0.f);
            expect(same == std::vector<std::int16_t>{200, -200, 20000, -20000}, "a slider at 100 % or 0 changes nothing");
        }
        { // a file as loud as samples go that says it was made at a slider of 1 %: at the player's 5 % it plays at 5 %
            audio::ReplaySoundTrack loudest(48000u * 2u);
            const std::vector<std::int16_t> full(48000u * 2u, 32767);
            loudest.append(full.data(), full.size() / 2);
            for (std::uint64_t t = 0; t <= 60; ++t) loudest.mark_at(t, static_cast<double>(t) * 800.0, 0.01f);
            std::stringstream sent(std::ios::in | std::ios::out | std::ios::binary);
            loudest.save(sent);
            sound.set_loaded(audio::ReplaySoundTrack::load(sent));
            std::int16_t heard[2]{};
            expect(sound.between(20.0, 21.0, 0.05f, heard, 1) && std::abs(heard[0] - 1638) <= 1, "a file's sound is never above the player's own slider (got " + std::to_string(heard[0]) + " of 1638)");
        }
        { // recorded at full volume, then with the slider at 20 %: at full volume again the second half is as loud as the first
            audio::ReplaySoundTrack turned(48000u * 4u);
            std::vector<std::int16_t> halves(48000u * 4u, 20000);
            std::fill(halves.begin() + 48000 * 2, halves.end(), std::int16_t{4000});
            turned.append(halves.data(), halves.size() / 2);
            for (std::uint64_t t = 0; t <= 120; ++t) turned.mark_at(t, static_cast<double>(t) * 800.0, t < 60 ? 1.f : .2f);
            std::stringstream sent(std::ios::in | std::ios::out | std::ios::binary);
            turned.save(sent);
            sound.set_loaded(audio::ReplaySoundTrack::load(sent));
            std::int16_t first[2]{}, second[2]{};
            expect(sound.between(20.0, 21.0, 1.f, first, 1) && sound.between(100.0, 101.0, 1.f, second, 1) && first[0] == 20000 && std::abs(second[0] - 20000) <= 1,
                   "a quiet part of a file is brought up to it (got " + std::to_string(first[0]) + " and " + std::to_string(second[0]) + ")");
        }
        std::int16_t none[4]{1, 1, 1, 1};
        expect(!sound.between(5000.0, 5001.0, 1.f, none, 2) && none[0] == 0 && none[3] == 0, "outside the recording an export is silent, and says so");
        sound.set_loaded(std::nullopt);
        // a ride as a PC records it: the first 4 s run 2 % slow, every mark is up to 8 ms off (its frame's), a click each second. Exported at
        // 1 x, 0.25 x from tick 300 to 360, 1 x: every click is within 8 ms of its tick's place in the video, and the tone never jumps
        audio::ReplaySoundTrack rough(48000u * 20u);
        std::vector<std::int16_t> ride(48000u * 18u * 2u);
        const auto true_at = [](double t) { return t < 240.0 ? 4000.0 + t * 816.0 : 4000.0 + 240.0 * 816.0 + (t - 240.0) * 800.0; };
        for (std::size_t i = 0; i < ride.size(); ++i) ride[i] = static_cast<std::int16_t>(std::lround(3000.0 * std::sin(6.283185307179586 * 200.0 * static_cast<double>(i / 2) / 48000.0)));
        for (int second = 1; second < 14; ++second)
            for (int i = 0; i < 8; ++i) ride[static_cast<std::size_t>(true_at(second * 60.0) + i) * 2] = 20000;
        rough.append(ride.data(), ride.size() / 2);
        for (std::uint64_t t = 0; t < 900; ++t) rough.mark_at(t, true_at(static_cast<double>(t)) + static_cast<double>((t * 7919) % 769) - 384.0, 1.f);
        sound.set_loaded(std::move(rough));
        sound.follow(std::nullopt, 0.0, true);
        std::vector<std::int16_t> clip;
        std::vector<double> expected; // where each second's click belongs in the video (samples)
        double at_tick = 30.0;
        for (std::uint64_t n = 0; at_tick < 780.0; ++n) {
            const double next = at_tick + (at_tick >= 300.0 && at_tick < 360.0 ? 0.25 : 1.0);
            if (std::fmod(at_tick, 60.0) == 0.0) expected.push_back(static_cast<double>(n) * 800.0);
            std::vector<std::int16_t> lr1(1600);
            expect(sound.between(at_tick, next, 1.f, lr1.data(), 800), "tick " + std::to_string(at_tick) + " is exported");
            clip.insert(clip.end(), lr1.begin(), lr1.end());
            at_tick = next;
        }
        std::vector<double> clicks;
        int jumps = 0;
        for (std::size_t i = 1; i < clip.size() / 2; ++i) {
            if (clip[i * 2] > 9000 && (clicks.empty() || static_cast<double>(i) - clicks.back() > 4000.0)) clicks.push_back(static_cast<double>(i));
            jumps += std::abs(clip[i * 2 + 1] - clip[i * 2 - 1]) > 120; // (the right side has the tone alone: 79 a sample at most)
        }
        expect(clicks.size() == expected.size(), "every click is in the video (" + std::to_string(clicks.size()) + " of " + std::to_string(expected.size()) + ")");
        for (std::size_t i = 0; i < clicks.size() && i < expected.size(); ++i)
            expect(std::abs(clicks[i] - expected[i]) < 384.0 * (expected[i] >= 270.0 * 800.0 && expected[i] < 510.0 * 800.0 ? 4.0 : 1.0),
                   "click " + std::to_string(i) + " is at its picture (" + std::to_string((clicks[i] - expected[i]) / 48.0) + " ms off)");
        expect(jumps == 0, "no jump in the tone, at the speed changes neither (" + std::to_string(jumps) + ")");
        // the editor's own stream after a stall of 60 ms (under what is put right at once): in step again within seconds, no jump
        audio::ReplaySoundTrack counted(48000u * 20u);
        std::vector<std::int16_t> places(48000u * 19u * 2u);
        for (std::size_t i = 0; i < places.size(); ++i) places[i] = static_cast<std::int16_t>(i / 2 / 32); // (its place / 32)
        counted.append(places.data(), places.size() / 2);
        for (std::uint64_t t = 0; t < 1100; ++t) counted.mark_at(t, static_cast<double>(t) * 800.0, 1.f);
        sound.set_loaded(std::move(counted));
        std::vector<std::int16_t> block(1600);
        double off = 0.0, most = 0.0;
        int leaps = 0;
        std::int16_t last_place = 0;
        for (int f = 0; f < 900; ++f) {
            sound.follow(100.0 + f, 1.0, true);
            if (f >= 60 && f < 64) continue; // the stall: four frames nothing is pulled
            sound.pull(block.data(), 800);
            off = (static_cast<double>(block[0]) * 32.0 - (100.0 + f) * 800.0 - static_cast<double>(audio::ReplaySound::kOutAhead)) / 48.0;
            if (f >= 64) { most = (std::max)(most, std::abs(off)); leaps += std::abs(block[0] - last_place) > 30; }
            last_place = block[0];
        }
        expect(most > 40.0 && std::abs(off) < 5.0 && leaps == 0, "a stall's " + std::to_string(most) + " ms go away without a jump (" + std::to_string(off) + " ms left, " + std::to_string(leaps) + " jumps)");
        sound.set_loaded(std::nullopt);
    }
    if (failures == 0) std::printf("replay_sound_tests: all passed\n");
    return failures == 0 ? 0 : 1;
}
