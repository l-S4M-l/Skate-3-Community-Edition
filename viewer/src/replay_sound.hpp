#pragma once
// ==== replay sound ==== (Community Edition, user 2026-12-20: "replays dont play audio") The Replay Editor plays the game's own sound
// at its playhead. TU3 records the audio presentation with the frames; here the sound is rendered from the live game state (the
// audio engine's voices, the AEMS / contact / grain streams), so what is rendered while the game records goes into a ring on the
// RECORDING's clock (48 kHz frames that pass only while replay frames are captured: a pause or the editor costs no ring), and each
// captured frame's history tick is marked on that clock. In the editor, while the playhead runs at 1x forward over this game's own
// recording, a stream of its own plays the ring from the playhead's place (at the recorded ticks' own pace: Online Speed runs 61.5 a
// second, the editor plays 60; at the volume the SFX slider has now); the held game's world voices are gated off meanwhile
// (main.cpp set_world_open). Music and the world ambience are not recorded (the engine's host sources): they play on live.
// HOST: no sound at other speeds or in reverse, nor for a loaded demo / replay (their files keep no sound; Render Video re-runs
// them with it).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace skate3::viewer::audio {

// The recording: stereo PCM16 on the recording clock and the history ticks marked on it. Times (seconds, any steady origin) are
// passed in, for the tests; not thread-safe (ReplaySound locks).
class ReplaySoundTrack {
public:
    static constexpr double kRate = 48000.0;
    static constexpr double kGap = 0.25; // no frame captured for longer: the game is held, the clock stops
    // shortcut: 5 min 10 s of stereo PCM16 (~60 MB once the game records) whatever the footage's length (2 min unless an F9 clip
    // runs); size it from the recorder's capacity if the memory matters.
    static constexpr std::size_t kSpan = 48000u * 310u;
    explicit ReplaySoundTrack(std::size_t span = kSpan) : span_(span) {}

