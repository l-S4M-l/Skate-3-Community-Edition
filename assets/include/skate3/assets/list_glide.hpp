#pragma once
// ==== smooth scroll ==== (HOST, Community Edition; user 2026-12-30: "make it when using keyboard stuff do smooth scroll, but still do
// snappy with controller") The menus' lists move by whole rows. While the keyboard or the mouse scrolls one, what it draws glides to its
// new place: the rows that leave are the last frames' picture of them, cut to the list's window with the new ones. Only the drawing
// moves: the list itself, and the boxes the mouse is tested against, are at the new rows at once. A controller jumps a row, as in the
// game. Used by the APT movies (apt_renderer.cpp, scroll_list) and the host's own lists.
#include "skate3/render/ui.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <vector>

namespace skate3::assets {

void smooth_scroll_input(); // the keyboard or the mouse scrolls now: a list that moves within the next moment glides

// What was drawn from `first_vertex` / `first_batch` on, cut to a box (x0, y0, x1, y1, in clip space).
void cut_ui(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches, std::size_t first_vertex, std::size_t first_batch,
            const std::array<float, 4>& box);

class ListGlide {
public:
    // Once a frame, after the list drew its rows (everything from `first_vertex` / `first_batch` on). top: how far down its content the
    // window is, window: the rows' box, both in clip space. list: which list this is (another one in its place does not glide).
    void rows(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches, std::size_t first_vertex, std::size_t first_batch,
              float top, const std::array<float, 4>& window, std::size_t list = 0);
    // Once a frame: where something that goes to `target` is now (a scroll bar's thumb).
    float follow(float target);

private:
    struct Page { float top = 0.f; std::vector<render::UiVertex> vertices; std::vector<render::UiBatch> batches; };
    Page last_;               // the rows as last drawn, at rest
    std::vector<Page> pages_; // the ones still leaving, the newest first
    std::size_t list_ = 0;
    float at_ = 0.f, target_ = 0.f;
    std::chrono::steady_clock::time_point then_{};
};

// A scroll bar under the mouse: a press on its thumb holds it there, one on the track takes it by its middle; it goes with the cursor until
// the button is let go.
struct BarDrag {
    bool held = false;
    float grab = 0.f; // the cursor past the thumb's start
    // Along the bar: the cursor, the bar's start and length, its thumb's length; scroll of `most`: where the list is. The scroll while held.
    std::optional<float> move(bool pressed, bool down, bool over, float at, float start, float length, float thumb, float scroll, float most) {
        const float room = std::max(length - thumb, 1e-4f), place = most > 0.f ? start + room * scroll / most : start;
        if (pressed) held = over, grab = at >= place && at <= place + thumb ? at - place : .5f * thumb;
        held = held && down && most > 0.f;
        if (!held) return std::nullopt;
        return std::clamp((at - grab - start) / room, 0.f, 1.f) * most;
    }
};

} // namespace skate3::assets
