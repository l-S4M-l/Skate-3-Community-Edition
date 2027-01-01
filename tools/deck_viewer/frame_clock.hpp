#pragma once
// The length of a frame in seconds.
#include <chrono>
#include <cmath>
#include <cstdint>

namespace skate3::viewer {

// KUSER_SHARED_DATA InterruptTime (100 ns units, in steps of up to 15.6 ms).
inline double system_seconds() {
    const auto at = [](std::uintptr_t offset) { return *reinterpret_cast<const volatile std::uint32_t*>(0x7FFE0000u + offset); };
    std::uint32_t low, high;
    do { high = at(0x0C); low = at(0x08); } while (high != at(0x10));
    return static_cast<double>(static_cast<std::uint64_t>(high) << 32 | low) * 1e-7;
}

class FrameClock {
public:
    using Time = std::chrono::steady_clock::time_point;
    explicit FrameClock(Time now, double system = system_seconds()) { restart(now, system); }
    // The next frame starts now, whatever came before.
    void restart(Time now, double system = system_seconds()) { last_ = now; last_system_ = system; }
    // The seconds since the last frame.
    double step(Time now, double system = system_seconds()) {
        const double by_counter = std::chrono::duration<double>(now - last_).count(), by_system = system - last_system_;
        restart(now, system);
        counted_ += by_counter;
        elapsed_ += by_system;
        const bool differ = elapsed_ > 0. && std::abs(elapsed_ - counted_) > tolerance;
        if (differ) apart_ = true;
        if (elapsed_ >= window) { apart_ = differ; counted_ = elapsed_ = 0.; }
        return apart_ ? by_system : by_counter;
    }

    static constexpr double tolerance = .05, window = 10.; // s

private:
    Time last_{};
    double last_system_ = 0., counted_ = 0., elapsed_ = 0.;
    bool apart_ = false;
};

} // namespace skate3::viewer