    // A captured replay frame of history tick `tick` at `now`, with the SFX slider at `sfx`.
    void mark(std::uint64_t tick, double now, float sfx = 1.f) {
        if (!marks_.empty() && tick < marks_.back().tick) clear(); // the history began again (a new scene)
        if (last_mark_ && now - *last_mark_ >= kGap) { // back from a hold: one frame on; what the menu sounded like meanwhile goes, every stream starts again here
            clock_ += kRate / 60.0;
            hi_ = (std::min)(hi_, static_cast<std::int64_t>(std::llround(clock_)));
            streams_.clear();
        } else if (last_mark_) clock_ += (now - *last_mark_) * kRate;
        last_mark_ = now;
        if (marks_.empty() || tick > marks_.back().tick) marks_.push_back({tick, clock_, sfx});
        while (marks_.size() > 2 && marks_[1].at < clock_ - static_cast<double>(span_)) marks_.pop_front();
    }
    // A continuous stream's block as its producer writes it, rendered from the game state of `now`. The blocks go in back to back, as
    // they are heard (a producer writes some ms early or late: placed by its time, each block's edge would click). Every kSettle blocks
    // the stream moves to where it belongs if it is off on average: a queue filled at once as it starts, the device's clock against ours.
    void feed(const void* stream, const std::int16_t* pcm, std::size_t frames, int channels, double now) {
        if (!last_mark_ || now - *last_mark_ >= kGap || channels < 1) return; // not recording
        const double at = clock_ + (std::max)(0.0, now - *last_mark_) * kRate;
        auto& s = streams_[stream];
        if (!s.started || std::abs(static_cast<double>(s.next) - at) > 0.3 * kRate) s = {static_cast<std::int64_t>(std::llround(at)), 0.0, 0, true};
        s.off += static_cast<double>(s.next) - at;
        if (++s.blocks == kSettle) {
            if (const double off = s.off / kSettle; std::abs(off) > 0.01 * kRate) s.next -= static_cast<std::int64_t>(std::llround(off));
            s.off = 0.0;
            s.blocks = 0;
        }
        write(s.next, pcm, frames, channels);
        s.next += static_cast<std::int64_t>(frames);
    }
    // The clock at a (fractional) history tick, between the marks; none outside them.
    std::optional<double> clock_at(double tick) const {
        if (marks_.empty() || tick < static_cast<double>(marks_.front().tick) || tick > static_cast<double>(marks_.back().tick)) return std::nullopt;
        const auto hi = std::lower_bound(marks_.begin(), marks_.end(), tick, [](const Mark& m, double t) { return static_cast<double>(m.tick) < t; });
        if (hi == marks_.begin()) return hi->at;
        const auto lo = hi - 1;
        const double f = (tick - static_cast<double>(lo->tick)) / static_cast<double>(hi->tick - lo->tick);
        return lo->at + (hi->at - lo->at) * f;
    }
    // How long the ticks around `tick` took, over the 1/60 s each is played at (0.976 with Online Speed on), and the SFX slider then:
    // the marks of the two seconds either side, up to time nobody recorded.
    struct Around { double pace = 1.0; float sfx = 1.f; };
    Around around(double tick) const {
        if (marks_.empty()) return {};
        const auto here = (std::min)(std::lower_bound(marks_.begin(), marks_.end(), tick, [](const Mark& m, double t) { return static_cast<double>(m.tick) < t; }), marks_.end() - 1);
        const auto joined = [](const Mark& a, const Mark& b) { return b.tick - a.tick <= 8; }; // (a frame's ticks at most)
        auto a = here, b = here;
        for (int n = 0; n < 120 && a != marks_.begin() && joined(*(a - 1), *a); ++n) --a;
        for (int n = 0; n < 120 && b + 1 != marks_.end() && joined(*b, *(b + 1)); ++n) ++b;
        const double ticks = static_cast<double>(b->tick - a->tick);
        return {ticks >= 60.0 ? (b->at - a->at) * 60.0 / (kRate * ticks) : 1.0, here->sfx};
    }
    // `frames` stereo frames into `lr` from clock position `from` on, `step` clock frames apart (between two of them, blended), times
    // `gain`; silence where the ring holds nothing.
    void read(double from, double step, float gain, std::int16_t* lr, std::size_t frames) const {
        const std::int64_t span = static_cast<std::int64_t>(span_), low = (std::max)(hi_ - span, std::int64_t{0});
        const auto at = [&](std::int64_t p, std::size_t side) { return ring_.empty() || p < low || p >= hi_ ? 0.f : static_cast<float>(ring_[static_cast<std::size_t>(p % span) * 2 + side]); };
        for (std::size_t i = 0; i < frames; ++i) {
            const double place = from + static_cast<double>(i) * step;
            const auto p = static_cast<std::int64_t>(std::floor(place));
            const float f = static_cast<float>(place - static_cast<double>(p));
            for (std::size_t side = 0; side < 2; ++side) lr[i * 2 + side] = add(0, (at(p, side) * (1.f - f) + at(p + 1, side) * f) * gain);
        }
    }
    void clear() { marks_.clear(); streams_.clear(); last_mark_.reset(); clock_ = 0; hi_ = 0; std::fill(ring_.begin(), ring_.end(), std::int16_t{0}); }

private:
    static constexpr int kSettle = 64; // blocks (0.34 s of 256 frames)
    struct Mark { std::uint64_t tick; double at; float sfx; };
    struct Stream { std::int64_t next{}; double off{}; int blocks{}; bool started{}; }; // next: where its next block goes; off: how far from its time, summed
    std::size_t span_;
    std::vector<std::int16_t> ring_; // stereo frames, clock frame p at p % span_
    std::int64_t hi_{};              // the clock frame after the last one written
    std::deque<Mark> marks_;
    std::unordered_map<const void*, Stream> streams_;
    std::optional<double> last_mark_;
    double clock_{};

