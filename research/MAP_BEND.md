# The bent map (the city curled up over the skater)

HOST, Community Edition (not TU3). The picture alone bends. Physics, collision, the recorded skating, scoring and online play never see it.
It is off unless something asks for it (`DebugViewer::set_map_bend`, one frame at a time); `tools/deck_viewer/map_bend_play.hpp` asks for it
while playing, when the switch `bend-map` is on.

## 1. What a bend is (`renderer/include/skate3/render/map_bend.hpp`)

- `MapBendSettings` is what the player sets: shape (Roll: both sides curl round the skater; Fold: one side hinges over), amount (-1 .. 1),
  direction (degrees), start (metres kept flat each side of the centre), size (the full tube's radius; the fold's crease), and the centre
  (follows the skater, or pinned).
- `map_bend(settings, follow)` makes one frame's `MapBend`: a point `over` metres past the flat part goes round by `over x curve` radians
  about a level axis. Roll: curve = amount / size, at most half a turn each side; past that nothing is drawn (the two sides meet there: the
  seam). Fold: curve = 1 / size, at most amount x 180 degrees, then straight on.
- At the centre's height lengths along the ground are kept; heights are kept everywhere. The third axis (along the tube) does not change.
- `shaders/map_bend.glsl` is the same maths for the shaders. `tests/rendering/map_bend_tests.cpp` (ctest `map_bend`) covers the C++ side.

## 2. How the picture is bent

- `map.vert` puts every world, prop, skater and board vertex at its bent place; the frame block's `host_bend` carries the bend (`[0].w` = 0:
  off, one uniform test a vertex). The outputs it interpolates (`world_position`, normals) stay the UNBENT ones, so the light, the baked
  lightmap, the shadows, the lamps, the snow and the puddles stick to the ground as it curls. Shadow maps are drawn unbent.
- `map.frag` sees each bent pixel as the camera would stand to it with the map turned back there (`s3_bent_camera`): reflections, glass,
  highlights and fog follow the picture. What projects an unbent point near the pixel (screen reflections, planar water) uses
  `s3_bent_view`. The lamp and sign halos are worked out along the picture's own ray, with the heads where they are drawn.
- Glare cards (Skate 1 / 2) go along by their centre and still face the camera. Skies are not bent.
- Things built on the CPU each frame are bent there as they are uploaded: ribbons and particles, neon paths, location ribbons (turned whole),
  labels, the Hall of Meat bones, the wheels' spray, the lamps' shafts.
- Decals (materials with a depth pull) get 4 cm more pull while bent: they and their ground are cut in different places.

## 3. No straight roads, no cracks: the split map

A triangle's edges stay straight however its corners move. An edge of length L stands off a curve of radius R by L x L / (8 R), so a 60 m road
triangle would stand metres off. So the first bent frame of a map splits the static map: every edge longer than its limit (measured level:
upright edges stay straight anyway) is halved until none is (`split_for_bend`). The limit is 4 m within 400 m of the bend's centre and grows
beyond (about a pixel of error at any distance). Whether an edge is cut depends on that edge alone, so neighbours cut a shared edge at the
same places: no cracks (the test counts the twins of every edge). When the centre has gone 250 m the map is split again round it.

The new vertices go after the map's own in `map_vertices` (made larger once; nothing else that draws from it changes) and `Bend::first` maps any
run of map triangles onto its pieces, so the draw lists stay as they are (`draw_of`, `bind_world`). The map is read back from the card for it;
nothing is kept in memory, and none of it is made when nothing bends. A first version split everything to 4 m and kept a copy of every vertex:
9 s and 1.3 GB on Skate 2's San Vanelona.

Dropped objects, the christmas trees and the skater are not split: their triangles are small (a 12 m rail stands 12 cm off at R = 150 m, and
only out in the curl).

## 4. What is drawn

Each frame the clusters' and models' boxes are moved to where the bend draws them (`bent_box`, conservative) and the usual frustum cull runs on
those. Off while bent: the anti-frustums (what a wall hides on the flat is in plain sight overhead), the island area test, the far
proxy world (every full-detail cell is drawn: the far city hangs over the camera; Skate 1 keeps its own pick of details) and Performance Mode's render distance.

The sea stays near the skater: it runs on for miles, and curled up it walled off the whole sky (Skate 3's round the town, Skate 2's between its
districts). While the map curls up, `ocean.default` thins out between 130 and 210 m from the centre and its glare is held back (from straight above
the sun fills all of it white) (`map.frag`), and the boats far out go with it (`Bend::opaque_afloat`: small models at sea level, outside the box
that holds 96 % of the map). A small planet (amount below 0) keeps all of it.

Seen from overhead the maps show what players were never meant to see: retail has gaps under some roofs and behind rocks, and foam lines on the
sea round old shorelines. They are in the unbent map too (looked at from above, University and Industrial).

## 5. Spikes

`MapBendSettings::spikes` (0 .. 1, 0.6 by default):
the roofs of the buildings overhead are drawn out into long points, like stalactites: 3.5 times the building's height or 0.6 of the radius, whichever is
more, never past 0.85 of the radius (the tube's middle stays free). It starts at 0.4 radians of turn and is all there at 1.6; near the skater
nothing changes.

- `bend_spikes` finds the buildings when the map is split: the highest surface in every 5 m cell of a 3.2 km square, and under it the ground, the
  highest surface that nowhere climbs steeper than 35 % (so hills are ground, and a basement is not). Cells over 6 m tall that touch are one
  building, its tip where it is thickest (one every 45 m of a large one). Each cell holds how much of the point it is: 0 at the edge, all of it at the tip.
- `s3_spiked` (map.vert; `spiked` in the header is its twin) lifts a vertex by that, blended between the four cells round it, times its height over the
  ground: what lies side by side moves alike, so nothing tears. (Two earlier versions pulled whole buildings sideways to a point: neighbours, trees
  and canopies came apart.) Trees stay as they are.
- The table goes after the materials in `map_materials`, a buffer `map.vert` reads anyway: no new binding.
- The light is still that of the building as it stands.

## 6. While playing

Splitting the map takes one to three seconds. With `MapBend::live` it is a job (`BendJob`): the map is read back, cut on a worker and sent up again, a
step a frame on the drawing thread, and swapped in when it is whole. The map shows unbent until the first split is there
(`DebugViewer::map_bend_ready`), then `map_bend_play` lets the city curl up. Without `live` a frame waits for the split.

A recording in the Replay Editors is shown with the same bend (`studio_play::replay_bend`, round the recorded skater), so Quick Export has it. Render Video's
copy of the game is told it (`--map-bend "SHAPE AMOUNT DIRECTION START SIZE SPIKES"`) and bends round the skater it runs again.

HOST diagnostic: `SKATE3_MAP_BEND=<shape 0 roll / 1 fold>,<amount>,<direction>,<start>,<size>,<spikes>` bends every frame round the skater.
Several of them, `;` between, with `SKATE3_MAP_BEND_SHOTS=<folder>`: a picture of each in one hidden run.
