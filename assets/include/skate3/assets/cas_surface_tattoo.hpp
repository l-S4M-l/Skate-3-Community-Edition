// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== face / hand tattoos ==== (HOST) tattoos on the face and the hands. The game's stamps go on the second UV, which is no use there (all
// one point on a hand, garbage on a head), so these are laid on the skin by its bind-pose 3D shape and painted into charts of the part's
// DIFFUSE UVs (UV0: every head and hand mesh has its own there, neither mirrored nor overlapping). UV0 differs per gender, body and sleeve
// cut, so a placement is never kept in UVs: it is a place on the body, and metres walked along the skin from there.
//
// Projection: the point's offset from the anchor in the plane across the mean way out of the skin under the picture, lengthened to the arc
// along the way the skin bends. Exact on planes, spheres and cylinders (any axis), so a picture wraps round a finger by arc length; no mesh
// unfolding, so no cracks and nothing that depends on the triangulation.
// Ink goes only on skin facing within 75 degrees of the anchor. On a hand it must also be joined to the anchor through such skin, by a way
// that agrees with the straight one (never "down one finger, over the web, up the next"), and a tattoo that has come onto a finger is that
// finger's: the others stay clear from where they leave the hand; a face has nothing of that kind, and a picture
// there runs over the lips and round the eyes.
#include "skate3/assets/cas_parts.hpp" // CasStamp, CasSkinInk, CasPartGeometry

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace skate3::assets {

// ---------------------------------------------------------------- places (Record::Tattoo zone / location)
// zone 5 = face: 0 Forehead, 1 Left Cheek, 2 Right Cheek, 3 Under Left Eye, 4 Under Right Eye
// zone 6 = hand: 0 Left Hand, 1 Right Hand, 2 Left Knuckles, 3 Right Knuckles
// (left = the skater's left, +x in bind space)
inline constexpr int ink_zone_face = 5, ink_zone_hand = 6;
inline constexpr std::size_t cas_ink_most = 16; // face + hand tattoos on one skater
struct CasInkSpot {
    std::array<float, 3> point, normal, up; // bind pose, metres; up: the picture's top (a hand's: towards the wrist)
    float scale;                            // the default placement's
    std::array<float, 4> limit;             // metres a tattoo may be moved from here to its left, right, up, down (an ellipse between them)
    float reach;                            // the largest of them
};
std::span<const CasInkSpot> cas_ink_spots(int zone); // empty for another zone
// A placement {rotate, scale, x, y}: rotate in radians (turning on screen as an arm tattoo's), the picture's width in metres = .10 / scale
// (larger = smaller, as every stamp's; height = width x the sheet's height / width), x / y metres walked along the skin from the spot, x to
// the tattoo's right and y up as seen from outside. This one within the limits: finite, scale .5 .. 25, (x, y) inside the spot's `limit`
// ellipse (so never past its reach); an unknown place gives {0, 1, 0, 0}.
std::array<float, 4> checked_ink_placement(int zone, int location, std::array<float, 4> placement);

// ---------------------------------------------------------------- a skin mesh ready to be painted
// Made once per mesh (cas_surface: a head 20 ms, an arm under 1) and only read afterwards, from any thread: whoever keeps the part's
// geometry keeps it.
struct CasSurface {
    bool face = false;                                  // a head (above)
    std::vector<std::array<float, 3>> position, normal; // per vertex, bind pose
    // per vertex: the way out as a tattoo stands on it: the normal; on a head smoothed over 20 mm, so a picture moved over a lip or an
    // eyelid does not turn into the fold, and none (zero: no tattoo stands there) inside the mouth and the nostrils
    std::vector<std::array<float, 3>> outward;
    // per vertex, in the skater's own shape: what painting measures on; empty: as position / normal
    std::vector<std::array<float, 3>> shaped, shaped_normal;
    std::vector<std::array<float, 2>> uv;               // UV0
    std::vector<std::uint32_t> indices;                 // the triangles that may be painted
    std::vector<std::uint32_t> weld;                    // vertex -> position id (the copies along a UV seam share one)
    std::vector<std::uint32_t> vertex;                  // position id -> one of its vertices
    std::vector<std::uint32_t> first, faces;            // position id -> its triangles: faces[first[id] .. first[id + 1])
    float longest = 0;                                  // the longest triangle edge
    // a head's eyes (the left one first) seen from the front, on the skin painting measures on: what the lids and lashes take up, where there
    // is no ink, is an ellipse round the opening's middle (`up` and `down` its two halves' heights); side 0: no such eye
    struct Eye { std::array<float, 2> centre{}; float side = 0, up = 0, down = 0; };
    std::array<Eye, 2> eyes{};
    std::array<std::vector<std::uint32_t>, 2> openings; // the position ids round each opening
    // a hand's, per position id (cas_ink_surface, from the part's skeleton; empty without one): the finger it belongs to (1 .. 5 the left thumb
    // to little finger, 6 .. 10 the right's, 0 none), how much (its skin weights) and which way that finger points there
    std::vector<std::uint8_t> finger;
    std::vector<float> on_finger;
    std::vector<std::array<float, 3>> finger_way;
    std::array<std::array<std::array<float, 3>, 2>, 10> knuckles{}; // each finger's first joint and the way it points from there (zero: none)
};
// `native_frames`: SkaterModel::native_frames (the vertex "normal" is then the tangent). `face`: a head: only the triangles of the largest
// UV0 island (its face and neck; not the eyeballs, teeth, mouth and ears). Throws on a triangle list that does not fit the vertices.
CasSurface cas_surface(std::span<const SkateVertex> vertices, std::span<const std::uint32_t> indices, bool native_frames, bool face);
// A part's own (unmorphed positions, so a placement stays on the same skin whatever the face sculpt); the slot "Rostral" is a head. nullptr
// for a mesh that cannot be painted.
std::shared_ptr<const CasSurface> cas_ink_surface(const CasPartGeometry&);
// The same skin in the skater's own shape (the face sliders, Body Shape: the positions compose_cas_skater gives). WHERE a tattoo is stays told
// by the unshaped skin (the same pore whatever the shape), its size and form are measured on this one, so a circle stays round on a wide face.
// Whoever draws a skater: keep cas_ink_surface(g) with the geometry, make this one from it for the shape on show (about 1 ms; `unshaped` itself
// when the shape moves nothing) and give it to cas_ink_chart / CasPartMaterialInput::surface; when the shape changes make it again and repaint.
std::shared_ptr<const CasSurface> cas_ink_surface(const std::shared_ptr<const CasSurface>& unshaped, const CasPartGeometry&, const CasMorphValues& shape);

// A point on the skin with the way out of it and the picture's up.
struct CasSurfaceAnchor {
    std::array<float, 3> point{}, normal{0, 0, 1}, up{0, 1, 0};
};
// The nearest point of the skin facing `normal` (within 75 degrees), with `up` laid into its tangent plane; none without one.
std::optional<CasSurfaceAnchor> cas_surface_snap(const CasSurface&, const std::array<float, 3>& point, const std::array<float, 3>& normal,
                                                 const std::array<float, 3>& up);
// The anchor moved (dx right, dy up) metres in its own frame, walking the skin in 3 mm steps: on a hand never across to another finger,
// stopping at an edge (with a skeleton and a `place` it climbs onto the finger's back and turns along it); on a face over the gap of the lips or an eye (it may end in the air there, the picture on the lids).
// `place` (unset: anywhere): the way out where the tattoo belongs; the walk stops where the skin turns over 66 degrees from it (a back of a
// hand's tattoo does not come round to the palm, a knuckle's not down between the fingers).
CasSurfaceAnchor cas_surface_move(const CasSurface&, const CasSurfaceAnchor&, float dx, float dy, const std::array<float, 3>& place = {});
// Where a placement puts the tattoo on this mesh (placement checked); none where the mesh does not have that place (2 cm).
std::optional<CasSurfaceAnchor> cas_ink_anchor(const CasSurface&, int zone, int location, const std::array<float, 4>& placement);

// ---------------------------------------------------------------- painting
struct CasInkChart {
    SkateTexture ink;    // the skin's multiplier, as CasTattooChart::ink (opaque, white where none is)
    SkateTexture colour; // the player's own pictures, straight alpha, as CasTattooChart::colour; empty without one among them
    std::array<float, 4> window{}; // the part of UV0 the charts cover: chart = (uv0 - window.xy) * window.zw, nothing outside 0..1
    bool empty() const { return ink.width == 0; } // nothing to draw on this mesh
};
// One tattoo at a place of its own (cas_ink_chart makes these from the placements).
struct CasSurfaceTattoo {
    const CasStamp* stamp = nullptr; // decal: the picture, row 0 its top; local_png: its colours too. placement / zone unused
    CasSurfaceAnchor anchor;
    float width = .05f, height = .05f; // metres on the skin
    float rotation = 0;                // radians, counterclockwise as seen from outside
    const SkateTexture* sheet = nullptr; // when set the picture, instead of stamp->decal (CasSkinInk::sheet)
    std::array<float, 3> place{};      // as cas_surface_move's: no ink on skin turned over 78 degrees from it; unset: no such limit
    float max_detour = 1.25f;          // on a hand the way along the skin may be this times the straight line, plus 4 mm
};
// A picture as large as the painter can use it (512 a side at most). A player's has 2048 (16 MB): repainting from that one takes three times as
// long, so whoever repaints while the sticks move keeps this one as CasSkinInk::sheet.
SkateTexture cas_ink_sheet(const SkateTexture& picture);
// The charts of these tattoos, the later over the earlier: one window round everything inked, as fine as the sharpest picture needs (35 to 100
// texels per cm of skin), at most 768 K texels and 2048 a side. An anchor is a place on the unshaped skin; each picture lies along the mean
// of the skin under it.
// painted_hair: a map on UV0 whose alpha says how much hair painted into the diffuse covers the skin (FaceHairBuilder::apply): no ink on it.
// overlay: the part's i_decal (the live facial hair): the program draws it over the ink itself, so only the colours keep off it.
CasInkChart cas_paint_surface(const CasSurface&, std::span<const CasSurfaceTattoo>, const SkateTexture* painted_hair = nullptr,
                              const SkateTexture* overlay = nullptr);
CasInkChart cas_ink_chart(const CasSurface&, std::span<const CasSkinInk>, const SkateTexture* painted_hair, const SkateTexture* overlay);

} // namespace skate3::assets
