#include "frame_clock.hpp"

#include <iostream>
#include <thread>

int main() {
    int failed = 0;
    const auto check = [&](bool ok, const char* what) { if (!ok) { ++failed; std::cout << "FAILED: " << what << '\n'; } };
    using namespace std::chrono;
    using skate3::viewer::FrameClock;
    const auto at = [](double s) { return FrameClock::Time(duration_cast<steady_clock::duration>(duration<double>(s))); };
    double real = 100., counter = 50.;
    FrameClock clock(at(counter), real);
    // `seconds` of frames at 144 fps.
    const auto play = [&](double seconds, double rate, double grain = 1. / 64.) {
        double game = 0.;
        for (const double end = real + seconds; real < end;) {
            real += 1. / 144.; counter += rate / 144.;
            game += clock.step(at(counter), grain > 0. ? std::floor(real / grain) * grain : 100.);
        }
        return game;
    };
    const auto near = [](double a, double b, double by) { return std::abs(a - b) <= by; };
    check(near(play(60., 1.), 60., .001), "a minute of frames");
    for (const double rate : {.5, .9, .99, .1, 0., 2., 10.}) {
        play(25., 1.);
        check(near(play(60., rate), 60., .2), "a minute of frames, other rates");
    }
    play(25., 1.);
    { const double before = real; const double first = clock.step(at(counter += 1. / 144.), std::floor((real += 1. / 144.) * 64.) / 64.);
      check(real > before && near(first, 1. / 144., 1e-6), "one frame"); }
    clock.restart(at(counter += 30.), real += 30.);
    check(near(play(20., 1.), 20., .02), "after a restart");
    { FrameClock still(at(0.), 100.); double game = 0.; for (int i = 1; i <= 1440; ++i) game += still.step(at(i / 144.), 100.);
      check(near(game, 10., .001), "ten seconds of frames"); }
    { const auto from = steady_clock::now(); const double system = skate3::viewer::system_seconds(); std::this_thread::sleep_for(300ms);
      check(near(skate3::viewer::system_seconds() - system, duration<double>(steady_clock::now() - from).count(), .04), "system_seconds"); }
    if (!failed) std::cout << "frame clock: all passed\n";
    return failed ? 1 : 0;
}
