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
  Since 2027-01-01 it runs at the end of a map's load (`load_ray_world`), its loading screen still moving, and the ray programs are made there too (3 s at the first start after an update, a few ms later). At the first
  load the mods have not set their options yet: the mask the map was last drawn with says whether it had rays. In a map's first frame (a row switched on later) everything stands still for it: 489 ms at University
  and 1443 in San Vanelona before, 188 and 557 in the frame now: as many structures at once as 64 MB of scratch hold (297 -> 50 and 566 -> 132 ms), the lists on all threads. All of a map's structures lie in a few buffers, not
  each in memory of its own: no faster to trace (10.15 against 10.18 ms at University, High), some 500 allocations fewer. The map's first frame: 626 -> 123 ms at University, 1525 -> 301 in San Vanelona. The loading
  screen's own frames pass through `prepare_rays` too and must leave by its first line (`!p.show_map`): one that went on freed the structures under the build, and the game crashed on its first load.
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
- **Small signs light their wall** (user, 2026-12-30, of HOT FOOD / GRILL / OPEN in Industrial: "make da signs light up as well"). A sign lies flat on its wall and shone to the front alone, so the wall
  stayed dark. Neon letters and other signs under 1.5 m2 now stand up to 0.25 m off it and shine to all sides; from 6 m2 on a lit board shines to the front as before, between the two it goes over
  (`add_ray_emitters`: `board`, `front`, `off`; `glow_from`). Their light is the mean of four pieces of the picture, each squared by itself: thin letters on black gave about a fifth (`glow_colour`).
  A stronger light (2.5, 5 and 10 x) was tried and taken back: San Vanelona's tunnel lamps blew out and OPEN could not be read any more.
- HOST display choices: `ray_glow_gain`, a fairy light's 0.02 at 1 m, and the small signs' sizes and distances above. `SKATE3_RAY_EMITTERS=<metres>` lists the map's glowing things near the camera.
- Not in it: props of the Object Dropper that glow, painted glow (the Glow Painter), and the arrows' tubes in reflections (they are in no acceleration structure).

## 4. The weather

User, 2026-12-29: "also make it work with the weather effects". All from the frame block's `host_weather_*`; nothing of it is in a dry frame's shader.

- **Wet ground and puddles** (reworked 2026-12-30, section 11): with Reflections on, the rays alone, the sky's too (section 10). No screen trace: that is the last picture as one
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

- **Over the frames** (`ray_history.frag`, half size, 32-bit): this frame's paths are added to the last 32 frames' (Medium 48, Low 60: below), found again through the last frame's view-projection and kept where the
  distance there fits. The count of frames sits in the lowest six bits of the distance. What moves, and what comes into view, begins anew and leans on the smoothing. Paths take other
  directions every frame (`what.y`), so section 1's "nothing depends on the frame" holds for the sun, lamps and occlusion alone: two renders of one replay differ by less than the eye sees.
- **Bounces aim at the lights** (`near_light`): each surface a path meets picks one of the lamps and glowing things round it by its share and sends one ray there. Before, a glowing thing
  counted only when a path met it by chance, which made most of the blotches, and lamps shone through walls.
