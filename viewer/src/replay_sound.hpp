#pragma once
// ==== replay sound ==== (Community Edition, user 2026-12-20: "replays dont play audio") The Replay Editor plays the game's own sound
// at its playhead. TU3 records the audio presentation with the frames; here the sound is rendered from the live game state (the
// audio engine's voices, the AEMS / contact / grain streams), so what is rendered while the game records goes into a ring on the
// RECORDING's clock (48 kHz frames that pass only while replay frames are captured: a pause or the editor costs no ring), and each
// captured frame's history tick is marked on that clock. In the editor, while it plays, a stream of its own plays the ring from the
// playhead's place (at the recorded ticks' own pace: Online Speed runs 61.5 a second, the editor plays 60; times the editor's speed,
// so slow motion is slower and deeper; at the volume the SFX slider has now); the held game's world voices are gated off meanwhile
// (main.cpp set_world_open). Music and the world ambience are not recorded (the engine's host sources): they play on live.
// A saved replay and a demo file (2026-12-24) carry their ride's sound (cut / save / load); an older one holds none, so a headless
// copy re-runs the ride (as Render Video does) and hands over what it sounded like (--render-sound). The editor plays that one instead.
// Quick Export takes its sound track from the same places (between). HOST: scrubbing and reverse are silent.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <istream>
#include <mutex>
#include <optional>
#include <ostream>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace skate3::viewer::audio {

