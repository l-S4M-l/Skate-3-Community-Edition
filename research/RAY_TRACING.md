# Ray tracing in the Graphics Overhaul

User, 2026-12-29: "i want you to work on ray tracing in the graphics overhaul". Branch `claude/ray-tracing-7eb622`, from main 906660bf.
HOST throughout: Skate 3 has none of this. Off by default, and off = the game as it was.

## 1. Plan (written before the code)

**What the game draws today, and what rays can better** (Downtown and University, the overhaul on):

| Light | Today | With rays | Gain for the cost |
|---|---|---|---|
| Sun shadow, Dynamic Lighting | the baked lightmap's (retail sun), or one 512 x 512 map over 58 m round the camera (a custom sky's sun) | every leaf, rail and roof, at any distance, soft with the distance to what casts it | **most**: 1 ray a pixel |
| Street lamps at night | no shadow but the skater's own, from three lamps | posts, benches, walls and trees shade the lamps' light | **high**: 1 ray a pixel, whatever the number of lamps |
| Ambient occlusion | the Skater XL maps' own screen-space one, nothing on Skate maps | corners, kerbs, ledges, under objects, on every map | good |
| Reflections (glass, wet ground) | a 256 x 256 cube round the camera, screen-space on wet ground | the street that is really there | good, dearer: what a ray hits must be shaded |
| Bounced light | none (the lightmap has the retail day's) | colour from sunlit ground on walls | least: noisy without a temporal filter, which this renderer does not have |

They are built in that order, each with its own switch, each measured before the next.

**How.** Ray queries (VK_KHR_ray_query) in full-screen passes of their own, not ray tracing pipelines and not in map.frag:
- map.frag is 4.3 MB of SPIR-V, compiled once per frame feature set (SHADER_LEAN.md). A ray in it would put the driver's ray tracing compiler
  through all of that, and every overlapping layer would trace again. A pass of its own is one small shader, traced once a pixel.
- The world already has a depth pre-pass (PERFORMANCE.md 17). The scene pass is split after it: depth -> rays -> two blurs -> the world pass goes on and
  reads the result at its own pixel. A pixel whose depth is not the pre-pass's (glass, moved objects) keeps the light it had before.
- map.frag's few lines that read it stand behind a constant (`s3_rays`, constant_id 13). Off, the game's own trimmer (`spirv_trim.hpp`) drops them before the driver
  sees the shader. A set with rays is one more frame mask (bit 22, which no frame mask had), compiled in the background like every other.
- Noise: no temporal filter (there are no motion vectors, and videos are rendered frame by frame). Each pixel of a 4 x 4 block takes another of sixteen
  directions, and a depth-aware 4 x 4 blur adds the block up: the same picture every frame, still when the camera is still.

**What the rays hit.** One acceleration structure per cell set of the map (the cells the game draws near the player and the stand-ins far off are picked
each frame, as the draw does), solid triangles apart from cut-out ones (leaves, wire) whose alpha the shader tests; the skater, boards and other players
built again each frame from the vertices the game draws; dropped objects and the Christmas trees when they change.

**Cards.** VK_KHR_acceleration_structure + VK_KHR_ray_query + bufferDeviceAddress, on the Vulkan 1.3 path alone. Without them the rows are grey and say why. Any
vendor: nothing is asked for that AMD (RX 6000 on) or Intel (Arc) lacks. `SKATE3_RAY_TRACING=0` keeps the device as it was without any of it.

Sources: [Vulkan: acceleration structures](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html),
[NVIDIA: best practices for RTX ray tracing](https://developer.nvidia.com/blog/best-practices-for-using-nvidia-rtx-ray-tracing-updated/) (fast trace + compaction for what stands
still, solid and cut-out triangles apart, the top level rebuilt), [NVIDIA: compaction](https://developer.nvidia.com/blog/tips-acceleration-structure-compaction),
[AMD: RRA on build and trace cost](https://gpuopen.com/learn/improving-rt-perf-with-rra).

## 2. What was built

Code: `renderer/src/vk_renderer.cpp` "==== ray tracing ====" (the block before "depth of field"), `renderer/shaders/ray_*.{frag,glsl}`, `map.frag` `s3_rays` / `s3_read_rays`.
Settings: Game Settings > Mods > Graphics Overhaul > Ray Tracing (`modding/src/builtin_mods.cpp`), the replay's Graphics tab (`replay/studio`).

| Row | `host_rays.x` | Pass | In map.frag |
|---|---|---|---|
| Sun Shadows | 1 | ray_light.frag r | the shadow of `host_dynamic_light`; without Dynamic Lighting the cascades' answer (`s3_environment_csm`, `s3_world_csm_*`) |
| Lamp Shadows | 2 | ray_light.frag g | the share of `host_lamp_light` that arrives |
| Ambient Occlusion | 4 | ray_light.frag b | the sky's light (Dynamic Lighting), else the whole of the lightmap's |
| Path Tracing | 8 (with 1 and 2) | ray_bounce.frag, ray_smooth.frag | the sky's light of `host_dynamic_light`: needs Dynamic Lighting |
| Reflections | 16 | ray_mirror.frag | every reflection look-up (`s3_host_cube`), the wet ground's |

- A frame: `prepare_rays` (what is missing is made; anything that fails switches rays off for the run and says so in the log), `record_ray_scene` (what moves, then the top
  level), the scene pass up to its depth pre-pass, `record_rays`, the rest of the scene pass.
- `build_ray_world` reads the map back from the card once, sorts its triangles by cell set and kind (`ray_kind`: solid, cut out, glass; not there: skies, glow cards, water, painted
  decals) and builds them compacted. Switching every row off frees all of it.
- Not with a bent map, Performance Mode, the photo and the menus' own pictures: those are drawn as before.
- Test aids: `SKATE3_RAYS=<bits>` (these rays whatever the settings say), `SKATE3_RAY_TRACING=0` (the device without any of it), GPU_PASSES marks 32 .. 37.

## 3. Emissive Lights

User, 2026-12-29: "make sure the things that are designed to be emissive like the lights and christmas deco and glowing arrows all emmis". Row Emissive Lights, `host_rays.x` 32,
`ray_glow.frag` + `ray_smooth.frag`, read by the world and the characters (`s3_ray_glow`). Path Tracing switches it on too.

- **What gives light** (`gather`: `take_ray_glow`, `add_ray_emitters`): every triangle whose material the renderer already keeps out of the night (`visual_material_flags::host_emissive`:
  Skate 3's `incandescent.*` signs, Skate 1's lit signs, a custom map's emission, the Christmas glow) and the two neon pages of a lit program (`host_neon_page`). Triangles of one
  material within 2 m that face alike are one light, in the colour of the part of the texture they show, read from a small mip when it is picked. The fairy lights are cards with no
  geometry: `tools/deck_viewer/main.cpp` hands them over, six neighbours as one (`set_decoration_lights`). The arrows are the five points each of Neon Indicators' own light, which this
  replaces where it is drawn. The street lamps are Lamp Shadows'.
- **How a pixel takes it**: a grid of 48 x 48 cells of 4 m round the camera keeps each cell's 24 strongest lights (made on the processor when the camera moves on a cell). Half the
  picture's size, one light a pixel picked by its share of the light there, one ray, then the four smoothing steps of Path Tracing.
- **How bright a sign is**: its program (RECOVERED, baseincandescent / scrollincandescent / videoscreen / transparentincandescent_defaultPS) shows picture^2 x `m_params.y` x the exposure,
  whatever the light; `m_params.y` is 1 to 0.25 by the sign (bank word 1). Reflections show just that (`RayHit::glow`); before, all were drawn at 4 x their picture and stood white in
  the puddles (user: "a lot of the signs in reflections are always at full brightness"). The light a sign gives is that x 1.6 (`ray_glow_gain`).
- HOST display choices: `ray_glow_gain`, and a fairy light's 0.02 at 1 m.
- Not in it: props of the Object Dropper that glow, painted glow (the Glow Painter), and the arrows' tubes in reflections (they are in no acceleration structure).

## 4. The weather

User, 2026-12-29: "also make it work with the weather effects". All from the frame block's `host_weather_*`; nothing of it is in a dry frame's shader.

- **Wet ground and puddles** (reworked 2026-12-30, section 7): with Reflections on, the rays alone, over the probe's and the clouds' light. No screen trace: that is the last picture as one
  sharp mirror. (So the fairy lights and falling snow, which no ray meets, are not in a puddle then.) Damp ground keeps six tenths of its bumps and spreads over 12 x 12 pixels; in standing
  water the ray goes off the rain's rings and small waves. Strength: damp 0.05 + 0.4 F, a puddle 0.08 + 0.75 F (0.32 .. 0.85 without rays; user: "the reflections are too strong").
- **What a ray hits** is wet or under snow as the picture has it (`ray_weathered`, by the weather's own map of what stands over a place), and veiled by the fog and the haze (`veiled`).
- **Clouds**: the sun and the sky's light as `host_weather_overcast` has them; the sun's shadow up to six times softer.
- **Lying snow** takes the live light with the rays in it; on the lightmap's light, the occlusion. Nobody is in the depth pre-pass then, so characters keep the ordinary light.
- **Lightning**: while a flash lights the scene the sun's ray goes toward the strike (`host_rays.x` 64), and the flash's direct share is shadowed by it.

## 5. Without Dynamic Lighting

The lightmap has the still world's sun shadows in it, so there Sun Shadows is the shadow of what moves alone (`host_rays.x` 128): blocked by something that moves and by nothing that
stands still. A custom map has no such lightmap and gets all of them.

Test aid: `SKATE3_RAYS=272` (16 + 256) shows every surface as a reflection would, to compare with the picture itself.

## 6. Ray Quality, and light gathered over the frames

User, 2026-12-29, in a San Vanelona tunnel at night with Path Tracing: "yo this is rlly bad looking allow low med high for raycount ect". One path a pixel and no memory left dark blotches.

- **Over the frames** (`ray_history.frag`, half size, 32-bit): this frame's paths are added to the last 32 frames', found again through the last frame's view-projection and kept where the
  distance there fits. The count of frames sits in the lowest six bits of the distance. What moves, and what comes into view, begins anew and leans on the smoothing. Paths take other
  directions every frame (`what.y`), so section 1's "nothing depends on the frame" holds for the sun, lamps and occlusion alone: two renders of one replay differ by less than the eye sees.
- **Bounces aim at the lights** (`near_light`): each surface a path meets picks one of the lamps and glowing things round it by its share and sends one ray there. Before, a glowing thing
  counted only when a path met it by chance, which made most of the blotches, and lamps shone through walls.
- **Small glowing things are lamps**: under 1 m2 their light is up to 3 x what their picture shows (HOST; a screen cannot show how bright a tube is).
- **Closed places**: the skater and props take the share of the sky's light the paths find round them (`s3_ray_share`, 0.1 .. 1); before, the skater stood pale in a black tunnel.
- **Ray Quality** (row under Path Tracing, the replay's Graphics tab, `ray_quality`, Medium at the start; `ray_qualities`):

  | | sun / lamp rays | occlusion rays | paths x bounces | glowing things | smoothing steps |
  |---|---|---|---|---|---|
  | Low | 1 | 2 | 1 x 2 | 1 | 4 |
  | Medium | 1 | 2 | 2 x 2 | 2 | 4 |
  | High | 2 | 4 | 4 x 3 | 4 | 3 (finer) |

  Test aid: `SKATE3_RAY_QUALITY=0..2`.

## 7. Reflections follow the surface

User, 2026-12-30: "issues lighting reflections are innacurate too shiny, its like it doesnt take the normal into account so its just like a perfect mirror, it looks super unrealistic".
Branch `ray-reflection-bumps`.

- **Causes.** `ray_mirror.frag` sent one ray off the triangle's flat normal: no normal map, no gloss map, the same sharp picture on tiles, brushed metal and glass. Skate 3's and Skate 2's
  programs reflect as strongly square on as at a glancing angle (RECOVERED; only Skate 1's have a `fresnel_exponent`): over a small blurred cube nobody sees it, a sharp picture makes a chrome
  plate of every window. On wet ground the screen trace went first, one sharp mirror again, and grass was wet ground like any other.
- **The bumps** (RECOVERED, `surface_of`): N' = normalize(T x + B y + N z) with (x, y) = 2 (normal.xy + detail.xy) - 2, z = 2 normal.z - 1, T = cross(B, N) w. No detail map in Skate 1's and
  the `_simple` programs.
- **The grain**: the power of the sun's highlight on that surface, 290 x the gloss map's green + 10 (Skate 2 keeps half of it there), one number a material in Skate 1 (bank word 62), as facets
  that lean sqrt(2 / (2 + power)). The sixteen pixels of a 4 x 4 block each take another of them, the world pass takes the block's mean (`s3_ray_block`): the same picture every frame.
- **Strength** (HOST): 0.4 of the game's own square on, all of it at a glancing angle (Schlick's fifth power). Not on Skate 1's programs. What meets the sky leaves the game's own reflection.
- **Street lamps on wet ground** (`lamps_in`, HOST): sixteen rays would meet a lamp by chance, and a wet street at night without their glints looks dry. Their light off the grain toward the
  eye (Beckmann), a shadow ray each where it is worth one, at a fiftieth and never above white: at its true strength every glint stood in a white pool. On dry ground, as in the game, none.
- **Grass and earth** (`visual_material_flags::soft_ground`, by the diffuse map's name): darker when wet, no puddles, no mirror. With and without rays.
- **Foliage Season**: what a ray meets has the season's leaves, without the snow on them. `host_outdoors.glsl` holds them and the puddle field for map.frag and the rays.
- Not done: a pane of glass has no normal map in the game and stays flat; the skater's and the board's own shiny parts keep the live cube.
