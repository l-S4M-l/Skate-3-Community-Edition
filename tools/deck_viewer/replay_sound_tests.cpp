// ==== replay sound ==== viewer/src/replay_sound.hpp's recording (ReplaySoundTrack), on made-up times: a producer that keeps eight
// 256-frame buffers queued (as the game's streams), the game's frames marked at 60 Hz. Checked: the sound at a tick's place is the
// block rendered at that tick's time (within 15 ms, once the queue has settled); the blocks go in back to back however unevenly they
// are written; a hold stops the clock and drops what is written meanwhile, and the sound after any number of them is in its place; a
// new scene's history starts it afresh; outside the recording reads silence; the pace and the slider a tick was recorded at.
#include "../../viewer/src/replay_sound.hpp"

#include <cstdio>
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
    if (failures == 0) std::printf("replay_sound_tests: all passed\n");
    return failures == 0 ? 0 : 1;
}