// One side of a sound at 4 bits a sample (IMA ADPCM, as the game's own sound files are close to): a demo file's, 2 MB a minute packed where the
// PCM16 takes 6. Its error is some 30 dB under the sound.
struct Adpcm {
    int value = 0, index = 0;
    static constexpr std::int16_t kStep[89] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
        253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
        3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static constexpr int kIndex[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    std::int16_t decode(unsigned code) {
        const int step = kStep[index], d = (step >> 3) + (code & 4 ? step : 0) + (code & 2 ? step >> 1 : 0) + (code & 1 ? step >> 2 : 0);
        value = std::clamp(code & 8 ? value - d : value + d, -32768, 32767);
        index = std::clamp(index + kIndex[code & 7], 0, 88);
        return static_cast<std::int16_t>(value);
    }
    unsigned encode(int sample) {
        const int off = sample - value;
        const unsigned code = static_cast<unsigned>((std::min)(std::abs(off) * 4 / kStep[index], 7)) | (off < 0 ? 8u : 0u);
        decode(code);
        return code;
    }
};

// A video's sound as it would be with the slider that made it (0 .. 1) at 100 %: at the player's own 20 % a video came out at -40 LUFS,
// all but silent (user 2026-12-25: "WHY DONT REPLAYS SAVE SOUND"). A slider at 0 stays silent.
inline void full_volume(std::vector<std::int16_t>& pcm, float slider) {
    if (slider > 0.f && slider < 1.f) for (auto& v : pcm) v = static_cast<std::int16_t>(std::lround(std::clamp(static_cast<float>(v) / slider, -32768.f, 32767.f)));
}

// The recording: stereo PCM16 on the recording clock and the history ticks marked on it. Times (seconds, any steady origin) are
// passed in, for the tests; not thread-safe (ReplaySound locks).
class ReplaySoundTrack {
public:
    static constexpr double kRate = 48000.0;
    static constexpr double kGap = 0.25; // no frame captured for longer: the game is held, the clock stops
    // shortcut: 5 min 10 s of stereo PCM16 (~60 MB once the game records) whatever the footage's length (2 min unless an F9 clip
    // runs); size it from the recorder's capacity if the memory matters.
    static constexpr std::size_t kSpan = 48000u * 310u;
    static constexpr std::uint64_t kMaxFrames = 48000ull * 3600; // the longest a file may hold (an hour, 691 MB)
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
    // The next stretch of a sound that is made on a clock of its own (a render's: exact, no producer's queue), and tick `tick` at its
    // end so far.
    void append(const std::int16_t* lr, std::size_t frames) { write(hi_, lr, frames, 2); }
    void mark_at(std::uint64_t tick, double at, float sfx) { if (marks_.empty() || tick > marks_.back().tick) marks_.push_back({tick, at, sfx}); }
    // The part of the recording from history tick `from` to `to` as one of its own; none where there is no sound (all of it silent, at an
    // SFX slider of 0, included). Copied straight out of the ring: a demo is saved while the game plays, and the producers wait for it.
    std::optional<ReplaySoundTrack> cut(std::uint64_t from, std::uint64_t to) const {
        const auto a = std::lower_bound(marks_.begin(), marks_.end(), from, [](const Mark& m, std::uint64_t t) { return m.tick < t; });
        const auto b = std::upper_bound(marks_.begin(), marks_.end(), to, [](std::uint64_t t, const Mark& m) { return t < m.tick; });
        if (ring_.empty() || b - a < 2) return std::nullopt;
        const double start = std::floor(a->at);
        const std::int64_t span = static_cast<std::int64_t>(span_), first = static_cast<std::int64_t>(start);
        ReplaySoundTrack out(static_cast<std::size_t>((b - 1)->at - start + kRate / 60.0));
        out.hi_ = static_cast<std::int64_t>(out.span_);
        out.ring_.resize(out.span_ * 2);
        for (std::int64_t p = (std::max)({first, hi_ - span, std::int64_t{0}}), end = (std::min)(first + out.hi_, hi_); p < end;) {
            const std::int64_t n = (std::min)(end - p, span - p % span);
            std::copy_n(ring_.begin() + p % span * 2, n * 2, out.ring_.begin() + (p - first) * 2);
            p += n;
        }
        if (std::all_of(out.ring_.begin(), out.ring_.end(), [](std::int16_t v) { return v == 0; })) return std::nullopt;
        for (auto m = a; m != b; ++m) out.marks_.push_back({m->tick, m->at - start, m->sfx});
        return out;
    }
    // A whole recording to and from a file, its samples as they are or `four_bit` (Adpcm). What is read may be a stranger's: everything in it is checked.
    void save(std::ostream& out, bool four_bit = false) const {
        const auto put = [&](const auto& v) { out.write(reinterpret_cast<const char*>(&v), sizeof v); };
        const std::uint64_t marks = marks_.size() | (four_bit ? kFourBit : 0), frames = static_cast<std::uint64_t>(hi_);
        put(marks);
        put(frames);
        for (const auto& m : marks_) { put(m.tick); put(m.at); put(m.sfx); }
        if (frames > span_) out.setstate(std::ios::failbit); // (its start is gone)
        else if (four_bit) {
            std::vector<std::uint8_t> codes(static_cast<std::size_t>(frames)); // a frame each: the left side's code, the right one's above it
            Adpcm left, right;
            for (std::size_t i = 0; i < codes.size(); ++i) codes[i] = static_cast<std::uint8_t>(left.encode(ring_[i * 2]) | right.encode(ring_[i * 2 + 1]) << 4);
            out.write(reinterpret_cast<const char*>(codes.data()), static_cast<std::streamsize>(codes.size()));
        } else out.write(reinterpret_cast<const char*>(ring_.data()), static_cast<std::streamsize>(frames * 4));
    }
    static std::optional<ReplaySoundTrack> load(std::istream& in) {
        std::uint64_t marks = 0, frames = 0;
        const auto get = [&](auto& v) { return static_cast<bool>(in.read(reinterpret_cast<char*>(&v), sizeof v)); };
        if (!get(marks) || !get(frames)) return std::nullopt;
        const bool four_bit = (marks & kFourBit) != 0;
        marks &= ~kFourBit;
        if (marks < 2 || frames == 0 || marks > 10'000'000 || frames > kMaxFrames) return std::nullopt;
        ReplaySoundTrack t(static_cast<std::size_t>(frames));
        for (std::uint64_t i = 0; i < marks; ++i) {
            Mark m{};
            if (!get(m.tick) || !get(m.at) || !get(m.sfx) || !(m.at >= (i ? t.marks_.back().at : 0.0) && m.at <= static_cast<double>(frames) + kRate) ||
                (i && m.tick <= t.marks_.back().tick) || !(m.sfx >= 0.f && m.sfx <= 1.f)) return std::nullopt;
            t.marks_.push_back(m);
        }
        t.ring_.resize(static_cast<std::size_t>(frames) * 2);
        std::vector<std::uint8_t> codes(four_bit ? static_cast<std::size_t>(frames) : 0);
        if (!in.read(four_bit ? reinterpret_cast<char*>(codes.data()) : reinterpret_cast<char*>(t.ring_.data()), static_cast<std::streamsize>(frames * (four_bit ? 1 : 4))))
            return std::nullopt;
        Adpcm left, right;
        for (std::size_t i = 0; i < codes.size(); ++i) { t.ring_[i * 2] = left.decode(codes[i] & 15u); t.ring_[i * 2 + 1] = right.decode(codes[i] >> 4u); }
        t.hi_ = static_cast<std::int64_t>(frames);
        return t;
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
    // The same without the marks' jitter (each sits on the frame that drew its tick): a line through the marks of the second either side,
    // the near ones counting most, so it moves on evenly from tick to tick. `per_tick`: clock frames a tick there.
    struct Smooth { double at, per_tick; };
    std::optional<Smooth> smooth_at(double tick) const {
        const auto at = clock_at(tick);
        if (!at) return std::nullopt;
        const auto joined = [](const Mark& a, const Mark& b) { return b.tick - a.tick <= 8; }; // (a frame's ticks at most)
        double n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        const auto add_mark = [&](const Mark& m) {
            const double x = static_cast<double>(m.tick) - tick, y = m.at - *at, w = 1.0 - std::abs(x) / 60.0;
            if (w <= 0.0) return false;
            n += w; sx += w * x; sy += w * y; sxx += w * x * x; sxy += w * x * y;
            return true;
        };
        const auto here = std::lower_bound(marks_.begin(), marks_.end(), tick, [](const Mark& m, double t) { return static_cast<double>(m.tick) < t; });
        for (auto m = here; m != marks_.end() && add_mark(*m) && m + 1 != marks_.end() && joined(*m, *(m + 1)); ++m) {}
        if (here != marks_.begin() && joined(*(here - 1), *here))
            for (auto m = here - 1; add_mark(*m) && m != marks_.begin() && joined(*(m - 1), *m); --m) {}
        const double d = n * sxx - sx * sx;
        if (d < 1.0) return Smooth{*at, kRate / 60.0};
        const double slope = (n * sxy - sx * sy) / d;
        return Smooth{*at + (sy - slope * sx) / n, slope};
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
    // `gain`, no louder than `most`; silence where the ring holds nothing. Faster than it was recorded (a step of 1.5 and more): the frames
    // stepped over are averaged in, not dropped (they would come back as false tones).
    void read(double from, double step, float gain, std::int16_t* lr, std::size_t frames, float most = 32768.f) const {
        const std::int64_t span = static_cast<std::int64_t>(span_), low = (std::max)(hi_ - span, std::int64_t{0});
        const auto at = [&](std::int64_t p, std::size_t side) { return ring_.empty() || p < low || p >= hi_ ? 0.f : static_cast<float>(ring_[static_cast<std::size_t>(p % span) * 2 + side]); };
        const int taps = std::clamp(static_cast<int>(std::lround(step)), 1, 8);
        for (std::size_t i = 0; i < frames; ++i) {
            float sum[2]{};
            for (int tap = 0; tap < taps; ++tap) {
                const double place = from + (static_cast<double>(i) + static_cast<double>(tap) / taps) * step;
                const auto p = static_cast<std::int64_t>(std::floor(place));
                const float f = static_cast<float>(place - static_cast<double>(p));
                for (std::size_t side = 0; side < 2; ++side) sum[side] += at(p, side) * (1.f - f) + at(p + 1, side) * f;
            }
            for (std::size_t side = 0; side < 2; ++side) lr[i * 2 + side] = add(0, std::clamp(sum[side] / static_cast<float>(taps) * gain, -most, most));
        }
    }
    void clear() { marks_.clear(); streams_.clear(); last_mark_.reset(); clock_ = 0; hi_ = 0; std::fill(ring_.begin(), ring_.end(), std::int16_t{0}); }

private:
    static constexpr int kSettle = 64; // blocks (0.34 s of 256 frames)
    static constexpr std::uint64_t kFourBit = 1ull << 63; // in a file's number of marks: its samples are Adpcm codes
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
    // A loaded demo's / replay's own sound (its re-run's), none until it is there and once the editor is on this game's recording again.
    void set_loaded(std::optional<ReplaySoundTrack> track) { std::lock_guard lock(mutex_); loaded_ = std::move(track); playing_ = false; }
    // The shown ride's sound to save with it (`loaded`: a loaded file's, as follow).
    std::optional<ReplaySoundTrack> cut(std::uint64_t from, std::uint64_t to, bool loaded) const {
        std::lock_guard lock(mutex_);
        return loaded ? loaded_ ? loaded_->cut(from, to) : std::nullopt : track_.cut(from, to);
    }
    // The main loop, every frame: the editor's playhead (history tick), else none; the speed it plays at (1 = as recorded; 0: it does not
    // play); whether it shows a loaded file; the SFX slider now. True while the output should be there (the editor is up).
    bool follow(std::optional<double> tick, double speed = 0.0, bool loaded = false, float sfx = 1.f) {
        std::lock_guard lock(mutex_);
        show_loaded_ = loaded;
        const bool moves = tick && last_tick_ != tick; // (playing under a popup: the playhead stands)
        last_tick_ = tick;
        const auto from = moves && speed > 0.0 ? place(*tick, speed, sfx) : std::nullopt;
        if (from) {
            gain_ = from->gain;
            most_ = from->most;
            const double want = from->at + static_cast<double>(kOutAhead) * from->step;
            if (!playing_ || std::abs(read_ - want) > kLoose * (std::max)(from->step, .5)) { read_ = want; late_ = 0.0; }
            // a smaller error (the sound device's clock, a stall) goes within seconds, by a speed at most 2 % off; the frames' jitter is averaged out
            late_ += (want - read_ - late_) * .05;
            step_ = from->step * (1.0 + std::clamp(late_ / (ReplaySoundTrack::kRate * from->step), -.02, .02));
        }
        playing_ = from.has_value();
        return tick.has_value();
    }
    // The output thread: its next `frames` stereo frames (silence unless the editor plays).
    void pull(std::int16_t* lr, std::size_t frames) {
        std::lock_guard lock(mutex_);
        if (!playing_) { std::fill(lr, lr + frames * 2, std::int16_t{0}); return; }
        shown().read(read_, step_, gain_, lr, frames, most_);
        read_ += static_cast<double>(frames) * step_;
    }
    // Quick Export: the sound of a video frame that runs from tick `from` to `to`, as `frames` samples: from the one's place to the other's,
    // so the next frame goes straight on and nothing drifts. False (silence) where nothing is recorded.
    bool between(double from, double to, float sfx, std::int16_t* lr, std::size_t frames) const {
        std::lock_guard lock(mutex_);
        const auto a = to > from && frames ? place(from, 1.0, sfx) : std::nullopt, b = a ? place(to, 1.0, sfx) : std::nullopt;
        if (!b || b->at <= a->at) { std::fill(lr, lr + frames * 2, std::int16_t{0}); return false; }
        shown().read(a->at, (b->at - a->at) / static_cast<double>(frames), a->gain, lr, frames, a->most);
        return true;
    }

private:
    mutable std::mutex mutex_;
    ReplaySoundTrack track_;                 // this game's own recording
    std::optional<ReplaySoundTrack> loaded_; // a loaded file's
    bool show_loaded_{};
    std::chrono::steady_clock::time_point t0_{std::chrono::steady_clock::now()};
    static constexpr double kLoose = 0.08 * ReplaySoundTrack::kRate; // how far (in heard frames) the sound may be off its place before it is put there
    std::optional<double> last_tick_;
    double read_{}, step_{1.0}, late_{}; // late_: how far read_ is behind its place, averaged
    float gain_{1.f}, most_{32768.f};
    bool playing_{};

    const ReplaySoundTrack& shown() const { return show_loaded_ && loaded_ ? *loaded_ : track_; }
    // Where the shown recording's sound of a tick is, how far a heard frame steps through it at `speed` and the gain (recorded at the
    // slider of then: its samples have it in them). None where there is no sound, or it was not recorded at the game's pace. A file's sound
    // is never louder than the slider's own level, whatever slider it says it was made at (recorded rides: 0.69 of theirs at most).
    struct Place { double at, step; float gain, most; };
    std::optional<Place> place(double tick, double speed, float sfx) const {
        if (show_loaded_ && !loaded_) return std::nullopt;
        const auto here = shown().smooth_at(tick);
        const auto around = shown().around(tick);
        if (!here || !(speed > 0.0) || around.pace <= 0.8 || around.pace >= 1.25) return std::nullopt;
        return Place{here->at, here->per_tick * 60.0 / ReplaySoundTrack::kRate * speed, around.sfx > 0.f ? (std::min)(sfx / around.sfx, 8.f) : 1.f, show_loaded_ ? sfx * 32768.f : 32768.f};
    }
    double seconds() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count(); }
};

} // namespace skate3::viewer::audio
