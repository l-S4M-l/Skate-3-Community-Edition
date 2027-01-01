#pragma once
// ==== 1% Low, GPU Usage, CPU Usage, Ping, Packet Loss ==== the words beside the FPS counter: the frame rate of the slowest hundredth of the
// last ten seconds' frames (an average hides a stutter), how much of the time the game keeps the graphics card busy, the PC's processor use and, while online, the ping to the server and the share of its data that got lost on the way here.
#include "skate3/assets/pause_submenus.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

struct PerfReadout {
    using Show = skate3::assets::OptionsScreen;
    struct Totals { // since the PC / the connection started
        std::uint64_t cpu_idle = 0, cpu_all = 0;
        double ping_ms = -1.0; // below 0: not online, or no answer yet
        std::uint64_t sent = 0, received = 0; // datagrams: the server's, and those of them that came
    };
    static constexpr double refresh_seconds = 0.5, loss_seconds = 5.0, low_seconds = 10.0;
    static constexpr std::uint64_t loss_datagrams = 50; // (alone in a game the server says little: a longer look, not a wild number)

    // Every drawn frame: its graphics card time (0: unknown) and what is switched on (Show::Readout). `read` gives the Totals, asked once a refresh.
    template <class Read> const std::string& frame(double now, double gpu_ms, std::uint8_t shown, Read&& read) {
        gpu_sum_ += gpu_ms;
        if (const double took = now - last_frame_; took > 0.0 && took < 1.0) frames_.push_back({now, took}); // (longer: the line was away, in a loading screen)
        last_frame_ = now;
        while (!frames_.empty() && frames_.front().first < now - low_seconds) frames_.pop_front();
        const double elapsed = now - refreshed_;
        if (elapsed < refresh_seconds) return text_;
        const bool resumed = elapsed > loss_seconds; // (switched on, or hidden for a while: the old totals are no start)
        refreshed_ = now;
        const Totals t = read();
        text_.clear();
        const auto add = [&](std::uint8_t what, const char* format, double value) {
            if (!(shown & what)) return;
            char b[48];
            std::snprintf(b, sizeof b, format, value);
            text_ += (text_.empty() ? "" : "   ") + std::string(b);
        };
        if (!frames_.empty() && now - frames_.front().first >= low_seconds / 2.0) {
            std::vector<double> took;
            for (const auto& f : frames_) took.push_back(f.second);
            const auto slowest = took.begin() + static_cast<std::ptrdiff_t>(std::max<std::size_t>(1, took.size() / 100));
            std::partial_sort(took.begin(), slowest, took.end(), std::greater<>());
            double sum = 0.0;
            for (auto f = took.begin(); f != slowest; ++f) sum += *f;
            add(Show::show_low_fps, "1%% Low %.0f", static_cast<double>(slowest - took.begin()) / sum);
        }
        if (!resumed && gpu_sum_ > 0.0) add(Show::show_gpu, "GPU %.0f%%", std::fmin(100.0, gpu_sum_ / (elapsed * 10.0)));
        gpu_sum_ = 0.0;
        if (!resumed && t.cpu_all > last_.cpu_all)
            add(Show::show_cpu, "CPU %.0f%%", std::fmax(0.0, 100.0 - 100.0 * static_cast<double>(t.cpu_idle - last_.cpu_idle) / static_cast<double>(t.cpu_all - last_.cpu_all)));
        last_ = t;
        if (t.ping_ms < 0.0) { loss_percent_ = -1.0, loss_from_ = {}; return text_; }
        add(Show::show_ping, "Ping %.0f ms", t.ping_ms);
        if (resumed || !loss_from_.sent || t.sent < loss_from_.sent) loss_from_ = t, loss_since_ = now, loss_percent_ = -1.0; // (a new connection counts from 0)
        else if (now - loss_since_ >= loss_seconds && t.sent - loss_from_.sent >= loss_datagrams) {
            // (late ones of the look before count in this one: not below 0)
            loss_percent_ = std::fmax(0.0, 100.0 - 100.0 * static_cast<double>(t.received - loss_from_.received) / static_cast<double>(t.sent - loss_from_.sent));
            loss_from_ = t, loss_since_ = now;
        }
        if (loss_percent_ >= 0.0) add(Show::show_packet_loss, "Packet Loss %.0f%%", loss_percent_);
        return text_;
    }

private:
    Totals last_, loss_from_;
    std::deque<std::pair<double, double>> frames_; // when, how long
    double refreshed_ = -1e9, last_frame_ = -1e9, loss_since_ = 0.0, gpu_sum_ = 0.0, loss_percent_ = -1.0;
    std::string text_;
};