- **Small glowing things are lamps**: under 1 m2 their light is up to 3 x what their picture shows (HOST; a screen cannot show how bright a tube is).
- **Closed places**: the skater and props take the share of the sky's light the paths find round them (`s3_ray_share`, 0.1 .. 1); before, the skater stood pale in a black tunnel. And its colour (2026-12-31): as far as the light found cannot be the sky's (its least channel against the sky's own colour), they take that colour instead of the sky's, however bright the place is (`s3_ray_tinted`); a white shirt stood grey-blue in San Vanelona's tunnel of red lamps. A tall prop with nothing near behind it takes the light of the ground it stands on. Open: a prop gets no direct light from what glows, only the bounced (it is not in the pre-pass).
- **Ray Quality** (row under Path Tracing, the replay's Graphics tab, `ray_quality`, Medium at the start; `ray_qualities`). Since 2026-12-31 the three differ in time (user: "make the low mid high
  presets make an actuall dif in prof"). Before, a settled pixel sent the same rays at each of them, and Low, Medium and High lay within 0.7 ms of 11.4 (University), so what they differ in now is how
  many pixels are traced:

  | | sun, lamps, occlusion | paths and glowing things | new pixel: paths x bounces, picks | smoothing | reflections |
  |---|---|---|---|---|---|
  | Low | at half size, the mean at every pixel | one of 4 x 4 pixels | 2 x 2, 2 | 3 + 1 steps | rough ones at a quarter, glass and wet ground at half size |
  | Medium | as Low | one of 3 x 3 | 2 x 2, 2 | 3 + 1 | rough ones at half size, glass and wet ground at every pixel |
  | High | a ray at every pixel | one of 2 x 2 | 2 x 3, 4 | 3 + 1 | as Medium |

  Once the frames before have plenty (12 frames) it is one path and one glowing thing at each level. Ultra and rendered videos have none of the savings.

  Measured 2027-01-01 (City Dusk, everything on, 2560 x 1440, no anti-aliasing, still camera, tries in pairs within one run; before: the levels of 4b8b1368, by their switches off in an earlier run of the same night):

  | ms a frame (fps) | High | Medium | Low | before: High, Medium |
  |---|---|---|---|---|
  | University | 9.5 (106) | 7.0 (144) | 6.2 (162) | 10.8, 10.7 |
  | San Vanelona | 11.0 (91) | 7.0 (143) | 5.8 (171) | 13.1, 12.6 |
  | Industrial by the sea | 8.6 (117) | 5.7 (174) | 5.2 (193) | 10.2, 9.9 |

  **Open**: in two long comparison runs (sweeps with `rays=` tries, so several copies of each program) one pass alone went to 2.5 to 3.5 times its time some 30 s in and stayed there: High's light pass at University
  (2.2 -> 7.7 ms, T12_uni), the reflections in San Vanelona (1.1 -> 3.4, H13_sv1). Not once in 12 plain runs of 4600 frames since, six with the programs in the saved pipeline cache and six without
  (`SKATE3_RAY_CACHE=0`), nor in the other sweeps. Not explained; if a player's frame rate drops half way with rays on, look at GPU_PASSES for one pass alone.
  - **The first rays** (`ray_light.frag` FIRST, MEAN): one ray for 2 x 2 pixels, at another corner of the 2 x 2 for each neighbour, so a shadow one pixel wide falls on some whichever way it runs. Then each pixel
    takes the mean of the 5 x 5 round it that lie on its own plane, the outer ones by 1/4 and 3/4: all 16 directions count the same, and a wide soft edge is smoother than High's 4 x 4 blocks. The four pixels
    of a 2 x 2 share the reads and hand round finished sums (0.45 to 0.8 ms less than handing round the samples). Where less than a quarter of the 5 x 5 is on its plane (leaves, wire) it is the mean by nearness in depth; where nothing is, a ray of its own.
  - **Rough reflections** (`ray_mirror.frag` what.y 2, `ray_blur.frag` reflections): the same directions as with one ray for 2 x 2 pixels, but in a pass where all four pixels of a 2 x 2 work (before, three of four
    stood idle), and their mean made once at half size, not by up to 25 looks for every pixel of the world.
  - **Low's reflections** (what.y 2 with z 0, then way 4, `mirror_mean`): a rough surface's rays at a quarter, packed into the corner of the half-size picture, then the mean of 4 x 4 of them; where fewer than 12 of
    the 16 directions are of a pixel's surface, its 2 x 2 sends four rays of its own. Softer where a thing touches a shiny floor. Not for Medium and High: there it would be seen.
  - **Each rough ray reads the picture it meets as wide as its share of the cone** (`RAY_SOFT`), at every level: in the model the change from frame to frame falls from 5.7 to 3.7 of 255.
  - **Settled light rests longer** (`ray_bounce.frag` REST): from 60 frames on one frame of four in place of two, more than 12 m from the skater (nearer, his fading soft shadow lasted longer). `ray_history.frag`
    counts to 63 for it; a new ray weighs as before. 0.4 to 0.55 ms at High. Tried and not taken: the same for the glowing things, whose shadows are sharp: the skater's own was up to half off.
  - **More frames at Low and Medium** (`RayQuality::frames`, 60 and 48): they draw nearly twice as many in the same time, and their fewer, larger paths left soft blotches on shaded walls by day.
  - **A third and a quarter** (`RayQuality::part`, `ray_part.glsl`). By a CPU model (2026-12-31, the hub's notes folder, rt-deep-dive/audit-2026-12-31/noise.md) noise goes with the smoothing's steps and
    softness with steps x size: with High's 3 + 1 at all three, Medium's settled flicker is 1.1 and Low's 1.2 of High's, 0.2 % of the light at most, and the shadow at the foot of things stays (with 4 + 1 at
    a quarter it was nearly gone). A second path on pixels with less than 12 frames takes a quarter to a third off the flicker in motion for 6 % more rays.
  - **Which pixel of the 3 x 3 or 4 x 4** (`whole_of`): the middle one where they are one plane; beside a rail or a post, by turns as on a chessboard, the one nearest to the camera and the farthest. Always the
    middle one lost and found thin things as the camera moved: in the model 25 to 33 % of the light on thin rods went and came, 9 to 11 % this way. By turns everywhere dragged the light along flat ground, 15
    pixels off its place from the skater's low camera (4 now), and sent up to a fifth more rays. The history adds how far a place has moved to its own pixel, whichever of the block it stands for.
  - The pictures are made as large as the level needs them (`ray_made_for`): Low has 80 MB at 2560 x 1440, High 160. Another level waits for the card once.
  - **Tried and dropped**: rays again wherever the half-size ones round a pixel do not agree: 0.6 ms SLOWER than a ray for each pixel at University, nothing gained at High. By night each sample asks another lamp, so
    a third to two thirds of the picture never agrees.
  - **High's second ray at shadow edges went** (4000000000, `ask_again`, 2026-12-30 and 31): only the 2 x 2 that did not agree sent it, so edges came out harder and thin shadows paler (a line one pixel wide lost 29 %
    of its darkness in the model). One ray a pixel is nearer to the truth, and takes less.

  Test aids: `SKATE3_RAY_QUALITY=0..3`; `SKATE3_RAY_LEVEL=<eleven numbers with dots>` (`RayQuality`'s, in its order) for a whole run; in a sweep `quality=`, `level=` and `without=<host_rays bits>`. A try that changes the
  level begins the light over the frames anew: `SKATE3_PERF_WINDOW=90` and `SKATE3_PERF_SETTLE=42`.

Rough surfaces (user's screenshot, 2026-12-29: the kerb and the asphalt of San Vanelona showed the cafe's awning and the street lamps as clear as glass, weather off): one exact mirror ray for
every material with a reflection, where the game's cube maps were soft by themselves. The first answer, one cone of 0.12 for all but glass and wet ground, gave way to each surface's own bumps and
grain (section 11) when the two came together on 2026-12-31. What finds nothing shows the sky (section 10).
Below Ultra a rough surface's rays go out at half size or less (section 6), by the same bumps and grain.

Skate 1's and Skate 2's own shaders: every build of this branch before 2026-12-30 was configured without `SKATE1_RENDER_BIG` / `SKATE2_RENDER_BIG` (SHADER_LEAN.md 38), so San Vanelona and the
Skate 1 maps were judged and measured with map.frag's stand-in, not as players see them. University and DownTown are not touched by it. To look at again there: the reflections' brightness (0.45),
the tunnel, the presets. A right build says `WORLD_PROGRAMS ... without one: none` in a San Vanelona run.

## 7. Rendered videos

User, 2026-12-29: "get it in the render video thing". Render Video (the Replay Editor's, the Advanced Editor's too) has a row Ray Tracing: As in Game (what the game or the edit has), Off, Low, Medium,
High, Ultra; any but the first two is all of it with Path Tracing, whatever the game has on. The running game draws the video (REPLAY_STUDIO.md 8): it sets `render::host_video_rays` for the
render's length (taken over the settings in host_graphics.cpp); the command line and Export to Blender's headless copy have `--render-rays off|low|medium|high|ultra` for it. Ultra is the videos' alone: 4 shadow rays, 8 paths x 4 bounces, 4 glowing things a pixel; over 9 million pixels (4K with supersampling) High takes
its place, for one draw of two seconds is a lost card to Windows. Path Tracing still needs Dynamic Lighting. A captured frame waits for its own shaders (`wait_for_ray_set`), so the rays are
there from the first frame. Test hook: SKATE3_TEST_DEMO_RENDER_RAYS=0..4 beside SKATE3_TEST_DEMO_RENDER.

## 8. God Rays by rays

User, 2026-12-29: "real light shafts would be cool". No row of its own: with God Rays on (Light Rays page) and any ray tracing drawn, the rays find the light in the air. Off, or with no
ray tracing: god_rays.frag and lamp_rays.frag with their shadow maps, as before (research/modding/ATMOSPHERE.md "God Rays").

- **One shader**, `ray_shafts.frag`, takes the place of the first, half-size stage of both (`record_half_post`, `shafts_traced`); lamp_rays.frag's blur and blend follow. It has the rays' own
  sets and, as a fourth, the half-size passes' (`ensure_shaft_pipeline`). No shadow map is made or redrawn meanwhile, and nothing depends on the frame's number.
- **The sun**: `lit_air`, steps along the view ray, more of them near (weight e^(-t / 60 m), to 200 m; the shadow map's march ended at 50 m). A ray to the sun at each, and from lit air one more
  1.2 or 3.5 m beside it: the same rule as god_rays.frag's (lit air beside shaded air counts), so open ground stays as it was. The skater, boards, other players and props count as trees do.
- **Lamps**: `lamp_air`, the 16 lamps and cones of `fit_lamp_rays`. Each lamp's light along the view ray is added up without a ray, then rays at places picked by their share of it say how much arrives.
- **Signs, neon and bulbs light no air.** They did (`glow_air`), with a few rays a pixel, which made a cloud of crawling blotches round every string of lights as soon as the camera moved (user, 2026-12-30:
  "the fuzzing when moving was insane arround the lights"; with it gone: "its gone good shit"). To bring it back it would need its own light over the frames.
  Measured with the camera moving at University (the picture with shafts minus the one without, the top sixth of it): brightness 25.8 with the signs' light, 7.3 without, 6.9 by the shadow maps;
  roughness (its distance from its own smooth self) 7.2, 4.7 and 7.4. A mean over the whole picture does NOT show this fuzz: compare that layer, or a piece round the lights.
- **No white veil** (2027-01-01, user: "re work all the current presets in order to make them look good with rtx on and off"): down a long street toward the sun the light in the air added up to
  half the picture, and DownTown's far houses went in Spring Morning, Misty Dawn, Summer Haze, Overcast, Big Sky, Harvest Gold and Golden Hour. It now covers at most 0.2 of the picture (`most`);
  a beam that covered 0.1 covers 0.086. The far houses' contrast / brightness, without rays, before, now: Spring Morning 49 / 141, 34 / 204, 43 / 168; Misty Dawn 20 / 158, 23 / 214, 19 / 184.
  At 0.12 little more came back (46 / 157). Lamps and lightning are added after it, as before. Pictures of these two only: the other presets have none with the limit yet.
- **How fine**: steps to the sun 4 / 6 / 8 / 16 and rays a lamp 1 / 2 / 2 / 6 at Low / Medium / High / Ultra (`begin_traced_shafts`).
- **Weather**: thicker air (`thickness`: the Fog row's, and the rain's and snow's own haze) takes more light. Under closed cloud there is no sun to cut (as before); a lightning flash
  sends its own shafts from the strike.
- Test aid: `SKATE3_RAYS=<bits | 512>`: the shadow maps' shafts with the same rays, to compare.

## 9. The rays made faster

User, 2026-12-29 / 30: "i want the rtx running a lot better"; "can u make it go faster pls and then push the fix". Every way below has a switch (`PerfBit`; `SKATE3_PERF_OFF`, `SKATE3_PERF_ON` and a
sweep's off= / on= take the hex value); `SKATE3_PERF_OFF=3FEFF87FD000` is all of them off (before Ray Quality's: BEFF87FD000; before the third round: CFF87FD000).

| Value | What |
|---|---|
| 1000, 8000, 20000000, 40000000, 80000000 | paths: better spread numbers and half as many; fewer where the frames before have plenty; settled 8 x 8 tiles rest every other frame; weak ones end by chance; no ray to a light too weak to matter |
| 4000, 10000, 20000, 10000000 | smoothing: frames and first step in one go; five 3 x 3 steps; no full-size pass; one blur |
| 40000 | OFF by default since 2026-12-31: passes with no wait between them. The same picture, and up to 0.7 ms a frame slower |
| 100000, 200000 | the map's triangles and leaves in 32 bytes each, read at one place |
| 80000, 400000 | structures kept for a minute with the rays off; decorations built for fast rays |
| 8000000 | no light pass where the rays give neither sun, lamps nor occlusion |
| 100000000, 200000000 | the world pass and a map's loading: the lean pipeline on every map; no program compiled that only a material's name asks for |
| 400000000, 800000000 | reflections: one surface search for 2 x 2 pixels; wet ground sends a ray only where it reflects |
| 8000000000 | High: one path and one glowing thing a pixel where the light has settled |
| 40000000000, 100000000000, 200000000000 | Ray Quality's savings (section 6): paths at a third or a quarter; the first rays at half size; rough reflections in a half-size pass (takes 2000000000's place) |
| (no switch) | each ray program holds only its own way's code (`WAY`, constant 2): 0.2 ms at High; the reads of `whole_of`, the history and the smoothing with no loop round them |
| 2000000000 | Rough reflections: one ray for 2 x 2 pixels, their mean over 8 x 8; a thing narrower than two pixels sends its own (needs 400000000). Not at Ultra or in a rendered video. On since 2026-12-31: rides at Medium show no added flicker |
| 10000000000 | one planar picture for one waterline, with the rays off too: Industrial's sea, lifted to its waterline, was drawn twice |
| 80000000000 | with rays: the water's planar pictures after the depth pre-pass, and none where it left no water in sight (VK_EXT_conditional_rendering; off for a whole run: not asked for) |
| 20000000000 | with rays: the Christmas trees' depth first, then the front needle card alone |

**Measured** (2026-12-30, University by the strings of lights, City Dusk, everything on, Ray Quality High, 2560 x 1440, no anti-aliasing, still camera, card at 1860 to 1980 MHz; a sweep in one run,
medians, 4 or 5 pairs; built BEFORE the last two switches (4000000000, 8000000000), and 40000 off throughout):

| | GPU a frame |
|---|---|
| as it was then | 21.2 ms (47 fps) |
| all the new ways off | +14.8 +- 0.3 ms: 36.0 ms (28 fps) |
| without tiles at rest (20000000) | +2.3 +- 0.3 |
| without ending by chance (40000000) | +1.4 +- 0.3 |
| without the shared surface search (400000000) | +0.3 +- 0.3: next to nothing |
| WITH passes without a wait (40000) | **+0.9 +- 0.6: it may cost time** (off since 2026-12-31, below) |
| WITH rough reflections at a quarter (2000000000) | -0.3 +- 0.5 here; more in San Vanelona, below |
| trial of 4000000000 (`agree`) | -1.8 +- 0.3 |
| one sun and one lamp ray everywhere | -2.1 +- 0.1 |
| no lamp rays at all / no sun rays at all | -3.2 +- 0.03 / -1.2 +- 0.2: the most the lamps and the sun can still give |
| trial of 8000000000's paths / its glowing things | -1.6 +- 0.3 / -0.1 +- 0.4 |

The last two switches together, same camera path before and after, 7 frames each: the change from frame to frame 16.09 against 16.06 of 255, the same frame 0.6 of 255 apart. Not to be seen.

The commit of the last two switches says 33.2 ms for all off: that was read from the unfinished run; 36.0 is the whole run's.

**Tried later and dropped** (2026-12-31, PERFORMANCE.md section 26): opacity micromaps for the leaves (slower in full sun), the sun at a hit by the world's shadow map, no copy for the wet ground with
rays on, the rays' sky cube at 60 faces a second.

**Measured again** (2026-12-31, build 74575864, City Dusk, everything on, 2560 x 1440, no anti-aliasing, still camera; ms a frame, tries in pairs within one run; all of them on driifty's PC):

| Place, Ray Quality | then | all new ways off (BEFF87FD000) | WITH 2000000000 | without 40000 |
|---|---|---|---|---|
| University by the lights, High | 12.1 | +16.1 +- 0.1 | -0.16 +- 0.12 | -0.20 +- 0.08 |
| San Vanelona, High | 18.3 | +26.8 +- 0.2 | -0.39 +- 0.12 | -0.53 +- 0.15 |
| San Vanelona, another street, Medium | 19.5 | +8.7 +- 0.3 | -0.91 +- 0.20 | -0.61 +- 0.16 |
| Industrial by the sea, Medium | 11.5 | +7.7 +- 0.4 | +0.08 +- 0.10 | +0.13 +- 0.12 |

What the third round alone gives (off = slower by): one sea picture and none unseen (90000000000) 1.8 ms at Industrial's wall and 1.9 by its sea (118 and 101 fps, 98 and 85 without), nothing in University and San
Vanelona; the Christmas trees' depth (20000000000) 0.9 ms in University at Medium, 0.8 after rain. The frame times of one place differ between runs by up to a fifth (15.9 and 19.4 ms at the same San Vanelona street):
other programs share the card, and nobody held its clock. Only the pairs within a run count.

A ride's first frames still have the automatic exposure settling (up to 5 of 255 over the whole picture): bring both films to one brightness before comparing them, or it reads as flicker.

**NOT measured**: Low outside San Vanelona, snow, Ultra, and any card but this one. A hidden run in San Vanelona needs `SKATE1_DATA` and `SKATE2_DATA` set to the two ISOs. Only seen on driifty's own screen: University at Medium 67 to 82 fps, Industrial at Medium 61 to 70, San Vanelona about 40 at High and 52 at Low.

## 10. No cube map under the reflections

GitHub issue 37 (a player on playtest 825969; user, 2026-12-31: "can u fix this pls before the next update"): over the ray traced street in a glass front lay another roof and a hazy sky. Where a ray
met nothing, `ray_mirror.frag` wrote "found the sky" and `map.frag` left the reflection source's own picture there (Live, Baked or Game Cube Maps), which has buildings, trees and clouds of its own seen from
another place; soft surfaces took it by share. Now a ray that meets nothing shows the sky.

- **The sky**: `ray_sky_image`, a cube of 256 a face beside the live one, drawn by the same pass (`record_reflection`, `sky`) with nothing in it but the map's sky clusters (`map_sky_clusters`: `never_cull`). So it is
  the sky of the picture, whatever draws it: a custom sky, the game's own, Skate 1's and 2's, with the clouds, haze, exposure and lightning. Its pass number is -1 (`camera_position.w`): the lamps' halos are left out,
  for they stand where the camera sees the lamps.
- **How often** (`sky_cube_faces`): a face a frame; all six before the first use, in a captured or rendered picture, and while lightning lights the sky.
- **Under the horizon** (past the map's edge, over the sea, which is in no ray's scene) the horizon's colour, as the sea's own shader does; the dome is dark there.
- **No fixed cube map anywhere** (user, 2026-12-31: "auto turn off the cubemap reflections"): what no ray answers for (characters, dropped objects, a shiny surface behind glass) shows the live cube while traced
  reflections are on, whichever source is picked (`live` where the frame's cube face is picked). Pools and the sea (`water_surface`: "water." and "ocean.default") stay the picked source's (`host_reflect.w`); waterfalls and other flowing water read a cube without being marked so, and show the live one. Enhancements > Reflections reads Ray Traced then, grey; the
  picked source is kept. For Live nothing changes; with Baked or Game Cube Maps the live cube's face is the price, 0.3 to 0.6 ms a frame.
- **One reflection in a puddle**: `host_weather_ssr` still ran over the rays' answer, so with Live and Baked a lamp post stood there twice, the second one blocky and beside the first. `known` is now `mirror.a > 0`.
- **Characters** never had a cube map: the game's own character programs, glasses included, have no cube look-up (`character_native.glsl`); only map.frag's stand-in for glass (family 13) has.
- **Measured** (hidden runs, builds 839055b0 before, 12a59b0d this fix alone, 74575864 with everything of the day). The three sources against each other, share of pixels off by more than 8 of 255: University's square
  1.9 % before, 0.1 % after; San Vanelona under the bridge 3.7 %, 0.2 %. What is left moves by itself (leaves, clouds). Frame time on the graphics card, 2560x1440, High, Live, steady part of one run each:
  University 13.5 / 12.9 / 12.5 ms, University after rain 13.1 / 13.1 / 12.9, San Vanelona 12.8 / 12.7 / 13.0; about 0.3 ms of noise and more in the first number, so: no cost seen, and no gain claimed.
  A ride at 4 m/s in San Vanelona, 25 frames: second difference 42.01 before, 42.03 after. Rays off, before against after: Industrial 0.002 of 255 apart, University 0.00 where nothing moves, San Vanelona 0.9 to 1.4
  (at most a step or two everywhere; the same build twice is 0.7 apart there).
- `ray_mirror.frag` marks nothing any more: a pixel with a distance has its whole reflection. An old `ray_mirror.spv` in a sweep folder still writes -1 and shows black.

## 11. Reflections follow the surface

User, 2026-12-30: "issues lighting reflections are innacurate too shiny, its like it doesnt take the normal into account so its just like a perfect mirror, it looks super unrealistic".
Branch `ray-reflection-bumps`.

- **Causes.** `ray_mirror.frag` sent one ray off the triangle's flat normal: no normal map, no gloss map, the same sharp picture on tiles, brushed metal and glass. Skate 3's and Skate 2's
  programs reflect as strongly square on as at a glancing angle (RECOVERED; only Skate 1's have a `fresnel_exponent`): over a small blurred cube nobody sees it, a sharp picture makes a chrome
  plate of every window. On wet ground the screen trace went first, one sharp mirror again, and grass was wet ground like any other.
- **The bumps** (RECOVERED, `surface_of`): N' = normalize(T x + B y + N z) with (x, y) = 2 (normal.xy + detail.xy) - 2, z = 2 normal.z - 1, T = cross(B, N) w. No detail map in Skate 1's and
  the `_simple` programs.
- **The grain**: the power of the sun's highlight on that surface, 290 x the gloss map's green + 10 (Skate 2 keeps half of it there), one number a material in Skate 1 (bank word 62), as facets
  that lean sqrt(2 / (2 + power)). The sixteen pixels of a 4 x 4 block each take another of them, the world pass takes the block's mean (`s3_ray_block`): the same picture every frame. Glass too; with 2000000000 on, dry ground
  and walls by one ray for 2 x 2 pixels and their mean over 8 x 8.
- **Strength** (HOST): 0.4 of the game's own square on, all of it at a glancing angle (Schlick's fifth power). Not on Skate 1's programs.
- **Street lamps on wet ground** (`lamps_in`, HOST): sixteen rays would meet a lamp by chance, and a wet street at night without their glints looks dry. Their light off the grain toward the
  eye (Beckmann), a shadow ray each where it is worth one, at a fiftieth and never above white: at its true strength every glint stood in a white pool. On dry ground, as in the game, none.
- **Grass and earth** (`visual_material_flags::soft_ground`, by the diffuse map's name): darker when wet, no puddles, no mirror. With and without rays.
- **Foliage Season**: what a ray meets has the season's leaves, without the snow on them. `host_outdoors.glsl` holds them and the puddle field for map.frag and the rays.
- Not done: a pane of glass has no normal map in the game and stays flat; the skater's and the board's own shiny parts keep the live cube.
- **Joined with sections 9 and 10** (2026-12-31): the surface is found by the 2 x 2's shared search (`Under`), then `surface_of` reads its corners and its maps; a ray that meets nothing shows the sky.
  In the picture a distance below 0 is the water on wet ground (it was a rough surface for a day): a shiny surface under water shows what the water does.
