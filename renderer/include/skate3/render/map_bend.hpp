#pragma once
#include "skate3/assets/skate_map.hpp"
#include "skate3/collision.hpp"
#include "skate3/render/visibility.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// ==== map bend ==== (HOST, Community Edition; research/MAP_BEND.md) The city curled up over the skater, or one side of it folded over. The finished picture's geometry alone is bent, in the vertex
// shaders (shaders/map_bend.glsl holds the same maths): physics, collision and the recording never see it. Light, shadows and materials
// go on being worked out where the map really is.
namespace skate3::render {

// What a bend is asked for with.
struct MapBendSettings {
    enum Shape : int { roll = 0, fold = 1 };
    int shape = roll;        // roll: both sides curl round the skater; fold: one side of the city hinges over
    float amount = 0.f;      // -1 .. 1; 0 off. Roll 1: a full tube (-1: a small planet). Fold 1: folded right over (180 degrees)
    float direction = 0.f;   // degrees: the way across the bend, turned about up
    float start = 40.f;      // metres kept flat, each side of the centre
    float size = 150.f;      // metres: the full tube's radius (roll), the crease's (fold)
    // 0 .. 1: the buildings that have gone overhead have their roofs drawn out into long points
    float spikes = 0.6f;
    bool pinned = false;     // the centre stays at `pin` (else it follows the skater)
    Vec3 pin{};
    friend bool operator==(const MapBendSettings& a, const MapBendSettings& b) {
        return a.shape == b.shape && a.amount == b.amount && a.direction == b.direction && a.start == b.start && a.size == b.size && a.spikes == b.spikes &&
               a.pinned == b.pinned && a.pin.x == b.pin.x && a.pin.y == b.pin.y && a.pin.z == b.pin.z;
    }
};
inline constexpr float map_bend_min_start = 5.f, map_bend_max_start = 300.f, map_bend_min_size = 40.f, map_bend_max_size = 600.f;

// One frame's bend. A point `along` metres past the flat part goes round by along x curve radians; at the centre's height lengths along
// the ground are kept, higher up they shrink inside the curl.
struct MapBend {
    Vec3 centre{};
    float curve = 0.f;            // 1 / radius, signed (+ up); 0: off
    float across[2]{1.f, 0.f};    // the way across the bend (world x, z; unit)
    float start = 0.f;
    float turn = 0.f;             // the most it goes round (radians): beyond it straight on (fold), or gone (roll)
    bool one_side = false, closed = false; // fold; roll (nothing is drawn past `turn`)
    float spikes = 0.f;           // MapBendSettings::spikes
    bool live = false;            // while playing: the map is made ready in the background, unbent until then (else the frame waits)
    bool on() const { return curve != 0.f; }
};

MapBend map_bend(const MapBendSettings&, Vec3 follow);

// Where a world point is drawn, and how the world is turned there: `right` / `up` are the unbent `across` and up as drawn (a turn about
// the third axis, which stays).
struct MapBendFrame { Vec3 position{}; float cosine = 1.f, sine = 0.f; bool gone = false; };
inline MapBendFrame bend_point(const MapBend& b, Vec3 p) {
    MapBendFrame out{p};
    if (!b.on()) return out;
    const float u = (p.x - b.centre.x) * b.across[0] + (p.z - b.centre.z) * b.across[1];
    if (b.one_side && u <= 0.f) return out;
    const float side = u < 0.f ? -1.f : 1.f, over = side * u - b.start;
    if (over <= 0.f) return out;
    float h = p.y - b.centre.y, a = over * b.curve, rest = 0.f;
    if (std::abs(a) > b.turn) {
        if (b.closed) { h = 0.f; out.gone = true; } // (past the seam: all of it on the seam's ground line, no area left to draw)
        else rest = over - b.turn / std::abs(b.curve);
        a = b.curve < 0.f ? -b.turn : b.turn;
    }
    const float half = std::sin(0.5f * a), s = 2.f * half * std::cos(0.5f * a), c = 1.f - 2.f * half * half;
    const float v = b.start + (s / b.curve) - h * s + rest * c;
    const float y = 2.f * half * half / b.curve + h * c + rest * s;
    out.position = {p.x + (side * v - u) * b.across[0], b.centre.y + y, p.z + (side * v - u) * b.across[1]};
    out.cosine = c;
    out.sine = side * s;
    return out;
}
inline Vec3 bent(const MapBend& b, Vec3 p) { return bend_point(b, p).position; }
inline Vec3 turned(const MapBend& b, const MapBendFrame& at, Vec3 d) { // a direction of the map there, as drawn
    const float u = d.x * b.across[0] + d.z * b.across[1], moved = (at.cosine - 1.f) * u - at.sine * d.y;
    return {d.x + moved * b.across[0], at.sine * u + at.cosine * d.y, d.z + moved * b.across[1]};
}

// ---- Spikes: the roofs of what stands tall and has gone overhead are drawn out into long points ----
// The buildings of the map round `centre`: a height map in 5 m cells; the ground is the highest surface under it that nowhere climbs steeper than
// 35 %, so hills are ground and buildings stand on it; tall cells that touch are one building with one point (one a 45 m of a large one).
struct BendSpikes {
    static constexpr float cell = 5.f;
    static constexpr std::uint32_t side = 640;
    float origin[2]{};                // the first cell's corner (x, z)
    float lowest = 0.f;               // the ground is counted from here
    // side x side, 0 none: how much of the point a cell is (10 bits: 0 at the building's edge, 1023 its tip), how tall the building is (10
    // bits, 0.25 m) and the ground it stands on (12 bits, 0.25 m over `lowest`)
    std::vector<std::uint32_t> cells;
    std::uint32_t buildings = 0;      // (for the log)
    bool any(Vec3 minimum, Vec3 maximum) const; // a building's cell under the box, and the box reaches over its ground
    std::vector<std::array<std::uint32_t, 4>> words() const; // as map.vert reads it
};
// `at(k)`: the k-th corner of `count` / 3 triangles, or null for one that does not count (a sky's, a tree's leaves)
BendSpikes bend_spikes(Vec3 centre, std::size_t count, const std::function<const float*(std::size_t)>& at);
// `p` before the bend (map.vert s3_spiked, the same maths): its height over the ground, more of it the nearer the tip. What lies side by side
// moves alike, so nothing tears.
inline constexpr float bend_spike_reach = 0.85f; // of the radius: the tube's middle stays free
Vec3 spiked(const MapBend&, const BendSpikes&, Vec3 p);

// The box as drawn: round the bent middle, as wide as the box can get (the bend stretches nothing by more than its height's share of the
// radius, on the outside of the curl). false: nothing of it is drawn (past the closed tube's seam).
bool bent_box(const MapBend&, Vec3 minimum, Vec3 maximum, Vec3& out_minimum, Vec3& out_maximum, bool spikes = false); // (spikes: BendSpikes::any)

// The map's triangles split where a straight edge would show against the curve: every edge longer (across the ground) than its limit is
// halved until none is. An edge's limit depends on the edge alone, so two triangles that share one split it alike: no cracks. Limit:
// 4 m within `fine` metres of the bend's centre, more beyond (what is far off may be coarser and still look round).
struct BendMesh {
    std::vector<assets::SkateVertex> added;     // numbered on after the given vertices
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> first;           // triangle t's pieces: indices [first[t], first[t + 1])
};
struct BendMeshLimits { float edge = 4.f, centre[2]{}, fine = 400.f; };
float bend_edge_limit(const BendMeshLimits&, const float* a, const float* b); // squared metres
// `keep(material)`: a material whose triangles stay whole (the sky, cards that turn to the camera); `halves(material)`: its decal_uv holds
// packed halves (visual_material_flags::decal2_uv).
BendMesh split_for_bend(std::span<const assets::SkateVertex>, std::span<const std::uint32_t> indices, std::uint32_t first_new_vertex,
                        const BendMeshLimits&, const std::function<bool(std::uint32_t)>& keep, const std::function<bool(std::uint32_t)>& halves);

// The map's middle (x lo, z lo, x hi, z hi): where 96 % of its triangles are. Backdrops and seas are few triangles far out.
std::array<float, 4> map_middle(std::span<const assets::SkateVertex>, std::span<const std::uint32_t> indices);

} // namespace skate3::render
