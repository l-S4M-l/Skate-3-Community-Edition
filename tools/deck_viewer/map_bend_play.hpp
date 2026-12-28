// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== map bend ==== (HOST; research/MAP_BEND.md) the bent map (render/map_bend.hpp) round the skater while playing, when the switch `bend-map` is
// on. The picture alone is bent, the skating never sees it. The map is split in the background (MapBend::live), then the city curls up.
#include "skate3/render/map_bend.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <sstream>
#include <string>

namespace skate3::viewer::map_bend_play {

inline constexpr const char* switch_id = "bend-map";

struct State {
    render::MapBendSettings set{.amount = 2.f}; // as picked
    float amount = 0.f;                         // as drawn: goes to the picked amount, and to 0 when switched off
    Vec3 centre{};
    bool placed = false;
    float slid = 0.f;                           // the textures, so far

    // A row's pick
    void pick(const std::string& key, int index) {
        const auto of = [&](const auto& values) { return values[static_cast<std::size_t>(std::clamp(index, 0, static_cast<int>(values.size()) - 1))]; };
        if (key == "shape") {
            set.shape = index == 1 ? render::MapBendSettings::fold : render::MapBendSettings::roll;
            planet = index == 2;
        } else if (key == "strength") set.amount = of(std::array{.5f, .75f, 1.f, 1.5f, 2.f, 2.5f, 3.f});
        else if (key == "amount") set.amount = static_cast<float>(std::clamp(index, 0, 9) + 1) / 10.f;
        else if (key == "direction") set.direction = static_cast<float>(std::clamp(index, 0, 7)) * 45.f;
        else if (key == "start") set.start = of(std::array{20.f, 40.f, 60.f, 100.f, 150.f});
        else if (key == "size") set.size = of(std::array{80.f, 100.f, 150.f, 200.f, 300.f});
        else if (key == "scroll") set.scroll = of(std::array{0.f, .05f, .15f, .4f});
    }
    // What is picked (Planet: the other way round), as a recording is shown with it (studio_play::replay_bend)
    render::MapBendSettings picked() const { auto s = set; if (planet) s.amount = -s.amount; return s; }
    // `--map-bend` for the copy of the game that renders a video, and there a frame of it: all of it at once, waited for
    static std::string text(const render::MapBendSettings& s) {
        std::ostringstream out;
        out << s.shape << ' ' << s.amount << ' ' << s.direction << ' ' << s.start << ' ' << s.size << ' ' << s.scroll;
        return out.str();
    }
    static std::optional<render::MapBendSettings> from_text(const std::string& text) {
        render::MapBendSettings s;
        std::istringstream in(text);
        if (!(in >> s.shape >> s.amount >> s.direction >> s.start >> s.size >> s.scroll)) return std::nullopt;
        return s;
    }
    render::MapBend rendered(const render::MapBendSettings& s, Vec3 skater, float seconds) {
        set = s, planet = false, amount = s.amount;
        auto bend = frame(true, true, skater, seconds);
        bend.live = false;
        return bend;
    }
    // This frame's bend; ready: the map shows bent already (DebugViewer::map_bend_ready). Off without it: nothing.
    render::MapBend frame(bool on, bool ready, Vec3 skater, float seconds) {
        const float want = !on ? 0.f : planet ? -set.amount : set.amount;
        if (!on && amount == 0.f) { placed = false; return {}; }
        if (!on && !ready) amount = 0.f; // (switched off before it showed)
        const float step = std::clamp(seconds, 0.f, .1f) * .35f * std::max(1.f, std::abs(set.amount));
        amount = ready ? amount + std::clamp(want - amount, -step, step) : amount;
        // the ground he is over, slowly: a jump does not rock the city; a teleport goes there at once
        const Vec3 away{skater.x - centre.x, skater.y - centre.y, skater.z - centre.z};
        if (!placed || std::hypot(away.x, away.y, away.z) > 60.f) centre = skater;
        else {
            const float level = 1.f - std::exp(-seconds / .1f), up = 1.f - std::exp(-seconds / .8f);
            centre = {centre.x + away.x * level, centre.y + away.y * up, centre.z + away.z * level};
        }
        placed = true;
        auto now = set;
        now.amount = std::abs(amount) < .001f ? (want < 0.f ? -.001f : .001f) : amount; // (asks for the split before anything shows)
        auto bend = on || std::abs(amount) >= .001f ? render::map_bend(now, centre) : render::MapBend{};
        bend.live = true;
        slid = std::fmod(slid + set.scroll * seconds, render::map_bend_scroll_wrap);
        bend.scroll = slid;
        return bend;
    }

private:
    bool planet = false;
};

} // namespace skate3::viewer::map_bend_play
