#include "skate3/assets/list_glide.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace skate3::assets {
namespace {
using Clock = std::chrono::steady_clock;
Clock::time_point scrolled_at{}; // smooth_scroll_input
} // namespace

void smooth_scroll_input() { scrolled_at = Clock::now(); }

void cut_ui(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches, std::size_t first_vertex, std::size_t first_batch,
            const std::array<float, 4>& box) {
    const std::vector<render::UiVertex> drawn(vertices.begin() + static_cast<std::ptrdiff_t>(first_vertex), vertices.end());
    vertices.resize(first_vertex);
    const auto mix = [](const render::UiVertex& a, const render::UiVertex& b, float t) {
        render::UiVertex v = a;
        for (std::size_t k = 0; k < 2; ++k) v.position[k] += (b.position[k] - a.position[k]) * t, v.uv[k] += (b.uv[k] - a.uv[k]) * t;
        for (std::size_t k = 0; k < 4; ++k) v.colour[k] += (b.colour[k] - a.colour[k]) * t;
        return v;
    };
    for (std::size_t b = first_batch; b < batches.size(); ++b) {
        auto& batch = batches[b];
        const std::size_t from = batch.first_vertex - first_vertex, count = batch.vertex_count;
        batch.first_vertex = static_cast<std::uint32_t>(vertices.size());
        for (std::size_t i = from; i + 2 < from + count; i += 3) {
            std::vector<render::UiVertex> polygon(drawn.begin() + static_cast<std::ptrdiff_t>(i), drawn.begin() + static_cast<std::ptrdiff_t>(i) + 3);
            for (std::size_t side = 0; side < 4 && !polygon.empty(); ++side) {
                const auto inside = [&](const render::UiVertex& v) { return side < 2 ? v.position[side] - box[side] : box[side] - v.position[side - 2]; };
                std::vector<render::UiVertex> kept;
                for (std::size_t k = 0; k < polygon.size(); ++k) {
                    const auto &p = polygon[k], &q = polygon[(k + 1) % polygon.size()];
                    const float dp = inside(p), dq = inside(q);
                    if (dp >= 0.f) kept.push_back(p);
                    if ((dp >= 0.f) != (dq >= 0.f)) kept.push_back(mix(p, q, dp / (dp - dq)));
                }
                polygon = std::move(kept);
            }
            for (std::size_t k = 2; k < polygon.size(); ++k) vertices.insert(vertices.end(), {polygon[0], polygon[k - 1], polygon[k]});
        }
        batch.vertex_count = static_cast<std::uint32_t>(vertices.size()) - batch.first_vertex;
    }
    std::erase_if(batches, [](const render::UiBatch& batch) { return batch.vertex_count == 0; });
}

float ListGlide::follow(float target) {
    const auto now = Clock::now();
    const float dt = std::chrono::duration<float>(now - then_).count();
    then_ = now;
    // (not drawn for a while: a screen that opens is where it is)
    if (dt > .25f || (target != target_ && now - scrolled_at > std::chrono::milliseconds(150))) at_ = target;
    target_ = target;
    at_ = target + (at_ - target) * std::exp(-dt / .06f); // 95% of the way in .18 s
    if (std::abs(at_ - target) < .0007f) at_ = target; // (clip space: a quarter of a line at 720)
    return at_;
}

void ListGlide::rows(std::vector<render::UiVertex>& vertices, std::vector<render::UiBatch>& batches, std::size_t first_vertex, std::size_t first_batch,
                     float top, const std::array<float, 4>& window, std::size_t list) {
    if (std::exchange(list_, list) != list) then_ = {}, last_ = {}, pages_.clear();
    if (!last_.vertices.empty() && last_.top != top) {
        // Further than a window at once (the scroll bar): the old rows leave as if they were next to the new ones.
        const float step = top - last_.top, far = std::copysign(std::max(0.f, std::abs(step) - (window[3] - window[1])), step);
        pages_.insert(pages_.begin(), std::move(last_));
        for (auto& page : pages_) page.top += far;
        at_ += far;
    }
    const float at = follow(top);
    last_.top = top;
    last_.vertices.assign(vertices.begin() + static_cast<std::ptrdiff_t>(first_vertex), vertices.end());
    last_.batches.assign(batches.begin() + static_cast<std::ptrdiff_t>(first_batch), batches.end());
    for (auto& batch : last_.batches) batch.first_vertex -= static_cast<std::uint32_t>(first_vertex);
    if (at == top) { pages_.clear(); return; }

    const auto place = [&](std::size_t vertex, std::size_t batch, float down, float y0, float y1) {
        for (auto i = vertex; i < vertices.size(); ++i) vertices[i].position[1] += down;
        cut_ui(vertices, batches, vertex, batch, {-10.f, y0, 10.f, y1});
    };
    const float down = top - at; // the new rows are still this far below their place (above: negative)
    // What they draw past the window at rest (a lit row's glow) comes back with them, not all at once at the end.
    float past = 0.f;
    for (const auto& v : last_.vertices) past = std::max(past, down > 0.f ? v.position[1] - window[3] : window[1] - v.position[1]);
    past = std::max(0.f, past - std::abs(down));
    place(first_vertex, first_batch, down, down > 0.f ? window[1] + down : window[1] - past, down > 0.f ? window[3] + past : window[3] + down);
    using Gap = std::array<float, 2>;
    std::vector<Gap> gaps{down > 0.f ? Gap{window[1], std::min(window[3], window[1] + down)} : Gap{std::max(window[1], window[3] + down), window[3]}};
    std::size_t used = 0;
    for (; used < pages_.size() && !gaps.empty(); ++used) {
        const auto& page = pages_[used];
        const float moved = page.top - at;
        std::vector<Gap> left;
        for (const auto& gap : gaps) {
            const float y0 = std::max(gap[0], window[1] + moved), y1 = std::min(gap[1], window[3] + moved);
            if (y1 - y0 < 1e-4f) { left.push_back(gap); continue; }
            const auto vertex = vertices.size(), batch = batches.size();
            vertices.insert(vertices.end(), page.vertices.begin(), page.vertices.end());
            std::transform(page.batches.begin(), page.batches.end(), std::back_inserter(batches),
                           [&](render::UiBatch b) { b.first_vertex += static_cast<std::uint32_t>(vertex); return b; });
            place(vertex, batch, moved, y0, y1);
            if (y0 - gap[0] > 1e-4f) left.push_back({gap[0], y0});
            if (gap[1] - y1 > 1e-4f) left.push_back({y1, gap[1]});
        }
        gaps = std::move(left);
    }
    pages_.resize(used);
}

} // namespace skate3::assets
