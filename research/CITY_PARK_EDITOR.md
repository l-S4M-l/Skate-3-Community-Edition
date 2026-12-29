# The Park Editor outside the parks (driifty, 2026-12-28)

Order: "make it so da park edita is the objekt droppa now in out of parks". LB + B opens the skate.Park editor (TU3 FE state 53) on every map,
not the retail open-world spawner (FE state 55: props only, fixed camera, 9 m leash). driifty's order goes over retail here; everything
inside the editor stays as recovered (`PARK_EDITOR.md`, `park_editor/*.md`). Tag in the code: `==== city layer ====`. All of it is HOST: TU3 has
no editor, no pieces and no saved props outside a skate.Park.

## Words
- **park world**: a world with IsSkatePark. Unchanged: template, My Parks, Save Park, volumes, ceiling, start marker.
- **city**: every other map (Skate 3 districts, Skate 1 / 2 / It maps, DLC maps, custom maps). `park_session::in_city()`.
- **layer**: what the player built on one city map: pieces, props, and which street objects he moved or deleted.

## How it works
| Part | Where |
|---|---|
| The layer is the live park (`park_session::live` + `park_session::city`), so the editor, the collision bake, the grinds and the props' physics are the park's own | `viewer/examples/park_session.hpp`, `park_editor_host.hpp` |
| The skate.Park he left (unsaved edits, undo history) waits in `park_editor::aside` and is there again when he goes back | `enter_city` / `leave_city` |
| One file per map: `<profile>/CITY_PARKS/<map>.city` (a park data block as Save Park writes it, then the street objects). Written with every change, never SPARK_SKATER, never the map. Unreadable files are kept as `.bad`; nothing built = no file | `tools/deck_viewer/city_layer.hpp`, test `city_layer` |
| Props: `dropper_live::drops` while skating (grabs, session marker, missions, census, demos work on them), park objects while the editor is open. `city_out` hands them over, `city_in` takes them back in their old order | `tools/deck_viewer/main.cpp` |
| Street objects: all of the map's go into the editor (its camera flies anywhere), not only the spawned ones near the skater; they are no part of the budget | `city_out`, `park_editor::street_object` |
| A built prop has its own locator id (`city_layer::built`): the session marker can take it, a reset puts it back where it was placed (TU3's spawned DMOs have the null id: a reset culls them) | `Drop::placed` |
| Reset All Props: the LB menu's Y row, shown once something was built, with the retail spawner's question (`ID_DMO_RESET_CONFIRMATION`) | `city_clear` |
| Online games and Party Play: the layer is off the map and not saved meanwhile | `city_hide` |
| No start marker, park volumes, camera ceiling, achievement. Leaving: as in a park (skater and session marker at the spot under the view); no water, not inside a wall; else where he stood | main.cpp's editor enter / leave block, `leave_editor` |
| Limits: the retail budget (748 pieces, 200 000 collision triangles, 47 / 48 props, the world's memory limits) with the retail popup | `park_editor::park_budget_of` |
| Drawing while skating: the pieces have a vertex buffer of their own, sent only when they change (the census, fades and pushed props upload the others' often). Culled per piece (view, curtains, shadow tiles). While the editor is open they are in the props' buffer with their item states, as in a park | `park_session::send_city_pieces` -> `VulkanRenderer::upload_static_pieces` (`static_props[1]`; [0] = the Christmas decorations). `SKATE3_DECOR_TRACE=1` prints what is drawn |
| Light: TU3 lights pieces by the park's projected lightmap, which a city has none of. Each pixel gets 0.12 (shade) + 0.33 N.L in the sun, shadowed by the static world-shadow map (28.8 m round the camera) and the cascades; Dynamic Lighting's live light when that is on; x 1 / 0.33 in Skate 2's and x 1 / 0.7 in Skate 1's and Skate It's maps, whose lightmaps are brighter. Levels are calibration, not retail data | `retail_world.cpp` `city_piece` (bank word 26 = 3, word 20), `map.frag` `city_piece` |
| Shadows: pieces cast into the near cascades. The cascades reach 6 m over and under the skater (TU3), so the top of a taller ramp casts none | `rebuild` (`casters`), `static_props` |
| A built piece shades itself through the cascades, which no TU3 piece does: the lookup is moved off its surface by the blur's reach (5 texels x the sine to the sun) and none is made on a side the sun does not reach, or it is in stripes of its own shadow | `map.frag` `s3_piece_csm` |
| Ray tracing: the pieces have an acceleration structure of their own, made again when they change, and count as something that moves (their shadow is in no lightmap). They are in the depth pre-pass while rays are drawn, so they take the rays' sun, lamps and sky light as the world does. A piece itself reflects nothing by rays (the reflection's own surface is looked for in the map alone); in reflections it has its light's scale on a Skate 1 / 2 map, not its painted tint | `vk_renderer.cpp` `ray_static`, `ray_shade.glsl` `RayHit::piece` |
| Hover highlight: only the piece's bank words change, its vertices are not sent again | `park_session::highlight_in_place` |
| Built teleporters work outside a park too; off while a challenge runs, in online games and in Party Play | `MissionHost::set_park_teleports_open` |
| A layer that cannot be written is tried again every 2 s and the player is told once with the game's popup; one that cannot be read, or holds more than 1000 pieces / props or numbers out of range, is not loaded and kept as `.bad` | `city_layer.hpp` `kMost`, `problem` |
| A demo carries the layer it was recorded on (`city` line, `DEMO_FILES.md`); while it plays, the player's own layer is off the map and not saved | main.cpp demo header, travel loop |
| Models: every recipe's is registered when a city loads (about 54 MB of card memory and 90 MB of memory more, estimated) | main.cpp `DROPPER palette` |
