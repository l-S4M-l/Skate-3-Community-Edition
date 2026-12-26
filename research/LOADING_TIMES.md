# Loading times (2026-11-11)

Branch `loading-times` (worktree `..\skate3-loading-times`, build `.TESTING BUILDS\builds\loading-times`, launcher
`.TESTING BUILDS\loading-times.bat`). User bug from playtest 654014: "loading screens seem to take ages sometimes"
(intermittent). HOST work: no shader, pipeline state, draw, descriptor content or gameplay change. Labels: R = RECOVERED
(read in TU3 code / measured here), I = INFERRED.

## 1. What takes "ages" (the intermittent case)

R (measured, `LOADING gpu phase=pipelines`, `LOADING map pipelines workers=...`): the map pipelines (11: character
opaque / blend / two hair passes, world opaque / blend, park foreground, DMO ghost depth / blend, park mask, park
character mark) compile in the NVIDIA driver in **~21 s** (RTX 4070 Ti SUPER, 11 workers; 82 s on one worker,
docs/rendering/WORLD_MATERIALS.md) whenever the app pipeline cache (`private\vulkan-map-*.cache`) has no entry for them.
From the cache they take 0.4 - 1.1 s. The driver's own disk cache does not help (WORLD_MATERIALS.md).

The cache missed far more often than "once per build":

- The descriptor set layout is part of every pipeline, and it was sized **per map**: the texture array to the next power
  of two above the map's texture count (128 ... 4096 ...), the cube array to the exact environment cube count + 1. Each
  new (textures, cubes) pair compiled all eleven pipelines again: University 4096 / 6, the character-creator set (Edit
  Skater, the Free Play picker) 512 / 1, other districts, the skate.Parks and the DLC worlds their own sizes.
- So on a new build (any shader change gives a new cache file name) the user paid ~21 s on the first launch, ~21 s on
  the first Edit Skater / picker, and ~21 s on the first visit to every world with another size, and again after a
  driver update. A warm cache only covers the sizes already met: "sometimes".
- And a warm cache did not stay warm. R (measured, `LOADING pipeline_cache saved bytes=`): the cache file grew 13.5 MB per
  layout (University 13.7 -> + Industrial 27.5 -> + MegaPark 40.9 -> + the set 54.6 MB) and then stopped growing; in the next
  session MegaPark's character and blend pipelines missed again (15.7 / 16.0 s, `saved bytes=54642893` unchanged after the
  compile), so MegaPark took 31.7 s on every visit with a "warm" cache. I: the NVIDIA driver keeps about four layout sets in
  one pipeline cache object (~54.6 MB) and drops entries past that; which worlds miss depends on the visit order. With
  per-map layouts any session that visits more than ~4 layouts recompiles some world each time it is visited.
- The user's own log (`build-dist\Skate3Native-playtest\_internal\last_run.log`, copied, not modified) is a warm run: the
  cache already held University 4096 / 6 and the set 512 / 1 (27 MB = two 13.5 MB layout sets); its loads are 1.2 - 4.3 s.
  Every other world would still have compiled once.

## 2. What TU3 does

R: TU3 loads its whole shader library once at boot, before any world:
`Sk8::Sk8AppMan::Init` 0x826D5980 -> boot 0x826D35F8 (line ~971 of its decompile) -> render init 0x826DD6B8
(`XBox2GraphicsMan::Init`, `ViewMan::Init`) -> 0x8280A0C8 = `xcore::FileLoader::SyncLoad("data\big/shaders_final.big")`
into the "RenderShaders" allocator, built by 0x82CA5FD0 and stored at XBox2GraphicsMan+0x441C8 (278984). The shaders are
precompiled Xenos microcode; no world load, loading screen or travel compiles or loads a shader. (IDA copy
`research/private/tu3/symbols/sk83_tu3-loading.i64`, scripts `loading_str.py` / `loading_callers.py`, dumps in
`research/private/tu3/symbols/loading/`.)

I: the port's equivalent of TU3's flow is "the map pipelines exist before the first world load and never depend on
the world".

## 3. Fixes