    static std::int16_t add(std::int16_t a, float b) { return static_cast<std::int16_t>(std::clamp(static_cast<float>(a) + b, -32768.f, 32767.f)); }
    void write(std::int64_t place, const std::int16_t* pcm, std::size_t frames, int channels) {
        if (ring_.empty()) ring_.assign(span_ * 2, 0);
        const std::int64_t span = static_cast<std::int64_t>(span_), end = place + static_cast<std::int64_t>(frames);
        for (std::int64_t q = (std::max)(hi_, end - span); q < end; ++q) { const auto r = static_cast<std::size_t>(q % span) * 2; ring_[r] = ring_[r + 1] = 0; }
        hi_ = (std::max)(hi_, end);
        for (std::int64_t p = (std::max)({place, hi_ - span, std::int64_t{0}}); p < end; ++p) {
            const std::int16_t* f = pcm + static_cast<std::size_t>(p - place) * static_cast<std::size_t>(channels);
            float l = f[0], r = channels > 1 ? f[1] : f[0];
            if (channels >= 6) { l += 0.707f * (f[2] + f[4]); r += 0.707f * (f[2] + f[5]); } // FL FR FC LFE BL BR, as AudioCapture folds
            const auto at = static_cast<std::size_t>(p % span) * 2;
            ring_[at] = add(ring_[at], l);
            ring_[at + 1] = add(ring_[at + 1], r);
        }
    }
};

// The process's recording; the main loop's ReplaySoundOutput (replay_sound_output.hpp) plays it.
class ReplaySound {
public:
    static ReplaySound& get() { static ReplaySound* s = new ReplaySound(); return *s; } // never destroyed (producers outlive statics)
    static constexpr std::size_t kOutAhead = 2048; // the output's queue (4 x 512 frames): what it pulls now is heard that much later

    // Producer threads (AudioCapture::stream): every continuous stream's block.
    void feed(const void* stream, const std::int16_t* pcm, std::size_t frames, int channels, std::string_view label) {
        if (label == "music" || label == "world_ambience" || label == "rwac_master") return; // (the engine feeds its voices alone: "rwac_voices")
        std::lock_guard lock(mutex_);
        track_.feed(stream, pcm, frames, channels, seconds());
    }
    // The main loop: a captured replay frame, its history tick and the SFX slider (0 .. 1) as it was then.
    void mark(std::uint64_t tick, float sfx) { std::lock_guard lock(mutex_); track_.mark(tick, seconds(), sfx); }
    // The main loop, every frame: the editor's playhead (history tick) while it shows this game's own recording, else none; the SFX
    // slider now. True while the output should be there (the editor is up on the game's own recording).
    bool follow(std::optional<double> tick, float sfx = 1.f) {
        const double now = seconds();
        std::lock_guard lock(mutex_);
        bool play = false;
        if (tick) {
            if (!rate_from_ || now - rate_from_->second > 0.5) { rate_from_ = {*tick, now}; rate_.reset(); }
            else if (now - rate_from_->second >= 0.05) { rate_ = (*tick - rate_from_->first) / ((now - rate_from_->second) * 60.0); rate_from_ = {*tick, now}; }
            const auto at = track_.clock_at(*tick);
            const auto around = track_.around(*tick);
            play = at && rate_ && *rate_ > 0.8 && *rate_ < 1.25 && around.pace > 0.8 && around.pace < 1.25; // 1x forward only
            if (play) {
                pace_ = around.pace;
                gain_ = around.sfx > 0.f ? (std::min)(sfx / around.sfx, 8.f) : 1.f; // (recorded at that slider: its samples have it in them)
                const double want = *at + static_cast<double>(kOutAhead) * pace_;
                if (!playing_ || std::abs(read_ - want) > 0.08 * ReplaySoundTrack::kRate) read_ = want;
            }
        } else { rate_from_.reset(); rate_.reset(); }
        playing_ = play;
        return tick.has_value();
    }
    // The output thread: its next `frames` stereo frames (silence unless the playhead plays).
    void pull(std::int16_t* lr, std::size_t frames) {
        std::lock_guard lock(mutex_);
        if (!playing_) { std::fill(lr, lr + frames * 2, std::int16_t{0}); return; }
        track_.read(read_, pace_, gain_, lr, frames);
        read_ += static_cast<double>(frames) * pace_;
    }

private:
    std::mutex mutex_;
    ReplaySoundTrack track_;
    std::chrono::steady_clock::time_point t0_{std::chrono::steady_clock::now()};
    std::optional<std::pair<double, double>> rate_from_; // (tick, seconds) the playhead's speed is measured from
    std::optional<double> rate_;
    double read_{}, pace_{1.0};
    float gain_{1.f};
    bool playing_{};

    double seconds() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count(); }
};

} // namespace skate3::viewer::audio