1. **One fixed map layout** (renderer/src/vk_renderer.cpp `prepared_map`, `map_fixed_slots` 16384 textures /
   `map_fixed_cubes` 64 cubes; unused descriptors are white, as the per-map layout's spare slots already were). Every map
   that fits uses it (all measured: University 2971 textures / 5 cubes is the largest seen). One pipeline set for the
   whole process; the cache file is `vulkan-map-<shaders>-<device>-bc-L16384x64.cache` (13.7 MB, one set). A map that
   does not fit logs `LOADING map layout: ... per-map layout` and takes the old path.
2. **Compiled behind the loading screen** (`VulkanRenderer::Options::prepare_map_pipelines`, set by DebugViewer, creates
   the fixed layout and loads the cache at construction; `VulkanRenderer / DebugViewer::prepare_map_pipelines()` starts the
   compile on worker threads; the deck viewer calls it right after its loading screen begins, else the first map that uses
   the layout starts it). It overlaps the district read and the texture / geometry uploads; the first map's pipelines stage
   only waits for what is left (`LOADING map pipelines from the start-up compile (ready|waited N ms, started M ms before)`).
   First tried right after device creation: the eleven compile threads then slowed the swapchain (median ~1.3 s vs ~0.4 s)
   and the loading screen's first frame, so the start moved (b3057f9).
3. **Character texture matches kept per process** (assets/src/cas_originals.cpp `MatchMemo`): matching the skater /
   board / material-map textures to their createacharacter.big originals read 852 - 1388 candidate files and took
   0.45 - 1.4 s on every scene load (the set, each district return, each rebuilt skater). The result per texture (the
   original, or none) is a pure function of the sources, the slot / channel / name and the RGBA; it is kept keyed by
   those (two 64-bit hashes of the RGBA). `CHARACTER_TEXTURES ... N from an earlier load`.
4. **Park projected-lightmap lookup kept per process** (viewer/src/retail_world.cpp `park_ready`): every non-park map
   (open worlds, the set) looked itself up in db.big and then opened all 9 DLC packs and parsed all their vaults on each
   load, because the dropper palette's park pieces ask (~0.25 s, `NATIVE_PARK projected lightmap lookup N ms`). Result kept
   per (db.big, map, DLC packs).
5. **skate.Park pieces read once per model, in one load step** (viewer/src/debug_viewer.cpp `park_parts`): each park
   piece (MegaPark: 451) read its model in an offload step of its own, and a step that outlives the 2 ms first wait waits
   for a whole loading-screen frame (~33 ms in hidden runs): ~15 s of a 19 s MegaPark load were loading frames, ~2 ms of work
   a piece. Now `PARK_PIECES 57 distinct models for 451 objects read in ~0.2 s`; a model that failed gives the same
   `MAP_OBJECT skipped` line.

A / B: `SKATE3_LOADING_AB=old` turns 1 - 5 off in the same exe (the old per-map layout and cache file name, every search
and lookup each load). Test hook: `SKATE3_TEST_TELEPORT="FRAME:ID;FRAME:ID"` puts the next Challenge Map location ID in
the map's teleport request at that frame of the next scene (one per scene; `list` prints the ids), so hidden runs travel
through the player's own path. Instrumentation: `LOAD_TIMING run=N begin / loading_screen / menu / viewer / ready /
first_frame ... from_request_ms`, `LOADING renderer_init ms= instance= device= ...`, `LOADING pipeline_create` (> 25 ms),
and the offload lines' `at_ms` (since the viewer's construction).

## 4. Measurements

Method: hidden, muted, no-controller runs of the loading-times exe (the final one, b3057f9) in a playtest-layout copy outside
the repo (`M:\S3LT\playtest`, deleted 2026-11-12: a robocopy of build-dist\Skate3Native-playtest with this exe, launch.bat's own arguments), seconds
from the request to the scene's first frame (`LOAD_TIMING ... first_frame from_request_ms`). Before = `SKATE3_LOADING_AB=old`
in the same exe (identical to main's code path). Cold = no app pipeline cache for that mode (the first session of a new build or
driver: later loads of the same session reuse what earlier ones compiled, as a player's would). Warm = the caches the cold pass
left. Scenarios: `launch`; `travel` = SKATE3_TEST_TELEPORT University -> DownTown (aletown) -> Industrial (quarry) -> MegaPark
(park:dist_megapark_full) -> Sanitarium DLC -> University (library); `cas` = Team > Edit Skater > Back > Yes (`--menu-screen
MyCareerTeam --menu-input "150:select|200:back,260:select|"`); `picker` = Career > Free Play (5 downs, select) > Go Skate.
RTX 4070 Ti SUPER, while other sessions' viewers and builds (and the user's playtest) ran: single numbers are single runs,
ranges are median (min - max). The cold-before column is from the first batch (same old code path, exe ab3).

Playtest-layout copy (warm = two passes, interleaved old / new):

| scenario | load | cold before | cold after | warm before | warm after |
| --- | --- | --- | --- | --- | --- |
| cas | 1. launch -> University | 11.3 | 7.7 | 7.5 (7.3-7.7) | 9.6 (7.2-11.9) |
| cas | 2. cas_enter -> CreateSkater | 22.7 | 3.6 | 3.7 (3.5-3.8) | 2.9 (2.8-3.0) |
| cas | 3. scene_leave -> University | 5.7 | 4.6 | 4.3 (4.3-4.3) | 3.5 (3.3-3.8) |
| launch | 1. launch -> University | 34.5 | 22.5 | 8.4 (7.8-9.0) | 6.8 (6.4-7.2) |
| picker | 1. launch -> University | 11.5 | 8.1 | 8.3 (8.1-8.4) | 6.5 (6.2-6.7) |
| picker | 2. picker_enter -> CreateSkater | 3.2 | 1.8 | 2.8 (2.8-2.9) | 1.6 (1.5-1.7) |
| picker | 3. scene_leave -> University | 3.5 | 3.1 | 3.2 (3.2-3.3) | 2.9 (2.8-2.9) |
| travel | 1. launch -> University | 12.3 | 10.5 | 7.9 (7.3-8.4) | 7.3 (7.1-7.5) |
| travel | 2. travel -> DownTown | 9.3 | 8.1 | 7.2 (6.3-8.0) | 7.0 (7.0-7.1) |
| travel | 3. travel -> Industrial | 26.8 | 6.9 | 6.6 (5.8-7.3) | 5.8 (5.6-6.0) |
| travel | 4. travel -> MegaPark | 36.5 | 3.7 | 31.7 (29.4-34.1) | 3.5 (3.5-3.5) |
| travel | 5. travel -> SanitariumDLC | 5.7 | 4.0 | 4.1 (4.0-4.2) | 3.8 (3.7-4.0) |
| travel | 6. travel -> University | 6.4 | 6.0 | 5.1 (5.1-5.2) | 5.3 (5.2-5.4) |

Dev tree (repo root, `.TESTING BUILDS\loading-times.bat`'s arguments, the shared `private\` caches). Its "cold before" is
not cold: the shared `private\` already held an old-layout cache for these shaders from other sessions' builds (University,
the set, Industrial, ...), so only the layouts it lacked compiled (MegaPark 20.3 s). "Cold after" is the first run with no
`-L16384x64` file (21.0 s launch):

| scenario | load | cold before | cold after | warm before | warm after |
| --- | --- | --- | --- | --- | --- |
| cas | 1. launch -> University | 7.3 | 7.5 | 7.6 (7.6-7.7) | 7.5 (6.3-8.8) |
| cas | 2. cas_enter -> CreateSkater | 3.3 | 3.5 | 3.7 (3.6-3.7) | 2.6 (2.6-2.7) |
| cas | 3. scene_leave -> University | 4.2 | 3.9 | 4.4 (4.4-4.4) | 4.2 (3.7-4.7) |
| launch | 1. launch -> University | 7.4 | 21.0 | 10.1 (8.1-12.2) | 8.6 (7.5-9.7) |
| picker | 1. launch -> University | 9.5 | 6.5 | 10.1 (10.0-10.2) | 9.7 (9.6-9.7) |
| picker | 2. picker_enter -> CreateSkater | 3.9 | 1.5 | 4.4 (3.5-5.3) | 1.9 (1.6-2.2) |
| picker | 3. scene_leave -> University | 4.9 | 2.9 | 4.2 (4.0-4.3) | 3.7 (3.4-4.1) |
| travel | 1. launch -> University | 9.1 | 8.5 | 8.3 (7.7-8.9) | 6.7 (6.5-7.0) |
| travel | 2. travel -> DownTown | 10.4 | 8.5 | 7.4 (7.0-7.7) | 7.0 (6.8-7.2) |
| travel | 3. travel -> Industrial | 9.8 | 5.4 | 7.1 (6.7-7.5) | 5.5 (5.1-5.9) |
| travel | 4. travel -> MegaPark | 20.3 | 3.6 | 16.4 (15.6-17.1) | 3.2 (2.9-3.5) |
| travel | 5. travel -> SanitariumDLC | 4.0 | 3.6 | 4.6 (4.3-4.9) | 4.0 (3.8-4.1) |
| travel | 6. travel -> University | 5.2 | 6.9 | 6.5 (6.5-6.6) | 5.1 (4.9-5.3) |

Reading the tables: every load is the same or faster; the big wins are the first load of a layout (launch, Edit Skater,
Industrial, MegaPark, DLC worlds) and MegaPark every time (old: ~16 s recompile + one loading frame per park piece). The
launch rows carry the renderer start-up noise (vkCreateInstance 0.3 - 11.7 s, swapchain 0.2 - 6 s between runs on this
PC): see `LOADING renderer_init` in the logs before comparing single launch numbers. The one row where "after" is higher
(the copy's warm Edit Skater launch, median of 7.2 and 11.9 s): the 11.9 s run spent 5.5 s building the loading screen's
placeholder window (0.9 s in the other run, renderer init 1.4 s), before any of this branch's code runs (the compile starts
after the loading screen begins); its load proper ("viewer") was 3.9 s vs 4.5 s old.

Validation (R): the travel chain (University -> DownTown -> Industrial -> MegaPark -> Sanitarium DLC -> University) with
`--validation` (VK_LAYER_KHRONOS_validation, SDK 1.4.363) on the final exe: `validation_messages=0` in all 12 viewers.

Logs and scripts: `research/private/loading-times/` (runs-batch1 = first batch incl. cold-before; runs-final = final exe;
validation_new_travel.log; scripts/ run.sh, run_dev.sh, batch1.sh, batch3.sh, batch4.sh, table3.py, launch_phases.py;
user_last_run.log = the user's log, copied).

## 5. Other findings (not changed)

- Respawns / in-world teleports do not load: `RESPAWN ... teleport places the deck` happens in the running scene; the
  only cost is the texture stream's new focus (`STREAM_TEX ... teleport_ms` ~100 ms in the user's log).
- Launch before the loading screen shows: the front-end load (`PauseMenuHost::load`, ~1 s) runs before the window and
  renderer exist (`LOAD_TIMING ... loading_screen t_ms`). Overlapping them would need the Apt screen size
  (`assets::set_apt_screen`, a plain global) to be fixed before both: left as is.
- `vkCreateInstance` takes 1.2 - 2.9 s on this PC (Vulkan loader + implicit layers; OBS / overlays install layers), the
  swapchain 0.4 - 3 s under load: driver / OS, not app work.
- Hidden runs present the loading screen at ~30 fps, so every offloaded load step that takes > 2 ms costs at least one
  loading frame (~33 ms) there; in the user's visible run those steps took 0.04 - 0.3 ms. Measured numbers below are
  hidden runs (pessimistic).
- Still per scene (warm): the animation graph (`CAS_LOAD graph_ms` 0.2 - 0.45 s; `GRAPH_SKATER load_ms`: StockAnimation ~175 ms, collections ~20, graphs ~22; StockAnimation is const + internally locked, so it could be shared per process; only the picker reuses the graph: a gameplay
  scene needs a fresh instance), `load_retail_world_materials` bank build, `build_visual_map` (~0.2 s for University),
  the geometry upload (0.13 - 0.4 s), the debug collision mesh upload. Candidates for a later pass.
- The OS file cache: the first read of a district after boot is slower (University 236 MB: 0.52 s warm vs 1.9 s in a
  fresh copy under load). Not controllable from the app; on a hard disk it would be more.

## 6. Edit Skater (2026-12-25)

User: "can we also see if we can speed up the time it takes to get into the edit skater screen right now its too long when you click edit skater".
Branch `fix-editskater`. R (measured): the user's own log (playtest 463451, a 12-thread laptop with 16 GB and a 4 GB graphics card), four openings, ms:

| step | 1st | 2nd | 3rd | 4th | what it is |
| --- | --- | --- | --- | --- | --- |
| click -> `begin` | 519 | 380 | 372 | 361 | the world ends, its last picture stands still; ~240 is the riding sounds' outputs closing |
| `begin` -> `menu` | 622 | 645 | ~660 | ~640 | the front end (`PauseMenuHost::load`) built again |
| `menu` -> `viewer` | 269 | 632 | ~540 | ~560 | the set, and the object dropper's 119 models (`PARK palette` 53 .. 281) |
| `viewer` -> `ready` | 937 | 652 | ~560 | ~580 | riding sounds ~310 .. 440, scores ~93; the 1st also the graph, 251 (133 of it the banks read again) |
| `ready` -> `first_frame` | 162 | 138 | ~150 | ~140 | the set's first picture |
| total (`from_request_ms`) | 2509 | 2447 | 2277 | 2284 | |

- The sounds' part is by difference: a hidden `--mute-audio` run of V.0.5.2 (no sound objects) took 1996 with 143 before `begin`, and its `scene_leave`
  began after 14, against ~250 in the user's log.
- Why sounds cost anything there: each AEMS class opens a waveOut device of its own, also with the audio engine on, where those devices only play
  silence. R (a test with 16 silent outputs on that PC): opening them 209 .. 762 ms; closing them one by one 262 .. 268 ms, side by side behind one
  lock (as `AudioOut` holds it) 65 .. 88 ms. No audio tick runs in a set (`!scene_picker`), so none of them could be heard there.
- Shader compiling is not in the wait: the set's first compile (21.6 s in that log) runs in the background behind a stand-in.

Changes:

1. The menu host goes along to Edit Skater (main.cpp, the reuse branch of the menu load), as it did for the pickers. It had been kept out because Edit
   Skaters, still playing its outro, showed through the createskater movie's transitions: `PauseMenuHost::open_cas` plays that outro to its end first,
   unseen and unheard. R: `open_cas` 10 ms on a carried host, `load` 567 ms. Not into a gender swap, as before.
2. A set (Edit Skater, the pickers, the trick guide) loads no dropper models, riding sounds, reverb bus or scores: nothing there uses them. The mixer
   (`board_audio`: the volume sliders) and the world emitters (the music zone) stay.
3. The riding sounds of a run close side by side at its end; the one that plays on another's states goes before it, the mixer they read after them.
4. The animation banks (`StockAnimation::shared`, a weak pointer) are held from the world to the set.

I (computed from the table, not measured): ~0.8 .. 0.9 s the first time, ~0.6 .. 0.8 s after that. To measure: the `cas` scenario of section 4, once with
`--mute-audio` (changes 1, 2 and 4) and once with the sound objects up (3, and the sounds of 2). Test: ctest `edit_skater_host`.

## 7. Back out of Edit Skater, and every map load (2026-12-25)

R: the same log as section 6, `scene_leave`, ms (above ten minutes the log rounds to 10):

| step | University | Skate 1's map, three times | what it is |
| --- | --- | --- | --- |
| click -> `begin` | 255 | 249 / 244 / 270 | the set ends: the sounds' outputs closing (section 6) |
| `begin` -> `menu` | 729 | ~730 / ~770 / ~1020 | the front end built again (the old host's thumbnail pool was thought lost) |
| `menu` -> `viewer` | 2965 | ~4960 / ~4930 / ~6510 | the map: below |
| `viewer` -> `ready` | 1794 | ~1310 / ~1340 / ~1620 | sounds, graph, scores, the leader and his grinds, menu pictures |
| `ready` -> `first_frame` | 342 | ~300 / ~300 / ~480 | the first picture |
| total | 6085 | 7547 / 7590 / 9901 | |

Shaders are not in the wait (`pipelines reused`).

Changes:

1. The menu host comes back from the set. What a new scene's UI slots lose, `reupload_cas_images` puts back. R: 567 ms saved (section 6), and the map pictures'
   lookup (`REWARD_ICONS`, 0.15 s) runs once a host. It keeps nothing that was not in memory: the old host was held during the load anyway.
2. The collision tree kept across visits is used without decoding the district's again first (University 70 .. 110 ms, Skate 1's map 170 .. 340).
3. The collision's picture is a debug view: not made or uploaded where no key can show it. R: ~170 ms (University), ~450 ms and 190 MB of the card (Skate 1's map).
4. `upload_visual_map`: world-shadow blocks, weather blocks, HOST clusters and the ocean's shore field only read the map; they run beside its upload
   and are joined where they were made. R: Skate 1's geometry stage 1134 -> 663 ms, University's descriptors stage 231 -> 28 ms.
5. The object dropper's / park editor's models are read beside the district (47 .. 303 ms, now `read in N ms beside the district`).
6. `WinMmStereoBlockOutput` opens its device on its worker. R (16 silent outputs): the maker waits 2 ms, was 123 .. 183.

R (the viewer alone, no skaters, dropper or sound; hidden, below-normal, a 4 GB graphics card; second and third load of the map in one process, to the first frame, ms):
Skate 1's map 3976 / 4619 before, 3330 / 3278 after (again: 3252 / 4444, the last with other work on the PC); University 2466 / 2301 before, 1876 / 1773 after.
Private memory after the load: 3510 -> 3148 MB and 1706 -> 1578 MB. The pictures: Skate 1's map equal to within 2 of 255; University 14 pixels off, two runs of the same code 20.

I (computed, not measured): 1.3 .. 2.5 s less for the whole way back.

Not changed: `viewer` -> `ready` but for the sounds and pictures; copying the kept district (65 .. 240 ms); `build_visual_map`. Keeping the finished map instead would
cost 0.5 .. 1 GB of memory more.
