HANDOFF.md: READ THIS FIRST. Shared by Codex and Claude (format version 1). Trimmed 2026-11-29: old, finished entries are one-line footnotes at the bottom.

HOW THIS FILE WORKS
- One root HANDOFF.md for every agent; no Claude-only copy. New entries go at the TOP of "ENTRIES, NEWEST FIRST" below: a CAPS heading line

  (WHAT, then date, branch, worktree, session and the user's words in brackets), then "- " bullets: what was done, what was checked, what is
  NOT checked or open, and the commit / merged / pushed state. Link research/ and docs/ instead of copying proof in here.
- Keep an entry in full only while it is current: open or unfinished work, something waiting on the user, or the latest state of a live area.
  When it is finished and merged, cut it to ONE footnote line at the bottom (title, date, commit + line range, doc path, "open:" if anything is
  left) and remove the full text. Never remove an entry without that pointer. Leave other sessions' entries as they wrote them.
- Old text: a footnote's `<hash> L<from>-<to>` is a line range of HANDOFF.md at that commit:
  `git show <hash>:HANDOFF.md | sed -n '<from>,<to>p'` (PowerShell: `git show <hash>:HANDOFF.md | Select-Object -Skip <from-1> -First <count>`).
  8c13399c is the file before the first trim (2026-11-29, 10459 lines, every entry back to 2026-10-27). A later trim adds footnotes with its own hash.
- A full hand-over (stopping a task, or running out of context) uses the v1 shape: a header block `Format version: 1` / `Updated:` / `Updated by:` /
  `Checkpoint:`, then 1 Active task and user instructions, 2 Repository and working tree, 3 Implemented state and evidence, 4 Validation and
  reproduction, 5 Open problems and failed checks, 6 Next actions in order. Replace stale state with the real current state; do not copy an old
  chat prompt over newer work. Stable preferences go in PROJECT_MEMORY.md, findings and proof in research/. The rules for every session: AGENTS.md.

CURRENT STATE (2026-12-16; trimmed by the CE main session, user: "clean up the codebases notes")
- The full entries below are the current ones: today's merges (not in a playtest yet), held / unmerged branches and the latest
  playtest. Everything else is a footnote at the bottom. The 2026-11-30 LIVE AREAS list is a footnote too.
- Releases: v.0.3.1 = playtest 280748 (GitHub release by the user, 2026-12-15); tag V.0.3.2 on 3a60ee2d. Tag V.0.3.4 on f27379b2. Playtest 671478 (2026-12-18). `shader-rewrite` merged 2026-12-17 (entry below); no held branch.

ENTRIES, NEWEST FIRST
SKATE 1 SET: THE 3x IN AN ONLINE SPOT BATTLE, AND A TESTER'S LIST (2027-01-01, branch `skate1-2-physics`; a tester's list, passed on by the user).
- "theres no 3x in spot battle under skate 1 physics either": Skate 1 8233D1D0 turns the multiplier off in Photo, Best Trick and Mega Ramp only, so its Own the Spot
  scores with it. Who rides the Skate 1 set now has x1.5 / x2 / x3 in an online Spot Battle (`online_challenge.hpp scores_with_multiplier`, `SKATE1_PHYSICS.md` P20).
  1-Up and Domination, which Skate 1 does not have, stay without. Party Play rides Skate 3's set, as before.
- "grinding doesnt work at all": not reproduced. University, ledges of 0.17 and 0.71 m met at 15, 30 and 45 degrees, seven pop timings each: the Skate 1 set locks on 29 of 42 tries
  (2, 3, 5 of 7 on the low one; 6, 7, 6 of 7 on the high one), Skate 3's on 21 of 35. After a switch from
  Skate 3 to Skate 1 in the middle of a ride (30 degrees): 5 of 7 and 7 of 7. Kerbs as on 2026-12-29. The tester's build is older than the Skate 1 camera (user).
- "i cant pop glitch" (a kush pop, a flick out of a revert; user): FIXED. In Skate 1 the board turns to the clip's pose in one tick (8265E1D0, spring 3600, damping 62.4); our set used Skate 3's
  20000 / 283, half the gap a tick, so the wheels went into the ground inside the clip's danger zone and he fell. `DeckLab::tick`, `SKATE1_PHYSICS.md` row 130, test `board_ollie_tests`. Every trick in the air uses this drive.
  Hardflips now fly 3.20, 2.35 and 1.97 m at 10, 11 and 12 ticks after the stick. Kickflips still fall at 7 to 14, ollies do not fly (Skate 2 set: hardflips 2.63, 2.23 and 1.85 m at the same ticks, kickflips land low). NOT compared with a run of the real Skate 1.
- "doesnt seem to spin as fast", 1260s that do not count: as Skate 1. An ollie off a roof, 2.8 s of air, stick held: 894 degrees plain, 889 and 892 with a right and a left grab, counted 878 to 880 (a 900);
  Skate 1's formula with the disc's numbers gives 880. Skate 3's set turns 844 in the same air. A 1260 counts from 1180 degrees, which takes 4.0 s of air after an ollie, 4.7 s without one.
- Joined with GitHub main 8495a10e, then 28c3dbe1. With the kush pop fix on the second: built, 309 tests, stock gate 21 of 21, grinds 31 of 42 (29 before), the same spins (the 900s count).
  Launcher tests: 420 of 421; `test_grid_cards_share_out_the_row_and_list_rows_fill_it` fails now and then with the same code (the launcher is not touched here), and one run ended in a crash of the test program.
  NOT checked: a Spot Battle played online, the spins on a vert ramp.
- Joined with main adb53742 (2027-01-01 evening; this branch is not in main): full build, 312 tests, launcher 463 passed and 5 skipped. Render Video plays the recorded frames now, so a demo whose physics
  this PC cannot skate should render too (by the code, not tried); Validate and Export to Blender still say why they cannot. The stock gate passes on
  test build 263359, this branch's physics with main c46b804a (21 of 21 the same); what main brought after that, up to adb53742, changes nothing in src/ and has had no gate run. Skate 1's tricks measured again after the kush pop fix (`PHYSICS_THREE_GAMES_MEASURED.md`): ollies and
  flips rise 1 to 2 % higher, a flick out of a revert flies 3.20 and 1.97 m instead of a fall, the pumped quarter pipe is lower, 0.83 m against 0.95 (one ride each, cause not looked for).
  NOT done yet, held back for a playtest build: the switch in the middle of a ride, falls, demos, first steps, quarter pipe, the city ride and Skate 2's tricks on this join.

RTX 50 CARD LOST AT THE FIRST WORLD FRAMES, AGAIN (2027-01-01, branch `rtx50-world-reads` on CE main 172c8a7c, worktree `.CLAUDE WORKSPACES\skate3-ce-clothes`,
  session performance bugs; user sent GitHub issue 44: "vk fences bug again"; merged into CE main 2027-01-01; not pushed)
- RTX 5070 Ti, build 955708: `vkWaitForFences` -4 after four world frames; the driver's fault report names an invalid instruction pointer. v.0.5.1 took the
  textures' own mips out of the skaters' program switch for these cards; the world's still had 222 reads and 2 derivatives in it.
- Fix 1, certain: after such a loss the next start is meant to stay on the base map shaders. It never did when Windows was slow to say that the card was lost
  (ten seconds, the limit is five). It counts to the last frame handed to the card now.
- Fix 2, the likely cause: on RTX 50 cards only, every world texture's step is worked out before the switch (map.frag `s3_early_mips`, constant 14,
  written by tools/generate_world_shader.py). `SKATE3_EARLY_MIPS=1` / `0` forces it on / off on any card. research/SHADER_LEAN.md end of section 37.
- Checked: full build without warnings, ctest 299 of 299 (without world_query_candidate), `python tools/test_generate_world_shader.py`; on an RTX 4070 Ti
  Super the new reads forced on, against the old ones: University at the player's own spot with
  the report's settings (validation layer silent, the same shader set as in the report) and at the spawn in night rain: the same to the eye, at most 0.03 % of the
  pixels differ by more than 8 of 255. DownTown, Skate 1 and San Vanelona (Skate 2) in night rain: the same too, validation layer silent.
- Checked on the merged code (4643b610): full build without warnings, ctest 301 of 301 (without world_query_candidate).
- NOT checked: an RTX 50 card (none here): an owner has to confirm (asked on the issue). What the new reads cost in speed. Glass and other cube maps by day. That the reads are the cause is inferred from v.0.5.1, not shown.

GHOST SECONDS IN THE CHALLENGE MAKER (2027-01-01, branch `ghost-seconds` on CE main 172c8a7c, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session
  "CE New Mods"; user: "make it so in the challenge builder you can decide to add ghost seconds in or not on like session and manual revert"; GitHub issue 40)
- Ghost seconds = the 2 s Skate 3 gives a Spot Battle's turn after its timer. Pack challenges always cut them (user, 2026-12-14). The editor's Details now
  have Ghost Seconds On / Off for a Session Spot, manual map and revert map; Off at first, so nothing made before changes.
- In the pack file: `"ghost_seconds": true`. Party Play and online both read it (`Host::cut_at_timer`); it is in the online key, so players with and without it
  do not meet. docs/MODDING.md "Challenge packs", research/modding/CUSTOM_CHALLENGES.md.
- Checks: `party_play_host_ready` plays 5 s pack challenges of the three types on the real graph: every run, the last too, is 5.0 s without and 7.0 s with. The button seen in a hidden
  editor run (Session Spot, Revert Map; none for a 1 Up) and in the saved file; 300 of 300 tests on main 0e962538. Not played in an online round.
- State: merged into CE main 2027-01-01 (user: "Merge it"), not pushed.

WATCHING SOMEONE IN AN ONLINE HALL OF MEAT, THE OTHERS IN A REPLAY (2027-01-01, branch `meat-spectate` on CE main c1ab4d11, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session bug shi; merged into CE main 2027-01-01, not pushed; user: "hall of meat spectate breaks and we can't see their points", "shadows are a
  bug when you have dynamic shadows on"; a player: "i can see players shadows skate by", "their outfits get updated in real time")
- Their points: who watches a bail now has its score on the screen, the total alone (the rows are not sent). In a round from the facts
  (online_challenge.hpp, `watched_bail`), for a spectator in a lobby or a free skate from the audio record, whose three Hall of Meat fields were sent empty.
- The view: `keep_steady` took a skater flung off at hundreds of m/s for one that flashes, hid it and threw who watched back on their own skater for four
  seconds. Going somewhere fast is no flash now; only to and fro is (ten times a second for the skater, its head and its board). A camera that does
  flash stands still where it last was steady, and the view stays with the watched player while their skater is hidden.
- The others in the Replay Editor: the soft shade under their boards stood at the live boards, and a look changed while it was open went on the recorded
  skater. Both are the recording's now (research/REPLAY_EDITOR.md section 8).
- The Game row's help text on the Online Challenge Map and in Party Play's Versus Options ran out of its box: the list of games is gone from it.
- Checked: full build, 300 tests pass (4 skipped: discs). Two hidden games on a local server: six bails in a row, both see the other's score count up and
  go once; the old build showed lone shades in the editor, this one none, and the looks go back with the timeline. 139 saved clips (272,000 frames)
  through the real `keep_steady`: ordinary play never held, the clip "Crazy bail bug" keeps its skater and its view (before: both gone for 220 frames).
- NOT checked: the join with `online-turn-skips` (clean, both touch online_challenge.hpp) is not built; a real Hall of Meat bail that broke the view (none
  was sent; found from a saved online clip that did it); a video rendered across a change of outfit, where a few frames can be without that skater.

NOBODY'S TURN IS SKIPPED WHEN SOMEBODY LEAVES OR COMES BACK (2027-01-01, branch `online-turn-skips` on CE main 172c8a7c, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`,
  session Online; user: "also sometimes it just skips peoples rounds especially when someone rejoins a session while its running"; merged into CE main 2027-01-01; not pushed)
- The fault is in Skate 3's own scripts: the online 1-Up, and the Spot Battle where it runs on Skate 3's script. Skate 2's scripts do not have it.
- 1-Up: when the runner leaves, the script also takes the next player out of the round, and out of the whole 1-Up. Five such cases, all in
  research/ONLINE.md "Turns kept when somebody leaves, joins or comes back".
- Spot Battle: after somebody joined or came back, players who had gone went again, and the last run ended in the loading screen without its 2 s.
- `kOneUpLeaverSource` and `kTu3SpotBattleEndSource` (missions/src/skate2_challenge.cpp); a leave is delivered before that tick's timers (online_challenge.hpp).
- ONLY WHEN EVERY GAME IN THE ROUND HAS IT: each says so in its tick 0 notes; with a V.0.5.5 game or the Rust port in the round the old turns stay, the
  same for all. The log says "turns after a leave or a join: kept" or "the game's own". No server change.
- Checked: new ctest `online_turns` (about 1,460 games with a leave, a join or both at every part of a run: nobody skipped; with the old rule hundreds are),
  `online_round_load_retail` (three games' 1-Up, the runner leaves), full build (one old warning, mixmap_runtime.hpp), ctest 300 of 300;
  console players on a local server (1-Up and Spot Battle, the runner vanishes and signs in again, one with an older game): right order, same states.
- NOT checked: the whole game with a window, over the internet, a 1-Up / Spot Battle with more than four players, team games (they keep the old rule).
- Left: the Rust port runs the same Skate 3 1-Up script; the fix would have to go there too before its players have it.

A PLUGIN MOD CAN HAVE A PAGE IN THE LAUNCHER (2027-01-01, branch `claude/relaxed-haslett-550f76`, a side session of "Core: S3CE"). research/modding/PLUGINS.md "A page in the launcher".
- A plugin pack with a signed `mod/launcher_page.py` has a button in the sidebar while it is installed (launcher/gui/mod_pages.py, main_window.py `_show_mod_pages`). Without such a pack nothing changes.
- Checked: every launcher test (426 with the 6 new ones; the four about window sizes need a real screen, offscreen they fail with and without this), and a real pack in the real window.
- State: on main. In players' hands with the next launcher release.

GITHUB'S 21 COMMITS JOINED, AND TAGS OVER THE SKATERS (2027-01-01, branch `join-github-jan01` on CE main 172c8a7c + GitHub main 28c3dbe1;
  merged into CE main 2027-01-01; not pushed)
- The join: ten clashes, all in the ray tracing and the notes. Ray Quality's half and quarter size reflection passes read the surface's bumps, grain and
  gloss as the full-size one does; wet ground keeps its own look. Two renderer performance switches moved to free bits (research/PERFORMANCE.md).
- Skater tags: a mod option (replay/demo mod_options.hpp, a list that can be added to) can have a tag. Its name stands over the skater while it is on, drawn with
  him and kept inside the picture while he is in it: live, in the Replay Editor, in videos (Skater Only and its mask too), and over other players online. None of the
  built-in options has one. Demos: research/DEMO_FILES.md; online: two bits of the flags word, research/ONLINE.md. `tools/deck_viewer/ride_points.hpp`: your own PC's additions.
- Checked: full build, 300 of 300 tests (without world_query_candidate; Skate 1 and 2 discs there). Hidden on University, 1080p, ray quality High: night in the
  rain and day against the exe before the join, at most 0.3 of 255 apart in the mean, no mirror on the wet ground, no dot patterns. Three PB demos of older builds
  play back bit for bit. A tag: live, in the editor, in a video, in a Skater Only video and its mask, in a demo saved and loaded again.
- NOT checked: Ray Quality Low, Medium and Ultra, AMD and Intel cards, speed, by hand in play.

OLDER INTEL CHIPS CRASHED AT EVERY START (2026-12-31, branch `intel-old-driver` on CE main 061929d1, worktree `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`,
  session bug shi; user sent GitHub issue 41; same crash as issue 30; merged into CE main 2027-01-01; not pushed)
- HD 530, Intel driver 101.2115 (the last one for 6th to 10th generation chips): the driver reads a null pointer in vkCmdBeginRendering, in the first
  shadow pass (`record_shadow_atlas`). Our call is valid; newer Intel drivers take it.
- Intel Windows drivers before 101.3000 are now drawn as a Vulkan 1.2 card without dynamic rendering: render passes, which the 1.2 mode had already
  (`dynamic_rendering_crashes`, render/vulkan_mode.hpp). Whatever the `vulkan` setting says: Vulkan 1.2 chosen by hand crashed as well, by the extension.
- Checked: full build, 298 tests pass (3 skipped: discs). This PC's UHD 770 (101.6129), hidden, with render passes: University still byte for byte the
  same as with 1.3, storm and San Vanelona drawn, validation layer silent. The driver check itself on an exe whose limit was patched to 101.9000: taken
  with `vulkan` auto and 1.3, same still.
- NOT checked: the old driver itself (an owner has to confirm), its speed. skate 3 cpp has no Vulkan 1.2 path, so it still crashes there.

SHADERS READ ONCE MORE, TWO COPIES GONE (2026-12-31, branch `shader-squeeze` on CE main 061929d1, worktree `.CLAUDE WORKSPACES\skate3-ce-clothes`, session performance bugs;
  user: "just start auditing shader code and try and optimize more shi, that includes like graphics overhaul too"; merged into CE main 2027-01-01; not pushed)
- About 9 % less card time in the rain without anti-aliasing (1.58 to 1.44 ms, University, the user's own look), 0.02 ms elsewhere. No more fps on the user's PC: the processor is the limit there.
- Kept: `perf_post_swap` (400000000000), `perf_weather_depth` (800000000000), and the signs' glow pass before the wet ground's copy. Only vk_renderer.cpp, no shader changed.
- Dropped after measuring, with numbers: opacity micromaps, the sun by the shadow map in rays, two more. research/PERFORMANCE.md section 26.
- Checked: full build without warnings, ctest 298 of 298 (without world_query_candidate); Vulkan's validation layer in the rain, with 4 x anti-aliasing and with every ray: 0 messages; stills, both on against both off: University in the rain 0.03 % of the pixels by at most 2 of 255, DownTown dry 0.001 % by 2, Skate 2 in the rain 0.005 % by 2, DownTown in the rain no more than two equal runs, University with every ray 0.05 of 255 in the mean.
- NOT checked: AMD and Intel cards, by hand in play, a gain on a slower card.

THE LAUNCHER'S TRAY CAN BE TURNED OFF (2026-12-31, branch `launcher-tray-option` on CE main 921e0cf5, worktree `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`,
  session bug shi; user: "make it so you can turn off the launcher from going to tray please"; merged into CE main 2026-12-31; not pushed)
- Settings > Launch > Launcher > Keep running in the tray (`ui.tray` in the launcher's settings.json), on as before. On: Play hides the launcher in the
  tray, and its X only ever hid it there too. Off: no icon, the window stays while the game runs, and the X really ends the launcher.
- Off, and the X pressed while the game runs: play time stops counting until the launcher is open again (the game itself goes on).
- A PC without a tray: the X ends the launcher as well (before, it stayed in memory with no way back to it).
- Checked: the launcher's tests; the real launcher (main.py) on a desktop of its own, its X pressed: off = the process ends with code 0, on = it stays.
  NOT checked: a packed launcher.exe, a real game started from it, the restart after an update with it off.

PLAYTEST 955708 (2026-12-31, CE main 62d7f989; user: "put driiftys in the build playtest as fast as possible").
  Replaces 825969, which is release V.0.5.5.
- Everything merged after 825969: the entries between this one and PLAYTEST 825969. Notes since V.0.5.5: build-dist\discord-955708.md.
- Not in it: `skate1-2-physics`, `linux-support`, `quick-pop-research`, `direct-read-inputs`, and GitHub main's 12 newest commits (df5a9f75, the undershirt under Skate 1 / 2 tops). Not pushed. A release needs its line in `other_version`.
- Joins 0.3.9 servers only. build-dist\playtest refreshed in place, signed (build-dist\sce-release-955708.sig). Not zipped.
- Checked: all 298 tests on exactly this code; the finished exe hidden: University (2,500 frames) and a 166 MB custom map pack with baked light (6 million triangles, 3,000 frames), both exit 0 and 0 validation messages. Not checked: by hand, online, AMD / Intel, frame rate.

BIG CUSTOM MAPS: FAR BLOCKS DRAWN AS ONE RUN EACH (2026-12-31, branch `custom-map-lods` on CE main bae12203, worktree
  `.CLAUDE WORKSPACES\skate3-ce-baked-maps`, session custom map LODs, started by the CE main session; user: "do build in a system for maps to have lods so if
  we do anything less risky but large map we can do it"; merged into CE main 2026-12-31; not pushed)
- Map packs already had three levels of detail per 32 m cell; on a big map the processor still paid for every far cell. Now 128 m blocks that are 128
  m away or more are drawn as one run per kind of material: the same triangles, the same picture. Built when a pack is loaded: no new pack format, old
  packs have it too. How, numbers and the price on the graphics card: research/CUSTOM_MAPS.md "The far level". `SKATE3_FAR_BLOCKS=0` = without it.
- Checked: pictures with and without it are the same in nine views (a made-up town, copies of Grind and snow sesh; only the "Compiling shaders" bar
  differs). On maps of ordinary size it makes no difference: Grind from up high (a copy, 1,687 cells) 377 frames per second with it and 370 without,
  snow sesh from above (a copy, 267 cells) 935 and 943 (medians of four runs each, in balanced order; other builds were running beside it. Earlier
  runs that always started with it on showed it a little slower: that was the order).
- Full tests on this code (228b9f98): 291 pass, 3 skip (they need discs), `other_settings` failed twice, then passed 16 of 16: Windows now and then
  refuses the rename in tools/deck_viewer/playtest_config.hpp (one try, no retry), so a setting is not saved. Not from this branch, not fixed.
- 2026-12-31, later: `custom-map-baked-light` (7c7893f8, `s3_baked_light`: a material brings its whole light in its Lightmap image) is merged into this branch,
  because a big map needs both: the live sun shadow ends 29 m from the camera. CE main is merged in as well (the one clash was two pairs of new members
  side by side in vk_renderer.cpp). Main's ray tracing leaves out every simplified level, so also the far blocks. Full tests on that merge (ed007165, main a3c78356):
  294 pass, 3 skip (they need discs), world_query_candidate left out (Malwarebytes stops it on this PC).
- Checked on a real town of 1.4 million triangles (own use, not in the repo): from high above 341 -> 412 frames per second, on its square 758 -> 738; its baked
  light in twelve places against the live light; rides from nine starts and six grinds (with the far blocks, before the light was baked).
- NOT checked: a weak graphics card; ray tracing on a map with far blocks (only read in the code). The whole map is still loaded at once: this helps the
  frame rate, not memory or loading. A `.blend` opened without packing has no levels of detail.

A SKATER WITH A MISSING ITEM KEEPS ARMS AND LEGS (2026-12-31, branch `demo-skater-legs` on CE main 06fe525a, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session
  "CE New Mods"; user: "fix the missing legs bug")
- A demo's skater wearing an item this PC lacks (a pack that is off or gone, a game that is not set up) stood without lower legs in shorts, in the editor, a re-run and a video.
- Cause: `CasSession::profile_text_here` puts default parts for what is missing and corrects the outfit again, but the record it built for that had no colours and no body name.
  TU3's GetLegForPants / GetArmForTorso look for a part in the skin's tone, found none, and took the arm and the leg away.
- Now it reads the text's colours, and what is not in it comes from the body's own parts, by the code the saved skater always had (`colours_from_body`, moved out of ensure_loaded).
- Online too: a player whose pack item is off here goes through the same function (`online_without_missing_items`).
- Checked: `cas_dlc_tests` has a skater in short pants with one item missing; it fails on the old code. Full build, 297 of 297 tests. The Party Play demo's skater that showed it, built and
  drawn as the game builds him (the waist test's software drawing): legs and arms there, the same two parts the demo names.
- NOT checked: in a running game, and a player online with an item missing here.
- State: merged into CE main 2026-12-31, "Merge it"; not pushed.

RENDER VIDEO DRAWS THE RECORDED FRAMES IN THE GAME; QUICK EXPORT IS GONE (2026-12-31, branch `render-from-frames` on CE main 17fab227, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session "CE New Mods"; user: "when rendering out just do it how quick render does but have the options
  that normal render has just rerun the state frames ... and remove quick render"). research/REPLAY_STUDIO.md section 8, docs/DEMOS.md.
- Both replay editors: Render Video (now also for the game's own recording in the regular editor) opens the same settings as before, then the running
  game draws the clip frame by frame as the editor plays it. No hidden copy, no re-run, so no run-up and no drift. Quick Export and Name Video are out.
- One writer: `EditorHost::render_video`. The picture's size, the texture filter and vsync are the video's while it runs, the player's again after.
- The Advanced Editor's MSAA choice is "at least" now: a running game cannot change its MSAA, so more than it has is drawn with supersampling.
- Different from the old Render Video: no music or city ambience in the sound (as Quick Export); the regular editor's slow motion and colours ARE in it; the ground has
  the Replay Editor's own motion blur as the editor shows it (TU3's: SetICEMatrix keeps the last frame's camera), where a re-run ride had play's picture without it.
- The HUD at the first frame: 28 passes come before it, in which the HUD alone plays the 3.5 s up to it (`EditorHost::hud_tick`), as the old render's run-up did.
- The hidden copy stays for Export to Blender, Validate, a loaded file's missing sound, `--render` on the command line and the launcher's Reel page.
- Checked, on CE main 9d596b0a merged in: full build (0 warnings), 296 of 296 tests; after that one line (`hud_tick`, a pass early), built with the replay editor's test and
  the Party Play render again. Hidden renders on the NVIDIA card, sizes and frame counts right, sound in each: the live ride from the editor's menu (1080p60), a saved demo
  (720p60: 2.2 s, the hidden copy 18.8 s for the same clip, same moments and scores), World Only with both masks, 4K without the HUD, a cancel half way (no file left, the
  game's size and filter back), the Advanced Editor's Best Quality (56 s for 1 s of 1080p60: 32 renders a frame at 4 times the pixels), a Party Play demo ("Go!", timer and score
  right from the first frame).
- CE main a3c78356 (Drifty's 95 commits) joined after that. His Ray Tracing row set the hidden copy's `--render-rays`; the running game now has `render::host_video_rays` for the
  video's length (`EditorHost::video_rays`). His Skater row needs nothing: the video draws the skater the editor shows.
- Checked on the joined code: full build, 297 of 297 tests; hidden renders again: the live ride from the menu, a Party Play demo with the replay's skater and with Mine, the same
  clip with Ray Tracing Ultra and Off (the glass mirrors, light under the roof; 3.6 to 10.1 s against 1.8 to 2.6 s for 1.8 s of 1080p60).
- Seen, not from this branch (the hidden copy draws the same): the skater of a demo whose outfit has items this PC lacks can have no lower legs under shorts. Fixed after it, entry above.
- NOT checked: by hand with a pad, AMD / Intel cards, Skate 1 / Skate 2 maps and their HUDs, keyed cameras and slow motion in a real video (tests only), a minimised window.
- State: merged into CE main 2026-12-31, "Merge it"; not pushed.

DRIFTY'S 95 COMMITS OF 12-29 TO 12-31 JOINED (2026-12-31, branch `join-drifty-dec31` from CE main 9d596b0a with GitHub main 2ca22df7, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`; user: "merge driftys commits in too"; merged into CE main 2026-12-31; not pushed)
- In: ray tracing's second and third part, light shafts by rays, the Replay Editor's Skater row, hands and legs in replays, demos dropped on the
  launcher, Skate 1's long sleeves, the replay trick name fix, Bloom as the player's own. Their entries are below.
- Both sides had reworked the ray traced reflections; joined by hand (map.frag, ray_mirror.frag, ray_shade.glsl; research/RAY_TRACING.md 10, 11):
  the shared surface search, the speed switches and the real sky from GitHub's side; bumps, gloss, weaker square on, the lamps' soft glint, no
  puddles on grass and the seasons' leaves from ours, in place of the one cone of 0.12. With rays the wet ground never marches through the screen.
- Cherry Blossom has GitHub's lighter pink, in the rays too.
- Checked: full build; all 297 tests (the three that need Skate 1's data ran with it); the launcher's tests (a drop test now answers "turn it on?");
  12 hidden stills in the user's own look, before and after, at six spots: storm at night by the lamp, wet road, wet Downtown, glass by day,
  Downtown by day, San Vanelona's stone. Same reflections and wet ground, no errors in the logs; only the blossom's pink is new.
- NOT checked: the frame time, AMD and Intel cards, played by hand, the picture in motion.

MOTION BLUR, OFF BY DEFAULT (2026-12-30, branch `motion-blur` on CE main e6f34009, worktree `.CLAUDE WORKSPACES\skate3-ce-clothes`, session performance bugs;
  user: "yo add motion blur option in the setting DO NOT TURN IT ON BY DEFAULT"; merged into CE main 2026-12-31, "Merge it"; not pushed)
- Video Settings > Graphics > Motion Blur, under Classic Effects; the launcher's Settings > Game > Display; config.ini `motion_blur = on / off`. Off until it is switched on, at once.
- HOST, not TU3's: TU3 has a motion blur in skate parks and the Replay Editor alone (`park_postfx.frag`), and Skate 1's look has its own; both stay as they were.
- `renderer/shaders/motion_blur.frag`, one full-screen pass before every bloom and last colour step (`record_motion_blur`), so all games' looks and HDR have it alike and the
  HUD stays sharp. 16 taps along each pixel's way across the screen since the previous camera (scene depth + the two cameras), half a 60th of a second long at any frame
  rate (`viewer::motion_blur_share`, classic_view.hpp), at most 6 % of the picture's height. Off: no pass, no extra depth or mark, the same picture as before.
- Characters and boards within 5 m of the camera stay sharp, none from 10 m on (TU3's and Skate 1's rule, their mark `park_char_mark.frag`).
- None on a teleport or a cut (the view over 5 m or 45 degrees away), when paused, in the Replay Editor and the menus' own scenes (they hand over no previous camera), or in a
  video rendered with several exposures (that has a real one).
- Only the camera's motion is known: a car driving past is not smeared by its own speed.
- The debug camera (F2) now tells its previous camera's real age, so Skate 1's own blur is right there too.
- Checked: full build (0 warnings), 296 of 296 tests (after main went in: 295, audio_out_tests ran dry once under load, then passed 10 of 10 alone), the launcher's settings tests (14). Hidden rides on University at the map's own spawn with the user's skater and settings
  (storm at night), the same seven ticks off, on (`--validation`: 0 messages) and with the build before: on smears ground, buildings and rails along the camera's way, the skater
  and the board stay sharp with no halo; off against the build before differs no more than two off runs of one build do (the wheels' spray and the rain are random).
  The row pictured in Video Settings > Graphics, switched on and off there: at once, both saved.
- Seen: thin rain streaks nearly vanish in a fast turn with it on (they smear with what is behind them).
- NOT checked: the fps cost (other builds were running), AMD / Intel cards, by hand in real play, Skate 1 / Skate 2 maps and HDR with it on.

VALIDATE NAMES THE OLDER VERSION A DEMO WAS MADE ON (2026-12-31, branch `demo-older-version` on CE main 1eaa33fe, worktree `.CLAUDE WORKSPACES\skate3-ce-demo-version`, a side
  session of the CE main session; user: "check why this doesnt verify as its a valid run", then "make it so if its on a older build say was on older build version x"; merged into CE main 2026-12-31, "Merge it"; NOT pushed).
- Why an honest demo failed: skated on V.0.3.4 (build 372339), checked on 825969. V.0.3.4's own exe verifies all 61,080 ticks; the physics were corrected since. research/DEMO_FILES.md
  "Validate names an older version".
- Now: "Not verified: it was recorded on an older version, V.0.3.4 (build 372339), and plays differently on this one from tick ...". Words only: still not verified, still exit code 2.
- **A new GitHub release needs its line in `other_version` (replay/demo/include/skate3/replay/demo_file.hpp)**; until then its demos say "another version (build N)".
- Checked: playtest preset built; the six demo tests (four new checks in demo_file_tests); hidden game: the V.0.3.4 demo gets the new words and exit code 2, a V.0.5.4 PB demo still verifies.
- Checked on the merged main 2f539acb: everything built, ctest 295: 292 passed, 0 failed, 3 skipped (foreign_pro_skaters, collar_fit, waist_fit).
- NOT checked: the words for a sealed file (this build had no release key, so the run said "its file says it was recorded on ..."); the popup, exit box and end notice on screen.

CLASSIC LOOK IN HUD OPTIONS, HUD STYLE GONE (2026-12-31, branch `hud-options-classic-look` from CE main 17fab227, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`; user: "classic look and hud options can be merged forsure, also the ui and camera got stuck on from og
  in the demo", then "it didnt show the hud in replay only in a render"; merged into CE main 2026-12-31, "Merge it"; not pushed)
- Game Settings > Mods > HUD Options holds Classic Look (Look, HUD, Colours, Effects, Camera), HUD Colours and Movable HUD; the launcher's too. HUD Style
  is gone: Classic Look's HUD row did the same. A Skate 1 / Skate 2 pick made in HUD Style is moved there once (`take_hud_style`), with Classic Look
  switched on and its camera left at Skate 3's; `hud_style` in an older config.ini is read for that and dropped.
- The render: Render Video starts a second copy of the game, which reads Classic Look's picks from its saved file. Saved before `mouse-scroll` they are
  not readable (`b:1`), so that copy fell back to Match Map: Skate 1's HUD and camera in the video, Skate 3's in the game and the replay. The save
  itself was fixed in `mouse-scroll`; a player whose picks were saved before that picks once more. No code for it here.
- A copy that plays the ride again also films with this game's own camera settings, not the recorded camera. Left as it is: branch `render-from-frames`
  has Render Video draw the editor's recorded frames instead. The launcher's export and Export to Blender still play the ride again.
- Checked, 2026-12-31: builds without warnings; mods_builtin (with the Skate 1 and Skate 2 files), classic_look, playtest_config_exposure,
  camera_skate1, camera_skate2; the launcher's test_mods_ui. Hidden runs: an old HUD Style pick is moved; a demo of another map opened in the Replay
  Editor and left again leaves nothing behind on the HUD or the camera (its last score fades after a moment). A hidden render on the Skate 1 map comes
  out with Skate 1's HUD and camera with `b:1` picks and with Skate 3's with readable ones.
- NOT checked: the user's own render that showed it (none of the saved videos has it); the launcher's page on screen.

A CRASH LEAVES A REPORT AND OPENS A WINDOW; THE PLAYER DECIDES WHAT IS SENT (2026-12-31, branch `crash-reports` on CE main e6f34009, worktree `.CLAUDE WORKSPACES\skate3-ce-crash-reports`,
  session Scope Sentry, with pull request 33 by daytryan merged into it; user: "i want to be able to allow the user to decide to send logs dont want it forced", "dont do sentry do it
  inhouse", "ye join em ... check his code too ... remove his tests"; merged into CE main 2026-12-31, "Merge it"; NOT pushed, nothing written on the pull request). docs/CRASH_REPORTS.md.
- daytryan's: the game writes gamedata\crash-reports\crash-<time>.txt (every thread's stack, registers, loaded files, mods, the log), also for a crash Windows ends at once and for a freeze (a
  small second copy of the game watches), the cleaning of names, chat and folders, and the window.
- Added: Send on GitHub (opens GitHub's own page filled in and copies the report; the player presses Submit), the box for what the player was doing, the tick that turns the window off,
  Settings > Launch > Report a problem, a SPEED line in every log each 10 s, no chat or lobby codes in the log at all. No key or account of ours anywhere.
- Changed in daytryan's: his tests are out (user; one played Windows' error sound), testers' zips no longer take gamedata\crash-reports and last_run-2.log along (they would have), the window does not resize
  from its edges (main has a new way for that; it maximises), crash_names.py also reads skate.3.exe, the map is made for the playtest build only.
- His code was read in full before it ran: no network, no registry; it starts only the game, launcher.exe and Windows' own wevtutil, and writes only its reports and the log.
- Test: launcher/tests/test_real_crash.py and tools/crash_game.py rip memory out of the real, hidden game (user: "force a crash by ripping a bunch of memory out at runtime").
- `local/crash-maps/<build>.map.gz` (7 MB each, kept by make_playtest.py) turns a report's addresses into function names: keep it for every build that goes out, never ship it.
- Fixed in daytryan's: its Windows calls took plain paths, so in a folder of over 260 letters no report could be written (ctest long_paths_runtime_opens failed on it): `install` makes folder and log long once,
  and long_paths_check leaves crash_report.cpp's Windows calls out for that reason.
- Each part of a report stands on its own (`part` in crash_report.cpp): with memory gone one that fails costs only itself. A report without a place takes it from the game's own CRASH line.
- Checked in the real, hidden, silent game (packed build 111111): memory ripped out at 0.1, 2, 25 and 100 % and an end from outside: the window opened 5 of 5 (test_real_crash.py); of the
  four memory crashes the game wrote two reports itself and the watcher two, on the final build (what is left to write with is chance). Started without a launcher the
  game opened the packed launcher.exe's crash window by itself, once, after a memory crash (3 of 3) and after a freeze of 25 s ended as Task Manager does. crash_names.py names the functions of a report. No
  Windows user name or drive path in any of the reports. test_report.py 10 of 10; the launcher's other tests passed after the join (window sizes on a desktop of their own).
- Tests on the final build: ctest 296, 0 failed, 3 skipped for want of the discs (foreign_pro_skaters, collar_fit, waist_fit). Launcher: 448 passed, 5 skipped, 4 window size tests failed without a
  screen (test_ui_scale 3, test_cosmetic_builder 1); the four passed on a desktop of their own.
- The merged code (1eaa33fe, main 6cef07b3 in it) built and tested again, 2026-12-31: ctest 296, 0 failed, the same 3 skipped; launcher 449 passed, the same 4 need a screen; five real crashes 5 of 5
  (three written by the game with stack and place, two by the watcher). HUD Options (9eb0e930) came into main after that and is NOT in these runs.
- Open, a limit: with all of its memory gone (2.2 GB) the game can end before it or Windows writes anything; that report has the log and the error code but no place (1 of 2 such runs).
- NOT checked: Send on GitHub up to a real issue (it would be public), AMD or Intel cards, Windows 10, a crash while online, a crash of a player's own PC.

CUSTOM ITEMS ONLINE UP TO 30 MB AND 200,000 TRIANGLES (2026-12-30, branch `online-item-limits` on top of `replay-editor-names`, CE main bae12203 in it, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`; server: Rust port branch `item-limits` on Wispp's 4e1edbf, worktree `.CLAUDE WORKSPACES\skate2-item-limits`; session "Online";
  user: "up the limit to 30mb and like 200k tris and make it so the user can modify that in the launcher"; merged into CE main 2026-12-31 on the user's word, not pushed; the server branch `item-limits`: PR 59 to Wispp, opened 2026-12-31, https://github.com/skate6743/skate2-rust-port/pull/59)
- An item: 30 MiB (was 8), a mesh 200,000 triangles and 300,000 points (65,536 and 65,535), a player's items 64 MiB (32). A full character: 200,000 triangles (was 50,000 points). research/ONLINE.md "Bigger custom items".
- NEEDS THE NEW SERVER for single items: older games leave a server at a manifest past the old sizes and older servers drop who sends one, so the new sizes hold only where the server grants feature bit 4 (value 16). On today's server this game keeps to the old ones. Characters go up to 200,000 triangles on today's server too, between updated games.
- Launcher, Settings > Game > Online: Largest custom item (1 to 30 MB) and Most triangles in a custom item (1,000 to 200,000), what this player's game loads of others' items and characters (`online_custom_item_mb`, `online_custom_mesh_triangles`). A bigger one shows as the game's own item, or the default skater.
- The items a player shares are now all held to the 24 items and the sum (before, pack items past them made the game throw). An item its owner cannot send yet is asked for up to 5 times (was 3).
- Cosmetic Tools add-on: warns past 200,000 triangles.
- A full character past one part is now cut by height: cut in the file's own order, a scattered 176,000 triangle one shared so many points between its parts that receivers refused it.
- Checked, 2026-12-31: the game builds without warnings; online_net, online_play_pose, online_boundary, playtest_config_exposure, full_character, custom_cosmetics, no_new_private_reads, challenge_map_panel, help_overlay, the launcher's settings tests, the add-on's headless tests and the server's 236 tests pass.
- Checked with players on local servers: on the new one a 24 MB item of 200,000 triangles arrives in 35 s, a player set to 10 MB never asks for it, one set to 100,000 triangles does not use it, the game from before hears only of the small item and stays in; on the 0.3.9 server everyone keeps to the old sizes and stays in. A hidden game and a second player each got the other's 176,256 triangle shirt (7.3 MB); the game built that skater in under a second. A 176,256 triangle character comes back whole, a 705,024 triangle one is not sent.
- NOT checked: a 30 MB item between two real PCs, several big ones at once, fps with many of them in view. The server's allowance (512 MB an hour and address, 40 GB a day) is spent by about 1,365 sends of 30 MB a day.

NO PLAYER NAMES IN THE REPLAY EDITOR (2026-12-30, branch `replay-editor-names` on CE main accb1d0f, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`, session "Online";
  user: "when in replay editor hide all player names please too, and then renable when you exit"; merged into CE main 2026-12-31 with the entry above, not pushed)
- In an online free skate, the only place the editor opens online: while it is open, no names over the other players, no player box and no "X joined" lines, whatever its
  HUD row says. All back as it closes. A round's scoreboard in a loaded demo stays (the HUD row turns that off). research/REPLAY_EDITOR.md section 8.
- Checked, 2026-12-31: a hidden game in a free skate with a second player in view: name and player box there before, both gone in the instant replay and in the timeline, back after leaving.

LAUNCHER SETTINGS PAGE: THE GAME'S FIRST CHANGE TO AN OLDER config.ini SHOWS (2026-12-30, branch `launcher-old-value` on CE main c441bbfa; worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session CE New Mods; user: "Fix it"; merged into CE main, "Merge it"; not pushed)
- The first time the page opens a file that lacks keys it adds them. That save came before the watch, so nobody told it, and `_own_write` stayed set and swallowed the game's next
  change. It is set only when the file is watched already.
- Checked: the test (told_after) fails on the old code; an old file arriving while the page is open, written in place and swapped in; all launcher tests.

MENUS: SCROLL BARS BY MOUSE, SMOOTH SCROLL, LT / RT TABS; CLASSIC LOOK STAYS (2026-12-30, branch `mouse-scroll` from CE main a4f4794f, worktree
  .CLAUDE WORKSPACES\skate3-ce-old-city-doors; user: "you cant click a scrollbar to move also make it when using keyboard stuff do
  smooth scroll, but still do snappy with controller"; a player: "menus where it tells you to use your trigger to tab over wont work")
- A list's scroll bar is dragged by its thumb or by a press on its track, in the game's own menus and in ours. The wheel over a list with
  a bar scrolls the list; the highlight comes back under the cursor afterwards. research/MENU_MOUSE.md has how and where.
- Lists glide on the keyboard, the wheel and a dragged bar, and jump a row on a controller as before. Drawing only (assets/list_glide.hpp):
  the list itself and what a click hits are at the new rows at once.
- LT / RT turn the tabs of every menu (Music Player, the profile ...), as their pictures say; before, only the challenge map's. The
  bumpers still do too. Not in Edit Skater (they turn the skater), the park editor and the Replay Editor.
- Classic Look keeps its picks after a map change (user: "classic look doesnt stay on when switching map either"): its rows' picks were
  saved as a flag (`look b:1`: a `const char*` goes to Storage::set's bool), and every map starts the mods again from what they saved,
  so each one was Match Map / Same as Look again. Storage::set now takes a `const char*` as text. Picks saved before are not readable:
  pick once more. HUD Style was right already.
- Tests: skate3_menu_mouse_tests (glide_tests, bar_tests), skate3_mods_check (Classic Look on the next map).
- Checked: ten tests (menu mouse, chat, tournaments, feed, records, Realistic Mod, both replay ones, classic_look, mods_builtin); hidden runs
  with pictures: the challenge map's list by its bar, the wheel, a held key (glides) and a held pad button (jumps); LT / RT / RB in the
  Music Player; a map started with a saved Skate 2 pick has Skate 2's HUD and camera. Test build 423452, "Smooth Scroll".
- NOT checked in a run: the bars of the feed, chat, records, PBs, tournaments, Realistic Mod and the Replay Editor (tests only), LT / RT in the
  profile, a map change by hand with Classic Look on, a real mouse. skate 3 cpp has the same LT / RT fault, not fixed there.
- State: merged into CE main 2026-12-30 (user: "Merge it"), not pushed.

THE LAUNCHER NO LONGER CRASHES WHEN A WATCHED FILE CHANGES AS ITS PANEL OR WINDOW GOES (2026-12-30, branch `launcher-panel-crash` on CE main bae12203;
  worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session CE New Mods; user: "Fix the crash"; merged into CE main 2026-12-30, "Merge it"; not pushed)
- Both file watchers (config.ini in the settings panel, the data / profiles / mods folders in the main window) called a lambda. Qt tells a change late, from its own thread;
  with the panel or window gone by then, Python had cleared the lambda: 0xC0000005. Both now start their timer directly, so Qt drops the late call. "Not while a mod goes in"
  moved to `MainWindow._folders_changed`. New watchers: connect to the timer's `start`, never to a lambda.
- Checked: old code crashes on the first panel and the first window, every time; fixed: about 150 panels and 287 windows a run without one. Two new tests (told_after) crash the
  old code and pass now.
- FOUND, fixed after it (entry above): the first time a panel opens a config.ini that lacks keys, it adds them and then misses the game's next change to the file, once (`_own_write` stays set: the
  watch starts after that save). The panel shows the old value until the change after that.

THE LAUNCHER CAN BE RESIZED FROM ANY EDGE OR CORNER (2026-12-30, branch `launcher-resize` on CE main bc3e7854, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session CE New Mods; user: "allow the launcher to be resized btw"; merged into CE main 2026-12-30, "Merge it"; not pushed)
- The window draws its own frame. It could be resized before, but no arrow ever showed, and a press only counted where it reached the window itself (not over a list or button).
  Now it answers Windows' question where the border is (`MainWindow.nativeEvent`, `_border_at`: 7 px in, corners 16 px along), so Windows shows the arrows and does the
  resizing. `begin_edge_resize` is gone. Smallest size 960x620 as before; the size is kept for the next start as before.
- Home's scroll bar in a very short window lies on that border: there the bar keeps the mouse.
- Not done: Windows' own snapping (Win + arrows, dragging to a screen's edge) still does nothing; it needs a window with a Windows frame.
- Checked: on a private desktop, never on the user's screen (session notes, launcher-resize\drag.py): every edge, corner and arrow on all 11 pages, real drags out and
  back in to the smallest size, maximised, a window on a screen left of the main one; pictures of all pages at 960x620 and 1900x1200. Launcher tests: all pass, except
  the crash below.
- NOT checked: with a real mouse; at 125 % and more display scaling (only the numbers).
- FOUND, not fixed, on main too: the launcher crashes when config.ini changes just as its settings panel is closed (game_settings_panel.py, `watcher.fileChanged.connect(lambda ...)`:
  the lambda is called after Python cleared it; fixed, see above). It made two of about 15 test runs die here (0xC0000005); launcher-resize\stale2.py forces it on main 3 of 3 times.

BLENDER ADD-ONS WITHOUT THIS PC'S PATHS (2026-12-30, on CE main bc3e7854; user: "Clean both")
- The skater files inside both add-ons' zips (`data/skater.blend`, `data/skaters.blend`) held the folders they were made in, user folder included. New
  `tools/blender/drop_paths.py`, run by `build_cosmetic_kit.ps1`, cuts every path under a user's folder to its file name and fails if one is left.
- Remade: `build-dist\blender plugins\` (both), `build-dist\skate3_map_tools.zip`, `.TESTING BUILDS\skate3_map_tools.zip`; the main checkout's
  `tools/blender/skate3_map_tools/data/skater.blend`, which the next playtest packs. The cosmetics zip there was from 2026-12-08: now main's code.
- Checked: pictures and meshes the same as before; from the zips, map add-on 20 of 20 and cosmetics add-on 85 of 85 in Blender 4.2 and 5.2.
- NOT checked: build_cosmetic_kit.ps1 from start to end (only the new step).

HD TEXTURES FOR SKATE IT'S 14 MAPS (2026-12-30, branch `hd-textures-skate-it` on CE main accb1d0f, worktree `.CLAUDE WORKSPACES\skate3-ce-hd-skate-it`;
  user: "Start"; merged into CE main 2026-12-30, "Merge it"; not pushed)
- `Skate It HD textures.sce`, 283 MB, in build-dist\Distributable mods\other: 1,015 colour textures of the maps at 4x, opened by the player's own Skate It files alone. It
  needs a build with this branch: before it the game did not look for larger pictures on these maps.
- Code: the Skate It loader asks the packs (`hd::best`, world_district.cpp); `skate3_hd_textures` list / dump / pack read the decrypted image or the folder; the upscaler waits for
  `skate.3.exe` too (the release's name), not only `skate 3.exe`.
- Checked: all pictures against their originals; ctest 295 of 295 (the three that need discs, and `skate_it_world` with the real disc, run on their own); launcher tests 430; `upscale.py self-check`;
  the .sce installed, on and off through the launcher's own code; all 14 maps load with the pack at their spawn; three maps with and without; four 22 s rides in Paris, about 1000 fps both ways.
- NOT checked: riding around by hand, away from the spawns; travel between maps; online; a card with little memory. One Plan B run took 63 s to close (its first frame came at 11 s);
  two more took 12 and 14 s, the cause was not found. One run of the upscaler died by itself (python, 0xc000070a) and went on after a restart.
- How it is made, numbers: research/modding/HD_TEXTURES.md "Skate It".

DEMO FILES: ONE MORE LINE A SECOND (2027-01-01, branch `claude/relaxed-haslett-550f76`, a side session of "Core: S3CE"). research/DEMO_FILES.md "The beat line".
- A run keeps one `beat` event about once a second; the seal covers it, a playback does nothing with it. Older builds skip it: tried with the readers of c9a810ef^, v.0.5.2 and V.0.5.5.
- The check (`--demo-verify`, Validate) says when a demo was made with the TAS tools (`set tas 1`). The verdict and the exit code are as before.
- Checked on 4b8b1368: full build, ctest 298 of 298 (-E world_query_candidate); hidden University rides recorded and verified (2522 ticks), one with a pause, one at 200 ms a frame;
  a demo of 2026-12-25 still verifies; Validate in the Replay Editor.
- NOT checked: HDR, the playtest build, and a build together with e654a3ce (queued). State: on main.
SKATE 1'S BOARDS ARE THE RIGHT WAY UP (2027-01-01, branch `claude/s1-boards-way-round-8ca046`, a side session of "Core: S3CE"; user: "the skate 1 boards are
  upside down"). research/CREATE_A_SKATER.md "Skate 1's boards were upside down".
- Skate 1's decks have their graphic half a turn round on the map; the game laid it on Skate 3's deck as it was, so every Skate 1 graphic was end for end
  (Edit Skater, on the street, online, replays). `turn_skate1_deck` turns it. Skate 2's own decks were right.
- The pros' boards in Edit Skater had a rule that turned all of Skate 1's and 30 of Skate 2's and Skate 3's the wrong way (`marquee_deck_texture`): gone.
- 63 of those pros' boards stood on their head in the menu's pictures: turned, and the picture tool takes decks nose first as the game's own are.
- Saved skaters are built again by themselves (`foreign_cosmetics_build_version` 13: a branch that raises it too needs the higher one plus one). HD packs still fit.
- Checked from the game files alone: every deck and pros' board mesh of the three games, 145 pros' boards drawn from their own meshes, 53 Skate 1 decks with the turn (each where its
  own game has it; with the old code none was).
- NOT checked yet, queued in the shared queue: that it compiles, the tests (new: `puppet_board`'s graphics, `foreign_cosmetics`, `hd_textures`), pictures in the running game, online, an
  HD pack's deck in the game.
- State: on main by the user's word (2027-01-01, "just push it"), before it was built.
NO WHITE VEIL OF SUN BEAMS WITH RAYS ON (2027-01-01, branch `claude/ray-tracing-7eb622`; side session of Core: S3CE; user: "re work all the current presets in order to make them look good with
  rtx on and off", "push what we got"). research/RAY_TRACING.md 8.
- All 25 presets drawn with rays on and off: the daytime ones lost the far houses toward the sun. `ray_shafts.frag`: the sun's light in the air covers at most 0.2 of the picture (half before).
- Checked: full build on a8e51956 (so Skate 1's boards and the demo beat with it) and ctest 298 of 298, 2027-01-01, beside the user's game; Spring Morning and Misty Dawn drawn with the limit (a build of 8495a10e).
- NOT checked: the other daytime presets with the limit, thin beams between trees, fps (one line of shader more). No preset file changed.

RAY QUALITY'S LEVELS DIFFER IN SPEED, MAPS LOAD FASTER WITH RAYS ON (2027-01-01, branch `claude/ray-tracing-7eb622`; side session of Core: S3CE; user: "do a full proformance audit of the ray
  tracing system and make the low mid high presets make an actuall dif in prof", then "do more"). research/RAY_TRACING.md 2, 6 and 9.
- High / Medium / Low at 2560 x 1440, everything on, dusk, still camera: University 106 / 144 / 162 fps (before 93 / 93), San Vanelona 91 / 143 / 171 (76 / 79), Industrial 117 / 174 / 193 (98 / 101).
  Low and Medium trace at half, a third or a quarter of the size and make the picture even again; High only lost work nobody sees. Ultra and rendered videos have none of it.
- A map's structures and the ray programs are made behind the loading screen; the first frame stands still 0.12 s at University (0.63) and 0.3 in San Vanelona (1.5), and no more 3 s after an update.
- Checked: full build, ctest 298 of 298, four maps loaded twice, the validation layer with synchronisation (no message), 42 still pictures and 40 rides against the old Medium (no more flicker; the builds before the last loading fix, the last 18 and 12 with these shaders), settled pictures over
  time by day, two readers through the whole change (they found a crash in the first load; mended and tested).
- NOT checked: any card but the RTX 3070, HDR, Party Play, a rendered video, snow, play by hand. Open: one ray pass slowed down half way in two of the comparison runs, never in a plain run (RAY_TRACING.md 6).
- Left for later: San Vanelona's list of sign lights is made anew every 4 m (2 to 3 ms of the processor); three waits for the card when another player's skater joins with rays on.

THE ERIC SHIRT: NO T-SHIRT THROUGH IT, AND WORN OPEN (2026-12-29, branch `claude/eric-shirt-open-e8b406`, a side session of "Core: S3CE"; user, with two pictures: "fix this and make it
  openable pls"). research/CREATE_A_SKATER.md "The undershirt came through".
- Skate 3's undershirt goes behind the Skate 1 / Skate 2 top worn over it (`tuck_undershirt`, `trim_undershirt`): Eric, Alex Chalmers, Fabio, Seb, Jerry Hsu and Skate 2's ten open tops. Skate 1's
  pros' tops and Skate 2's open ones swell with Body Shape as Skate 3's long tee: no ledges, no belly through the front.
- Edit Clothing > Wear Style on the Eric Shirt: Option 2 is worn open, on Skate 3's own open shirt, with the Undershirt row. Not Skate 1's other 23 button shirts (their pictures are laid out differently).
- Merged with the sleeves (`claude/s1-shirt-collars-d63a3c`, fefda7fc), their work untouched; their `collar_fit` leaves the open style out. `foreign_cosmetics_build_version` 12.
- Checked with single files built against another worktree's libraries: ctests `undershirt_fit` (new) and `collar_fit`, all tops before and after drawn and looked at, Skate 3's own the same to the bit.
- On main 79ec4c49 (2026-12-31): the changed files compile without a warning; ctests `undershirt_fit`, `collar_fit` and `waist_fit` pass, linked with the ray tracing worktree's libraries.
- NOT checked yet, queued in the shared queue (`build/eric/all.sh`): the full build, the full test run, pictures in the running game, the Wear Style and Undershirt rows in Edit Skater, a ride (the open shirt's cloth).
- State: on main by the user's word (2026-12-31, "fire just push now"), before its full build and before it was seen in the game.

RAY TRACING, THIRD ROUND OF SPEED-UPS (2026-12-31, branch `claude/ray-tracing-7eb622`; side session of Core: S3CE; user: "push any new optimisations", "push it")
- Built and tested whole (3a0cae2a, 2026-12-31 14:32): full build without an error, ctest 297 of 297. That is also the first whole test of what went to main unbuilt today: no cube map under ray traced
  reflections (issue 37), Skate 1's sleeves with the trick name fix, the speed-ups below. The wet ground's second lamp post (issue 37) is repaired in it: no march through the screen where the rays know the answer.
- Done 2026-12-31 evening: the timings and the flicker rides (section 9), sea, wall, canal, trees and snow with and without the speed-ups (the same picture).
- Traced reflections turn the cube maps off by themselves (c0dfb08d; user: "auto turn off the cubemap reflections", issue 37; section 10). Built and tested whole as 74575864 (2026-12-31 18:29): ctest 297 of 297;
  the issue 37 chat read it through and takes the pictures (dropped objects, glasses, a waterfall).
- In, each with its switch (`PerfBit`, research/RAY_TRACING.md 9): Industrial's sea mirrored once, not twice (also with the rays off); with rays no planar water picture while no water is in sight
  (VK_EXT_conditional_rendering, where the card has it); the Christmas trees' depth first; the signs' list walked with less work.
- On since the rides showed no added flicker (82c077c8): rough reflections by one ray for 2 x 2 pixels. Off again: the passes with no wait between them (they cost time). The wet ground by the last frame's picture stays off
  (it saves nothing, two blind readers split on its look).
- 82c077c8 also: the skater takes the colour of a closed place's light (a red tunnel), dust and the cigarette's smoke take a custom sky's light (they stayed at full daylight at night), a video set to "as in the game" sends all its rays.
- 82c077c8 built and tested whole (2026-12-31 20:01): ctest 298 of 298, Eric's shirt (df5a9f75) with it. Seen in San Vanelona's red tunnel at night: the shirt takes the red, the smoke by the face stays dim (at most 101 of 255, 239 before).
- Two readers went through it before the merge; what they found is in. Reports: the hub's notes folder, `rt-deep-dive\hunt-2026-12-31`.
- With it: Skate 1's long sleeves and the replay trick name fix (459e1d90, built and tested on 5a86d4cb: 296 of 296; their pictures are still to come). Their own entries are below.

NO CUBE MAP UNDER RAY TRACED REFLECTIONS (2026-12-31, branch `claude/rt-cube-maps-3d1578`, side session of Core: S3CE; GitHub issue 37; user: "can u fix this pls before the
  next update", then "push")
- Where a reflection's ray met nothing, the reflection source's cube map (Live, Baked or Game) stayed there, with a second, wrong street in it. Now that ray shows the sky: a cube of the
  map's sky alone, drawn as the scene draws it (`ray_sky_image`, `record_reflection` with `sky`, `sky_cube_faces`). Glass, soft surfaces and wet ground. No new setting. research/RAY_TRACING.md 10.
- On main, built and tested with the rest of the day's ray tracing (74575864: 297 of 297). Also in it: a lamp post stood in a puddle twice (the wet ground's march over the last picture lay on the rays' answer).
- Looked at in hidden pictures: University's glass tower, glass roof and puddles, day and night, San Vanelona, Industrial: Live, Baked and Game are nearly the same picture now. No cost measured: 12.5 to 13.0 ms a frame
  against 12.8 to 13.5 before (2560x1440, High, one run each, about 0.3 ms of noise). A moving camera flickers no more than before. Ray tracing off: the same picture. Numbers: research/RAY_TRACING.md 10.
- Not looked at: rain falling, lightning, HDR, Render Video, a shiny dropped object (the three tried are dull).
- For `claude/rt-speed-3`: `ray_mirror.frag` writes no -1 any more and `s3_ray_mirror.a` is 0 or 1; its `lone` and `beside` lines meet these. An old `ray_mirror.spv` in a sweep shows black.

SKATE 1'S LONG SLEEVES (2026-12-29, branch `claude/s1-shirt-collars-d63a3c`, a side session of "Core: S3CE"; user, with a picture: "fix these arms look ass
  whats with the big bulge"; later a picture of Eric's shirt). research/CREATE_A_SKATER.md "Skate 1's long sleeves bulged at the forearm".
- All 21 long-sleeve tops of Skate 1, the shop's 11 and its pros' 10, on a man and a woman: the sleeve is taken in to Skate 3's thinner forearm (`take_in_sleeves`) and bends as
  Skate 3's long tee; on a pro's top only the sleeves change (`sleeves_as`). Every other Skate 1 top is the same to the byte. Eric's and Freeway's wide open cuffs are Skate 1's own.
- Checked without the game: ctest `collar_fit` (three new numbers, all 21 fail with the old code), drawn in the game's own stances, skin through the cuffs, a review by a second reader (shop tops only).
- NOT checked yet: the full build, the running game, `waist_fit`, the full test run. They wait in the shared queue for a free PC.
- Open: the pros' tops keep a ledge round the waist on a heavy skater (it was there before). Eric's T-shirt through his shirt, and wearing it open: its own chat (`claude/eric-shirt-open-e8b406`).
- State: committed on the branch, NOT pushed; the user said "push everything u havnt already", the hub pushes it once it has been seen in the game.

DROP DEMOS ON THE LAUNCHER (2026-12-31, branch `claude/launcher-drag-demos-bc5d15` on CE main 33f8ca94, side session of the CE main session;
  user: "add drag in demos into the launcher")
- `.s3demo` files dropped anywhere on the launcher's window are copied into the game's demos folder and picked on the Reel page (`reel.add`, `ReelPage.add`,
  `MainWindow.dropEvent`); saved replays (`.s3replay`) too. A taken name gets a number, one that is there already (same contents, any name, PBs too) is only
  picked, and a file that is no demo or has no end line is refused. The copy gets today's date, so it is on top here and in the game's My Replays.
- The game needs no change: `reel_list` (replay/studio/src/reel.cpp) reads the folder each time My Replays opens, by extension and header, newest date first.
- `demo_header`: a damaged "profile" line can no longer hang the launcher or give a raw Python message.
- Checked: test_reel, test_mods_ui, test_custom_maps (57 pass, two of them new); pictures of the launcher from a scratch folder. The whole launcher suite on the merge with
  b903d5d8: 420 of 420, with the test app at Windows' standard 3 lines a wheel notch.
- TRAPS: test_wheel fails on a PC whose Windows wheel setting is not 3 lines (driifty's is 10; the same on main without this change): open, the test should set
  it itself. QT_QPA_PLATFORM=offscreen has no Windows fonts, so four window-size tests fail in it: run the suite without it.
- NOT checked: a real drag from Explorer by hand; a dropped demo opened in the running game; the packed launcher.exe (not built). On main by the user's word ("Yes, push it").

RAY TRACING, SECOND PART: FASTER, LIGHT SHAFTS, SOFTER REFLECTIONS, PRESETS (2026-12-31, branch `claude/ray-tracing-7eb622`, holds `claude/rt-light-shafts-596c67` and
  `claude/rt-speed-and-rr-732d33`; side session of Core: S3CE; user: "push what we got and look for more places to optimise while keeping it looking good and no fuzz")
- Faster: University by the lights, High, 2560 x 1440: 36.0 ms a frame with every new way off, 21.2 with them, before the last two (about 3.4 ms more, each tried alone). A switch each (`PerfBit`,
  SKATE3_PERF_OFF / _ON): the table and what may cost time (40000) in research/RAY_TRACING.md 9. Decided: no upscaler, no frame generation, no Ray Reconstruction (research/UPSCALING.md).
- Light shafts: with God Rays and any ray tracing on, rays find the light in the air (`ray_shafts.frag`; section 8). driifty's test: "the fuzzing is really bad" = the signs' and bulbs' light in the air:
  taken out, "its gone good shit". A mean over the whole picture does not show such fuzz: section 8 says how to look.
- Small signs light the wall round them (4817c621, "make da signs light up as well"). A stronger light was tried and refused ("okay stop i like the old more"). OPEN: whether "the old" is 4817c621's signs
  (what is in) or the dark ones before it; asked, not answered. For the dark ones: revert 4817c621's two files.
- Stone, asphalt and tiles reflect softly, no longer like glass ("Yes, that"). Render Video has a Ray Tracing row up to Ultra (section 7). Presets after a second round of judging; Wide Sky for Big Sky.
- Checked (839055b0, with main dcc7a95c in it): the full build, the first of everything pushed on 12-31 (bloom's last change, the Replay Editor's Skater row, replays' hands and legs); ctest 296 of 296.
  Rays off against a build from before ray tracing (a locked camera; University by day, by night, in rain, with the Graphics Overhaul off, DownTown): no more apart than two runs of the old build are
  (what sways, twinkles and falls). driifty's street in San Vanelona with their own settings: no glass on dry ground. San Vanelona's own programs were in the build (WORLD_PROGRAMS without one: none).
- NOT checked: an AMD or Intel card, Vulkan 1.2, HDR, Party Play, Skate 1 and custom maps by picture; shafts by day and in rain, snow and storm; the rays-off check has no San Vanelona (no build from before
  ray tracing has Skate 1's and 2's shader programs); a last look at all 25 presets in DownTown comes after the push.
- TRAPS: a build here has no Skate 1 / 2 shader programs unless configured with SKATE1_RENDER_BIG / SKATE2_RENDER_BIG; a hidden run in San Vanelona needs SKATE1_DATA and SKATE2_DATA (the ISOs); an old ray_*.spv in
  a sweep folder reads wild addresses. Reports of both hunts for speed: the hub's notes folder, `rt-deep-dive\`.
- Next: the third round, the entry above.

HANDS AND LEGS KEEP THEIR LENGTH IN REPLAYS (2026-12-31, branch `claude/replay-stretched-hands-6683c8` on main 33f8ca94, worktree
  `.claude\worktrees\replay-stretched-hands-6683c8`, side session of Core: S3CE; user, with a picture of a palm drawn at twice its length: "also in
  replay this happens"; "right push"; on GitHub main since dcc7a95c, with the entry of the Skater row)
- On main and built: the ray tracing branch's full build with it in (839055b0), ctest 296 of 296, `replay_recorder_tests` with the new checks among them.
- NOT checked: by picture in the game, so that the flaps on the jeans are gone is by the numbers only (user: "push the fix idc that much ab testing").
- Before: a replay blended two recorded poses' skin matrices as they are. Between two ticks a fast-turning joint left its bone (four fingers 9 to
  15 cm too far out, a hand up to 83 cm off), and the thigh / shoulder helper joints lost their scale per axis on the ticks too (up to 32 cm: the
  flaps on the jeans, by the numbers). Now each joint is blended on its parent and composed again, as TU3 does (0x8278CB00).
- `replay::math::blend_pose` / `skin_rig`, `EditorHost::sample`, `DebugViewer::skins`; both editors and their exports, loaded demos, the other
  recorded skaters, the highlight reels, the PB ghost. Nothing recorded or saved changed. research/REPLAY_EDITOR.md "Two recorded poses blended".
- "STRETCHED LIMBS" (2026-12-13): this explains it in a shown demo, not on the player's own skater in live play, who is posed another way.
- Open: the recorded ticks themselves have an arm or leg bone 3 to 9 cm too long or short on .1 to 3.7 % of the ticks (the physical skater's joints
  giving way), so live play has that too; whether TU3 does is not known.

THE REPLAY EDITOR'S SKATER ROW: THE REPLAY'S SKATER OR YOUR OWN (2026-12-31, branch `claude/replay-skater-toggle-a184f5` from CE main 33f8ca94,
  with `claude/replay-stretched-hands-6683c8` 51b731cc merged in; user: "make a toggle for use custom or replay skater when viewing a demo", "just push it").
- "Skater: Replay / Mine" under HUD in the editor's menu and at the top of the Advanced Editor's Look tab, only for a demo or saved replay of another skater. It
  swaps the drawn skater in place; Quick Export, Render Video and Export to Blender follow it; the pick lasts for the game run; leaving the editor puts this
  game's skater back. A replay whose skater cannot be shown says why. Player text docs/DEMOS.md, design and numbers research/REPLAY_EDITOR.md section 7.
- No bind correction: every skater's body is bound to the same skeleton (108 pros measured, a few fingers and toes up to 8 mm off), and faces are recorded as the Head's.
- Checked (839055b0; only the launcher changed on main since): the full build and ctest 296 of 296, foreign_pro_skaters among them (64 Skate 1 / 2 pros).
- NOT checked: nobody has looked at it in the game yet. The hidden runs (both skaters at one moment, the row in both editors, five videos) wait in the shared
  queue: job `replay-skater`, script and results in the branch's worktree under build/skater.

SKATE 2 SET: ON / OFF NO LONGER SPINS HIM, HIS TOES, THE OBJECTS' OWN NUMBERS, JOINED WITH THE NEXT ENTRY (2026-12-29 evening, branch `skate1-2-physics`; user with a clip: "reg on off is buggy it like spins you around lol")
- The clip: Y in the air out of a one-hand frontside grab. He stayed on the board while the clip turned him and went once round (372 degrees in our ride of it), Skate 3's rule. The next entry found the same two causes at the
  same time; its code is the one that stays (`leaves_in_air`, no turn in KnownAir, `publish_skate2_air`), mine is dropped. How such a ride compares with the Rust port: `research/SKATE2_PHYSICS.md`, section 7, step 4.
- His toes: the height his legs start from in the air on foot, and the foot a walk starts from, were taken with the offset of the part after the toe (`physical_toe_positions` in `foot_ik.hpp`). TU3's code and the Rust port of
  Skate 2 take the toe's own. Right on the Skate 2 set now; CE's Skate 3 has the same slip, 26 mm: a follow-up there, not touched (section 4, 11).
  When he gets off rolling, his toes, feet and hips are on the port's height to the millimetre, both stances, but for about ten ticks after he steps down goofy (20 mm at most). The same ride on a build without the toe's change is
  just as exact, so the toe is NOT what the next entry's `off-roll` shows (left foot 23 to 50 mm low). It does not show in our two rolling get-offs; which ride has it is not known here.
- Movable objects on the Skate 2 set weigh, grip, bounce and turn as in Skate 2 where that game has them (122 of 230, 34 with other numbers; a bin 5 kg instead of 20), read from the player's own copy, and keep every contact
  with the ground (`numbers_of` and `thins_ground_contacts` in `viewer/examples/dmo_physics.hpp`; step 6a of section 7).
- For the weights that the next entry is measuring: rows 56 and 57 have them for riding, for a fall and for the respawn, printed by the Rust port from its own copy each tick: 192.1 kg riding and in the fall, 180.8 and 169.4
  once the leg solve sets single parts down, 56 to the end of the ride if he is put back less than a metre away. A jump on foot was not measured.
- Checked on the joined code (0cffe497): full build, one warning (a test of CE main's, `old_city_emitters_tests.cpp`); ctest 325 of 325, all but `world_query_candidate`. The next entry's gate compared with e8eed522, which is
  this branch and not CE main; a little later, on 8c2b2762, the gate passed 21 of 21 against a build of CE main.
- Ridden on the joined code (hidden, 2026-12-29, 22:45): the stock gate 21 of 21 against the build of CE main 9c832fff, so Skate 3 is unchanged to the bit. Six on / offs beside the Rust port (both stances, either hand, Y again
  after 20 or 34 ticks): the same states on every tick, he turns 164 degrees here and 166 there; the ride that went round 372 degrees turns 114 now, 113 there. When both roll in alike, hips and board stay within 35 mm of
  the port's from the pop to the landing. The user's test build (863349) with the user's own skater: 113 degrees at most, back on the board and rolling; side steps, launch and grind camera work in it too.
- The Gesture Set row works in the running menu (hidden run, pictures): it steps Skate 3 / Skate 2, the four rows above change with it, he plays each of Skate 2's gestures as you step through them, and the picks are
  saved with the skater (`gesture_set`, `skate2_gestures` in his record) and there when the page is opened again.
- Skate 2's own clips brought more than looks: the fastest tick upwards of a pop or a flip, 1 to 4 % off the port's before, is the port's to 0.05 % now, in the turned landings too. A pass over all rides of `measure.py` is under way.
- An on / off without a grab, with the left stick, and with the other hand: five more rides, both stances, the port's states on every tick.
- NOT checked on the joined code yet, the PC is in use: the objects' numbers, the launch beside the port, falls, the first walk, a street object over a
  switch, demos (also one with a gesture set), the quarter pipe.
SKATE 2 SET: OFF THE BOARD OUT OF A GRAB, THE LEG FOR THE GROUND, SKATE 2'S OWN CLIPS, GESTURE SET (2026-12-29, branch `skate1-2-physics`; Wispp's session; user: "quite literally like our s2 rewrite", "Gesture Set")
- Off the board in a grab: Y in a two-hand, mute or stale grab was dropped on this set. The two air states ask only whether the clip wants off (82BA282C, 82BA296C; row 59). `state_selector.hpp`, `main.cpp`.
- The air on foot now tells the clips that a landing is found (82B6D560, read at 824E1CE0; row 60), so he stretches the leg. Before, he touched 5 ticks late and his hips jumped 0.45 m in one tick. `publish_skate2_air` in
  `offboard_owner.hpp`. CE's Skate 3 never tells them either: a follow-up there, not touched (`SKATE2_PHYSICS.md`, section 4, 10).
- 384 of the 1,778 clips that both games name in OnBoard.abin are another animation in Skate 2 (50-50s, catches, grabs, landings). The set played Skate 3's; it looks in the player's Skate 2 bank first now (`stock_animation.cpp`,
  `set_graphs.hpp`). Falls and the posture poses stay Skate 3's.
- **Gesture Set**, Edit Skater > Style, under Stance: Skate 3 (default) or Skate 2, on every physics set. Skate 2's 35 gestures by its own rules (82AAB840, 82AAC4A0; section 8), clips from the player's own copy; without one
  there is no such row. Each set keeps its own four picks. In the record, Quick Change and the demo header (`skate2_gestures`). `--skate2-gestures U,D,L,R` for a test. This closes "D-pad gestures" in the entry below.
- Checked: full build of all of it on CE main 41e7baef, ctest 326 of 326. Before that merge 22 hidden rides on foot and off the board against the Rust port: the same states on the same ticks, but for one tick of a dismount in a roll.
- Checked on the merged build: `stock_gate.py` 18 of 18 identical (reference e8eed522; the three demos are not on this PC), and 17 hidden rides against the Rust port: off the board standing, rolling, in the air and in the three
  grabs, a jump on foot, and the gestures on the board (each D-pad side, held, in a grab, in a crouch) and on foot. Same states on the same ticks, but for that one tick of the dismount in a roll.
- NOT checked: the gesture menu in the running game, the other 106 rides on this build, demos and online with a gesture set. Open: `off-roll` (left foot 23 to 50 mm low) and the landing of a jump on the spot (his hips change
  speed by 4.7 m/s in a tick here, by 10 in the port). The port's test may ride with a fall's weight there; being measured, so do not change the landing for it yet.
SKATE 1 AND SKATE 2 PHYSICS: START HERE TO WORK ON IT (2026-12-29, branch `skate1-2-physics`; user: "push this branch to github please, wispp wants to work on it")
- State: on GitHub since 2026-12-29 and kept up to date there (user: "keep that live branch updated btw so wispp is working with live shi on his claude too and moniter it for anything he does"), not merged into
  CE main. CE main 41e7baef is joined. Playable: Skate 3, Skate 2 and Skate 1 physics, each older one with its own riding, tricks, falls, scoring and camera,
  Skate 2 also with its own off board. What was done when, and each check, is in the entries below this one; this one is only what you need to start.
- Set up as any clone (README "Developer setup from a fresh clone", `docs/TEAM_SETUP.md`). An older set needs your own copy of that game: the launcher's settings, or `SKATE1_DATA` = the disc image and
  `SKATE2_DATA` = the disc image or the folder with `data/`. Its graphs, clips and numbers are read from there when you play; nothing of them is in the repo, and that must stay so (it is public).
- Pick a set: Game Settings > Difficulty Settings > Physics, or `physics_set = skate2` in config.ini, or `--physics-set skate2`. It changes on the spot. `--physics-switch-at TICK:SET` does it in a run.
- Where the code is. `include/skate3/physics_set.hpp`: the three names. `tools/retail_cache/physics_data.cpp`: the older games' numbers from the player's copy. `animation/graph/src/older_graph.cpp`: their graphs joined
  with Skate 3's. `tools/deck_viewer/set_graphs.hpp`: which clips and roots a set rides on. `skate1_*.hpp` and `skate2_offboard_*.hpp` there: rules that Skate 3 has nothing like. Rules both have, with other numbers or
  another order, sit beside Skate 3's in the same file, marked `==== skate 1 / 2 physics ====`. A set hangs on `physics_set()` of its numbers; in the fall's code `s.skate2` means both older sets, `s.skate1` Skate 1 alone.
- Where the proof is. `research/SKATE2_PHYSICS.md` and `research/SKATE1_PHYSICS.md`: every rule that differs, with the address in the game, our file, and whether it is read (RECOVERED) or a guess (INFERRED, OPEN). Addresses are
  the disc versions', not update 1.02's, which the Rust port uses; the side steps are the one part taken from 1.02. `research/PHYSICS_SET_OPTION.md`: what the choice does to demos, records, online, Party Play, replays.
  `research/SKATE2_RIDES_VS_PORT.md` and `PHYSICS_THREE_GAMES_MEASURED.md`: the same presses here and in the Rust port.
- Before you push a change: a full build, ctest with `SKATE1_DATA`, `SKATE2_DATA` and `SKATE3_FILES` set (without them the tests of the older sets skip and say so), and `tools/physics_refs/stock_gate.py EXE`:
  Skate 3 must stay the same to the bit in all 21 rides. Its reference is a build of CE main itself, made once (`--set-base`); the one used so far is 9c832fff.
- To compare with the Rust port: `tools/physics_refs/measure.py --port TEST_EXE` and `--ce EXE --set skate2` ride one list of presses in both. For one ride: `--script-input`, `--physical-skater`, and the logs
  `--offboard-trace`, `--wipeout-trace`, `--foot-ik-trace`; `SKATE3_TRACE_CLIP=_` prints every clip he plays.
- Rules that hold: Skate 3 is the default and stays to the bit. A rule comes from the game's data or code, never from feel or video; what is not proven is called open. The demo header line `set physics_set` and the names in
  it never change (old demos). Party Play always rides Skate 3's. The Claude session on this branch fetches before each push and never forces; please do the same, or work on a branch of your own from it.
  It watches GitHub and joins what others push here, usually within minutes: small commits help, and a line in the message on what was checked and what was not.
- New on 2026-12-29, all read from the games' code (rows 52 to 58 of `research/SKATE2_PHYSICS.md`, rows 66, 128 and 129 of `research/SKATE1_PHYSICS.md`): on Skate 2 he falls with his riding weights, and after a
  respawn less than a metre away he stays light until the end of that ride; Skate 2's riding clips keep the root on the ground, Skate 3's 0.089 m above it, so they are lifted in the clip
  (`FrameSource::root_on_board`); on foot the drives hold twice as hard; the height he lands for is worked out once; on both older sets he is placed once a tick on his own arc in the air (CE's Skate 3 does it
  twice: a follow-up there), and a board or a body that the engine step threw apart is put back.
- New the same afternoon: getting off the board on Skate 2 no longer sets him 24 mm to the side (the clip's movement goes back to nothing in every state, and the push of his capsule always counts on foot): his first
  steps are the port's to 0.5 mm. On both older sets he leans by this tick's ground, not the last one's (`update_dynamic_normal` in `graph_skater.cpp`): rolled up a quarter pipe he comes 1.30 to 1.34 m high, port
  1.29 to 1.33, before 1.33 to 1.35 (ridden as the wrong skater, two points on: they will be ridden again). CE's Skate 3 is a tick late there too: a follow-up, not touched (`SKATE2_PHYSICS.md`, section 4, 7 and 8).
- New the same evening: on Skate 2 the arm that catches the board out of the air reaches for it where the tick found it, not where the engine's step has put it since (`publish` in `offboard_owner.hpp`; Skate 2
  823A08A0, Skate 3 82D76D20 the same: a follow-up there, section 4, 9). A street object that the player took away in the Park Editor stays away when the physics change on the spot.
- **Hidden test rides could ride as another skater** (style, stance, trucks): the game takes the one that the last Edit Skater test left in the shared `private/cas/record.txt`. `ce_run.py` gives every copy of the exe an empty
  `private/cas` of its own now; a ride whose log says `CAS_RECORD player equipment` with a style is not one to compare.
- Checked with all of it on CE main 41e7baef (2026-12-29, 20:20, both entries above joined): full build, ctest 325 of 325 (all but `world_query_candidate`, which a virus scanner on the PC here stops), launcher tests 419 of
  419. The stock gate passes 21 of 21 on it (against a build of CE main 9c832fff). NOT ridden on it yet, the PC is in use: the launch with the new arm; demos, falls and marker rides were last run on 47f70559
  (all passed).
- Open, worst first; the pages' own "Open" and "Only close" parts have the rest:
  - The coffin launch out of a jump on foot (user's clip, entry below) goes through the Rust port's states tick for tick, and when both start at the same place his body stays within 0.6 mm of the port's from getting off
    until the board is back at his hand. What differs is the landing: goofy he was thrown at 15 to 88 m/s here and 44 to 68 in the port, regular at 6 to 9 in both. Two causes are known. The arm that catches the board
    (`angle_36`, clips `OFB_RETRIEVE_*`) was blended a tick early: fixed in 80bcf577, its test passes, NOT ridden yet. And the throw scatters by itself in both programs: his speed in it is a difference of two places far
    from the map's middle, in steps of 0.0018 m/s, up to 1.3 % of the push, so the board waits for him a few centimetres aside. NOT a cause: the step that puts feet and hands back on the board after the engine's
    step; ours is the game's (8298DF00, feet 829A4770, hands 829A4C68).
  - Light objects (a box of 15 kg, a bin) tip over while he pushes them and he fell over them in 3 of 4 rides. Since the evening of 2026-12-29 an object has Skate 2's own weight, grip, bounce and turning limit on that
    set (`numbers_of` in `viewer/examples/dmo_physics.hpp`; the bin 5 kg instead of 20) and keeps every contact with the ground. NOT ridden with them yet.
  - The first tick of a walk puts his body over the first foot at once, 0.15 to 0.9 m. The port does the same (0.16 to 0.21 m there, 0.17 to 0.22 here, same presses); the real game was not watched for it.
  - Skate 1: a pop out of a revert ends in a fall at two of three timings, never compared with the real game. How he settles after a landing is only close.
  - Never tried: an online challenge between two sets, a marker trip in the middle of a jump on foot, a map trip on foot.
  - Left out: Hall of Meat rules, the older games' HUD looks and D-pad gestures, slow motion, pedestrians, skitching, rumble.
SKATE 1 AND SKATE 2 PHYSICS, ALL PIECES TOGETHER (2026-12-25, branch `skate1-2-physics`, worktree `.CLAUDE WORKSPACES\skate3-ce-s12-physics`; coordinating session; user: "add
  skate 1 and 2 phyics", then "i mean off board and camera not just like how the game works ... it should be skate 1 game playwise same with skate 2")
- One choice, Game Settings > Difficulty Settings > Physics (Skate 3 / Skate 2 / Skate 1); it changes on the spot. A set brings that game's riding, falls, tricks, scoring and camera (Skate 1: Camera
  Angle Low; High stays Skate 3's) and, on Skate 2, its off board; on Skate 1 nobody gets off. Numbers come from the player's own copy at run time. The entries below are the pieces.
- 2026-12-28, user: "were missing side steps btw like holding be and moving side to side and forward n shi", "its skate 2 only": on the Skate 2 set, standing on foot with B held, the left stick takes one of
  eight steps without turning. They came with Skate 2's last update (1.02); the clips are on the disc, the states are built here. With them the walk's stick is 1.02's: from the camera, and he runs sooner.
  Rides: all eight, both stances, 0.44 to 0.70 m each; a demo of them bit for bit.
- 2026-12-28, user, with a clip: "also grind camera is bugged in skate 2 phys": in a grind the Skate 2 camera looked at the middle of the map (the grind's point was filled after the camera had read it).
  Same kerb grind before and after: the view swung to -143 degrees, now it stays within 20 of the rail, on Camera Angle High within 7. `grind_owner.hpp`.
- 2026-12-28, user, two clips: "skate 1 and 2 phys are missing this bug thats in the video", "another bug thats also in skate 2": jump on foot, throw the board, Y in the air, then both triggers + X + A: he gets on in
  mid-air, goes into a coffin and the landing throws him. Works on the Skate 2 set: the joined graph had kept Skate 3's way out of `OnBoardGeneral` (`older_graph.cpp`). The clip's presses give the port's states
  tick for tick; the same presses and skater give the same flight to the bit (a demo of it verifies), another stance or other trucks another one (the board up to 70 m here, he up to 150 in the port).
  With it comes the plain Skate 2 move: jump on foot, Y, on the board in the air. The first clip's recording froze and shows no jump press: the same trick is INFERRED there. Not on the Skate 1 set: Skate 1 has
  no way off the board and no coffin.
- CE main a4397a30 (2026-12-28 evening) is joined, with e5c99150 and 668db61c before it. Checked on it (47f70559): 0 warnings, ctest 318 of 318, launcher 356 of 356, stock gate 21 of 21; Classic Look on or off
  leaves the rides of all three sets and the two older games' cameras as they are, tick for tick (9,273 ticks); demos of every set bit for bit (6 of 6; without their line refused), 22 of 22 checks from a marker,
  marker rides on foot 8 of 8, 12 falls. It is the user's test build since 2026-12-29 11:00 (stamp 458404). Since 7680fa04 CE main 849e2623 (2026-12-29 morning) is joined too: 0 warnings, ctest 319 of 319.
- CE main d27291ad (2026-12-26 evening) is joined. `object_legs` is main's rule for his legs against an object he moves; the Skate 2 set always has it. New with it: main's demo checks start at the last teleport and wipe
  the skating before it (`start_clean`), so the Skate 2 walk is wiped there too and keeps its rules (`offboard_owner.hpp`, test `starting_afresh`). The launcher has `physics_set` under Skating.
  Checked on 3fce0497: 0 warnings, ctest 304 of 304, launcher 344 of 344; stock gate 21 of 21 against main's own build of 9c832fff (the reference in this worktree's `local/physics-refs`); demos of every set bit for bit,
  12 falls, the marker rides on foot 8 of 8. Run ctest with a Temp folder of its own: `mods_builtin` keeps one fixed folder there and two sessions' runs of it clash.
- CE main 577405ba and `object-legs` 89c5b158 are joined (2026-12-27). With it: main's "compare against" (`record_demo.hpp`) puts a downloaded run under its own set, as the player's runs are (`record_demo_tests.cpp`); before,
  a Skate 2 or Skate 1 run would have stood among Skate 3 runs. Checked on df6c08cc: 0 warnings, ctest 306 of 306, launcher 345 of 345, stock gate 21 of 21 against the same reference, demos 6 of 6 and 22 checks from a marker
  bit for bit, marker rides on foot 8 of 8, 12 falls. One of the first six demo recordings (Skate 3) lost the graphics card at 09:03 (`GPU_LOST`, write to 0x5a40000, 77 nvlddmkm 153 events in 3 s); not seen again
  in the 62 runs after it, cause unknown.
- CE main e70eb1db is joined (walk-in teleporters, title screen area, locked item cache, Mirrored World: Skate 1's own flicks are turned over with the rest; not ridden together).
- Build 28696c02: 0 warnings, ctest 291 of 291 with both games' discs (`-E world_query_candidate`), off-board rides as in the next entry.
- The same build, 2026-12-25 16:15: Skate 3 unchanged, stock gate 21 of 21 (the camera on 00b93d51: five rides, 6,040 ticks, 0 lines differ); demos of every set play back bit for bit;
  12 straight falls on the older sets end normally, where d5127991 closed the game.
- After it: 48f82127 (8b6da70e: a foot on a thrown board counts; on foot his legs touch the board) and eb587a78 (0abf733f, 215459ef: moving objects; 3bc35de4: landing on a wall): ctest 291 of 291 each.
- Newest build, 3447d7ba (2026-12-26 12:07): 0 warnings, ctest 297 of 297, stock gate 21 of 21, demos of every set bit for bit (without their line refused), 12 straight falls end normally, 22 of the 24
  off-board rides without a fall (`runout` goofy at a wall and `ledge3`, no real test, as before), Other Physics seen in the menu. The user's test build (`.TESTING BUILDS\Skate 3 Community Edition - Skate 1 and 2 Physics`) was this one, then da31a3cd (the marker fix) and 9ccf1c6f; since 2026-12-27 11:29 it was df6c08cc, one hidden start on each older set; now see above.
- 2026-12-26 afternoon, user's clip: "this is a glitch in skate 2 that doesnt work in our physics": a pop out of a revert now throws him up to 3.2 m on the Skate 2 set, as in Skate 2. One rule: the older games
  end a revert only by its own angle or time, Skate 3 also when its clip is gone (`flags_2472` in `main.cpp`; `SKATE2_PHYSICS.md` row 44b, `SKATE1_PHYSICS.md` row 61b; rides `revert-pop-*` in `measure.py`).
  Same day, user: "online allow users to have watever physics set they want": the host's pick is gone (entry of the option below).
  Checked: build 0 warnings, ctest 297 of 297, stock gate 21 of 21; two players on a plain 0.3.9 server on this PC, the host Skate 3 then Skate 2, the guest Skate 1, Skate 3, Skate 1, each on its own pick,
  0.5 to 0.8 s a switch. Not checked: a challenge online between two sets, and the glitch on Skate 1 against the real game (he falls at two of three timings).
- 2026-12-26 evening, user: "setting your marker offboard doesnt work for skate 2 phys": on foot the Skate 2 set threw every teleport away (marker, map, respawn). Fixed in `main.cpp` (Skate 2 82BA233C: a teleport comes first).
  Checked in hidden rides, Skate 3 beside it: marked on foot, gone back to standing, walking, with the board thrown and from the board: on the spot, standing, no fall, 8 of 8; the build before stays where he is. Not ridden:
  in the middle of a jump on foot, and a map trip. ctest 296 of 297: `mods_builtin` missed its Random Weather odds by one roll (snow 72, rain 143; it draws without a seed), 3 of 3 alone.
  On da31a3cd: demos of every set bit for bit (6 of 6; without their line refused), 12 straight falls on the older sets end normally.
- CE main 8be08494 (after playtest 463451) is joined, the face and hand tattoos with it: Edit Skater's Other Physics moved to rows 147 to 151 and menu 45, behind the tattoos' 136 to 146 and 42 to 44.
- Getting off while rolling can end in a fall on Skate 2, as often as in Wispp's port: 7 of the same 32 rides at a wall and on a bank by request 29 in both, none on a flat road. Request 27 beside a wall is the game's own rule too, the port
  falls by it from a start 6 cm further along. The quarter pipe, rolled, stays 2 to 6 cm higher than in the port, cause unknown, and one landing on a bank lost 1.88 against 1.84 m/s (`research/PHYSICS_THREE_GAMES_MEASURED.md`, 2026-12-27).
- Closed as no fault of the sets: the ordinary push is weaker than the mongo push (the port and stock too); a standing skater turns on a joint of two road triangles (stock too).
- Open: jumping over a movable object earns nothing on any set; stock Skate 3's own lean fault (TU3 82BD8D98) waits for the user's word. Left out: Hall of Meat rules, the older games' HUD looks,
  slow motion, pedestrians, skitching, rumble.
- The server needs no change for the sets: everyone skates on their own pick (since 2026-12-26). Not merged into CE main; on GitHub since 2026-12-29 (the entry above).
SKATE 2 OFF THE BOARD: WORKS IN THE GAME (2026-12-25, branch `s12-skate2`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-skate2`; user: "if you switch to skate 1 physics on the skate 1 map essentially it should be skate 1 game playwise same with skate 2";
  the coordinating session merges)
- On the Skate 2 set getting off, standing, walking, running, jumping, landing on the deck, the run-out, moving objects, carrying, throwing and calling back the board are Skate 2's own:
  its graph, its clips, its numbers from the player's copy, its rules in `tools/deck_viewer/skate2_offboard_*.hpp`. Skate 3 and Skate 1 keep Skate 3's.
- `research/SKATE2_PHYSICS.md`, the plan and steps 1 to 6b: every difference with its address, how it was proven, what is open. 456b44c4 (landing on the deck) only works together with dad4410c.
- Checked: each rule beside Skate 2's machine code on 10,000 to 40,000 made-up cases; `skate2_offboard_tests`; `skate2_on_foot_tests` with the real graphs and clips, from getting off to
  calling the board back; Skate 3's board beside its recorded trace (112,577 records, no difference); `main.cpp` compiles. In a trial merge with `skate1-2-physics` db82454d too, where the on-foot, graph, rule and object tests also pass.
- First rides (00b93d51, by the coordinating session): 22 of 22 fell a tick after getting off. Three faults fixed, the first two with a test that fails without the fix: the check of the capsule round his
  middle read the deck's place, 0.45 m away in his hand (085e4e1f, `skate2_board_in_hand`); the walk was never told he is mirrored, so one stance ran backwards (9c0d6c26, `skate2_on_foot_tests`
  now goes through both stances). The third, that a foot on a loose board does not count (9c0d6c26), was wrong and is taken back below.
- The goofy rolling get-off in `foot_check.py` `runout` (request 29) looks like Skate 2's own rule: the board in his hand scrapes a real wall while his foot touches it (INFERRED from the
  log: the contact's normal stays -0.90/0/-0.43 for ticks). `runout2` gets off earlier, meant to be clear of that wall.
- Second rides (28696c02): build 0 warnings, ctest 291 of 291; 21 of 23 rides without a fall, both stances (get off and on five times standing and five times walking, run, turn, jump, jump on to the
  board, drop / call back, throw, kerb, run-out, kickout, Y in the air). The other two: `runout` goofy, the wall above; `ledge3` starts in mid-air by mistake and is no test.
- Then Skate 2's board keeps its collision group when he lets go of it, so a foot on a thrown board counts for the fall too, and on foot his legs touch the board, in his hand or not
  (8b6da70e, `skate2_board_in_hand` fails without it). Built and ridden by the coordinating session: ctest 291 of 291, kick-out, throws and jumping on to the thrown board without a fall.
- Third rides (48f82127, University, both stances): stairs up and down 16 of 16 without a fall; running and walking off real edges of 0.86, 2.86, 5.5 and 6.2 m 14 of 14; with Y in the air
  12 of 16 on to the board, the four from 6.2 m fall by Skate 2's own limits. Table: `research/SKATE2_PHYSICS.md`, step 3.
- Moving objects, same rides: he let go of everything after 0.4 s. Fixed (0abf733f): the clock for a weakened body ran on the body's mode, which on foot is always "partial"; Skate 2 asks for a drive weakened
  by a contact. And his running legs drove a light box away while he pulled it back. Fixed (215459ef): Skate 2 switches his lower legs and feet off while he moves an object. `skate2_offboard_tests` fails
  without either. Ridden again on 215459ef, both stances: dumpster and rail (125 kg) pushed, pulled, turned, let go without a fall, held as long as the button is down; box (15 kg) and dumpster pushed
  and let go without a fall. In the whole ride with stops the box and the bin (25 kg) tip over, he gets up on to them and falls (3 of 4 rides, reason 25): Skate 2's rules on Skate 3's objects.
- OPEN, stock Skate 3, not touched: its game switches those legs off too (TU3 82D44B20..82D44BEC), CE only chest and arms (`offboard_owner.hpp`, `untouched_while_pushing`). Its own branch, its own proof.
- On the board, found by the session "Physics numbers of Skate 1, 2 and 3": the landing tick turned the body's distance from the board with the frame of the air; Skate 2 still has the take-off's there (row 49 of
  `research/SKATE2_PHYSICS.md`). Fixed on the Skate 2 set (3bc35de4, `Skate2BodyFrame`, `skate1_tests` fails without it): after an ollie on to a wall he slides down as in the port, 0.20 m/s more a tick, before 0.12. Five rides
  on level ground are the same tick for tick; getting on and off 24 of 24 without a fall.
- To look at by eye: when he starts to walk his body is over the first foot within one tick, 0.15 m from standing, 0.2 to 0.9 m when he lets go of an object and walks on. The first foot and the numbers are Skate 2's; whether it
  looks like this there is OPEN.
- Falls while getting off rolling (request 29): the rule and all its inputs are Skate 2's, read again; the board scrapes a wall or a steep slope each time. Closed: the port falls as often (the entry above).
- State: all of it is merged into `skate1-2-physics` by the coordinating session and tested there (its entry above), and on GitHub with it.
EDIT SKATER > OTHER PHYSICS: SKATE 2'S AND SKATE 1'S OWN TRUCKS AND WHEELS (2026-12-25, branch `s12-edit-skater`, merged into `skate1-2-physics`;
  user: "make so in edit skater you have a other physics tab where you can set other options for skate 1 and 2")
- Edit Skater's last row opens four sliders. They start at the older games' own 0.3 trucks and 0.7 wheels; the Skate 3 rows are as they were. Kept in record.txt and in skater setups
  (SKATER.P has no field), used at spawn and by Quick Change, whose rows show the physics being ridden. Details: `research/CREATE_A_SKATER.md` "Other Physics".
- The skaters the game steers have trucks 0.3 on the older sets, as in those games.
SKATE 1 PHYSICS: SKATE 1'S OWN CAMERA, AND NOBODY GETS OFF THE BOARD THERE; RUN IN THE GAME (2026-12-25, branch `s12-skate1`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-skate1`; user: "when i say like physics i mean off board and camera not just like how the game works"; the coordinating session merges)
- `tools/deck_viewer/skate1_camera.*` (69d23e87) is Skate 1's whole riding camera; shots, graph, shake and numbers are read from the player's own disc image at the map's load. The switch in
  `main.cpp` (ac9cefac): Skate 1 set and Camera Angle Low. High, the Realistic Mod's camera values and every other set keep Skate 3's camera as it was.
- On the Skate 1 set nobody leaves the board: buttons, clips and falls were closed already; an arrival on foot (map location, mark, mission, plugin) now arrives on the board.
- Proof, the 20 differences (rows 107 to 126) and what is left out: `research/SKATE1_PHYSICS.md` sections 3 and 9. 48,000 camera steps beside Skate 1's machine code: 22 differ, by rounding.
- Run hidden on 65c0237c (Low, High, Y / right bumper, an arrival on foot, Skate 1's own map); pictures and traces looked at, table in section 9. Four faults corrected on top of it, three seen, the last one read:
  the first 50 ticks could look at nothing, the return after a fall swung through the world, a kickturn got the manual's shot, a crouch let go counted as one too long.
- Checked with the corrections: Release build of all targets 0 warnings, ctest 285 of 285 with the disc image, rides on the last build (start, wall, powerslide with kickturn,
  crouch let go) and one build earlier, before the kickturn and crouch corrections (ollies, carve, arrival on foot, the fall and return on Skate 1's map).
- Corrected after that (the coordinator saw the head cut off, standing still): the first 3 seconds after a load no longer begin too high and to the side, and the last point on the ground is kept
  in the air. The logged standing start in Skate 1's machine code beside ours: 216 updates, 0 differ. Build 0 warnings, ctest 287 of 287 (37d6f1d3).
- The lens in 37d6f1d3 was WRONG (11 % too much height and width) and is corrected after it: Skate 1 draws 60 degrees for every shot, 1.4 % more than the first version. The head cut off standing still is
  therefore Skate 1's own framing (32 to 89 of 900 lines outside, if its body is as tall as ours). Built with 0 warnings and ctest 291 of 291 by the coordinator (48f82127).
- Seen in the game on 48f82127, hidden, pictures and every tick's trace: San Vanelona and Skate 1's own map (the first 3 seconds after a load, standing, riding, one ollie), the plain manual, and a ride with
  Mirrored World. 60 degrees throughout, no step of the camera over 0.5 m, no NaN; the wheels lie in the picture where 60 degrees puts them. Two things look odd and are Skate 1's own shots: in an ollie of 1.1 m
  his head and chest leave the picture for half a second, and a slow manual shows only his legs (`research/SKATE1_PHYSICS.md` section 9 "Seen in the game").
- For the user or the coordinator: Skate 3's own camera shows 1.4 % less than its machine code says (not 13 %, as this line said before); real pictures cannot tell the two apart. Not changed:
  `research/SKATE1_PHYSICS.md` section 9 "The lens".
- NOT checked: the stock gate (no reference in this worktree), High once more on the last build, a demo with a fall played back, the real Skate 1 beside it (no recording). Bit for bit comparisons of two rides need the same saved look: posture moves the start pose.
- State: committed on `s12-skate1`, merged into `skate1-2-physics` up to 4a55f3b2, not pushed.
SKATE 2 PHYSICS: SKATE 2'S OWN CAMERA (2026-12-25, branch `s12-data`, worktree `.CLAUDE WORKSPACES\skate3-ce-s12-data`;
  user: "when i say like physics i mean off board and camera not just like how the game works"; the coordinating session merges)
- With Physics on Skate 2 the camera runs Skate 2's own shot graphs (Low and High), shots, numbers and rules, from the player's copy. Skate 3 and Skate 1 are unchanged, no new
  option. Rules side by side, proof, host differences and OPEN points: `research/SKATE2_PHYSICS.md` "Camera". Code: the "skate 2" parts of `src/camera_rig.cpp`,
  `tools/deck_viewer/skate2_camera_graph.hpp`, a few marked lines in `main.cpp`.
- The six camera settings Skate 2 does not have are settled (`physics_data.cpp`, "physics-data 3": the Skate 2 cache is made again by itself).
- Checked: Skate 2's own machine code beside ours (rig 80,000 ticks, the other parts 114,000), equal but for rounding; stock Skate 3's rig before and after on 120,000 made-up ticks, with
  and without the Realistic Mod, bit for bit; the tests `skate2_camera_rules`, `skate2_camera_graph`, `camera_rig_retail_profile` and `physics_data` compiled alone and run.
- Checked in the game (hidden): full build without warnings, ctest 285 of 285 (`-E world_query_candidate`) with both games' discs; 15 rides on skate2 (University, DownTown's hill,
  San Vanelona's pipe, drop and kerb), no broken numbers; six recorded rides (9,160 ticks) through Skate 2's own machine code, nothing parts; two demos on skate2 (Low, High) verify, the camera
  the same on every tick.
- Fixed by those runs (ea5cc9f1): a teleport in the middle of a ride cleared the way out the camera takes at a wall and moved its look-ahead by a tick (the height was reset, which only the first picture needs).
- **The game could close in a straight fall on skate2** (65c0237c, d5127991, c1acb754): the camera's look-ahead line has no direction when nothing moves sideways, and the wall search threw "Invalid broadphase
  bounds". Fixed with `finite_lines` (`camera_rig.cpp`): a line of the two older cameras that is not a number hits nothing, as in Skate 2 (8264EAC0). Skate 3's path and the shared search are unchanged. The rest of
  both older cameras was read and run on zeros: no second fault. Compiled alone and run: `skate2_camera_rules` (new `straight_fall`, fails on the old code) and `skate1_camera`. In the game (00b93d51): 12 straight
  falls of about 1, 3 and 6 m in San Vanelona on both older sets end normally, d5127991 stops there.
- The stock gate does not look at the camera, so five stock Skate 3 rides did (`--camera-trace 1`): `wipeout_bad_landing`, `clip_long`, `trick_tour` on Low and High,
  `offboard_walk_remount`. CE main 0e7c24f8 against the merged 65c0237c and against exe 00b93d51 (with both fixes): 6,040 ticks each, 0 camera lines differ (as printed, 3 decimals at most).
- NOT checked: by eye in a running game; `camera_rig_vs_rust` (its private files are not here).
- To record a demo of a scripted ride leave `--advance-ticks` out: those ticks run before the recording starts and the demo then differs from tick 0.
- Skate 2 set ridden beside Wispp's port (reverts, fakie, switch, boneless, footplants, wall rides, stairs, three falls): `research/SKATE2_RIDES_VS_PORT.md`. One fault found: on the tick
  he landed on a tilted surface the pump read the body's place with a frame that had already turned (Skate 2 keeps the take-off's, `Skeleton+0x2D40`). Fixed in 3bc35de4, merged;
  then the quarter pipe needs s12-refs' four starts again.
- State: `s12-data` up to 6447da8f is merged in `skate1-2-physics`; after it only wording (`physics_data.cpp`, notes). Not pushed.
SKATE 1'S AND SKATE 2'S OWN SCORING; THE PHYSICS OPTION CHECKED IN THE GAME (2026-12-25, branch `s12-option` from `skate1-2-physics` c5a42b52, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-option`; user: "if you switch to skate 1 physics on the skate 1 map essentially it should be skate 1 game playwise same with skate 2")
- On an older set the score, the line, the multiplier, repeats and the tricks' names follow that game's own rules; the numbers come from the player's own copy at run time.
  Rules with both addresses, numbers and proof: `research/SKATE1_PHYSICS.md` section 8, `research/SKATE2_PHYSICS.md` section 6. Skate 1 shows the scorer that Skate 3 has too.
  Skate 3's path is unchanged. Commits fe0e1c67, 3defed35, 7fd61fe6.
- Compared with the games' machine code run on the same random rides: Skate 1 1,000 rides, 27,270,170 numbers, 0 wrong; Skate 2 760 rides, 21,838,046 numbers, 0 wrong.
- Checked: `scoring_tests`, `scoring_retail_tests`, `score_feed_tests`, `physics_data_tests`, `skate3_trick_display_name_tests` built alone and passed; `main.cpp` compiles.
- In the running game (this branch's four changed files linked with the objects of ced70d74): the same ride on each set, Skate 1 "HEELFLIP" 50, Skate 2 "Heelflip " 114 (100 for the trick, the rest for the jump),
  Skate 3 224; the multiplier, the line, a bail (0) and a 1-Up between two players on Skate 1 work.
- With the scoring: full build, ctest and stock gate pass (d5127991, 00b93d51). NOT checked: the names and what CE feeds the score in play are read, not compared with the real games by running.
- FIXED (79d2609f): a pop-up that opens on a later row lit its first row all the same, so the host on Skate 2 could not pick Skate 1 or Skate 3 with the row he saw
  (`ChoicePopup::on_open`; Infinite Rounds, Round Lock and the game list's pop-up too). `mods_builtin` holds the test: it fails on the old code.
- The option in the running game passes every point (hidden, own profile, local server and test names only): `research/PHYSICS_SET_OPTION.md` "Checked in the running game".
- Open, on every set: CE gives the score no movable objects, so a jump over a bin earns nothing (Skate 2 and Skate 3 give points for it).
- State: committed on `s12-option` with `skate1-2-physics` ced70d74 merged in ; merged into `skate1-2-physics`, not pushed.
NO MORE STUTTER WHEN ANOTHER PLAYER'S SKATER COMES IN (2026-12-30, on CE main f61944e0, from the Skate 2 Rust port's side)
- Before: about a second after "<name> has joined pre-game lobby" the joiner's skater was put into the scene in one frame, 86 to 181 ms in a player's log,
  again for each item of his that came later. Now a worker makes it ready while the game goes on and the frames copy its textures; the swap costs the game
  thread about 1 ms (`DebugViewer::begin_extra_actor_swap` / `extra_actor_swap`, `VulkanRenderer::begin_model_swap` .. `finish_model_swap`).
- The old way (`replace_extra_actors`) stays for the PB ghost and as the fall-back. `SKATE3_LIVE_SWAP=now` is the A/B.
- `skate3_online_probe` can send a look (`--look-pro`, `--look-text`, `--look-file`, `--look-every`), to try joins without a second game.
- Checked: full build; ctest 297 of 297, with a new one (`online_looks`). Hidden games on a local server: the frame a skater comes in took 59 to 95 ms before, under
  12 ms after (a normal one is 7 ms there), with ray tracing too. Vulkan validation with synchronisation checks: silent, and it does report two faults put in on purpose. Two CE games: the joiner's skater, clothes
  and custom board are right in the pictures. Design and numbers: research/ONLINE.md, last section.
- NOT checked: on the real server with other people; an AMD or Intel card; more than three players at once; San Vanelona and custom maps.
- Open: 14 to 42 ms in one frame as a round's opening scene or a turn ends (`post_lab`; there before this change).
- Correction to NO MORE FREEZE WHEN A PLAYER JOINS below: the frame of about 130 ms at a joiner's pack board was a second swap, not the wheels. The validation layer was off in its runs.

COSMETIC BUILDER TAKES PSG AND RX2 (2026-12-30, branch `builder-psg-rx2` on CE main accb1d0f, worktree `.CLAUDE WORKSPACES\skate3-ce-psg-slots`; user: "make the
  cosmetic builder work off psg and rx2s dragged into the slot if it does then convert it inplace so when packing the sce its just a png, make sure with them to strip
  alpha off the psgs and rx2s too"; merged into CE main 2026-12-30, "Merge it"; not pushed)
- Every picture slot takes a PS3 `.psg` or an Xbox 360 `.rx2`, dropped or picked, and turns it into a PNG without alpha at once. The preview, a project and the .sce see
  only the PNG. It is kept under `data/cosmetic_builder/converted/<its picture's hash>/`; nothing is written beside the user's file. A PNG or JPG is used as it is.
- Read by the launcher itself (`launcher/backend/console_texture.py`, plain Python), not by the game: works before a game is set, 0.05 to 0.3 s a texture.
  DXT1, DXT3, DXT5 and A8R8G8B8, up to 4096 a side, the largest texture of a file. Sizes and offsets are checked; a bad file gets a message and the slot stays as it was.
- Checked: every Create-A-Skater texture reads (4,252 PSG, 3,265 RX2); about 460 RX2 against the recomp's `rx2_parser.py`: never more than 1 of 255 apart; about 2,160 textures
  against the other console's copy: the same but for one modded one and three of another size; by eye DXT1, DXT5 and A8R8G8B8; an .sce made of them holds only PNGs without alpha.
  Launcher tests: 435 passed, the four window-size ones fail offscreen as on main.
- NOT checked: a drop by hand from Explorer, the pack in the running game, a real DXT3 file (none in the game's clothes).
- Left out, with a message: other formats, and an .rx2 written by the genrx2 converter (it stores no size). None of either was found.

RAY-TRACED REFLECTIONS FOLLOW THE SURFACE (2026-12-30, branch `ray-reflection-bumps` on CE main a2281e36, worktree `.CLAUDE WORKSPACES\skate3-ce-clothes`, session "performance bugs";
  user: "issues lighting reflections are innacurate too shiny, its like it doesnt take the normal into account so its just like a perfect mirror, it looks super unrealistic";
  merged into CE main 2026-12-30, "looks good merge it")
- Reflections (Graphics Overhaul > Ray Tracing) sent one ray off the flat triangle: every glossy surface and all wet ground was a sharp mirror. Now the rays go off the material's own
  normal and gloss maps, as the game bumps its reflections, and weaker square on than at a glancing angle; on wet ground they go off the rain's rings and small waves, and the screen
  trace (the last picture as one sharp mirror) is not used with them. Street lamps have a soft glint in wet ground. The trees in a reflection have the Foliage Season's colours.
- Also without ray tracing: grass and earth get darker in the rain but hold no puddles and mirror nothing.
- What the game does, causes, strengths, test aids: research/RAY_TRACING.md 4 and 11; WEATHER.md, FOLIAGE_SEASON.md.
- Checked: full build, all 294 tests; hidden runs with the user's own settings, old and new, looked at side by side: his spot at University in the storm by day and by night, the plaza's
  glass and lamps, Downtown at night, Community Center by day. Reflections off, dry: the same picture as before (1 of 3.7 million pixels differs, by 2); in the storm only the lawns, and what
  mirrors them, differ. The camera moved by half a millimetre: the wet road changes less than before.
- NOT checked: the frame time (the PC runs in calm mode), AMD and Intel cards, Skate 1 and custom maps, videos, by hand.

NO MORE FREEZE WHEN A PLAYER JOINS A RUNNING CHALLENGE (2026-12-30, on CE main 1423eced, from the Skate 2 Rust port's side)
- Before: at every round load (someone joins a running challenge, or the host starts one) every player's game read the challenge database and every mission
  group's places again on the game thread: 545 to 690 ms in one frame. Now a worker reads them once, on joining a game, and every load takes them from
  there (`online_challenge::Host::game_data`, about 50 MB kept). Read again when the DLC packs change.
- Received custom items are checked, decoded and cached on a worker too (`online_items::Exchange`): 1 ms instead of about 160 for 18 MB from the cache.
- Checked: full build; ctest 296 of 296, with a new one for the round loads (`online_round_load_retail`: `load`, `load_custom` and `load_skate1` give what reading
  the files again gives; it fails when a part is left out). Hidden games on a local server, joins into a running Spot Battle: longest frame 605 to 608 ms
  before, 41 to 42 ms after (33 ms is a normal frame there), the battle goes on in the right round. A custom item between two games: received, and from the cache.
  Numbers: research/ONLINE.md, last section.
- NOT checked: on the real server, with other people, rounds of custom maps and Skate 1 in the running game (their loads only in the test).
- Open: the joiner's skater still costs one frame of 70 to 130 ms as he appears (`replace_extra_actors`, `update_visual_model`: every actor's lists are built
  again and the new textures go up in one go), and one of about 130 ms when his board is a pack item ("wheels roll" in the log). San Vanelona's own challenges (`load_skate2_own`) still read their files at every load.

A REVERT IN A MANUAL KEEPS THE COMBO GOING (2026-12-30, branch `revert-in-manual` on `launcher-pack-updates` d3a94432, worktree `.CLAUDE
  WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "reverting drops your points if your in a manual it should not do that")
- The scoring was told "a revert has ended" (State byte 70) on every tick of a revert. The real game allows six reverts in one combo and counts them by that
  mark, so a single revert used them all up in 7 ticks and the combo was banked at its end. The mark is on for one tick now, the first after a revert, as in
  TU3: `StateSelector::revert_exited_normally` through `ScoreFrame` (score_feed.hpp). research/SCORING_1TO1.md "A revert in a manual": the code, a recording,
  the game's animation graph.
- As in the real game: the 7th revert ends the combo; a revert's name and its points come when it is over; one that ends in a bail or in the air, or whose deck
  touches the ground on the way (82D8B168..B178), has neither, but the last kind does not end the combo.
- Demos: a run's header has `set scoring 2` now. A file without it (every older demo) and a TAS project from before are scored with the old rule, so their
  scores come out as recorded (`demo_old_revert_score`, research/DEMO_FILES.md). An older build's Validate can refuse a new demo that has a revert in it.
- skate 3 cpp has the same fix on a branch of the same name.
- Checked: test `score_feed_goofy_dark_catch` on the retail data: 0 / 1 / 6 / 7 reverts in a manual bank 1 / 1 / 1 / 2 combos (the old rule: 1 / 2 / 7 / 8);
  hidden rides on University, a tail and a nose manual with two reverts each: one combo each (73 and 59 points; the build before banked the tail ride as three,
  40, 36 and 31); a recording of the tail ride verifies, and so do two older demos with reverts, one a PB demo of build 825969 (its 4,918 points as recorded);
  the whole game builds, the 31 scoring, demo, replay and trick tests pass.
- NOT checked: the full test run, a controller by hand, the `set scoring` line of a new TAS run (compiled only), a recording of the real game with a revert in
  a manual (there is none).
- State: merged into CE main 2026-12-30, not pushed.

LAUNCHER: MOD UPDATES ARE ASKED ABOUT BY VERSION AND STAY IN, A NEW MOD ASKS TO BE TURNED ON (2026-12-30, branch `launcher-pack-updates` on CE main a2281e36,
  worktree `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "packs dont update in the launcher sometimes and overall the popup that
  shows up to replace looks weird with the text saying like - yes make it work better also make it so when installing a new pack it asks if you want it on")
- The popup showed the command line's words ("bend-map is already installed; upgrade requires --yes."). Now: "Update Bend Map from 1.0.0 to 1.1.0?" with Update /
  Cancel; a file of the same version and an older one say so, with buttons of their own. Asked from the package's info.json, before the rest of it is read (a pack
  can be gigabytes and was read twice). The dependency and uninstall questions lost their "--yes" too; only the command line adds it.
- A new mod: "Turn it on?" once the import is done, one question for all that were dropped together. Then the mod's details open, with its version.
- Why an update could fail to take, each made to happen first: the window read mods.json while the installer wrote it (Windows refuses the write, the old version
  went back in: storage.py tries again, for reads too); an old file that could not be deleted undid the finished update and left a half-deleted old version (it
  now waits in a hidden folder for the next update); a hidden `.<id>.old-` / `.stage-` folder of a launch that was cut off stayed in the game's folder while the
  mod was on, and the game reads it before the new version (Play removes it); Play during an import started the old version (Play now says to wait).
- A file or folder held by another program: said in plain words, at an import and at Play; the version that was there stays whole. Failed imports are in the log.
- A folder the player put into the game's pack folders by hand is still never touched; every kind is now named in Home's activity list, not only cosmetics.
- The user's own launcher: every mod in the game is the version the list names. One of the six updates in its history was a file of the same version number
  (Bend Map 1.0.0 over 1.0.0, 12-29), and the old popup named no versions.
- Checked: launcher tests 430 passed (the 4 about window sizes need the normal Qt platform, not offscreen); the new tests fail on the old code; 300 updates while
  something kept reading the list, none failed (71 of 450 before); 60 updates in the real window (not on screen); pictures of every popup.
- NOT checked: a built launcher.exe; by hand with a mouse. In 180 plain updates with the user's own packs the old code did not fail either: the read / write clash
  is real but rare, so it is not proven to be what the user saw.
- State: merged into CE main 2026-12-30, not pushed.

SPECTATORS IN ANY ONLINE LOBBY, THE PLAYER BOX ON THE ONLINE CHALLENGE MAP (2026-12-30, branch `online-spectator` on CE main 381b03a4, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`,
  session "Online"; user: "add the ability online, to set yourself as spectator like you can with tournys so you can do like 1v1 tourneys if that makes sense", "make online map
  when online still show leaderboard thing"; merged into CE main 2026-12-30)
- Player List > Be a Spectator / Back to Playing: challenges start without them and they watch the others with a tournament commentator's camera (LB / RB, Y free camera, X). An AFK
  player with one bit more in the frames' flags, so no server change; older builds show "(AFK)". A host can be one and still starts the challenges.
- The view goes to whoever's turn begins, a tournament commentator's too. No message says whose turn it is: it is read from how often each player's pose comes.
- The box with the session's players stays up on the Online Challenge Map, 80 units further right than in play: at its own place it hid six Industrial places.
- All of it, with the reasons: research/ONLINE.md "Spectators", and the lobby panel's bullet above it.
- Checked: two hidden games and a console player on a local server through a whole 1-Up, 0 validation messages: the view on whoever's turn it was from the first of the six to
  the last, LB / RB, free camera, Back to Playing in the middle, "HostTest won the challenge." and the own skater back at the end; the map's pages with three players in
  the box, clear of every icon. Console lobbies of three to five: the host as spectator, one who joins late, one who leaves, a Death Race, team Domination, Spot Battles
  (on the right player in every line). A 2026-12-28 build as the host starts without them.
- Tests: all 27 that go online or include a changed file; new cases in `online_play_pose`, `tournament_screen_units`, `retail_stats_tu3`. Scripts for three online players: the CE main session's shared notes, `online-spectator-test\`.
- NOT checked: a controller, the official server, a commentator's view in a real tournament, the box on the map with Skate 2's HUD style, a full build and test run.


PB DEMOS GO ON A SECOND LONGER (2026-12-30, branch `pb-demo-tail` on CE main 381b03a4, worktree `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi";
  user: "if they land at the exact tick the run ends you dont see the final score ... if its got the 2s record 3s")
- Auto Save PB Demos: 3 s after the run instead of 2 for 1-Ups, challenge packs and Skate 2 spots; 1 s instead of none for every other spot, whose run already
  has Skate 3's 2 s after the timer in it (those are the ones that missed the final score). Still cut where the skater is moved. `pb_rollaway_ticks` in main.cpp;
  research/modding/PB_LEADERBOARD.md "Rollaway tail".
- Checked in hidden solo rounds: a combo landed on the run's very last tick at a Skate 3 spot, its score in the last second of the demo in the Replay Editor;
  a pack and a 1-Up; all their demos verify. In a video of a pack's or a Skate 2 spot's Party Play PB the third second is black: the game goes black there 2 s
  after a run.
- NOT checked: an online round, a full build and test run (main.cpp alone rebuilt, on 77430774; no test covers it).

THE LEADERBOARDS SHOW THE SITE'S CATEGORIES ON EACH PHYSICS (2026-12-29, branch `records-site-boards` on CE main 1423eced, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`,
  session "Online"; the user, asked "Make the in-game Leaderboards show the same categories as the site?": "Match the site"; merged into CE main 2026-12-30)
- The site changed on 2026-12-29: Skate 3 Normal and Hardcore have Overall only, on every map; a Skate 1 or 2 map's Old School is on Skate 2's physics only, its other
  categories on Easy only. The game showed the others there as empty tabs, and Old School where it has no runs instead of where it has them.
- `RecordsPage::categories` (viewer/examples/records_page.hpp) is that rule now, written out: `/api/game` does not say on which physics a board is, `/api/maps?game=&physics=` does.
  When the site changes it again, the game needs it again. docs/rendering/PAUSE_MENU.md.
- Checked: test `records_page_units`; the page's own code over the site's lists of the day, 320 spots on five physics: the same boards in the same order as `/api/maps`;
  one hidden game, pictures: Megapark's eight boards on Easy, Overall alone on Normal and Hardcore, Rock Blocks' two on Normal, Getting Technical's Old School and its run on Skate 2's physics; 0 validation messages.
- NOT checked: a full build and test run (built: that test and the game), a controller.

PLAYTEST 825969 (2026-12-29, CE main 44a25bd1; user: "if everything weve done today is in main, including upstream, ... build the playtest, do it fast").
  Replaces 951463, which is release V.0.5.4.
- Everything merged after 951463: the entries between this one and PLAYTEST 951463. Notes since V.0.5.4: build-dist\discord-825969.md.
- Not in it: `skate1-2-physics`, `linux-support`, `quick-pop-research`. GitHub main is the same code.
- Joins 0.3.9 servers only. build-dist\playtest refreshed in place, signed (build-dist\sce-release-825969.sig). Not zipped.
- Checked: all 294 tests on this code and all launcher tests; the exe's hash; signed; one hidden, silent, offline run of the playtest's own exe: University loads, 1,200 frames, clean end. NOT checked: by hand, launcher.exe on a real screen, online with other people, ray tracing with everything merged.

CLOSE GAME IN THE PAUSE MENU, NO XBOX WORDING (2026-12-29, GitHub PR 22 by daytryan, branch `menu-close-game`, merged by the CE main session;
  user: "get the prs from github got some new stuff"; merged into CE main 2026-12-29)
- Options > Close Game, the last row: asks first (No is picked), then closes as the window's X does. The game's texts no longer say Xbox LIVE, gamertag or
  gamer card (`AptLocalization::use_plain_words`, all six languages); the Xbox LIVE tab reads Online; the party row is greyed (`party_row_works`).
- Also fixed: a setting changed on a page still open as the window closes is saved; packing a long clip at the end holds the close watchdog.
- Read whole before the merge. Tests: `crossbar`, `help_overlay`. NOT checked: Close Game in an online session.

THE CHALLENGE MAPS SHOW EACH PLACE'S OWN MAP (2026-12-29, GitHub PR 21 by daytryan, branch `old-maps`, merged by the CE main session;
  user: "get the prs from github got some new stuff"; merged into CE main 2026-12-29)
- The Challenge Map, the Online Challenge Map and Party Play's show the map of the picked row's world: Skate 1, Skate 2 and its DLC, the Skate 3 DLC,
  skate.School, a park's screenshot, Skate It (put together from its Quickplay menu). Read from the player's own data; without it the city map, as before.
- `MissionHost::map_view`, `ChallengeMapModel::MapView`, `tools/deck_viewer/old_city_maps.hpp`. Tests: `old_city_maps`, `challenge_map_panel`, `online_places`.
- Read whole before the merge. NOT checked: in the game by us; online with other players.

CRACKLING SOUND WITH THE GAME IN FRONT (2026-12-29, branch `sound-crackle` on CE main 43e1782f, worktree `.CLAUDE WORKSPACES\skate3-ce-online-hardening`,
  CE main session; user: "got a user whos audio is bugged asf", "It crackles", "Merge it"; merged into CE main 2026-12-29)
- Once the sound has run dry, the game keeps 85 ms of it ready instead of 43 ms until it is closed. research/SOUND_PROGRESS.md, log 2026-12-29.
- NOT checked: on the player's PC. Whether it is their cause is not known (their log's `ran dry K times` says it).

PACK ITEMS' NORMAL MAPS: GONE CLOSE UP, BUMPS LIT AS DENTS, OWN LIGHT LEVEL (2026-12-29, branch `pbr-normals` on CE main 43e1782f, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pbr-normals`, session "Cosmetics"; user: "if you get too close it smooths and its normal map strenth is way too
  high and the lighting shading is off, work on that first", "Merge it"; merged into CE main 2026-12-29)
- Only the host PBR branch of renderer/shaders/map.frag (pack items with their own mesh or roughness / metal maps); the game's own clothes do not
  go through it. Causes, fix and how to check them: research/modding/CUSTOM_COSMETICS.md 1b "Shader".
- Checked in hidden runs, 1080p and 4K: panels tilted by the map match panels really tilted (2 / 255; swapped before), grey trousers as bright as
  the game's own (1 %; 16 % darker before), the Dr. Martens' stitching and creases show at 4K where they were gone.
- NOT checked: skating, online, night, Skate 1 / 2 / It worlds. Open: the Skate 2 terrain code in the same file uses the same `pbr_t` / `pbr_b`
  frame without `pbr_side`, so its bumps may be lit the wrong way round too: not looked at.

THE DEBUG CAM WORKS WHILE YOU WATCH SOMEONE ONLINE (2026-12-29, branch `spectate-debug-cam` on CE main 4ec3f10b, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`,
  session "Online"; user: "make it so when your spectating someone or watching someone play in spot battle or other game modes allow the debug cam to work atm it still
  attached to the user", "merge it once the checks pass"; merged into CE main 2026-12-29)
- Before: it opened, this game froze, and the view stayed on the watched player, whose camera is set once more after it (3a90efad, 12-05).
- Now, in someone else's turn and in Spectate, it has the view and the game runs on. F2 / D-pad Left + right stick click: back to the player. B: the same in a round; in
  free skate the skater is put on his board there, as always, and the watching ends. It closes by itself when the own turn starts. research/ONLINE.md, last section.
- Checked: full build and ctest 309 of 309 with main 01129163; with 4ec3f10b main.cpp was compiled alone, no full build or test run. Two hidden games on a local server
  with the real button pair and sticks from a pretend pad: free skate against the version before, and a whole Spot Battle (numbers in ONLINE.md).
- NOT checked: a real controller, three or more players, a tournament commentator's F2, the sound from the camera's place, turn games other than Spot Battle.
- Open, from reading only: on your own turn in a round it still freezes this game alone, and B puts the skater anywhere. Blocking it there is the user's call.

TESTING TAKES HALF AS LONG (2026-12-29, branch `test-prune` on CE main 29d1c70f, worktree `.CLAUDE WORKSPACES\skate3-ce-flaky-tests`, side session of the CE
  main session; user: "could you prune some of the tests, alot are old asf, keep them if you think its needed just testing takes a while yk"; merged into CE main 2026-12-29)
- A full ctest takes 38 to 47 s here (ten at a time); before, 74 s on a quiet PC and 107 s on a busy one. 287 tests instead of 309.
- Most tests are short (about 200 take under a second), so dropping old ones gains nothing. The time was in a few that did needless work:
  - `foreign_cosmetics` (62 -> 38 s on small cores): 980 lines that measured and printed, with no check in them, are out. All 604 checks give the same results.
    To measure again: `git show 29d1c70f:assets/tests/foreign_cosmetics_tests.cpp`. It reads each texture once.
  - `waist_fit`: without the 53 pairs of Skate 3 marquee trousers it drew and never judged; on half the processor, beside the other tests instead of alone.
  - `old_city_ambience` (41 -> 12 s): one bed per game in full, 20 s of each other one. Damage later in those beds goes unseen.
  - `vulkan12`: a shader without a discard is validated once, not twice.
- The 22 tests that could only skip here (and counted as passed) exist only where their private recording does: `*_vs_rust`, speed_wobble_tu3, the animation
  graph replays, anim_pose_tu3_interpreter. The recordings are in skate 3 cpp's `research\private`; linked in for one run, all of them ran: 0 mismatches.
- 39 tools that no test, script or target uses are no longer built each time (list: "tools by hand" in CMakeLists.txt). To get one:
  `cmake --build build/game --config Release --target skate3_<name>`. A change that breaks one shows only then.
- Checked: full build; ctest 286 of 286 in four full runs, two of them with the waist test apart (-E world_query_candidate, SKATE1_DATA and SKATE2_DATA set);
  `old_city_ambience` still fails on a damaged ambience.big; two of the tools built on request.
- Open: the build itself was not timed before and after.

THE PARK EDITOR ON EVERY MAP (2026-12-29, branch `claude/park-editor-anywhere-95b464`, worktree `.claude\worktrees\park-editor-anywhere-95b464`, side session of Core: S3CE;
  user: "make it so da park edita is the objekt droppa now in out of parks", 2026-12-29: "push"). research/CITY_PARK_EDITOR.md.
- LB + B outside a park opens the whole skate.Park editor (catalogue, free camera, snapping, sizes, styles, colours, groups), not the props-only dropper. What is built is kept per
  map in `<profile>/CITY_PARKS/<map>.city`; skate.Park saves and the maps themselves are never written. LB + Y resets all of it, with the game's own question.
- Off the map in online games and Party Play, back afterwards. A demo carries what stood on its map (`city` line, research/DEMO_FILES.md).
- NOT BUILT since main V.0.5.4's follow-ups came in (ray tracing 4cf775ce; bloom, online edges, the pros 06df6c07): the merged code has not been compiled. Built pieces in ray
  tracing (shadows, reflections, the rays' light) are written and read over by a second session only.
- Checked before those merges, on V.0.5.4 code, hidden runs in University: the editor opens, a piece is picked, placed, saved and there after a restart; day, rain and Dynamic
  Lighting look right; seven test programs of the parts touched pass.
- NOT checked: riding and grinding on a built piece, a placed prop, reset, the session marker, park and back, demos with and without pieces, online, Party Play, challenges, every
  other map (Skate 1 / 2 too), speed and memory with many pieces, all tests.
- Next: the build and those checks wait in this PC's queue (scratch scripts batchA.sh, batchB.sh), then fixes on top of main.

THE PROS OF SKATE 1 AND SKATE 2 AS WHOLE SKATERS (2026-12-29, branch `claude/s1-s2-pros-68dcf9`, side session; user: "Can u port the marquee and
  pros from skate 1 and 2", "can u port there marquee cosmetics too"). research/SKATE1_SKATE2_PROS.md.
- 36 of Skate 2's and 28 of Skate 1's in Free Play, Call Skater and Party Play, after Skate 3's, built at run time from the player's own discs.
- Checked on 6f1cfe74: full build, 309 of 309 tests, all 64 looked at in the picker (front, back, side, face), ten ridden, day and night, Party Play, a
  demo, online with and without the files. The one fault seen, white streaks in Skate 1 hair, is fixed in 40270c38.
- NOT checked: the merge with ray tracing and bloom is not built (read through only); 40270c38 itself was built and its three related tests pass. The hair fix
  and the whole trousers and shoes of Eric and Mike in Edit Skater (new with it) were not looked at in the game yet.
- Next, as soon as the PC is free: build the merge, look at both, then list the left-out Skate 1 haircuts that look right (`kSkate1LeftOut`).
- State: on main, pushed 2026-12-29 (user: "push it").

ONLINE EDGES ON EVERY COMPETITION MAP, AND IN PARTY PLAY (2026-12-29, branch `claude/comp-map-boundaries-02ff1b`, a side session of "Core: S3CE"; user: "need
  to do online fuzzing boundries on all comp maps", "add it to party play", "i dont want you to make boundries for maps that dont have them", "push what u got")
- Every online place has the edge the original games have for it: static from 13 m, sent back outside. New: all 35 Skate 1 games, 19 San Van free skates, the
  (Manual) row, Black Box Park's 1-Up; New San Vanelona's Downtown West had Skate 3's Downtown edge. None is made up or lent. Table: research/ONLINE_EDGES.csv;
  rules, versions together and oddities: research/ONLINE.md "Edges on every competition map"; code: tools/deck_viewer/online_boundary_files.hpp.
- Party Play: Better Party Play > "Play Area Edge", on by default. Demos carry the edge and mark each send-back (research/DEMO_FILES.md).
- `hom_indu_02_ol` starts at its own spot, not its career twin's 93 m outside the edge. Spawn on Player refuses somebody past this game's edge.
- Checked, all on the code before main's ray tracing came in: the game builds; ride after ride over every edge without rendering, no fault in any edge (the run failed on
  one start field no round reads; the check is corrected, not run since); hidden games: right edge loaded in five places, static in Park 'N Play, "Play Area
  Edge" off and Free Roam take it away, a skater put outside in the Hall of Meat round is sent back, that round starts inside.
- PUSHED ON THE USER'S WORD BEFORE IT WAS FINISHED (their game was open, so nothing could be built). NOT built: the merge with 4cf775ce, the test aid
  `cross=`, the Spawn on Player line. NOT checked: a skater RIDING out over an edge in the game, playback of demos with an edge and of old PB demos, ctest,
  mods_check, V.0.5.4 and this version in one session (read in the code only), by hand. The jobs for these wait in the shared queue.

B LEAVES THE SHIRT'S GRAPHIC PLACES IN EDIT SKATER (2026-12-29, branch `claude/shirt-graphics-stuck-5ec8ad`; user: "when putting graphics onto a shirt you
  always get stuck on the adding graphics menu and u cant exit it", then "push the fix")
- Shirt Graphic Location (Front, Back, Left Arm, Right Arm) has no B in the real game: there A on Adjust Graphic leaves for Merchandise. Since 2026-12-26 A
  goes back to the graphics list, so every way from that menu led back to it. It has B Back now, to Edit Clothing with the list's own camera.
  assets/src/create_skater.cpp; research/CREATE_A_SKATER.md "Several graphics on everything".
- NOT built and NOT run when it was pushed (the user's game was open): from the code alone. A test that walks every graphics menu in and out
  (`picked_first`) is on the branch, on this PC only, until it has been built.

BLOOM IN THE GRAPHICS OVERHAUL (2026-12-29, on main; branch `claude/overhaul-bloom-5d340b`, worktree `.claude\worktrees\overhaul-bloom-5d340b`, side session of Core: S3CE; user:
  "also pls add a bloom effect to the graphics overhaul", then "push"). Design, the numbers and how they were found: research/OVERHAUL_BLOOM.md.
- Game Settings > Mods > Graphics Overhaul > Bloom: Bloom (off by default) and Bloom Strength 1 to 10; the Replay Editor's Graphics tab has it too. Everything bright in the picture
  glows softly; it takes the place of the game's own small bloom while it is on. No preset holds it, turns it on or off (user, later that day: "dont make it auto on
  btw make it like the dof"). The old "Light Bloom" row (the lamps'
  halos) is called Light Halos now, same setting.
- Built and tested in its last state with everything on main (839055b0, the ray tracing chat's full build of 2026-12-31): ctest 296 of 296. Run in the game before that (ea9c76c1): University, DownTown, Industrial and the
  Skate 1 and 2 maps with Bloom on, three of them with the Vulkan validation layers and no message; `mods_builtin` and `picture_bloom` passed.
- NOT checked yet, queued on the branch (hidden runs with that build): that the picture with Bloom off is the same as before; the new strength in the game
  (tuned on saved pictures only); ray tracing with it; HDR, Classic Look, the Vulkan 1.2 mode, 4:3 and ultrawide; the cost at 2560 x 1440.
- NOT checked and not queued: AMD and Intel cards, custom maps, Render Video, by hand.

RAY TRACING IN THE GRAPHICS OVERHAUL (2026-12-29, on main; branch `claude/ray-tracing-7eb622`, worktree `.claude\worktrees\ray-tracing-7eb622`, side session of Core: S3CE; user: "i want
  you to work on ray tracing in the graphics overhaul", then path tracing, everything made to glow gives light, the weather, "allow low med high for raycount ect", "re work all the current
  presets ... make it a toggle in the presets", more presets; after playing it: "its good", "just push it to main"). Design, passes, numbers, test aids: research/RAY_TRACING.md.
- Game Settings > Mods > Graphics Overhaul > Ray Tracing: Sun Shadows, Lamp Shadows, Ambient Occlusion, Reflections, Emissive Lights, Path Tracing, Ray Quality; all off by default. The
  replay's Graphics tab has them too. Grey with the reason on a card without ray tracing and in the Vulkan 1.2 mode. Presets page: Ray Tracing switches all of it, and a preset may have
  `rt_<key>` lines for that look. Twenty-five presets, ten of them new; Blue Night and Green Night skies.
- Checked: full build; every test passes (`mods_builtin` again after the last menu fix); hidden runs with the Vulkan validation layers and every ray on, by day, in rain, snow and storm: no
  messages; University, DownTown, San Vanelona by day and night; the user's own runs on an RTX 3070. Cost there at 2560 x 1440, all rays: + 9 ms Low, + 11 to 13 Medium, + 18 to 22 High,
  measured before the last speed-up.
- NOT checked: AMD and Intel cards, Skate 1 maps, custom maps, HDR, Party Play, videos rendered with rays, the Vulkan 1.2 mode by hand; the picture and speed with every ray off against
  the build before, side by side.
- Next, on the branch, not built yet: the presets after a second round of judging, softer sun shadows under a closed cloudy sky, docs/MODDING.md.

REPLAY EDITOR: REWINDING NO LONGER STACKS THE TRICK NAME (2026-12-24, branch `claude/cool-babbage-39c7cc` from main 4ff49a74, worktree
  cool-babbage-39c7cc, side session; seen in Quick Export test runs as "Kickflip" three times). research/DEMO_FILES.md "The HUD a demo keeps".
- Cause: scrubbing reset the port's trick-name state but not the trick display movie, which keeps its own list of the line's names, so
  every scrubbed frame added the same name again. Rewinding between two trick notes also let the movie age forward (names faded early).
- Fix: a jump or any step back restarts the movie (`TrickDisplayScreen::reset`) and feeds the sequence on screen again with its clock
  (`demo_hud.hpp` `TrickPlayer::jump`, `apply`; main.cpp, also the TAS viewed tick). Leaving the editor resets the display too.
- Checked: Release build of all targets; ctest 276/276 (without world_query_candidate) with new `demo_hud_tests`; hidden University runs:
  before "Kickflip" x3, after one; play and rewind in one run within 1-2 movie frames at the same tick; a rewind frame's restart costs
  4 ms mean, 6 ms worst (134 frames). Screenshots: build/hud-shots/ in this worktree (not tracked).
- NOT checked: what the retail console does (the HUD row is our addition; the reference is the editor's own playback), a real pad,
  the TAS viewed tick in game (unit test only), leaving the editor in game, Skate 1 / Skate 2 HUD styles. Fast forward still fades
  later in ticks than playback (the movie runs on real time). Seen, not changed: the editor's "LS Hide" prompt sits on the score.
- Put on main 33f8ca94 on 2026-12-30 (user: "push everything u havnt already"): Skate 1's movie keeps its own way to jump (7b7b6d36), the others start over.

CLOTHES ARE DRAWN FROM BOTH SIDES (2026-12-29, branches `clothes-both-sides` ("it looks good merge it") and `clothes-own-inside` (the linings
  below; "Merge it"), both merged into CE main, worktree `.CLAUDE WORKSPACES\skate3-ce-clothes`, session "performance bugs"; user: "make clothing not do backface culling ples")
- What a skater wears (tops, trousers, shoes, socks, hats, belts, wrist items, props, rings) shows its inside at a neck hole, a sleeve end, a hem or a skirt
  instead of the background: `worn_material`, assets/src/skater_model.cpp. On purpose unlike the game, which culls it all (research/CULLING.md section 5), so
  this one is not a retail fix for skate 3 cpp. No switch.
- As before: the body, the skin a shaped top leaves bare, hair, beard, piercings, board, glasses, full custom characters.
- An inside face is lit with its normal turned round. One closer than 35 cm to the camera is left out: the Advanced Editor's Head Cam sits in the head.
- `clothes-own-inside`: the insides a garment brings itself stay one-sided as in the game (`find_insides`, same file; how they are told apart: research/CULLING.md):
  the strip behind a hem, a jacket's lining, a closed shell. The first merge drew their backs: the women's pack's pleated skirt got a pale hem where
  its two layers cross, and a white line hung under Mark Appleyard's tee from behind. Each such sheet moves to a one-sided copy of its material, at most
  one per item, and is drawn first: two draws an item, not one a sheet (a pack's studded belt would have made 1,076).
- Skate 1 and 2 clothes and loose hems gain the most; many of Skate 3's own have modelled edges and look the same.
- docs/MODDING.md and the Blender cosmetics kit say it too: a single sheet will do.
- Checked for the first merge: before / after pictures of 199 clothes (gaps filled, nothing lost); from inside a cap and a Head Cam ride (as before); three
  recorded rides frame by frame (no flicker); the user's skater and three men in the sun at University (at most 600 px of 2560x1440, nothing glows); insides
  coloured on 458 of the game's clothes, 800 pictures: at openings, and the linings above.
- Checked for `clothes-own-inside` with main 4ec3f10b: full build 0 warnings, ctest 292 of 292; the rule run over all 1,244 clothes of the game and 1,128 pack
  items; 24 pictures against the original: skirt, belts and linings as before, the openings (unzipped hoodie, shorts, a tucked polo) still filled.
  One run in University at the normal spawn with the user's skater and the pros: clean, 27 models loaded as before; the
  skater's picture is the first merge's but for 11 pixels at the shoes.
- Known, left: the strip under Ryan Gallant's hoodie that stands in for a tee shows its inside from below and behind, a white band (the original: a gap).
- Speed: NOT measured. Six runs at 17:16 fell into the time the PC was hot and pinned to its small cores, so they do not count; `speed.sh` again when the user
  says so (it needs a quiet PC).
- Not checked: other players' clothes online (the same drawing code), an RTX-less or old card.

THREE TESTS THAT FAILED NOW AND THEN, AND A HANG WHEN A VIDEO ENDS (2026-12-29, branch `flaky-tests` on CE main 5fc0db2e, worktree
  `.CLAUDE WORKSPACES\skate3-ce-flaky-tests`, side session of the CE main session; merged into CE main 2026-12-29)
- `video_writer_tests` (crashed twice, 12-20 and 12-28): a fault in the game's own video writer (Render Video, Quick Export). After each video it called
  MFShutdown and CoUninitialize while Windows' and NVIDIA's threads could still be finishing that video. Seen: a hang, every thread waiting, MFShutdown
  on one side and the encoder's callbacks on the other. Now Media Foundation starts once and stays; a cancelled or dropped video waits for the encoder
  (Finalize) before its file is deleted. The test takes 6 s instead of 14 to 25: the encoder is no longer loaded again for each video.
- The crash itself was never reproduced (about 1,350 card videos and 2,900 software ones on the old code), so that this was its cause is likely, not proven.
- `mods_builtin`: two causes, both in the test. One fixed folder in %TEMP%, wiped by another worktree's run (8 of 8 failed); and the Random Weather check
  missed its limit by chance in 1 run of 57 (now four times as long). ctest now gives every build its own folder, %TEMP%\skate3-tests-<build>, for
  all tests (CMakeLists.txt, test_temp.cmake): no need to set TEMP by hand any more. The shared `local\` junction was not a cause.
- `discord_presence`: "stops at once" allowed 1 s, too short on a busy PC. The wait it must not sit out is an hour now, and the test's own limit (2 minutes)
  catches it; a client changed to sit it out still fails.
- Checked: full build; ctest 308 of 308 (-E world_query_candidate, ten at a time, plain TEMP, SKATE1_DATA and SKATE2_DATA set). Repeated under the loads that broke them: mods_builtin 8 of 8 beside
  another copy in the same TEMP, discord_presence 28 of 28 starved, video_writer_tests 20 of 20 (four at a time, processor load beside them).
- A real export with the merged code (1fc2c17d, hidden, an 11.6 s ride, 1080p60 with sound, the card's encoder): done in 15 s, the file plays through, a clean exit.
- NOT checked: a cancelled export in the game itself; the hang again on the card with the fix. The runs that caused it were stopped: during them the NVIDIA
  driver reset (OBS's replay buffer stopped) and the PC stood still for 12 minutes. Details, stacks and tools: side-session note `ce-flaky-tests.md`.

ONLINE: ONLY 0.3.9 SERVERS (2026-12-29, branch `online-no-fallback` from CE main 5fc0db2e, worktree `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, the CE
  main session; user: "close up and open issues")
- The switch-over code of V.0.5.3 and playtest 951463 is out: no second sign-in as 0.3.8, no 0.3.8 challenge list, no plain chat letters. The official
  server runs 0.3.9 (the user's own run of 2026-12-28). A 0.3.8 server now refuses the game with the usual message.
- Nothing changes on a 0.3.9 server. How it worked: research/ONLINE.md "The switch-over build".
- Checked: skate3_online_probe against local servers: 0.3.9 signs in, 0.3.8 refuses (code 4); full build and all 308 tests. NOT checked: the game itself on a real 0.3.9 server.

QUICK EXPORT: EVERY FRAME RATE, AND A NAME FOR THE VIDEO (2026-12-29, branch `quick-export-names` on CE main 5514beb5, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "allow to quick export to rename it, and also allow quick export to be all
  the fps values not just 30 60")
- Regular replay editor: Quick Export's rows are Export, Frame Rate (24, 30, 60, 120, 144, 240: left / right in place), Quality and Cancel; the last
  choice stays while the game runs. Advanced Editor: a button for each of the six. One list for both and for Render Video (`render_rates`,
  replay/demo render_settings.hpp), so Render Video has 24 now.
- A finished video opens the game's naming box, "Name Video", on the file's name, in both editors (the Advanced Editor has no text field: the regular
  editor under it draws the box, `EditorScreen::name_video`). A / Enter renames the file, B / Esc keeps the name; "Video saved" comes after it.
- `History::rename_clip` names demos and videos: the same rules, the file's own ending (typed or not), never over another file.
- Fixed with it: the game's lines for the player (a replay's sound is ready) were taken by the regular editor hidden under the Advanced Editor and never
  shown; that editor shows them now.
- A size and rate H.264 cannot hold (above about 2560x1440 at 144 or 1920x1080 at 240) becomes H.265, as Render Video's: docs/DEMOS.md "Encoders".
- Checked, on CE main ba3d31ef: full build without a warning, ctest 308 of 308, none skipped. New tests: the popup's rows and every rate, naming (kept,
  refused, under the Advanced Editor), the files' names (replay/tests); the popup and the box on the game's own movie (mods_check). In the game, hidden,
  2560x1440, one ride of 5.9 s: 60 fps (name kept with Esc), 144 fps (typed, Enter) and, from the Advanced Editor, 240 fps (typed, A): the files have that
  rate, the ride's length and its sound, and no frame repeats another. The 240 fps one is H.265.
- NOT checked: a real pad and window, 4K, a PC without an H.265 encoder (it says which rates work), a hand-typed name in another alphabet.
- Main moved on after that (the controller hotkeys, the white on clothes, the launcher's Reel: 5514beb5). Only HANDOFF.md and docs/DEMOS.md in
  common; the joined code (0ba0ca5d) is built and passes all 308 tests.
- State: merged into CE main (user: "Merge it"), not pushed. Community Edition only (skate 3 cpp has no Quick Export).

THE LAUNCHER PLAYS YOUR VIDEOS ITSELF (2026-12-29, branch `reel-videos` on top of CE main 0ba0ca5d, worktree `.CLAUDE WORKSPACES\skate3-ce-reel-videos`, a side session of the
  CE main session; user: "allow user to play em back in the launcher too")
- Reel > a video > Play, or a double click: it plays in the page, in the lists' place. Pause (Space), a bar to jump along, volume, Back (Esc), and Open in Player for the PC's own
  player. It pauses on another page or when the launcher hides, and Back frees the file at once (rename / delete right after).
- launcher/gui/video_player.py: Qt's player, in the exe already, on Windows' own Media Foundation (its default, DirectShow, reads no .mp4). Qt draws the frames. Do not go back to a
  Python video surface: it hung or crashed the launcher in about one close in three. The colours are put back to full range (Media Foundation hands out 16 to 235).
- launcher/main.py ends the process at once when all is closed, as the updater did already: Qt's and Python's own shutdown could crash or hang there.
- Checked: all 417 launcher tests; the whole player in the real window, unseen; inside a packed one-file exe; a real Export Video from the button (a 6 s demo in 53 s, listed at once,
  then played), which the entry below had left open.
- The "video stuck on its first frame" (2 of 67 starts) was neither a frame nor stuck: it still said "Loading..." after 8 s. Qt asks for the OpenGL and Direct3D 9 drivers in the
  window's thread at the first video, and on a busy PC that takes long, with the window frozen; every load finished in the end. Now `load_drivers` gets them on another thread
  first. Longest freeze at the first video, before / after: 0.8 to 1.1 / 0.35 to 0.5 s, and 18 to 33 / 0.5 to 0.9 s on a PC starved on purpose. After 5 s the picture says "Still
  loading: your PC is busy."; Back works meanwhile. No retry: it would start the wait again. The first video may start 0.2 to 0.4 s later than before.
- Closing the launcher right after Play: main() ends the process itself, before Qt is taken down (15 of 15 clean closes through the real main(), 50 to 1500 ms after Play). It ended
  one step later before, and drivers still loading crashed it there.
- A real Export Video again, with the game built from 0ba0ca5d: 44 s, listed at once with its picture, played.
- Open: the graphics driver itself stood still for everybody twice while this was tested beside other sessions' games (11:59, with a driver reset in Windows' log, and 12:03 to 12:15):
  the launcher waits then like any program. The sound was never listened to (tests run at volume 0).
- Seen once, not from this and not fixed: a crash in tests/test_controllers.py, in the main window's folder watcher (gui/main_window.py `directoryChanged`, a lambda called while its
  window was going away). 24 more runs of that file were clean.
- State of these fixes: committed on `reel-videos`, not merged yet. The player before them:
- State: merged into CE main 2026-12-29 (user: "Merge it"), not pushed.

THE LAUNCHER'S REEL SHOWS YOUR VIDEOS, AND EXPORTS THEM (2026-12-29, branch `reel-videos` from CE main 906660bf, worktree `.CLAUDE WORKSPACES\skate3-ce-reel-videos`, a side
  session of the CE main session; user: "under reels in the launcher show the videos you have exported allow you to export from the launcher, show thumbnails of the videos and
  put videos next to pbs for the filters")
- `gamedata\videos\*.mp4` are listed with the demos and saved replays, in the list and the grid; All / PBs / Videos. A video has a play sign on its picture, a frame of it.
- The page's Render button is now Export Video, first in the row, beside Export Demo...; the finished video is listed at once. A picked video has Play, Export Copy..., Rename...,
  Delete... instead. A copy is made off the window's thread.
- Only whole videos are listed: an .mp4's header is written last (launcher/backend/reel.py `video_seconds`), so one still being rendered, cut off or broken is left out.
- The pictures are Windows' own thumbnails (launcher/gui/video_frame.py, ctypes, nothing new in the exe), one at a time off the window's thread, kept while the launcher is open;
  Windows keeps its own copy on disk. Where Windows has none (no codec, Wine) the tile stays dark.
- A refresh of the page keeps the scroll place now, as it kept the pick and the search.
- Checked: all launcher tests; the real window unseen on copies of the user's files (25 items: open in 83 ms, all nine pictures 0.5 s later), down to the smallest window; the same
  code inside a packed one-file exe; the game's video writer watched while it wrote with each encoder: never listed before it was whole.
- NOT checked: a real Export Video through the game from the new button (the user's game was open; the command it starts is unchanged), Play in a real player.
- State: merged into CE main 2026-12-29 (user: "Merge both"), not pushed. Playing a video inside the launcher: the entry above.

A PICKED WHITE ON CLOTHES IS THE GAME'S OWN WHITE (2026-12-29, branch `true-white` from CE main ba3d31ef, worktree `.CLAUDE WORKSPACES\skate3-ce-online-hardening`,
  the CE main session; user: "small bug, when adjusting colors bright white is actually not fully white")
- The game tints its white clothes 2.5 (the clothes are painted grey); a picked colour stopped at 1, so `#FFFFFF` was seen at 63 % of that. Picked colours
  on hats, tops, socks and pants with a colour mask now rise to 2.5 at full brightness; dark ones hardly change, bright ones saved before get brighter.
  research/modding/CUSTOM_COSMETICS.md "White clothing is white"; code: `cac::clothing_tint`, assets/src/create_skater.cpp.
- Checked: a picked white gives the same tint line as the game's white preset (`custom_cosmetics`, on the game's own data), and the related Edit Skater
  and save tests; the full build and ctest 308 of 308 on main 0ba0ca5d (with everything merged that day). NOT checked: a picture in the game. skate 3 cpp has no colour sliders: nothing to fix there. Merged 2026-12-29 (user: "Merge both").

THE CONTROLLER'S SHORTCUTS IN SETTINGS > GAME > HOTKEYS (2026-12-29, MERGED into CE main (user: "Merge it"), not pushed; branch `controller-hotkeys` from CE main 906660bf with ba3d31ef merged in, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pad-hotkeys`, side session of the CE main session; user: "add the controller binds too like debug cam and fast restart for party
  play. youll have to poll the controller to set em")
- Four rows under the keyboard's: free camera (D-pad Left + RS), Party Play fast restart (LB + D-pad Up), watch the next player (LB + B), spawn on that player
  (LB + X). Click one, hold the new buttons, let go: saved. Esc cancels, nothing for 5 s ends it, Reset puts these back too.
- The launcher reads the pads itself, through the Controllers page's own reader and layout, so a PlayStation or remapped pad gives the buttons the game sees.
- Two or more buttons, triggers count. Refused with the reason: one button alone, Start / Back, LB with the D-pad, A, B or Y (the game's own LB menu; an
  action's own default stays allowed), and buttons that would set off another of the four.
- File: the same `hotkeys` line, `pad_free_camera:Down+RS pad_restart:RB+X`; a bad or clashing value is the default. Read once, at the start of a run.
- Game: `assets/hotkeys.hpp` has the table, one press rule and `PadCombo`; manual_cam's `toggle_chord` and the online `SpectateCombo` are gone into it. With the
  restart moved, LB + D-pad Up is Go To Marker in Party Play again. With watch-next moved, the quick menu's B row (its picture is B) no longer says Spectate Player.
- Test aid: `--menu-input padbtn=` takes any buttons of the table (`padbtn=RB+X`), and the free camera listens to it.
- Known limit: a trigger in the watch / spawn buttons still reaches the skater as a grab; the other buttons are kept from him until let go.
- Checked: full build; ctest 308, none failed (collar_fit and waist_fit skipped: no disc data here; world_query_candidate left out); launcher tests 411 passed.
  Hidden Party Play runs (University Spot Battle, Better Party Play and Debug Camera on), one with the game's own buttons and one with `pad_free_camera:Down+RS
  pad_restart:RB+X`: each reacts to its own set only, the free camera goes on and off, the round starts again three times of three. The launcher's reader found the
  Xbox pad on this PC (0.1 ms a read).
- NOT checked: a real press on a real pad, in the launcher or the game; a PlayStation pad; watch-next and spawn in a real online game (their press rule is in
  `playtest_config_exposure`).
- Left alone: the game's own LB menu, and controller buttons for the keyboard's actions (not asked for).
- State: merged, not pushed. skate 3 cpp has no launcher hotkeys: nothing to take over there.

TEAM LOGOS WITHOUT THE BLACK BOX (2026-12-29, branch `team-logo-alpha` from CE main 906660bf, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`, session
  "Online", a side session of the CE main session; user: "teams logos arent transparent on team challenges, they are meant to be")
- The red and the blue team's logo stood on a black box, squashed, on the results card and in the banners. The port loaded Edit Skater's thumbnail of the
  logo (fedynamic.big, picked by its name); the real game loads the logo's own texture by its id (createacharacter.big, TU3 825A5B20): cut out, 256 x 128.
  So does the port now. research/CAREER_STORY.md section 32; code: viewer/examples/pause_menu_host.hpp, "the team logos from the GAME".
- The same pictures serve the career's team results, the magazine covers and Edit Skaters' logo list (not reachable in CE). The start-up preview tool
  (skate3_startup_viewer) had the same mistake: fixed, it reads all 42 (its logo picker not looked at). Start-up costs the same: 1.9 ms to open the archive.
- Checked: full build; ctest 308 of 308. New test in skate3_hud_colour_check: fails on the old loader, passes now. All 16 logos on the results card and a turn's
  banner of each team, drawn by the real Vulkan renderer in software (SwiftShader), no validation message.
- Checked in the game: a team 1-Up of three rounds between two hidden games on the local 0.3.9 server. Both logos cut out in every banner and on the results
  card, in both games.
- State: merged into CE main on "CE and cpp", not pushed. The same fix is in skate 3 cpp's main (4a67caf7).

PLAYTEST 951463 (2026-12-28, CE main b8a11eb8; user: "make sure everything is main, and all upstream is pulled once online is done were gonna make a playtest").
  Replaces 373976, which is release V.0.5.3.
- Everything merged after 373976: the entries between this one and PLAYTEST 373976. Notes since V.0.5.3: build-dist\discord-951463.md.
- Not in it: `skate1-2-physics` with its s12 branches, `linux-support`, `quick-pop-research`. GitHub main had nothing newer.
- Joins 0.3.9 and 0.3.8 servers, as 373976. The official server took 0.3.9 at once in the user's own run of 2026-12-28, so
  the 0.3.8 fallback went out of the code on 2026-12-29 (entry ONLINE: ONLY 0.3.9 SERVERS).
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-951463.sig). Not zipped, nothing pushed.
- Checked: full build and ctest 308 of 308 on this code (online session), the exe's hash, the signature on both exes; a hidden run of the playtest's own exe loads University and draws it (not waited for its end). NOT checked: by hand, launcher.exe on a real screen, online with other people.

EDIT SKATERS' CHANGE NAME WORKS WHILE ONLINE (2026-12-28, branch `live-name` from CE main d2defd3b, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`,
  session "Online", a side session of the CE main session; user: "also make change name on the edit skater, make it like live update cause atm you gotta
  disconnect from ea nation cause we got rid of the button")
- The server takes a name at the sign-in only, on every version. So the game signs in a second time under the new name beside the old connection, joins the
  same session, takes the host over when the player has it, then drops the old connection. No server update. research/ONLINE.md "Change Name while signed in";
  code: tools/deck_viewer/online_play.hpp `Rename`, `Session::rename`, `rename_step`.
- What the player sees: the new name at once; the same session, host, lobby code, place, AFK and team. The others read "<new> joined.", "<new> is now the
  host" and "<old> left.", and the skater is gone for them for a moment (their games build it again).
- It waits for a challenge or a tournament to end, and for leaving a full session or a private one whose code this game never had: a popup says which. It also
  waits, without a word, while the session moves, a proposal is open, or the player is in Edit Skater's set or the Replay Editor.
- A name the server refuses: "Nickname not permitted.", and the old name is back in config.ini and on the card (assets/src/pause_submenus.cpp: the open card
  follows the online name). No answer: tried again a minute later.
- Checked: full build without a warning from this change; ctest 308 of 308, none skipped. The real `online_play::Session` without the game, on local servers
  0.3.8 and 0.3.9: twelve cases each (alone, as host, as guest, private, gone private, full, refused, two names at once, AFK, chat and a round after it, a
  challenge under way, the server gone in the middle). A rename takes under 0.1 s there, the skater is back for the others 0.1 s after the old one went. Two
  hidden games on the local 0.3.9: guest, then host, renamed in Edit Skaters with the menu up; same session, nobody moved, names right on the scoreboard.
- Checked 2026-12-29, two hidden games, both skaters in custom pictures: a refused name ("Nickname not permitted.", the old name stays on the card and in
  config.ini), then both renamed: the pictures stay on.
- NOT checked: the tournament's popup, a real internet connection. skate 3 cpp has no online: nothing to take over there.
- State: merged into CE main b8a11eb8, on GitHub, in playtest 951463.

HOTKEYS IN THE LAUNCHER: SETTINGS > GAME > HOTKEYS (2026-12-28, MERGED into CE main (user: "Merge it"), not pushed; branch `launcher-hotkeys`; worktree `.CLAUDE WORKSPACES\skate3-ce-hotkeys`; side session of the CE
  main session; user: "claude add a way to customize hotkeys in settings in the launcher")
- Twelve keys of play, a row each: Free camera F2, Record a clip F9, Save last run F10, Online chat T, PB Leaderboard Tab, Find online games F6, Realistic Mod window F12, Controller setup
  F8, 1.0 Bounce Pop F5, Frame-rate cap F3, Brightness up / down Up / Down. Click a key, press the new one; Esc cancels; Default hotkeys puts all back.
- A key another action has, or one the game keeps for itself, is refused with the reason and nothing is saved.
- File: config.ini `hotkeys = chat:Y record_clip:R`, the changed ones only. A missing, bad or doubled value is the default key.
- Game: `assets/hotkeys.hpp` is the one table (action -> key, the kept keys); main.cpp reads it once, at the start of a run, so a change needs a new start of the game.
  Texts in the game that name one of these keys show the chosen one, and so do the launcher's (Mods cards, Reel, the other settings' descriptions).
- A chosen key that is no F key works in play only: not over a menu, a text box, the Replay Editor or an editor window (it types or steers something there).
- Launcher: `backend/hotkeys.py` (its tests compare its two tables with the header), the rows in `gui/game_settings_panel.py`.
- Checked: with CE main fb066a06 in it: all targets; ctest 308 (collar_fit, waist_fit skipped; world_query_candidate left out, Malwarebytes flags it); launcher tests 395. One hidden game with `chat:Y pb_leaderboard:T
  record_clip:S`: S starts and saves a clip, T opens and closes the scores, Tab does nothing.
- NOT checked: a real keyboard by hand. A key that a keyboard set up as a controller (Controllers page) also uses is not warned about; punctuation keys that differ by country cannot be picked.

B CANCELS THE LOGO BEING PLACED IN EDIT SKATER (2026-12-28, branch `logo-cancel`, CE main 18de5597 in it, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "allow the user to backout of a logo adding on a item by pressing B when you do that
  cancels the thing they were placing").
- B in Adjust Graphic went back to the list and left the graphic on. It says Cancel now (the game's own word) and puts the graphics back as they were before
  the A, X or drop that opened the screen: a new one comes off again, one that was on goes back where it was. A keeps it, Y resets it, as before.
- In every Adjust Graphic screen: tops, decks, hats, the griptape, the player's own pictures on any item, and the tattoos. A dropped picture goes back to the
  menu it was dropped on. research/CREATE_A_SKATER.md "Several graphics on everything"; code: assets/src/create_skater.cpp, `FeState::before_placing`.
- skate 3 cpp keeps the real game's B (Change Graphic: the graphic stays on until another is picked).
- Checked: picked_first (114 checks: a hat's logo, own pictures, two dropped at once, the griptape, a tattoo; new and moved) and ink_menu (148). Full build
  without a warning and ctest 306 of 306 with `security-fixes-dec28` joined in (not on this branch alone). In the game (hidden): a brand logo on a tee, B: off;
  again, A: kept; moved, B: back where it was; a picture dropped on the tee and moved, B: off, back in Edit Clothing.
- NOT checked: a real controller; decks, hats, griptape and tattoos in the game (by the tests only).
- CE main fb066a06 (both joined with the belts, Chowder and the curled city): full build without a warning, ctest 308 of 308, launcher tests 374.
- State: MERGED into CE main (user: "Merge both"), not pushed.

MADE-UP FILES AND CHANGED GAMES CAN DO LESS (2026-12-28, branch `security-fixes-dec28`, CE main 18de5597 in it, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "also some security shi added", then "Fix them"; after a report by daytryan).
- Files from others (replays, demos, packs, maps, settings, saves, controller files, discs): a name in them stays in its own folder and on this PC, and
  starts nothing. Sizes and counts they claim are checked before anything is made of them (demos: replay/demo demo_file.hpp `most_*`; Skater XL maps:
  assets/src/unity_bundle.cpp, unity_crunch.cpp, third_party/crunch/README.md). A public build runs signed plugins only, SCE_ALLOW_UNSIGNED_PLUGINS=1 lets a
  maker try their own (research/modding/PLUGINS.md).
- Online: a look holds what Edit Skater can make (`remote_look.cpp`), a custom item keeps to a skater's size and to a few seconds of work (`ce_items.cpp`), an
  over-long message is left out and the connection stays. Another player, their camera and their moving pictures are drawn steady: what goes to and fro more
  than a few times a second is not shown while it does (tools/deck_viewer/steady.hpp). Their board is heard within 10 m of them, their chat line stays theirs.
- Online rounds (tools/deck_viewer/online_round_pace.hpp, research/ONLINE.md): the other players' facts are taken in the order a game makes them, a game
  hurries only for what its own clock lost and five seconds, and the server is told who holds a round. In a team game a player picks a team for themself
  alone. AFK and team changes, each a line on every screen, are taken once every two seconds.
- Saves (research/SAVE_FORMAT.md): a save that does not read is kept beside the new one and the game goes on from the save before it, with a popup; saving
  works again after a demo was played as its own game; a pack or the Challenge Maker never writes over the player's own challenges.
- A player notices: the lobby's host is asked before a free skate activity somebody proposed starts (the game's own bar; guests accept by themselves as
  before, and so does a host who is AFK); a flashing GIF shows its first frame to the others; other players' moving pictures play slower when many are worn;
  `SKATE3_ONLINE_TEST_*` work in developer builds only.
- The limits were set by what is real: 97 published challenges, 17 looks, 81 custom items, 81 demos, 72 recorded rides (153,864 frames), 152 pieces of
  ordinary videos and 98 Skater XL maps come out as before. "Crazy bail bug.s3demo", which truly flickers, is hidden for 4 of its 118 seconds.
- Checked: full build with the team mode in it, no warning; ctest 306 of 306, none skipped, with SKATE1_DATA and SKATE2_DATA set; launcher tests 374
  passed; both Blender add-ons in 4.2 and 5.2. The made-up maps, textures and meshes ran under the memory checker.
  Rounds on a bench of three and four round hosts with a made-up clock and network: 1-Up, Spot Battle, Hall of Meat, Death Race and S.K.A.T.E. change
  state at the same ticks as before for honest games, for one that hangs 12 s and for one that starts 8 s late.
  Rounds of three games without a window over a real skate2-server on this PC (this code, main's and both in one lobby): the same five kinds change state
  at the same ticks on every game, with a player 4 s late, one who hangs 4 s, one the server drops and one who vanishes too; times and scores are main's
  (a whole 1-Up on the same draw: every state, line and letter at the same tick). Team games the same way (two to eight players, 39 cases: late
  joiners, leavers, AFK, hangs, several games in a row): teams, states, spots, tables and results alike on every game.
  A player who changes team and AFK in every frame: 14 lines in 12 seconds on the others' screens, 1,042 before.
  The host is asked about an activity, nothing starts without their yes, and main's host never waits for a guest.
  In the game (hidden runs, `logo-cancel` joined in): 26 scenes against the build of the pull requests: 24 without a changed pixel, Edit Skater's two as near
  as two runs of one build (its idle). Six demos bit for bit, scores as recorded. A damaged save: the popup, the save before it, the damaged file kept;
  saving after a demo was re-run as its own game.
  Two games in one free skate on a server on this PC (this code with itself, and with an older build as guest and as host): the player who rides, flips
  and bails is drawn on every one of 6,012, 3,317 and 3,323 frames; a 1-Up is proposed, voted in and its lobby opens.
- NOT checked: a round with other people over the internet, a real controller, the question to the host by hand, plugins of a public build in the game. The checks above ran on e5c99150.
- CE main fb066a06 (both joined with the belts, Chowder and the curled city): full build without a warning, ctest 308 of 308, launcher tests 374.
- State: MERGED into CE main (user: "Merge both"), not pushed.

THE CURLED CITY BENDS TIGHTER AND ITS TEXTURES SLIDE; THE POINTS ON THE ROOFS ARE GONE (2026-12-28, by Drifty, joined on the user's "Merge it"; side session; user: "add scrolling uvs make the map
  bending stronger and get rid off the spike", then "Push it"). research/MAP_BEND.md 1, 5.
- Up to three times as tight a tube. The first UV of the map's plain materials slides (map.vert, `MapBend::scroll`); the roofs' code is deleted.
- Checked: all targets; ctest 295 (collar_fit, waist_fit skipped); hidden runs on DownTown at 200 and 300 %, 0 validation messages.
- NOT checked: the sliding in replays and videos, on Skate 1 / 2 maps, its frame rate, a real controller.

EDIT SKATER: NO WAY OUT OF EDIT CLOTHING ON A PROP (2026-12-28, MERGED into CE main (user: "Merge it"), not pushed; branch `edit-clothing-back`; a player's log sent as "crash from a user").
- The game had not crashed: X on a prop opened Edit Clothing with one row, Custom Texture. A only opened the pictures, B did nothing there (retail's menu
  has no B), so the player closed the game. Since the Custom Texture row (2026-12-23): v.0.5.2 and V.0.5.3 have it.
- Fix: Edit Clothing has B Back, to the grid it was opened from, with that grid's camera and pose (`CreateSkaterScreen::pop`; A from a multi-select list uses it too).
- Test: `picked_first`, the player's presses on the real movie; it fails without the fix.
- Joined with the belts and Drifty's curled city (a4397a30): full build, ctest 306 of 307. `video_writer_tests` crashed once (SegFault) beside two hidden games and
  a build of other sessions; 23 runs after it passed, six at a time too. Cause not found; no video code had changed. Rings and Belts: B and A give their camera back (tested).
- NOT checked: by hand in the game.

SEVERAL BELTS AT ONCE, AND PICTURES OF THE BELTS (2026-12-28, MERGED into CE main (user: "Merge it"), not pushed; branch `multi-belts` on top of `party-render-start`; worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session CE New Mods; user: "make it so you can wear multiple belts cause otherwise you cant wear the chains alongside
  otherstuff also add proper thumbnails for them", "render with the stomach out")
- Edit Skater's Belts list takes several, like rings and wrist items. A second belt lies outside the first, a wallet chain hangs over them.
  (`multi_slot` in create_skater.hpp, the belts in cas_live_skater.hpp; research/CREATE_A_SKATER.md "Several belts at once".)
- Skate 1's seven belts have pictures (assets/art/skate1_cas_icons). The wallet chains' pictures are in the user's CE Props pack, now 1.0.1
  (`Custom textures\items\ce_props.sce`, not in the repo): it has to be imported again to show them.
- Open: a belt's colour also colours the chain worn with it (one colour for the list, as rings). Two stiff belts sit at one height, so the last one hides the first (a strap
  end or buckle of it can show in a small spot); three get thick enough to come through a tight tee.
- Checked: ctest 302 of 302 with both discs. Hidden pictures of every belt and chain, a belt with a chain, two belts, two belts with a chain; two
  belts under tight, loose and no tops and on a fat skater drawn by the processor (`waist_fit --belt canvas,doubleleather --sheet`; the first red, the others yellow).
- Seen in the running game (hidden): a chain and two belts picked in the list, one taken off again, the list left and opened again.
- NOT checked: two belts seen by another player online (they go the way rings do), saved with Finish and loaded again (the record is tested).

PARTY PLAY VIDEOS START AT THE LAST RETRY (2026-12-28, MERGED into CE main (user: "Merge it"), not pushed; branch `party-render-start`; worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session CE New Mods; user: "Yes, do it", when asked "Make Party Play renders start from the last restart too?")
- Rendering a Party Play clip played the whole session first. Now it plays the opening until the first run is on, then goes on one second before the last
  LB + Up retry at least 5 s before the clip. The party runs as before, so its own screens are drawn by the same code (`replay::demo::clean_start(file, true)`,
  `demo_begin_at` in main.cpp; research/DEMO_FILES.md "Party Play videos").
- The whole run-up stays for 1-Up, for two or more players, for demos without marks (before build 373976), and when a clip comes out otherwise.
- The user's marked clips are all solo Session Spots: 6 to 20 s of run-up instead of up to 5,999 s.
- Checked: ctest 302 of 302 with both discs; `demo_file_tests` has the rule.
- Checked with real renders: two clips, the short video against the whole one, the same picture by picture except the first 10 frames (the attempt before fades out).
- NOT checked: a clip on a Skate 1 or 2 map, and any game but Session Spot (no such marked clip here).

CHOWDER MOD: THE TEXTURES STAND STILL ON THE SCREEN (2026-12-28, MERGED into CE main (user: "merge it into main when the tests pass"), not pushed; branch
  `chowder`, worktree `.CLAUDE WORKSPACES\skate3-ce-chowder`,
  side session of the Main Session; user: "chowder mod, basically instead of using skate 3s normal uv coords everything uses camera coords so it looks
  like the cartoon chowder where the camera doesnt follow the textures", "it should be a sce mod btw").
- `Chowder.sce` (`plugins/chowder`: the switch alone, off as it comes; the user's own picture as its thumbnail). The look is `renderer/shaders/map.frag`
  `s3_chowder`, constant_id 12: the world's colours, normal and gloss maps by the pixel's place, a skater's colours alone (folds and muscles are shape);
  alpha, baked light and shadows at the surface's own coordinates. The sky, lamp glows, reflection cubes, Edit Skater and photos stay normal.
- Size (user: "make a a change that takes into a account skate 3s scaling on the UVS so it still scaled properly"): `s3_chowder_at` reads from each
  fetch's gradients how often a metre of the surface repeats the picture, across and up, and draws it so with 4 m to the height of the screen, never
  larger than the screen. It is the same from every side and distance, so the pattern stands still. In steps (1/2 a power of two; characters a whole
  one, both ways alike), as the raw value shakes; the pixel's step comes from its depth, `world_position` is too coarse far out.
- With the mod off the game's own trimmer drops the code before the driver sees it. Switching it loads the map again on the spot, as Mirrored World.
  With it on the later maps' shader sets are not compiled ahead.
- Checked: ctest 303 / 303 with Skate 1's and Skate 2's data, 305 / 305 joined with team mode (`spirv_trim` counts the mod's lookups: none without it). Mod off against main's own
  shaders, tick-paced stills: 0 px in University, Performance Mode, San Vanelona (Skate 1 and Skate 2). Seen on in hidden runs: University, DownTown,
  Industrial, both San Vanelonas, Skate It's Barcelona, Zen Plaza, Performance Mode (the scale itself: University, DownTown, Skate 2). Switched on
  and off in the Mods menu: the map loads again on the spot.
- Known: a face is patchy from the front (its picture is read from the screen too; the user was told).
- NOT checked: played by hand, online, the Replay Editor, a rendered video, an AMD or Intel card, frame time with the mod on.

A CHALLENGE'S MESSAGES AS SKATE 3 SHOWS THEM: THE GLOWING BANNER, THE SOUNDS, SINGLE-PLAYER CHALLENGES TOO (2026-12-28, MERGED into CE main 9967b691 (user: "Merge
  it"), not pushed; branch `message-lines`, worktree `.CLAUDE WORKSPACES\skate3-ce-team-mode`, online session; user: "Fix them too", on the messages in career
  challenges and skate 3 cpp's Party Play).
- What a player sees and hears, in Party Play and online: a message the scripts call "Green" ("One-Upped!", "X Wins!", "Round Over", a spot owned, "New Personal
  Best") stands in Skate 3's big glowing banner, on Skate 2's HUD in green letters; it was plain white. Every plain message has the game's sound for it (most had
  none, the lower one and a team's banner are silent in the game too). "+5.0 s added!" in a race, it was "+5 added!".
- One function does it for all three ways in (`PauseMenuHost::show_central_message`: Party Play, online rounds, single-player challenges). Rules and TU3's addresses:
  research/ONLINE.md "Message lines".
- Single-player challenges (viewer/examples/challenge_bridge.hpp): the three lines, a team's banner with its logo, a message that stays until the script clears it.
  THE CE HAS NO STORY, SO NOBODY CAN START ONE IN THIS GAME: tested headless alone.
- skate 3 cpp has the same for its career challenges and its Party Play in branch `story-audit` (2d55053b, not merged into its main). What it missed, two messages in
  one Party Play tick, went to that session as a patch (its session notes, `party-two-messages-in-one-tick.patch`; compiled against that branch, not run).
- Checked: full build without a warning; ctest 305 of 307 (collar_fit and waist_fit skipped: no Skate 1 / 2 discs), new `challenge_bridge_messages` and
  `challenge_bridge_team_banner`; tests/rendering/hud_colour_check.cpp on both games' movies (line, banner, colour, sound, values); all 555 single-player challenges
  run headless to the same end as before, line by line (`skate3_challenge_bridge_check <data> --all --tsv`, 25 s).
- Seen in the real game (hidden, 2026-12-28, no error in any run): Party Play 1-Up, two rounds ("Score Set: 110" in the glowing banner), and a whole Spot Battle;
  online on a local server, the same states on both sides: a team Domination (both teams' banners) and nine turns of S.K.A.T.E. each, where "HostTest, you are the
  leader" and "Set the trick" now stand together and "AwayTest is the leader" stays in the lower line until the turn ends.
- NOT seen there: "Has set" and "Copy the trick" (a trick counts from the marked spot on alone, the test skaters stood beside it).
- No server change: only what your own game draws and plays. NOT checked: the sounds by ear (the hidden runs are silent; the names the movie asks for are tested),
  Skate 2's HUD style in the running game.
- Commit 7668d927; main had not moved, so the merged code is the tested code. Not pushed.

TEAM MODE: SKATE 3'S RED TEAM AGAINST BLUE TEAM (2026-12-28, MERGED into CE main (user: "After the test"), not pushed; branch `team-mode`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-team-mode`, online session; user: "were missing all of skate 3s team mode, could you add that").
- Online Challenge Map > Team, the first tab as in retail: Join Team Lobby, Quick Match, Spot Battle, Hall of Meat, Street Contests, Tranny Contests,
  Deathrace, Domination, 1-Up (TU3 has no team S.K.A.T.E.). Pause > Switch Team in a team challenge's lobby. Team banners, standings and result screen are the
  game's own. Domination and the two contests are new to CE online, as team games only. Skate 1, custom map and challenge pack games have team games too.
- No server change: a team game is a challenge of its own (`<game>~team`, own key), so only builds that have it meet in it. A player's pick travels in two free
  bits of the lobby frames and a note on the round's first facts. Contests and Domination go as a Death Race, the only server type that fits them.
- All of it, with TU3's rules and what is a choice of ours (HOST): research/ONLINE.md "Team mode". Pause row: docs/rendering/PAUSE_MENU.md "Switch Team".
  Code: tools/deck_viewer/online_teams.hpp (new), online_challenge.hpp, online_play.hpp, main.cpp, missions/src/challenge_natives.cpp, assets/src/{challenge_map,
  crossbar_menu,end_challenge,hud_central,hud_leaderboard,hud_party}.cpp.
- Left out: ranked matches, lasting teams with a name and records and lobby against lobby (the servers know no teams), Own the Lot (its activities are not ported),
  the minimap's spots in Domination, the teams' intro and outro scenes. The Versus tab still has no contests and no Domination.
- Checked: full build without a warning; ctest 303 of 305 (collar_fit and waist_fit skipped: no Skate 1 / 2 discs), new `online_team_games` and
  `online_team_leaver`; all 116 team games of the disc played to their end headless with 2, 3, 5 and 8 players; two round hosts side by side on every contest and
  Domination map; console players over a local server (no game window; session notes `team-netplay\`), 36 cases, compared on all games: teams, states, lines, spots,
  tables and results, with Switch Team, leavers, latecomers, AFK, second rounds and a host who moves everybody from type to type; pictures of the Team tab, pause
  lists, banners, standings and results drawn on the processor.
- Found with them and fixed: a latecomer restarted a running team round; a race went on to its time limit when its last racer on the track left (`Race.IsInRace` was
  missing, so in every online race before this too); a leaver whose score does not count read "(D_RACE_DNF)" in the result.
- Seen in the real game (two hidden games on a local server, 2026-12-28; the same states on both sides in every run, no error): the Team tab with its seven kinds,
  Join Team Lobby (none there: the question, No, again and Yes, then the other player joins it), a host who moves the lobby to a game on another map and then to the
  next, Switch Team with its question, the two boxes, the banners with their logos, and one whole round each of team 1-Up, Spot Battle, Hall of Meat, a Street and a
  Tranny contest (ramps and fences on the map, tricks that count on its spot only, the table between two rounds), Deathrace and Domination (arrows over the free
  spots, a crown in the owner's colour over a taken one, "Red Team Jacked Your Spot!"), with the result screens. "Score" and "Points" touch in Domination's result:
  the game's own movie puts them there. A tied Spot Battle or Hall of Meat says "Red Team Wins!" before the result screen's DRAW: the game's own script.
- Found there and fixed: a team game's lobby left everybody where the map had put them, not at the game's place; Domination moved nobody to its start
  (`dom_*_locator` is one of the world's own locators, `assets::add_global_locators`); the names over the heads take the team's colour (TU3 0x824FF8A8); both
  questions list Yes first with Yes picked, and B does nothing (TU3's popups 0xB5 and 0x2E; they had No first).
- Also found there and fixed, for Party Play and every online round: the challenge HUD had ONE message line, Skate 3 has three (plain, a lower one, a team's banner:
  research/ONLINE.md "Message lines"). So "Round 1" took the first turn's banner away, a banner could stay up for a whole race, and in S.K.A.T.E. "Set the trick!"
  took "You are the new leader" away. Messages such as "Round 1" and "Bailed!" now stand about 75 lines lower, where the game has them. A team race's Position box
  follows the race (TU3 0x82560468); it read 1 all the time. On Skate 2's HUD (HUD Style) a celebration never showed: its movie has none, so that text, and a
  banner's, stands in its plain message now. Single-player challenges and the messages' colour and sound: the entry above.
- NOT checked: a round between real players over the internet.

SKATE 1'S HD TEXTURE PACK FINISHED (2026-12-28, MERGED into CE main, not pushed; branch `hd-textures-skate12`, worktree `.CLAUDE WORKSPACES\skate3-ce-hd-textures`; user: "start, im
  heading out again", "Merge it").
- `Skate1HD textures.sce`, 4.9 GB, in Distributable mods: the city (1,127 pictures, 968 MB) and the clothes (2,962 pictures, 3,937 MB). Opened by your
  own Skate 1 files alone. It needs a build from CE main b84804f2 or later, as Skate 2's does. No game code changed for it.
- Checked: all 2,974 clothes against the game's own, the 119 oddest by eye, 12 left out (whitish grain on folds, made-up glints and wrinkles on skin; in
  `SOFT` of tools/hd_textures/upscale.py); the .sce installed, on and off through the launcher's own code; upscale.py self-check. Skate 2's clothes were
  seen on a skater in the game (one outfit in San Vanelona, hidden run): right, +0.4 GB of video memory, +0.1 ms a frame.
- NOT checked: Skate 1's finished clothes on a skater in the game (only a green test pack was), by hand, online, a card with little memory.
- Merged: the 12 left out ids and the docs, no game code, so nothing was rebuilt. The .sce does not need them.

DAYTRYAN'S PULL REQUESTS 9 TO 20: FASTER STARTS AND LOADS, SMALLER SHADERS, FIVE FIXES (2026-12-28, branch `daytryan-prs-dec28` on CE main 61bc01ee,
  worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, session "bug shi"; user: "look at daytryan PRs and check all the code hes doing then merge if it
  looks good, dont half ass it check it all yk").
- Each one merged with its own commits (--no-ff). All read in full; nothing in them changed but one name in 11's own test (it hid another: an error here).
- Fixes: 9 the player list no longer stays on screen after leaving an online free skate in which Edit Skater was opened. 10 the LB menu's B row says
  Spectate Player online while somebody can be watched. 11 Skate 1's HUD no longer plays a replay's tricks on after the editor. 12 On Screen Help leaves
  the screen with the rest of the HUD (new ctest `help_overlay`). 13 the launcher's own refresh keeps what is being typed and the place in the Mods list.
- Speed: 14 the DLC and Skate 2 mission archives are read once (shorter freeze at the start of online rounds and on Skate 2 map loads). 15 the skater part
  list. 16 Skate 1's map on several threads. 17 first start and start after an update: hardly any wait for the stand-in shaders. 18 Edit Skater compiles no
  character shader again. 19, 20 smaller character and world shaders (Performance Mode's programs only in its own sets).
- 17's price: a PC that needs more than 45 s of compiling at a first start plays meanwhile without lamp light, custom sky, fog and live sun light, but gets
  in sooner.
- Checked: full build without a warning; ctest 303 of 303 with SKATE1_DATA and SKATE2_DATA set, none skipped; launcher tests 355 passed.
  Old and new readers give the same bytes: the missions of Skate 2 (8.7 s to 0.9 s) and Skate 3, the part lists of both (2 s to 0.03 s), nine DLC packs,
  Skate 1's 61 battles and its whole map (4.6 s to 2.0 s, with 1 to 16 threads). The 28 character programs of 19 have the same text.
  Hidden runs of the old and the new game side by side, 26 stills on five maps, a custom map and Edit Skater, with and without the graphics overhaul,
  weather and Performance Mode, the stand-in shaders held on for two of them: the same pictures (23 without one changed pixel, one with 30 off by 2 levels
  at most, Edit Skater's two as near as two runs of one game). Every scene ended 1 to 8 s sooner.
  A lobby of two on this PC: Spectate Player in the LB menu where the old game has a grey Object Dropper, the list gone after Quit Session (9 itself by its
  own test only). Six demos re-run bit for bit.
- NOT checked: an AMD or Intel graphics card, a slow PC's first start (17), a real controller.
- State: MERGED into CE main as 4045b99a (user: "merge if it looks good"), not pushed. GitHub shows the twelve as merged once main is pushed.

LEADERBOARDS: EASY, NORMAL AND HARDCORE BOARDS (2026-12-27, MERGED into CE main (user: "Merge it"), not pushed; branch `records-difficulty`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`, online session; user: "Add them", when asked whether the game should get the site's new boards).
- SKATE.RECORDS has Skate 3's physics as three since today: `skate-3` (Easy, every score so far), `skate-3-normal` and `skate-3-hardcore`.
  X on the page goes through all three by the site's names, also while one has no score yet, and a Skate 1 or 2 spot has all its boards
  on each (`RecordsPage::kSkate3`, `relist`, `categories` in viewer/examples/records_page.hpp; docs/rendering/PAUSE_MENU.md).
- V.0.5.3 and older show such scores too, but as "Skate 3-hardcore Physics", in no fixed order, and a Skate 1 / 2 spot's Overall only.
- The site picks a demo's board from its `physics` line (the difficulty at the start of the recording; one switched midway makes the demo
  unverifiable). Tell the comp website session before that line changes.
- Checked: the page's boards are the site's on all 20 pairs of game and physics; ctest `records_page_units`; pictures of the real menu drawn on
  the processor, 16:9 and 4:3, with made-up Normal and Hardcore scores. Full build without a warning,
  ctest 300 of 302 (collar_fit and waist_fit skipped: no Skate 1 / 2 discs).
- Seen in the running game after the merge (2026-12-28, hidden, 0 validation messages; the same made-up scores): X by the pad and the menu, a 1-Up,
  a Skate 2 spot's Classic on Hardcore, no X on the Skate 1 tab. NOT checked: a real Normal or Hardcore score (the site has none yet).

AFK IN ONLINE LOBBIES, BY HAND OR AFTER 10 MINUTES (2026-12-27, MERGED into CE main (user: "Merge it"), not pushed; branch `online-afk`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`, online session; user: "add a way to set yourself to afk so when you set it you never join the challenge, and if you
  sit still for like 10 mins it marks you as afk and leaves the challenge only").
- Pause > Multiplayer > Player List > "Go AFK" / "Come Back from AFK". In a round it asks first, then leaves it. Ten minutes without pad, keyboard or mouse do
  the same, with a line 30 seconds before; the next input ends that one. An AFK player stays in the session and every challenge starts without them.
- Others see "(AFK)" in the lobby panel and the Player List, and "X is AFK." / "X is back." in the chat box. No server change: 0.3.8 and 0.3.9 both do it.
- A host's Start Challenge does not count AFK players. An AFK host stays host: nobody else can start a challenge meanwhile.
- Fixed with it: a round the game had made ready but gave up before it began (called off, the session left) stayed behind and hid the lobby panel until the next
  one. `end_round` ends it for every way out.
- Files: tools/deck_viewer/online_play.hpp (`Afk`), main.cpp, assets/src/pause_submenus.cpp. research/ONLINE.md "AFK". Test aid `SKATE3_ONLINE_TEST_AFK=<seconds>`.
- Checked: full build (one warning, in main's old_city_emitters test); ctest 300 of 302, collar_fit + waist_fit skipped (no discs). Two hidden games on a local
  server, 0 validation messages: AFK by hand in the lobby and in a round, by sitting still, back again both ways; a host refused with too few players left; an
  older build as host; a challenge called off while it loads, and the session left while it loads. Test script: README in the online session's notes, `afk-test`.
  The merged state (668db61c) again: full build without a warning, ctest 300 of 302, the same two skipped.
- NOT checked: the full ten minutes on the clock (the runs used 34 seconds), a real controller or keyboard, more than two players, a tournament.

SMOKEY'S CHALLENGES: FOUR SESSIONS FACED THE WRONG WAY (2026-12-27, MERGED into CE main as 6a517735 (user: "Merge it"), not pushed; branch `smokey-spawn-direction`; worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, session "bug shi"; user: "alot of smokey maps spawn you facing the wrong direction i think his code
  like turns you after you spawn in so look for that, to make em correct theres one in rob fatansy factory on the roof thats wrong").
- Cause: the comp menu turns nobody, the game does as he lands. TeleportPlayerNow 82DB8998 faces along the start's forward row without its y, or +Z when
  that is no longer than 0.001. Fantasy (that roof), Community, Elementary and Parkade hold a row of -3e-7: the import made it -90 degrees, the game
  faces 0. Fixed in tools/comp_sessions/import_comp_menu.py and the pack written again (1.2.1): only those four differ. The other 93 were right: every
  start drawn from its world's files and looked at. research/modding/CUSTOM_CHALLENGES.md "The source".
- Any Party Play game: a skater within 1 m of the start when a turn ended was left as he stood for the next one, turned round or not (apply_placement's
  "already there" in party_play_host.hpp). A run now ends that rule, so every turn puts him on its start; a round reset still does it once.
- A played Party Play demo takes its teleports from its file, no longer from the party it runs again: old demos of the four keep playing (without this one
  of Fantasy differs from tick 167). research/DEMO_FILES.md.
- Checked: party_play_host_ready's new part fails with the old rule and passes now; the four in the running game (pictures sent to the user); the turned
  skater starts turn 2 at -88 degrees with one and with two players (before: 1); five demos made by the old game with the old pack, quick restarts
  and two players among them, VERIFIED by the new one with the new pack; the launcher updates an installed 1.2.0 to 1.2.1.
  Full build of 6fcb8b2a and ctest: 300 passed, 0 failed, 2 skipped (collar_fit and waist_fit want the discs' variables). Launcher tests: 346 passed.
- NOT checked: an online game. Both players need pack 1.2.1 there (its version is part of the game's key, as for every pack), so `Smokeys
  Challenges.sce` has to be handed out again; the build makes it.

CLASSIC LOOK (PULL REQUEST 8) AND CLASSIC EFFECTS IN VIDEO SETTINGS (2026-12-27, MERGED into CE main, not pushed; branch `classic-look` on CE main e1cd3950, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session "CE New Mods"; user: "remerge from main first so u get the new video settings thing / check this pr over and
  add the effects as a toggle in video settings").
- daytryan's pull request 8 (d8d253ad, one commit) merged into the branch: the built-in mod Classic Look, off by default: each map with the HUD, colours, screen
  effects and camera of the game it comes from, all read from the player's discs. docs/MODDING.md "Classic Look".
- Added: Video Settings > Display and Graphics > Graphics > Classic Effects (`classic_effects`, off by default, also in the launcher's Settings > Game > Display). It is the
  one switch of the old games' screen effects. On: Skate 1's and Skate 2's maps get their own game's, also without the mod; with the mod its Screen Effects row picks the
  game. Off: Skate 3's everywhere, and that row says "Off (Video Settings)". So the mod alone no longer switches the effects on.
  Files: assets classic_look (resolve_look's `effects`), video_settings.hpp, playtest_config.hpp, main.cpp (set after the two disc paths: hud_game_available looks once and
  remembers), ce_settings_icons.hpp, builtin_mods.cpp, launcher game_settings_panel.py.
- Fixed: tests/camera_skate1_tests.cpp used sscanf, which Visual Studio 2022 takes for an error (the pull request did not build here).
- Review, no defect found: no network, processes or binaries; its only file is Skate 2's camera in the game's cache; every pass falls back to the ordinary bloom when it fails.
  What it changes with the mod off: Skate 1's sun is drawn on its map; see-through draws, particles and ribbons no longer write the scene picture's alpha (nothing else reads it).
  Its camera is safe for demos: a tick that reads the camera's direction keeps it in the demo.
- Checked: full build; ctest 302 of 302 with SKATE1_DATA and SKATE2_DATA set, none skipped (the pull request's joint_pass_candidate, game_volume and video_writer_tests
  failures on the author's PC do not happen here); the launcher's test_game_settings.py 13 of 13. classic_look, other_settings, mods_builtin have the switch's own checks.
- Seen in the running game (hidden runs, the user's picture settings, RTX card): the row in Video Settings, switched live and saved, on Skate 1's and Skate 2's maps; no
  validation message. Graphics card at 2560x1440: Skate 1's map 1.13 -> 1.52 ms, Skate 2's 1.11 -> 1.08 ms (no cost). A skater who stands still on Skate 1's map looks nearly
  grey: that is the disc's own value (near greyscale 0.85 at intensity 0, 0.06 at 1 m/s, 0 from about 3 m/s), and riding brings the colours back.
- To picture that row in a hidden run: `screen=GameSettings`, then down / select as a player; `host=core:video/graphics` opens the page without drawing it.
- Not checked by anyone: AMD / Intel cards, online, Skate 2's DLC maps; the bail effects and HDR were not looked at here.
HD TEXTURE PACKS FOR SKATE 1 AND SKATE 2, SKATE 2'S FINISHED (2026-12-27, MERGED into CE main, not pushed; branch `hd-textures-skate12`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-hd-textures`; user: "start on skate 1 and skate 2 make a separate sce files", "do the rest", "Yes, finish Skate 2", "Merge it")
- One .sce per game, each opened by that game's own files alone; Skate 3's pack is as it was. City textures 4x, clothes, boards and heads 2x.
- Code (60c4b98c): Skate 1's sky goes through the packs; another game's clothes are found by the picture the game makes of them
  (`hd::best_picture`, cas_originals.cpp); the builder reads both disc images and makes those pictures with the game's own code (`worn`).
- Skate 2: `Skate2HD textures.sce`, 4.1 GB (2,203 city pictures, 1,899 clothes, 2,019 MB of it), in Distributable mods. It needs a build from this main.
- Skate 1: city done (1,127 pictures, 968 MB), the clothes the day after (entry above).
- Checked: full build with main 6b7b28c3, ctest 295 of 295 (collar_fit and waist_fit ran), launcher tests 345 of 345; every Skate 2 picture against its original, the oddest by eye, 14 left out;
  New San Van, San Van and all five DLC worlds in hidden runs (1 to 2 % of the frame rate, 0.3 / 0.9 GB more video memory); the Skate 2 .sce
  through the launcher's own code. How it is made, numbers: research/modding/HD_TEXTURES.md "Skate 1 and Skate 2".
- NOT checked: the finished clothes on a skater in the game (only a green test pack was), by hand, online, a card with little memory; not rebuilt with
  the leaderboard change 695ac184, which joined after the build (no file in common).

LEADERBOARDS: A 1-UP'S ROUNDS ON Y, OVERALL'S RUNS FROM OTHER BOARDS (2026-12-27, MERGED into CE main, not pushed; branch `records-rounds` on CE main e1cd3950, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`, online session; user: "ye show em and also list the 1ups how the website does where like pressing a
  button will switch rounds").
- A 1-Up is one row (19, were 61). Its rounds stand under the name; Y (or a click on its prompt) goes to the next one and keeps the board. In the
  list Y picks the round whose records it shows, "No Round 4" where a 1-Up has fewer. Underneath each round stays a spot of its own: the demo files
  and Compare Against go by its full name.
- Since 2026-12-27 SKATE.RECORDS has a map's best run as the 1st in Overall whichever board it is from (42 maps, all Classic (3 tricking)), and its
  list for the game names such a run twice, on its own board and under Overall (live, user in the comp website chat: "Put it live"). So V.0.5.3
  shows them too. The game's part is the orange "From Classic (3 tricking)" after the name. Never read the run's `overall` as well: it would show twice.
- Files: viewer/examples/records_page.hpp, records_page_tests.cpp. docs/rendering/PAUSE_MENU.md "Leaderboards".
- Checked: full build, no warning; ctest 293 of 295, collar_fit + waist_fit skipped (no discs). The real pause menu drawn without the game at 16:9
  and 4:3: Y and mouse clicks, in the list and on a board. The site's live list: all 354 Skate 3 boards start at 1st and are the site's own, read
  with V.0.5.3's code too; the 47 "From" lines as well. In the running game (hidden, on the real site): the pad's Y in the list, a board's rounds,
  Wunderland; 0 validation messages.
- NOT checked: V.0.5.3's own exe on the new list (only its code).
REPLAYS SHOW THE CURLED CITY AS IT WAS WHILE PLAYING (2026-12-27, branch `claude/replay-bend-the-map-eb9e8d`, side session; user: "i want it to
  bend the same way it did outside of replay"). research/MAP_BEND.md 6.
- With the switch `bend-map` on, both Replay Editors and Render Video bend the city round the recorded skater with its settings. Off: nothing changes.
- Checked: all targets; ctest 295 (collar_fit, waist_fit skipped); hidden runs, 0 validation messages: both editors on, the normal one off, and a Render
  Video of a real demo from the editor.
- NOT checked: Quick Export of it, a real controller, HDR.

CHALLENGE MAKER: THE SCORING BOUNDARY AS STRIPED WALLS (2026-12-27, MERGED into CE main, not pushed; branch `challenge-walls` on CE main 676e58d6, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session "CE New Mods"; user: "make the challenge makers bounding box render the like a hatched
  wall like striped that gets properly depthed so you know where the bounds is sitting yk").
- The box was 12 thin lines, over everything while picked. Now its four walls have diagonal stripes, and walls and edges are hidden behind the
  world: the ground and the ledges cut them. Details: research/modding/CUSTOM_CHALLENGES.md "The boundary's striped walls".
- Files: modding/src/challenge_editor.hpp (hatch_wall, boundary), assets host_graphics.hpp (LampEditorPanel::walls), tools/deck_viewer/main.cpp
  (they join the decoration cards), challenge_packs_tests.cpp. No shader changed.
- Checked: full build, no warning from these files; ctest 295 / 295 (collar_fit, waist_fit skipped); challenge_packs has the stripes' own test.
  Hidden University runs, pictures: 8 m box from outside, 64 m box through the buildings, 400 m from inside, the white ghost; the first try
  at .45 / .1 opacity hid the world, now .2 / .03.
- Not checked: the walls in the user's own config (exposure, weather) and on their Zen Plaza / Grind maps (a dev exe can't open packs sealed by
  the release build). How to run the editor hidden: --challenges-dir <scratch> --mod custom-challenges=on --menu-input
  "600:host=core:mods/custom-challenges.maker,640:right,710:down,740:select,920:lamp-pointer=1119/204/1,926:lamp-pointer=1119/204/0" (right: the
  next challenge; the last two click the Scoring Boundary row).
BLENDER MAP ADD-ON 0.5.0: MALE SKATER FOR SCALE, SPAWN ARROWS, PLAY IN GAME (2026-12-27, MERGED into CE main, not pushed; branch `blender-map-skater` on CE main 577405ba, worktree `.CLAUDE WORKSPACES\skate3-ce-blender-plugin`;
  user: "we need a base character, so people get a idea of scale add a button that returns the male player, just pack it into the addon its chill")
- Add panel > Male Skater (for scale): the game's default male, 1.77 m, one still mesh, at the 3D cursor. Role Ignore and off for rendering: not in the
  exported map, no grind lines, no shadow in Bake Lighting. docs/CUSTOM_MAPS.md "Building the map".
- He is in the add-on's zip, never in the repo: `skate3_map_tools/data/skater.blend` (ignored), made by tools/blender/build_map_skater.py from the cosmetic kit's
  data/skaters.blend; build_cosmetic_kit.ps1 runs it. After the merge that file must be in the checkout the playtest is made from (copy it from the worktree):
  make_test_folder.py zips it and prints a line when it is missing.
- Spawn arrows ("rotating spawn points doesnt update the arrow direction"): Blender drops an add-on's listeners when a file is opened, so the overlay stood still until
  a setting changed. The listener is `persistent` now. As every edit then redraws, the grind line preview got quicker (Drydocks about 3 s to 22 ms) and, where it is slow,
  waits for a pause. Exported maps are byte for byte the same (Drydocks, Zen Plaza, ExamplePlaza).
- Play in Game ("loads into the map with none of your settings"): it started the game with `retail` first, a developer's start that skips `gamedata`. With `gamedata`
  beside the exe it is `skate 3.exe --map <blend>` now: the player's own config.ini, profile and mods. A developer's build still gets `retail`.
- `--map` is only the start's map now (playtest_layout.hpp take_start_map). Before, every later load took it again: in playtest 373976 Edit Skater after
  `--map` reloads the custom map and the game ends ("CAS scene has no character bounds or set floor"). So this add-on needs a game built with this change.
- A map opened from outside `gamedata\maps` was in no challenge list ("when i hit play ingame it doesnt show the challenges to test in party play?"). `find_custom_maps`
  lists the maps this run has loaded too (`opened_custom_maps`), so Party Play, online and New Park have them. Game code: needs the next build. Until then the
  .blend has to be saved inside `gamedata\maps`. Hidden runs with a map of two
  Session Spots: 226 Party Play challenges before, 228 with this, and 228 in 373976 with the .blend inside `gamedata\maps`.
  (Commit 5b9f474e, merged into `main` 2026-12-27 after 1f5826c0; not pushed.)
- Checked: tests_headless.py 20 of 20 in Blender 4.2 and in 5.2 (the exported map is the same with him in the scene). Arrows in a real 5.2 window, two maps.
  playtest_layout tests pass with two new ones. main.cpp compiled and linked with playtest 373976's other objects: hidden, with a copy of the user's settings, `--map` loads
  the map with their config, mods and saved skater, the skater picker opens and goes back to the map. NOT run: the full build and the whole ctest suite. The zip installed in throwaway Blender 4.2 and 5.2 profiles and the button pressed there; a picture in the
  example map. NOT checked: build_cosmetic_kit.ps1 from start to end (only its new step, on the kit's shipped skaters.blend), a click in Blender's window.
LEGS OFF WHILE HE MOVES AN OBJECT: RIDES, AND THE MARKER RETURN (2026-12-27, branch `object-legs` on CE main 577405ba, worktree
  `.CLAUDE WORKSPACES\skate3-ce-object-legs`, session s12-skate2; user, asked if Skate 3 shall switch his legs off too: "Yes, like retail")
- The change itself is in main since d27291ad: Skate 3's own Update 82D44A10 switches off eleven parts in every tick he moves an object, CE had only the
  hands. Addresses, port and the rides: research/OBJECT_DROPPER.md. Demos carry `object_legs 1`; without it they play as recorded.
- New here, adfce3fe: after a marker return out of a moved object his legs came back 3 ticks late. Now at once, as the game does it.
- What a player sees: his legs no longer drag or stop his own dropped board (every ride before), and no longer kick a low object he moves (the traffic
  drum). Of 12 kinds of object that he took hold of in the old rule's shape rides, the drum is the only one his legs reached.
- Checked: 295 tests, 0 failed, 2 skipped (collar_fit, waist_fit); the stock gate 21 of 21; hidden rides in both stances; demos on the final exe: one from
  before `object_legs`, a new one, and two of playtest 373976's rule with a marker return out of a moved object all verify bit for bit.
- NOT checked: by a player, online, in Party Play. NOT changed, seen on the way: the game's Exit 82D449B8 also switches off the root part and the extra
  volumes (0, 24, 25), CE does not; what that does in play is unknown.
- State: merged into CE main 2026-12-27 (user: "Merge it"), two lines in tools/deck_viewer/main.cpp. Main had gained `custom-textures-off` since those tests. NOT pushed.
CUSTOM TEXTURES OFF IN THE PLAYER LIST, CUSTOM LOGOS OFF FOR EVERYONE (2026-12-27, branch `custom-textures-off` on CE main 577405ba, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`, online session; user: "can you add a way online in the player list to disable custom textures, cause people have so
  many and it lags there game", "make custom logos mod toggle actually work if you turn that shi off disable all custom logos on all players along with yours")
- Player List: "All Custom Textures" is the last row, "Custom Textures" the last one in a player's own menu; A, left and right switch them in place. Off: that player's
  pictures, pack items and full character are neither downloaded nor drawn, the game's own items show instead. Everyone's is kept in config.ini
  (`online_custom_textures`), one player's lasts until the game closes. research/ONLINE.md "Custom textures off".
- Custom Logos off: the mod only hid the picker in Edit Skater. Now nobody wears a player's picture (you, the other players, the PB ghost, a demo's skater), at once or
  from the start of the game; the other players see you without yours. The saved skater keeps them. Called teammates and a demo being watched change at the next map load.
- Fixed with it: an item with a mesh of its own that is not here (or a shadowbanned player's) left a skater without a torso; its slot shows the game's default item now.
  And the stock skater's file (`local/cache/skaters/default.s3skater`) was only built for people without a saved skater: on other installs anyone who should show as the stock
  skater stayed a copy of your own. An online game builds it when it is missing.
- Checked: full tests 294 of 295; the other one (`mods_builtin`, its weather check draws real random numbers) passed three times in a row by itself. No build warnings. In hidden
  games on a local server, from the pictures they took: everyone's and one player's switch, and config.ini after them; a skater in a top with a mesh of its own, pack items and
  pictures, joined with it off, then on and off; Custom Logos off and on in play in both players' games (own shirt and deck, and as the other player sees them); off from the start by
  `--mod`, config.ini and mods.txt; a demo's skater with the mod on and off; the stock skater built for a player with a saved one.
- NOT checked: how much faster a full session gets, the PB ghost, called teammates, Party Play with the mod switched in play, a scene that keeps no live data (the map loads again on the spot).
- FOUND, not changed: a full custom character never reaches other players. `checked_profile_text` (online/src/remote_look.cpp) knows no `character` line, so the look is refused before it is
  sent and the stock skater goes out instead. Same in main. The switch covers full characters, but there are none to switch yet.
- State: merged into CE main 2026-12-27 (user: "Merge it"). Main had not moved, so the tests above are of the merged code. Nothing pushed.
PLAYTEST 373976 (2026-12-26, CE main a93b9983; user: "make sure everything in main and build build build that playtest", "the skate1/2 phys btw
  leave that out"). Replaces 463451 (entry below), which is release v.0.5.2.
- Everything merged after 463451: the entries between this one and PLAYTEST 463451. Notes since V.0.5.2: build-dist\discord-373976.md.
- Not in it: `skate1-2-physics` with its s12 branches, and `object-legs` adfce3fe (a marker return while he moves an object; not tested yet).
- Joins 0.3.9 and 0.3.8 servers, as 463451. build-dist\playtest refreshed in place, signed (build-dist\sce-release-373976.sig). Not zipped, nothing pushed.
- Checked: full tests on the same code 295 of 295 (the clothing fit tests with both discs), launcher 344 of 344, no build warnings, the .sig against both exes. The packed game itself, hidden and offline, from a folder of its own: University loads and plays for 5,000 frames, 0 validation messages, the picture is right.
- NOT checked: a real Discord invite between two accounts, a demo download from the live site, the new launcher.exe by hand on a real screen.
DISCORD INVITES, LEADERBOARD DEMOS, COMPARE AGAINST (2026-12-26, branch `discord-invites` on CE main 087d108b, worktree `.CLAUDE WORKSPACES\skate3-ce-tournament`,
  online session; user: "in a online session have the invite through discord do we have to do anything like reaching out to discord or can we just do it", "have the
  rpcs show the challenge your doing if your online or in PP", "allow a user to download a demo if it exists, and then if it does let the user also do compare
  against where it show up in the PB section in a like a different way")
- Discord: no approval needed. In an online session the status carries the session (players of how many) and an invite; a friend who takes it joins, with the game
  closed too (Discord starts it, or the launcher does with `--discord-join`). Only the host of a private session can invite, nobody in a full one. The playtest
  button is away while there is an invite: Discord allows one of the two. The status names the challenge online and in Party Play. tools/deck_viewer/README.md.
- Leaderboards: a run with a demo on the site has a DEMO tag; A downloads it into `demos\SKATE.RECORDS`, A again is Compare Against, once more stops it.
- Compare Against: one run of another player a challenge, an orange VS row among the PBs (never a place), its ghost instead of the player's own, in Party Play and
  online. What the demo was on and which ticks are the run come from the demo (`record_demo.hpp`). research/modding/PB_LEADERBOARD.md "Compare against".
- The site's new boards (5 Popping, Flat ...): Skate 1 / 2 spots show Overall only on those games' physics, all other spots every board (as the site has them); tabs as wide as their names where even ones are too narrow.
- Fixed with it: after Restart Challenge the ghost stayed away and a PB demo held the attempt given up as well.
- Checked: built with main 087d108b, 295 tests, 0 failed, 2 skipped (collar_fit, waist_fit). In hidden runs with a stand-in for the site: download, Compare
  Against, a download that fails, the VS row in the PB list, Megapark's seven tabs at 16:9 and 4:3, and in Party Play at The Ditch the other player's ghost
  from the run's first tick with its name and score, "Session Spot: The Ditch" in the status (a stand-in Discord). On a local server with stand-in Discords:
  the host's invite taken in a running game (by the lobby code) and at the start through `--discord-join` (by the game's number), both arrive in the lobby and
  the statuses count 2 of 8; the host gone, the one left becomes host and its invite holds the lobby code. The board rule gives the same boards as the site's
  `/api/maps` for all four games on all three physics. The run finder over the user's 43 PB demos: 40 starts as the book has them, the other three had a
  Restart Challenge.
- NOT checked: a real invite between two Discord accounts (nobody sees their own Join button), Discord starting a closed game; a download from the live site by
  the game.
- State: merged into CE main (2026-12-26, user: "Merge it"), NOT pushed.
ALL FINISHED BRANCHES JOINED (2026-12-26, CE Main Session; user: "go go go, get all the shi in main, now")
- In: `prs-2-6` (pull requests 2 to 6 by daytryan), `pb-names`, `validate-score`, `neon-signs`, `loud-exports`, `object-legs`, `challenge-photos`; those without an entry of their own:
- `loud-exports`: a replay video has its sound at full volume whatever the volume sliders are; a slider at 0 stays silent (docs/DEMOS.md).
- `object-legs`: off the board his legs no longer push the object he moves (research/OBJECT_DROPPER.md); demos carry `object_legs`, older ones play as before. No ride has shown it in the game yet.
- Checked: the joined code built without warnings, 293 tests, 0 failed, none skipped; launcher 343 passed. 11 real demos still verify and three with changed scores are refused.
- State: merged into CE main, NOT pushed. Left out, not finished: `skate1-2-physics` with its s12 branches, `linux-support`, `hd-textures-skate12`.
PB NAMES AS THE GAME SHOWS THEM (2026-12-26, branch `pb-names` on CE main 60b3cc9f, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session
  "CE New Mods"; user: "fix pb names").
- A Party Play or online run's PB (list and demo name) had its points rounded, the game cuts them: The Boss at 19,365.85 was "PB 19,366" with
  19,365 on screen. Cut now. PBs saved before keep their number.
- Checked: built and tested together with validate-score (b4d9374e): 0 warnings, 289 tests, 0 failed (collar_fit, waist_fit skipped).
- Checked in a hidden 1-Up: 505.83 points is saved as PB 505 (it was PB 506). NOT checked: an online PB.
- State: merged into CE main (2026-12-26, user: "get all the shi in main, now"), NOT pushed.
LEADERBOARDS SHOW SKATE.RECORDS, JOIN BY CODE ROW, BLACK BOX 1-UP ONLINE (2026-12-26, branch `online-records` on CE main f97dc0a2, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`, online session; user: "repuropose online team join by code / leaderboards load the records website internally
  ask the comp website for the api endpoints, design it so it follows skate 3s things ples", "also blackbox 1up is just not showing up online")
- Leaderboards (Multiplayer): SKATE.RECORDS' boards in the look of the game's own leaderboard web page (its style sheet's numbers and pictures, read from
  the disc). Tabs per game, left / right the kind of spot, A a spot's board, the player's own row by the online name, X the physics where a game has more
  than one, mouse too. One request a game (54 KB), only while the page is up. docs/rendering/PAUSE_MENU.md "Leaderboards"; `viewer/examples/records_page.hpp`.
  The site's session (comp website) knows the game uses `/api/game?id=`: tell it before that changes.
- Join By Code: the dead Online Team row. Signs in first when it has to, then asks for the six digits over the pause menu.
- Black Box: its 1-Up (1up_bbpk_01) is in db.big, not in its pack, so the online list left it out. research/ONLINE.md, the DLC section.
- Checked: build without warnings, ctest 287 passed, 0 failed, 2 skipped (collar_fit, waist_fit); new test `records_page_units`. The real pause menu walked by
  buttons and mouse and drawn on the processor (the user was playing): every page with the live site's data, 16:9 and 4:3, and the code entry up to the
  join request.
- Checked in the game after the merge (hidden runs, a local server, two test players): the Leaderboards on the graphics card with the site's live data; signing in
  and joining a friend's free skate through the Join By Code row; the Black Box 1-Up in the online list, its travel and its lobby in the park.
- NOT checked: a whole round of the Black Box 1-Up with two players; the row with a real pad.
- State: merged into CE main (2026-12-26, user: "Yes, merge it"), NOT pushed. CE only (skate 3 cpp has no online or webkit page).
DOWNTOWN'S NEON SIGNS STOOD ON BLACK BOXES (2026-12-26, branch `neon-signs` on CE main f97dc0a2, worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`,
  session "performance bugs"; found beside the car wheels; user: "Merge + fix neon signs")
- Cause: the map reader has no see-through rule for Skate 3's lit see-through signs (`incandescent.transparent`), so their cards were drawn solid. The game blends them.
- Now blended, with depth, in viewer/src/retail_world.cpp (DownTown 80 materials, Industrial 9). research/SHADER_LEAN.md "The lit signs' black boxes".
- Skate 1's three and Skate 2's five signs of that name only add light and pass the new rule first: visual_map.cpp gives an additive material no depth
  write and no cutoff, or their faint glow was cut off (caught by listing Skate 1's materials; test added). Skate It runs no Skate 3 program.
- Checked: every material of Skate 1, San Vanelona and the three districts with and without the change (94,000): what the graphics card gets differs for those
  89 only, and every lit sign stays lit (Skate 1's 153 too). No sign disappears behind a window (63,000 views worked out). ctest: 0 failed of 288
  (collar_fit, waist_fit skipped), with main's skater graphics, Skate 1 screens and Custom Maps tab in.
- Looked at 4 before / after pairs (3 in DownTown, 1 in Industrial): the black boxes are gone, only the signs differ (0.5 to 1 % of a picture). Performance Mode draws the cup
  the same. Skate 2's glow windows and canopy lights, Skate 1's workshop windows and lit glass roof (the cards that only add light): not one pixel differs.
- A sign with thin lines (the cup on Satomi's door) is fainter than it was: its lines are partly see-through in the game's own picture.
- Only Downtown and Industrial have such signs: no other map, the seven DLC maps included (all counted). NOT checked: the frame rate, the game in motion (stills only).
- Known: live reflections and the water mirror draw only the solid world, so these signs are no longer in them (as all glass). Wet ground still shows them.
- skate 3 cpp had the same boxes: fixed there too (user: "Yes, port it"), its main 479cba95, not pushed.
- State: merged into CE main (2026-12-26, user: "get all the shi in main, now"), NOT pushed. Rendering only: no online, demo or save change.
VALIDATE CHECKS THE SCORE TOO (2026-12-26, branch `validate-score` on CE main f97dc0a2, worktree `.CLAUDE WORKSPACES\skate3-ce-demo-teleport`,
  session "rework demos"; user, to "Should Validate check the score too?": "Add it")
- The checksums hold the skater, not the score: an unsealed 1-Up demo with 505 changed to 905 still said Verified. Now the trick scores the re-run makes have
  to be the recorded ones, and every step up of the score bar has to be a combo landed just before it (`tools/deck_viewer/demo_score.hpp`, test
  `demo_score_units`; research/DEMO_FILES.md "Validate checks the score"; docs/DEMOS.md). The verdict names the score.
- Checked: small test, build 0 warnings, 289 tests 0 failed (b4d9374e, with pb-names). Hidden checks: 12 real demos verified with their score (solo, 1-Up 61
  and 505, Party Play 629 / 710 / 652, walking, online, Vari's Kube Bowl 29,001 from the load in 444 s), none refused for it; fakes 505 -> 905 and a changed
  combo refused. On the Main Session's joined build: oneup2, party2, t7-marker check from their teleport in 13 to 18 s. ewtstest (its mark is build
  451645's) still starts over from the load, as it does on a build without this check.
- Not checked: the leaderboard's rows and centre messages, Hall of Meat, S.K.A.T.E.; points on the bar before the clip (the verdict says so).
- State: merged into CE main (2026-12-26, user: "get all the shi in main, now"), NOT pushed.
PARKED CARS: THE EVENING SKY SHOWED THROUGH THEIR WHEELS (2026-12-26, branch `wheel-depth` on CE main bf852b36, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, session "performance bugs"; user, with a picture of the SUV on University's hilltop: "ayo mf you
  still didnt fix the render bug clanker")
- Cause: on Skate 3's own maps a parked car's wheel, and the dark panel in the arch round it, are the see-through glass material. CE drew that material
  without depth, so God Rays took the distance of what is behind the car and painted the trees and the sky over the wheel. The game writes depth.
- Now Skate 3's see-through world (glass, fences, bushes, signs, water) writes depth where its alpha test passes, as Skate 2's since 2026-12-15.
  research/SHADER_LEAN.md "The car's wheels": the game's states, the rule, how many materials.
- Skate 1, Skate 2 and Skate It did not have it. skate 3 cpp has no God Rays or lamp rays: nothing to copy there.
- Checked: the real car from the user's own spot under the same sky (Golden Hour): the old build shows the glow, the new one does not, nor does the old one with God
  Rays off. The skater's board right behind that wheel does not show through it (the 2026-12-21 fix, looked at on the real car for the first time). Downtown's fence,
  bushes and glass by day look as before; at dusk a glass canopy now stands out of the haze. ctest: 0 failed of 288 (collar_fit, waist_fit skipped) on main
  4b5328f3. Main's later merges (up to 376a9f25: skater graphics, Skate 1's screens and lit signs) touch other lines; the two together: 0 failed of 288 on `neon-signs`.
- Later that evening, with the neon signs in: the waterline of Industrial's harbour looks as before (0.04 % of the picture differs, a railing's edges) and the user's SUV
  is the same as in the first picture of the fix.
- NOT checked: the car in Performance Mode, the DLC worlds, the frame rate, the game in motion (stills only).
- Open: Downtown's neon signs stood on solid black boxes: the entry above.
- State: in CE main since 2026-12-26 (user: "Merge + fix neon signs"), not pushed. Rendering only: no online, demo or save change.
CUSTOM MAPS TAB IN THE LAUNCHER (2026-12-26, branch `launcher-custom-maps` on CE main 4b5328f3, joined with 60b3cc9f, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, bug shi session; user: "pull the new launcher code into here and add a tab thats custom maps, that
  can install s3maps")
- New side bar tab under Mods (gui/custom_maps_page.py, backend/custom_maps.py): lists the maps in the game's gamedata\maps, installs map packs
  (Install Map..., or .s3map files dropped anywhere on the window), asks before it replaces one, moves a pack to the Recycle Bin. A .blend is
  listed, never removed: it can be the only copy.
- A pack's file name is the map's name online, and Discord, GitHub and browsers change it ("Zen_Plaza", "Zen.Plaza", "Zen Plaza (1)"): the launcher
  reads the name in the pack's open header and puts that right. A pack renamed by hand keeps its new name.
- The side bar's logo takes the height the tabs leave (_fit_logo held a number for ten tabs; with eleven it ran into the words at 960 x 620).
- Checked: launcher tests 342 passed, 0 failed (14 new). Both real packs (Grind, Zen Plaza) installed into a made-up game folder, byte for byte;
  pictures of the tab at 1200 x 750 and 960 x 620.
- NOT checked: the packaged launcher.exe; a freshly installed map picked in the running game (it is the same file in the same folder as a copy by hand).
- Left out: pictures of the maps in the list (sealed in the pack, only the game has the key), installing a .blend, a map inside a .zip.
- State: merged into CE main 494c03a8 (2026-12-26, user: "Merge both"), NOT pushed. CE only (skate 3 cpp has no launcher).
SEVERAL GRAPHICS ON EVERYTHING (2026-12-26, branch `multi-logos` on CE main bb11d90b, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, session
  "CE New Mods"; user: "make it so you can put multi logo on everything like you can with tatoos").
- Customizable tops, hats and decks, the griptape, and the player's own pictures on any item now take several graphics (16 at most), with the
  tattoo lists' keys: A on / off, X Adjust. The save holds the last one per zone, the readable record and the online text hold all.
- How, formats and limits: research/CREATE_A_SKATER.md "Several graphics on everything". Player text: docs/MODDING.md "A picture on one item".
- An older build online shows one graphic per item (the last one).
- Joined with CE main 4b5328f3 (verify-run-only, render layers, mouse and caustics): only this file and docs/MODDING.md clashed.
- Checked: full build 0 warnings, ctest 288 / 288 (collar_fit and waist_fit run by hand with SKATE1_DATA / SKATE2_DATA). The menus are pressed
  through in `picked_first` (hat graphics, two pictures on an item), the charts and the online text in `item_texture_skater`, `griptape`, `online_net`.
- Pictures (hidden Edit Skater, a record written with the logos): tee front, back and both sleeves, hat, deck, griptape and a pair of pants with
  several each, the game's logos and own pictures mixed; the same skater without any is plain. On a fresh build wait for the shaders first: the
  stand-in programs draw no graphic at all, not even one.
- NOT checked: by hand with a pad, online with a second player, the back of a woman's top, two moving pictures on one item.
- State: merged into CE main (2026-12-26, user: "Merge it"), NOT pushed. Not in a playtest yet.
VALIDATE CHECKS THE RUN, NOT THE WHOLE DEMO + 1-UP ROLLAWAY (2026-12-26, branch `verify-run-only` on CE main bb11d90b, worktree `.CLAUDE WORKSPACES\skate3-ce-demo-teleport`;
  user: "i know this isnt cheated, but it fails to verify on tick 179?", "make verify verify the section that is the run instead of the whole demo",
  "the rollaway shi we did for demos on the skate 2 ... do the same for 1up")
- Fixed: a Party Play demo recorded with cutscenes on failed on a PC with Better Party Play's Cutscenes off (your switch won over the file's). The file's
  counts now, and its Barrier Break too (new header line). "Vari - Kube Bowl" is a real run: all 276,822 ticks as recorded, official seal.
- Validate and `-demo-verify` judge the clip's ticks only. They start at the last marked teleport 5 s or more before it, with the whole run as the way back.
  Validate lists its steps as the render does.
- Party Play teleports (turns, LB + Up) are marked now, so new Party Play demos check in seconds. Demos from before this still play their whole run first
  (Vari's: about 8 minutes).
- The mark is `start 2`: that teleport clears more of the earlier skating than 1 did (list and method: research/DEMO_FILES.md). Players can notice one thing:
  a bail that cannot be put back where it happened returns to the marker, never to a spot from before the teleport. Once released, the next leftover needs number 3.
- Auto Save PB Demos: a 1-Up's PB demo (Party Play and online) goes on 2 s past the run, or to where the game moves the skater. PB_LEADERBOARD.md "Rollaway tail".
- How and why: research/DEMO_FILES.md "Validate checks the clip". Player text: docs/DEMOS.md.
- Fixed too: B / Back on the pad cancelled a render or Validate while another game was in front (the screen read the pad whatever window had the focus).
- Checked: full build 0 warnings, ctest 287 / 287 (collar_fit and waist_fit skipped). Vari's run VERIFIED with Cutscenes off (536 s); new Party Play, walking and solo
  1-Up recordings verify from their mark and from the load; the 1-Up PB demos are the run + 120 ticks. 13 older demos (builds before V.0.5.0 and Dec 20 ones) are not
  verified, with the same first differing tick and checksum on the released build 463451.
- NOT checked: an online 1-Up's tail, by hand with a pad.
- State: merged into CE main bb18a72c (2026-12-26, user: "Merge it"), NOT pushed. The joined code is being built and tested by the demo session.
MOUSE HIDDEN WHILE YOU SKATE, CAUSTICS ONLY AT THEIR OWN SEA (2026-12-26, branch `mouse-and-caustics` on CE main bb11d90b, joined with bf852b36,
  worktree `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`, bug shi session; user, with a picture of a dry wall full of caustics: "so alot of the time
  when going in and out of the pause menu the mouse doesnt get hidden", "also at urban curves still has the caustics showing still")
- Mouse: only the lock hid the cursor, and a lock needs a click in gameplay and ends with Alt+Tab. With Mouse Lock on the cursor is now out of sight
  whenever no menu is up and the window is in front; the click still keeps it inside the window. It shows in menus as before, and now also on the
  cards over the game that take clicks (Party Play's ready screen, results, unlocks: `PauseMenuHost::pad_screen_open`) and in the Movable HUD's
  Edit Layout. tools/deck_viewer/mouse_lock.hpp. A new screen over the game that takes the mouse must be in main.cpp's `menu_mouse`, or it has no cursor.
- Caustics: Urban Curves is a Skate 2 online spot in New San Van. The shore field knows one sea a map; there it is the title screen island's
  (103 m), 2 km from the city, and every wall of the city at that height was taken for shore: 161,000 m2 with caustics, 0 now. Only crossings
  inside the sea's own box count, and a field without open sea gives none (Skate 2's Parkade). The island's sea walls have foam and caustics now.
- Checked: test `mouse_lock` (Windows faked; four checks fail on the old code). The caustics measured without the game on all 38 maps of the four
  games: University 3,271 -> 3,275 m2 beside the reservoir and 19,801 m2 at the Industrial's harbour unchanged, Parkade 199 -> 0, none away from water
  anywhere. In the game, old and new build from the user's own view of the wall (camera 1411,106.2,-520): clean, and nothing else in the picture changed.
- Built before the join (bc535184): no warnings, ctest 286 passed, 0 failed, 2 skipped (collar_fit, waist_fit).
- NOT built or run: the code after joining bf852b36 (user: "looks good merge it no need to test"). It joined without conflicts, in other parts of
  vk_renderer.cpp and main.cpp.
- NOT checked: the mouse by hand on a real screen (a hidden game has no cursor).
- Known limit: a map's other seas (New San Van has several) still get neither foam nor caustics. research/WATER.md.
- State: merged into CE main (2026-12-26, the words above), NOT pushed. skate 3 cpp has neither the mouse lock nor this water: nothing to do there.
RENDER VIDEO: ONE LAYER AND ITS MASKS (2026-12-26, branch `render-layers` on CE main bb11d90b, worktree `.CLAUDE WORKSPACES\skate3-ce-render-layers`;
  user: "make a way in the to render only like the hud or the character or the world, if they do that you need to render a black and white mask
  for the skater and the ui so editors have a mask")
- Render Video's HUD row is now Show: Everything, No HUD, World Only, Skater Only, HUD Only. One layer also saves `<name> skater mask.mp4` and
  `<name> hud mask.mp4`. Command line: `--render-layer world|skater|hud`. docs/DEMOS.md; how and proof: research/DEMO_FILES.md "One layer and its masks".
- Picked: the world keeps the skater's shadow and has no HUD; the skater alone has no ground shadow and is cut where the world stands in front;
  other skaters, pedestrians, trails and markers are world; the controller cam is HUD.
- The Advanced Editor's Render Video has the row too (the same screen). Quick Export has not: it could pass the layer to
  `set_offline_render` (editor_host.hpp).
- Checked: ctest 285 passed, 0 failed, 2 skipped (collar_fit, waist_fit); the layers laid over each other against the plain video on Industrial, Skate 2's and Skate 1's
  San Vanelona (table in DEMO_FILES.md); fixed cameras behind a building, posts, steps and a bush; an in-game World Only render and a cancelled one (nothing left behind).
- Known: a very bright floor's glow over the skater is in neither layer (DEMO_FILES.md).
- NOT checked: Skate It maps, snow and rain, a mirrored world, fisheye, lens supersampling, another skater standing in front, the row from
  the Advanced Editor, software encoders, a video longer than 15 s.
REPLAY EDITOR: A SHORTER X MENU (2026-12-26, same branch and worktree; user: "make the ui for the X menu cleaner", picked "Layout 1, grouped")
- 16 rows are 11: Save..., Load..., Export... and Check Demo... each open a short list (research/REPLAY_EDITOR.md). The rows with a value still step in
  place, the game's own three (or Exit) are still last. `editor_menu()`; test `check_menu_groups`; hidden runs: `SKATE3_TEST_EDITOR_MENU=1|2` (the menu and
  Save... looked at in the game).
- State: both parts merged into CE main 0957e85b (2026-12-26, user: "Merge it"), NOT pushed.
PHOTO MODE FOR A LIST OF CHALLENGES (2026-12-26, branch `challenge-photos` from CE main bb11d90b, CE Main Session; user: "eh lets remake all
  the photos for the challenges, tell main session on s3ce to setup the photo thing again", for the SKATE.RECORDS site).
- `SKATE3_LOCATION_PHOTOS_LIST=<list.tsv>`: the photo mode of 2026-12-16 over challenges, each at its first round's start, those with a PNG left
  out (research/CHALLENGE_MAP_PANEL.md section 6). Run by `.TESTING BUILDS\Challenge Photos\Challenge Photos.bat` (a copy of the dev exe).
- Checked: hidden runs, all 333 of the site's list found, stills of 15 in 13 worlds, a photographed one left out. NOT checked: by hand with a
  pad, the full test suite. A developer tool only.
- State: merged into CE main (2026-12-26, user: "get all the shi in main, now"), NOT pushed.

LAUNCHER: NEW LOOK (2026-12-26, branch `launcher-redesign` on CE main 5d52581e, worktree `.CLAUDE WORKSPACES\skate3-ce-launcher`; the user went
  through daytryan's pull request 7 and picked: "sidebar change is good", "change button to just be play with the arrow", "all of his setting page",
  "all of his controller page maybe darker cards on each section and remove battery led", "nothing from cosmetic builder keep ours", "saved skater
  is better", "reel keep ours but add some padding to the left ... a grid view and a way to only show pbs, add a search", "use all of his stuff for
  the setup"; own idea: "the launcher photo on the home screen has a little pen in the top left when you hover over it").
- daytryan's commit 313ca739 is merged in (438bd892, so he is credited), then what was not picked was taken out again.
- His: the side bar (icons with names, a box only on the open page), the colours (no outlines), Settings, Controllers (darker cards, no Battery and
  LED box: the values stay in the file), Saved Skaters, Profiles, the first setup, sharp and whole at 125 / 150 % Windows scaling.
- Ours in the new colours: Home, Mods, Cosmetic Builder, Export Assets, CFSS Importer, the update window. Left out: his skater on Home, mod icons.
- New: Home's photo can be your own (`data\home_photo.png`), and the Reel's grid, All / PBs, search, map filter and (PBs) challenge filter.
- Fixed with it: Controllers was cut off at the side in a window 1060 to 1150 wide.
- How: launcher/README.md. Colours in `assets/styles/main.qss`, one file per page in `assets/styles/pages`.
- Checked: launcher tests 328 of 328 (new: the photo, Delete profile, the Reel's filters); pictures of every page at 960x620, 1280x800, 1920x1050 and
  at 125 / 150 % scaling; Controllers at 23 widths, nothing cut off; the pen with a mouse moved over it by a script.
- Checked too: a trial pack (launcher_onefile.spec) holds the new styles and icons and starts without an error, with no screen.
- NOT checked: the launcher by hand on a real screen, a controller by hand on the new Controllers page.
- State: merged into CE main 2026-12-26 (user: "Merge it"), not pushed, in no playtest yet.
EDIT SKATER: WHAT IS ON COMES FIRST (2026-12-25, branch `picked-first` on CE main 8be08494, side session "bug shi"; user: "make it so the
  edit skater selection thats picked always shows first if its multiselection like props show em all that are selected at the top").
- A grid opens with everything that is on before the rest, after its Remove entry: props, rings, necklaces, wrist items, piercings and tattoos (all
  that are on), a hat or top worn in another style, the graphic or picture on the item, the character worn. While it is open nothing moves; opened
  again, or after the Y filter, it is sorted anew. What the filter or a search hides stays hidden. research/CREATE_A_SKATER.md, last section.
- Fixed with it: the tops and pants grids opened on Remove when the item was worn in another style, and Remove's preview took it off.
- CE only: skate 3 cpp has none of the multi-select lists, and there the first entry is the retail rule (SetScreenState 0x82600AF8).
- Checked: Release build 0 warnings, ctest 287 of 287 (`collar_fit` and `waist_fit` with SKATE1_DATA / SKATE2_DATA set; new: `picked_first`, on the
  real menu movie; ten of its checks fail on the code before).
  Seen in hidden runs of the dev exe: Props with three on (the 5th, 8th and 9th tile, then the first three), a cap and a button shirt in their
  second style (first after Remove, ticked; the shirts open on it and it stays on).
- NOT checked: a real controller by hand.
- State: merged into CE main 2026-12-26 (user: "Merge it"), not pushed; for the update after playtest 463451.
THE RENDER SCREEN LISTS ITS STEPS (2026-12-25, branch `render-log` from CE main e3889955, worktree `.CLAUDE WORKSPACES\skate3-ce-demo-teleport`;
  user: "rendering has like a log it shows so like opening demo pre render yadaaddadad")
- Under the bar of Render Video's black screen: each step with the time it began (opening the demo, loading the game files, the map, setting up,
  playing up to the clip, drawing the video, adding the sound and saving). Before the first frame the line under the bar is the step and a clock, not
  "0 %, about 0 s left". Export to Blender and Validate wait on the same screen and have the list too. The game's log has the steps as well ("DEMO step").
- The time left counts from the first frame, not from the start of the load.
- How: research/DEMO_FILES.md "The steps on the render screen". The steps come from lines the hidden copy prints anyway.
- Checked (3af5990e, CE main 1e5504c5 merged in): Release build of all targets, ctest 283 of 283 (-E world_query_candidate), hidden renders from the
  editor: a short start (the clip of a 5 min run drawn by 14 s), a run-up from the map load, a start over, a cancel (no file kept) and a Validate, each listing its steps in order.
  The screen itself was drawn to pictures by its own paint code (1920x1080, 1280x720).
- NOT checked: the real window on screen (hidden runs do not open it), Export to Blender.
- State: merged into CE main 2026-12-25 (user: "Merge it"), not pushed; for the update after playtest 463451.
THE CITY CAN CURL UP OVER THE SKATER WHILE PLAYING (2026-12-26, branch `claude/replay-bend-the-map-eb9e8d`, side session; user: "just merge the code
  that it needs into main"). research/MAP_BEND.md.
- The picture alone bends (map.vert, renderer/src/map_bend.cpp): skating, collision, recordings and online play never see it. Off unless the switch
  `bend-map` is on (tools/deck_viewer/map_bend_play.hpp); nothing is made and nothing drawn differently then.
- The map is split in the background (BendJob in vk_renderer.cpp), then the city curls up; again every 250 m.
- Checked: the same code on an older main, hidden runs on DownTown and University with a scripted ride: the city curls up 0.7 s after the map loads, no step over
  8 ms on the drawing thread, no validation messages. This merge was pushed on the user's word ("just push it") before its own build and tests were done.
- Joined with the local CE main (2026-12-26, user: "pulldown driiftys work"), NOT pushed: 294 tests, 0 failed (mods_builtin again alone: it shares a temp folder with other
  test runs), a clash in map.frag solved by keeping both sides; Downtown in the game flat and curled up (roll, fold, planet) looks right, no validation messages.
- NOT checked: a real controller, HDR, 21:9, small graphics cards (the split holds the map's vertices twice for a moment).
- Known: Skate 2's Waterfront shows pale sheets (what lies under its sea) when the sea side curls up; hillsides spike too; the far city is dark at night.

SKATE 1'S LIT SIGNS KEEP THEIR LIGHT AT NIGHT WITH THE GRAPHICS OVERHAUL (2026-12-25, branch `claude/loving-archimedes-6fed91` from main
  955397ef, worktree loving-archimedes-6fed91, side session; found while the X Games screens were made live: the EXPN board was dull grey at
  night). research/SKATE1_WORLD.md 8 "Lit signs at night", research/modding/NEON_SIGNS.md.
- Cause: the "neon at night" rule knew Skate 2's and 3's signs by name (`incandescent.*`). Skate 1's are named `model_...`, so they took the night
  like a wall: the neon in shop windows, the ad boards, the arena's EXPN boards and screens. (The tickers only took the lamps' colour.)
- Fix: `skate1_lit_sign` (renderer/src/visual_map.cpp) knows them by the effect they run. Five effects, picked from the disc's compiled programs:
  none reads the lightmap. Signs whose program does (the shops' name boards: CORALIE, PIZZERIA) still go dark, as do bins and grass on the unlit
  `diffuse` effect.
- Checked: Release, all targets, no compiler warnings; ctest -E world_query_candidate 279 / 279 (waist_fit is skipped there, it passed with the
  Skate 1 / 2 discs given); the new check in `rendering_scene` fails without the fix. Hidden runs of the old and the new exe (new: 0 validation messages):
  arena, tickers, shop windows, a roadside board, an underpass, with Driiftys Look, Moonlit Night, Sunny Day and the Overhaul off.
- Overhaul off: 0 pixels differ, but for the scrolling letters, which two runs of the old exe do not repeat either. By day: a sign loses the sky's
  faint tint, no more. Skate 3 (DownTown) as before; Skate 2 as before, night and Overhaul off.
- NOT checked: a real window, HDR, Performance Mode and the Weather mod in pictures (by code: no rain or snow on these signs now, as on Skate 3's).
- Known: the name boards over the shops (CORALIE, PIZZERIA) stay dark at night, as the original lights them with the street. With the preset's heavy
  fog far signs are dim, as Skate 3's.
- Merged with the live big screens (0c93995c): `show_skate1_video_screen` marks those screens as lit too; the two agree.
- On the merged version: ctest 286 / 286 (collar_fit and waist_fit with the discs), night pictures of the arena, the board and the shops again.
- State: on GitHub main (2026-12-26; user: "Push it"), merged with 0c93995c. In no playtest yet; the user has not tried it in the game.

SKATE 1'S BIG SCREENS SHOW THE LIVE PICTURE: X GAMES ARENA AND MATRIX PLAZA (2026-12-25, branch `claude/xgames-jumbotron-b56f2a` from main
  f00507de, worktree xgames-jumbotron-b56f2a, side session; user, a picture of the X Games screen: "make dees work this aint rite blud issa
  jumbotron"). research/SKATE1_WORLD.md 8c, research/SHADER_LEAN.md 16.
- Cause: the port drew the screens' own texture, a placeholder (the X GAMES logo; plain concrete at Matrix Plaza, under its "WARNING! TRESPASSER"
  sign). RECOVERED from the retail disc's code: the game gives every `diffusevideo` material its 640 x 360 copy of the finished frame, before the
  HUD. So they show the frame before now, all five meshes. The EXPN boards and the ticker are signs in the original: unchanged.
- One helper for every game's screens (`assets::video_screen_texture`). Same fault, fixed with it: in Performance Mode (and on the first-boot
  shaders) Skate 3's park screens showed EA's "JUMBO TRON TEMP" and Skate 2's arena screens were black.
- Checked: all targets, no warnings, ctest 277 / 277; hidden runs, 0 validation messages: before / after of the user's view, the hanging cube, the
  stands, Matrix Plaza; skating; the Replay Editor; HDR on; Performance Mode; the stand-in shaders; the Overhaul with Driiftys Look; Skate 2's
  arena and Maloof Money Cup in both modes. GPU at 2560 x 1440: 1.21 ms a frame before, 1.28 after, on
  Skate 1's map only (maps without a screen copy nothing, the other games' screens did before).
- NOT checked: a camera photo of the skater (by code: it shows the last frame), a real window or controller, Skate It's X Games (its disc is not on
  this PC; only the shared helper changed there), side by side with the real Skate 1.
- Not ported: the small skate. watermark the original lays over that copy.
- Seen, not changed: with the Overhaul at night Skate 1's lit signs (seen: the EXPN board) go dark with the walls; Skate 3's neon keeps its light.
- Play it: `.TESTING_BUILDS\xgames-jumbotron.bat` in the main checkout (starts in the arena; own profile, offline).
- State: 1c27a994, joined with GitHub main 36ebd1c7 and pushed to main 2026-12-26 (user: "Yes, push it").
  Joined: all targets, no warnings, ctest 286 / 286, the arena seen again, 0 validation messages. The user has not said whether they tried it.
PLAYTEST 463451 (2026-12-25, CE main ad7926b3; user: "add a weather mode thats like light snow where theres a snow effect but none on the
  ground"). Replaces 912252 (entry below).
- Light Snow (`render::weather_kind_light_snow` 7, saved as `light_snow`): Snow's fall and sky at half the intensity, nothing lying on the ground;
  between Thunderstorm and Snow in the Weather row, 5 % of Random Weather. An older build reads it as Clear. research/modding/WEATHER.md.
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-463451.sig). Notes since V.0.5.2: build-dist\discord-463451.md. Not
  zipped, nothing pushed.
- Checked: full build, ctest 283 of 283, launcher tests 319 of 319, the .sig against both exes, no build warnings. Light Snow by eye in a hidden run of
  the same code's dev exe (University spawn, saved as the menu saves it, intensity 10 and 5): flakes, grey sky, bare ground; at 5 few flakes show in a still.
- After the pack: `--weather light_snow` drew After Rain (`set_weather_override` still stopped at kind 6). Test switch only, the menu was right; not in 463451.
- NOT checked: Light Snow in the packed playtest exe itself, or in motion.
PLAYTEST 912252 (2026-12-25, CE main 21332aeb; user: "can you add a loading bar in the launcher for the big files like the hd texture pack
  ... add that too the playtest"). Replaces 451645 (entry below); the game's code is the same, only the launcher changed.
- Launcher: importing a mod that takes longer than half a second shows a window with what it is doing, MB done and a bar (`MainWindow.install_bar`;
  `ModManager.install(progress=)`). A package is read twice (check, unpack), not three times: `safe_extract` no longer inspects it again.
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-912252.sig). Notes since V.0.5.2: build-dist\discord-912252.md. Not
  zipped, nothing pushed.
- Checked: launcher tests 319 of 319, the .sig against both exes, the bar and its style in the packed launcher.exe. No game code changed since 080ff7aa (ctest 283 of 283 there).
- NOT checked: the bar with the real 7 GB HD Textures.sce (seen at 41% with a stand-in). A drive that cannot hard-link (exFAT) copies the pack
  again at the first Play, behind "Verifying and launching..." with no bar.
PLAYTEST 451645 (2026-12-25, CE main 080ff7aa; user: "make sure all finished shi is in main, all upstream shi is in then make playtest").
  Replaces 931377, which is on GitHub as V.0.5.2 (2026-12-24).
- In since 931377: every entry below down to PLAYTEST 931377. Drifty's f00507de joined last (7eadebe0): both sides had added Edit Skater rows
  133.. and menu 41; the custom textures keep theirs, the face and hand tattoos are rows 136 to 146 and menus 42 to 44. A placed texture that
  changes together with a tattoo is a whole build (`CasLiveSkater::repaints`).
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-451645.sig). Notes since V.0.5.2: build-dist\discord-451645.md (two
  messages). Not zipped, nothing pushed. Joins 0.3.9 and 0.3.8 servers; Wispp's released 0.3.9 has the same wire format as ours.
- Checked: Release build of all targets 0 warnings, ctest 283 of 283 (-E world_query_candidate), launcher tests 317 of 317, the .sig against both exes, sign-in to a local
  0.3.8 and a local 0.3.9 server.
- NOT checked: this exe in a running game, a tattoo and a custom texture together by eye, two games together, the official server.

SKATE 1 SHIRTS: TORN COLLARS AND BULGES AT THE WAIST (2026-12-25, branch `claude/s1-shirt-collars-d63a3c` from f00507de, worktree
  s1-shirt-collars-d63a3c, side session; user: "can u fix the collar on the skate 1 shirts asap", "at the waist on a lot of the skate1 shirts
  it kinda bulges out under the arms", "dont worry about the hoodies or nun"). research/CREATE_A_SKATER.md "Skate 1's shirts".
- Cause: our fit over Skate 3's body, not the shirts. It tore folded cloth apart; it pushed the hem out over an undershirt nobody wears under them, and
  the shirt bent with that; on a heavy or thin skater it swelled in ledges. (The picture's "blue": the light blue shirt's own colour in shadow.)
- Fix: `fit_garment_collar` (layers move together from the chest up) and `tuck_neck_flap` (the neck's skin behind the cloth), Skate 2's tops too; Skate 1's are
  fitted over what is there (neck, arms, all of Skate 3's trousers) and swell and bend as Skate 3's long-sleeve tee (`CasLiveSkater::skate1_top_body`).
- Skaters saved in Skate 1 / Skate 2 clothes are built once again (the "shirts" number in the stamp, its own number: the waists' branch raises the other).
- Checked: Release, all targets, no compiler warnings; ctest 280 / 281 on the merged code: online_places_retail
  passes without SKATE1_DATA (it fails with the Skate 1 disc set on any branch). New: collar_fit (all 20 Skate 1 tops pass, all 20 failed
  before), two checks in foreign_cosmetics. All 15 Skate 1 shirts and jackets photographed before / after, three fresh checkers on them (their
  finds fixed); a ride filmed in the striped button-up and the polo; heavy and thin skaters drawn offline; validation clean.
- NOT checked: online with another PC, a real controller, a woman in a Skate 1 shirt (Both Genders), Skate 2's tops in game pictures (offline numbers
  and drawings only: cloth folded over 677 -> 0 cm2 over 70 tops), Graphics Overhaul on.
- Known: a fleck of skin at the back neckline of one long-sleeve tee, a small notch behind the track jacket's collar, a 3 cm notch at the back hem of
  two tops in a very deep crouch. Older: open jackets show the background at the bottom of a deep V (no chest skin under Skate 1's open tops).
- With main 955397ef (the trousers' waists, Skate 1's body too) merged in, checked together: collar_fit and waist_fit pass; under Skate 1's tops none of
  Skate 1's, Skate 2's or Skate 3's own trousers comes through; Skate 3's marquee skaters' wide ones are pressed in under them too now (not Big Black's). On
  Skate 1's body (`--body skate1 --tops "S1 "`) no outfit is worse than with main's shirts, trousers in front of them 17094 -> 2768 cm2 in all.
- Play it: `.TESTING_BUILDS\s1-shirt-collars.bat` in the main checkout (own profile, offline).
- State: on GitHub main (2026-12-25; user: "Push it"). In no playtest yet; the user has not said how it plays.

SKATE 2'S AND SKATE 1'S TROUSERS NO LONGER CLIP AT THE WAIST, BELTS SIT ON THEM (2026-12-25, branch `claude/s1-s2-waists-f74171` from main
  f89f7352, worktree s1-s2-waists-f74171, side session; user: "make sure all the skate 1 and 2 pants dont do that thing where they like clip on the
  skaters waist and u can see where the bottom of the torso is", "make sure the belts also move so that they fit on the skate 1 jeans", "i dont
  want the pants to spike out by the waist"). research/CREATE_A_SKATER.md "Waists".
- All 94 pairs had it with a bare torso (Skate 1's end under the torso's edge, Skate 2's stand inside it), wide ones came out through shirts. Now, when the
  skater is put together: the belly (a bare torso's, or the one under a short top) goes into them and bends with them, a waistband narrower than the
  body widens, under a top they are pressed in, never narrower than Skate 3's jeans or the leg; a belt goes to their own waistband as one flat ring;
  shorts stay outside the thighs; Skate 2's pros' take the Body Shapes. Skate 3's trousers with Skate 3's clothes are untouched.
- `foreign_cosmetics_build_version` 7 (8 since; 9 once merged with the hat hair fix, which was 7 too): saved skaters in these clothes are built once again.
- New ctest `waist_fit` (needs SKATE1_DATA / SKATE2_DATA, else skipped). It passed a build in which fresh eyes found faults on every pair: pictures decide.
  The user asked for that check ("and quality check that too ion want fucky shit"): rounds by helpers who built none of it, every pair photographed.
- Checked: 0 of 94 pairs open in `waist_fit` and in the game's own pictures (28 a pair, before and after). Two rounds by helpers and four code reviewers; the last look by this
  session alone (the user: "end the agents"), after the belly fold in a crouch and the dark slivers over the boxers were fixed ("Fix them").
- Open, not from this: Skate 2's open women's jackets are see-through at the chest with any trousers: they ask for the undershirt "under open long
  sleeve", women only have "under shortsleeve" (InnerCutType); MQ3 ai_skater_03's shirt too.
- Not checked: `--both-genders` pairs and pack clothes in pictures, only in the tool or by reading. Known and left: research/CREATE_A_SKATER.md "Waists".
- Pushed to main 2026-12-25 (4e5777d0; user: "okay push", "push it").
- After that, pushed too (user: "Clean it up", then "Push it"): on Skate 1's body the pros' low jeans are raised as on Skate 3's, and Skate 3's own trousers get the
  inside of the waistband (`foreign_cosmetics_build_version` 8).

"PRESS A TO START" IN 1-UPS AFTER A ROUND RESET (2026-12-25, branch `claude/press-a-1up-again-3b874c` from main 5d05895e, worktree
  press-a-1up-again-3b874c, side session; user: "the press a to start screen on 1ups is broken again"). research/PARTY_PLAY.md 30.
- Cause, read from the user's own demo files: a 1-Up asked before a normal run, never after LB + D-pad Up (28 resets, 1 screen); the
  Spot Battles ask after every reset. The 2026-12-08 fix left it out on purpose, on a wrong belief about the other games.
- Fix: `party_play_host.hpp`, the reset run asks too. Older demos play back as recorded (`ready_1up_reset`, header `party_ready_1up_reset`).
- Also fixed: re-running an old party demo (or a TAS run in a party) kept the screens off until the game was closed (`--party-flag`
  pins were never taken off; `run_viewer` clears them at each load).
- Then the user said "never at all". The first screen is asked and drawn (own demos, own exe and settings), but A, the push button, closed
  it after 0.35 to 0.5 s in three of the four newest 1-Ups, and the 158 resets after it had none.
- So the 1-Up screen takes no A for its first 0.75 s (HOST; TU3 has only the movie's 0.17 s, and its own screens are left alone), except
  after a round reset. A fresh A after that starts the run at once.
- Found on the way and fixed: the switch turned On during a 1-Up did nothing until a new party; the Replay Editor opened over the
  screen, and its A started the run unseen (TU3 refuses Back there); the demo pins could outlive a demo file the game was started with.
- Test: ctest `party_play_host_ready` (new) runs the game's own Party Play host on the retail 1-Up: 1 and 2 players, 3-2-1 on and off,
  resets, the switch Off, older demos; 21 checks fail without the fix.
- Checked: ctest 275/275, and 279/279 merged with the tattoos; hidden runs with 1 and 2 players, DLC, Black Box, a pack's 1-Up, the switch Off; old and new demos.
- NOT checked: a real controller, a TAS run in a party, the user's `last_run.log` (locked while the game was open).
- Test build: `.TESTING_BUILDS/press-a-1up.bat` (its own skater and saves).
- The user tried the test build: "Yes, it works" (2026-12-25).
- State: on GitHub main (2026-12-25; user: "Push it"). In no playtest yet.

FACE AND HAND TATTOOS IN EDIT SKATER (2026-12-25, branch `claude/face-hand-tattoos-44e19e` from f89f7352, worktree
  face-hand-tattoos-44e19e, side session; user: "add face and hand tattooos pls"). research/CREATE_A_SKATER.md "Face and hand tattoos",
  docs/MODDING.md.
- Body Mods > Face Tattoo (forehead, cheeks, under the eyes) and Hand Tattoo (backs, knuckles), with the game's tattoos and the player's own
  pictures; several a place, 16 in all. A close camera on the place; hat and glasses, or the top and gloves, come off while placing.
- Painted by the skin's shape into charts on the diffuse UVs (assets/cas_surface_tattoo; map kinds 18 / 19, bank words 26 to 31): the second
  UV the stamps use is unusable on heads and hands. Moving one, or a face slider, repaints its chart in place without a hitch or a rebuild.
- HOST look choice: the skin's shine over the ink is dimmed (39 % less over the game's black), else black ink is grey on a dark face in the sun.
- Kept in record.txt only (SKATER.P unchanged); sent as stamp lines of slots no part has, which older builds ignore. A look that would be too
  long goes out without them. A GIF worn only there goes online as a still.
- Fixed with it: deleting a picture in Custom Logos left its other tattoos on the skater. Every skater's shader is cheaper: two host rows are
  only asked for where they can be (skin and clothes 2 to 37 % faster than before on an RTX 3070, hair 5 to 10 % slower, synthetic; the same
  picture bit for bit).
- Fixed on the same branch (ac11a53a, the user started it from a card): Lower Body Tattoo lost the colour picked for the pants, for good. All
  targets without warnings, ctest 278 / 278 (ink_menu has every way out), and seen in the game: green pants, a leg, B, Finish: still green.
- Checked: Release, all targets, no warnings; ctest 278 / 278 (new: cas_surface_tattoo, ink_menu, ink_live); v.0.5.1's, v.0.5.0's and
  v.0.4.1's own look check, parser and skater builder with 1 and 16 lines: the same skater; skaters without these tattoos as before.
- Seen in hidden runs, validation clean, on 355a5536 (before the finer charts, the shaped face and the shine): two local clients (a change is
  followed, the build before this shows the normal skater), Finish, restart, Swap Skater, Party Play, both replay editors, demos, card photo,
  riding by day and night with the Overhaul off and on.
- Seen on the final build (7e725a28's exe): him and her, four skins, small / large face, the three bodies, sleeves, watch, beard, moustache,
  glasses, cap, a small one on a finger, Overhaul off / on (light and dark); him, her and Skate 1 without tattoos: every pixel as f89f7352.
- NOT checked: a real controller; gloves in the game (ink_menu only); game frame times (the shader was timed off-screen); riding, saving and
  online on the final build (stopped on the user's word: "dont worry about crashes and stuff"); v.0.5.1's own exe online, a real network, the Skate 2 port online (by code: it gets none).
- Known: GIFs / MP4s show their first frame; none in Performance Mode, on teammates or on pack characters; Finish in an older build drops them;
  demos and replays carry no own pictures (as before); pulled out of the screens by an online game, the card photo shows the skater without what
  was off (as the shirt already did).
- Open: a small tattoo on a Skate 1 finger is a smudge; a huge one across the nose leaves a scrap of colour at the eye's inner corner; black
  ink on a very dark, sunlit forehead is still greyer than on an arm.
- Open, older: the Skate 1 body shows no arm tattoos; a demo's missing picture stays missing until
  its cached skater is deleted; many own pictures online arrive slowly.
- Play it: `.TESTING_BUILDS\face-hand-tattoos.bat` in the main checkout (own profile, offline).
- State: on GitHub main (2026-12-25; user: "Yes, push it"), merged with 5d05895e (scuffed pack decks). In no playtest yet; the user has not
  tried it yet.

SCUFFED DECKS FOR COSMETICS PACKS (2026-12-25, branch `local/worn-pack-decks`; user: "can u make a dirty mode for when out of edit skater")
- `worn_image_file` on a pack item (decks, wheels, shoes; docs/MODDING.md): Edit Skater shows `image_file`, the game rides the scuffed one,
  as with the retail "_d" decks. It is the item's in-game twin, swapped by Correct (`Assembler::game_twin`). Online sends the clean item
  (`without_worn_twins`).
- Checked: custom_cosmetics test, launcher pack checks, a deck picked in Edit Skater and kickflipped at University (hidden runs).
- Not checked: replays, a real online game, wheels and shoes in the game, the launcher tests that need `qtbot`.
MIRRORED WORLD, A .SCE MOD (2026-12-23, branch `mirror-world` from CE main 0e7c24f8, worktree `.CLAUDE WORKSPACES\skate3-ce-mirror-world`; user:
  "make a mod that inverts the world the player chgaracter is still the same its just up is still up but left and right as switch world wise",
  then "make a sce mod btw")
- STATE: merged into CE main 2026-12-25 (user: "Merge it"; CE main 226013cf joined, built and tested first); not pushed. The user's test build:
  `.TESTING BUILDS\Skate 3 Community Edition - Mirrored World` (559449, one hidden start; not played by hand yet).
- How: the world's data and the simulation stay as they are. The finished 3D picture is turned over (renderer `record_flip`), the game skates in
  the other natural stance with the pad's sides swapped (`tools/deck_viewer/mirror_world.hpp`), and the player's skater and board are drawn from
  mirrored meshes (`assets::mirror_model`), so they read the right way. No physics code is touched.
- TU3's flick patterns were drawn by hand and lean to one side (its ollie goes down-left to up-right), so a mirrored stick made the wrong trick:
  the patterns are turned over with the pad (`flipped_flicks`; a trick pack's too).
- `plugins/mirrored-world` (MirroredWorld.sce) is only the switch, off as it comes; one state per map load, a switch loads the map again on the spot.
- Off in online games; no PB Leaderboard scores or ghosts in it; a demo keeps `mirrored_world` in its header and plays back in it.
- Checked in hidden runs: a mirrored run is bit for bit the game's other stance with the pad swapped (401 ticks); an ollie, a kickflip and a
  360 flip are the same tricks as with the mod off; mod off against a build without it: 540 ticks and one picture identical; from a fixed camera
  the mirrored picture turned back is the normal one except for the skater; a mirrored demo plays back bit for bit with the switch off.
- The two worlds' runs are not each other's exact reflection: TU3's goofy and regular differ a little, so a long line drifts apart.
- Not covered: the Challenge Map's pictures are the normal ones; a .blend export writes the normal world and a mirrored skater.
- Also: the switch on and off from the menu (the same spot, both ways); one picture each of Skate 1, Skate 2 and Skate It; ctest 279 / 279.
- A mirrored demo or saved replay opened in the normal world asks first, goes to the mirrored map, and leaving it brings the normal world back
  (checked with a demo; a saved replay takes the same way, not run).
- Not checked in the game: joining an online game with it on, custom maps, Party Play, challenges, editing in the Replay Editor, which side
  sounds come from.

THE WALK-IN TELEPORTERS OF SKATE 1, SKATE 2 AND SKATE 3 (2026-12-25, branch `old-city-doors` with main 3a066317 joined, worktree
  `.CLAUDE WORKSPACES\skate3-ce-old-city-doors`; user: "MAKE THE SKATE 1 AND 2 TELEPORT IN THE MAP WORK SO WE CAN GOT TO LIKE THE FUNNY
  INDOOR PLACES LIKE SKATE 3")
- Walk into a door's box (its floating sign), D-pad up, answer its question. Skate 1: the Plan B Warehouse, the X Games stadium and its lift, the
  Matrix's lift, the ambulance and the taxi up to Danny's Mega Park. Skate 2: the stadium and its four ramps, the training facility, Dyrdek's
  apartment, the Maloof ramp. research/SKATE1_WORLD.md 2b, SKATE2_WORLD.md 3h.
- Skate 3's own were dead too: Free Play had left every walk-in teleporter out with the career. The Stadium, PCU Training, skate.School, the Downtown
  park, Team HQ, "Back to the top", the Mega Compound's four and a skate.Park's pairs work, and Skate 3's ask first. research/WORLDS.md.
- Three faults of the shared code, fixed in skate 3 cpp too (branch `question-back-to-play` there):
  - he arrived on the exit's own point, not on its spawn slot: the School's "Back to the top" dropped him through the world;
  - only his feet counted in a door's box: the Mega Compound's first one hangs 1.2 m above the ground and never offered itself;
  - a question asked while skating left the pause menu open after its answer. The online messages had closed that menu themselves; they no longer do.
- New San Van's list on the Challenge Map has a part "Indoors": the three doors that lead inside. San Van's rows "Plan B" and "X Games" did already.
- And a part "Title Screen" (user: "did you make it so you can go to the title screen area too?"): the island behind Skate 2's title screen and
  menus, in the city's own file, no way there before. Four rows, as no way joins its parts: the ramp of Press Start with the main menu's alley
  and yard, the hall of Free Skate, the beach park of Online with its pier, the plaza of Party Play. It is a film set: the ramp's floor ends in
  nothing (a long fall, then back). Skate 1 and Skate 3 have no such place. SKATE2_WORLD.md 3h.
- Skate 2's training hall is a small world of its own that loads beside the city.
- Online a door is shut in a round, while watching, when it leads to another world or out of the free skate's play area.
- Not ported: Skate 1's subway map screen (its nine stations are rows of the Challenge Map).
- Checked in the running game (hidden, pictures looked at): every door named above both ways, No and B at a question, the ramps' list, the five map rows
  that lead inside; online on a local server the "no other game" message, the Stadium's door, "Back to the top" in a free skate, and University's
  Stadium door staying shut. The city's still is the same to the pixel with the hall loaded, and memory too; a ride recorded in each old city
  before the change plays back bit for bit. The four title screen rows: he stands in each part; one picked from the list, and from University.
- 441432ab (main 3a066317 joined): Release build of all targets 0 warnings, ctest 279 of 279 (`-E world_query_candidate`). New: `old_city_doors` (the three
  games' doors, with the player's own Skate 1 / 2 too), `mods_builtin` (a question asked in play), `online_places_retail` (the School's four lead to the top).
- NOT checked: with a pad by hand; a door with a second player in the session.

OTHER PLAYERS' ITEMS: THE CACHE IS LOCKED TO THIS PC (2026-12-25, branch `item-cache-lock` from CE main 300a2af7, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`; online session; user: "make it so the only cached items get like encrypted by the users like id
  or summit so people cant steal other peoples cosmetics from the cache folder make it it also on next boot with this it clears all non
  encrypted cache")
- `online_items\` held every received item as sent plus a folder with its pictures and meshes, ready to copy. Now it holds one sealed file per
  item (`<sha256>.s3cx`, key = this PC's machine ID + the build's secret); the pictures and meshes stay in memory. Each start removes the old
  `.s3ci` files and item folders, nothing else. research/ONLINE.md "The cache on disk".
- `skate3::io` can serve files from memory now (`add_memory_file`); `decode_image_file` reads through it, `encode_png` is new.
- Checked: ctest 278 / 278 (new checks in `online_net` and `online_play_pose`: another PC's key, a changed or cut file, what is on disk, the
  clearing). Two hidden games on a local server: 11 of 11 old entries removed, a tee and headphones with a mesh drawn from the server, two
  sealed files on disk, and drawn again after a rejoin with nothing asked of the server.
- NOT checked: a custom picture or a full character in the real game (the same save and load code), a playtest folder, two real PCs.
- Limit: the game opens an item to draw it, so someone who takes the running game's memory apart can still get at it.
- Merged into CE main with Drifty's f89f7352 joined (user: "Yes, merge it"); not pushed.
DRIFTY'S f89f7352 JOINED WITH THE LOCAL MAIN (2026-12-25, branch `drifty-dec25`; user: "Merge Drifty's")
- In: the Skate 2 / Skate 1 marquee items, Quick Export and Save Demo in the replay editor, light cards without weather (entries below).
- Where both sides met: the replay menu lists Quick Export / Save Demo over the rows that step in place; Save Demo's file holds its sound as
  every other; hair under a hat takes Drifty's fit under the marquee hats and ours for Skate 1's hat cuts and a cap's opening.
- Changed by the join: the painted scalp in a cap's opening goes under the Skate 2 marquee cuts too (create_skater.cpp CorrectRostral).
  `foreign_cosmetics_build_version` is 7, both sides had 6 for their own change: other games' items are fitted once more on first use.
- Checked: Release build of all targets 0 warnings, ctest 278 of 278 (-E world_query_candidate; `mods_builtin`
  counts the new Quick Export row now), one hidden start on University. NOT checked: by eye in a running game (a marquee
  cut under a snapback most of all), a Save Demo file's sound by ear.
- State: in CE main, not pushed.

SKATE.REEL LOCKED THE GAME; REPLAYS OF ANOTHER MAP; SOUND INSIDE DEMO FILES (2026-12-24, branch `reel-replays` on top of `replay-menu-toggles`,
  worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user: "backing out of a replay that was loaded from skate.reel that is a dlc after you
  backout it will just softlock you in the skate.reel", "like cant open a replay from a different location like you can", "can you PLLLEASASE
  pack the sound into the replays", "you can delete them in skate.reel eithere")
- The lock-up: a message or a question over a pause screen (My Replays' "recorded on X: go there first", its delete question and any "No", My
  Parks' questions) took the place of the screen under it without closing it. After the answer that screen stayed up without the pad and kept
  the game paused. `show_park_popup` pushes the popup over the screen now, and its answer gives the screen back.
- A saved replay of another map asks "Go there and watch it?" and opens once the game is there, as a demo does: from My Replays, Load Replay and
  the Advanced Editor's list. research/DEMO_FILES.md "Load Demo of another map".
- Every demo file saved from now on holds what its clip sounded like (about 2 MB a minute), so it plays with sound at once. Released builds
  open such a file and skip the sound. research/DEMO_FILES.md "The clip's sound".
- Checked: `mods_builtin` (on the game's real menu movies: a message, a question and the delete question over My Replays, then leaving; 7 of those
  checks fail on the old code), `replay_editor_camera_tests` (Load Replay's question and the Advanced Editor's), `demo_file_tests`,
  `replay_sound_tests`. A real two-minute ride with its sound inside read by v.0.5.1's own code: everything else the same.
- This branch with the two below in it, joined with main 165ace7c: Release build of all targets 0 warnings, ctest 278 of 278
  (`world_query_candidate` left out: Malwarebytes takes it for a virus here).
- 2026-12-25, in a running game (hidden): the user's own replay opened from skate.Reel, backed out of, and the skater rides on.
- NOT checked: with a pad by hand, by ear.
- skate 3 cpp has the lock-up in My Parks (branch `popup-over-menus` there); it has no saved replays or demos.
THE REPLAY MENU'S ROWS CHANGE WITH LEFT AND RIGHT (2026-12-24, branch `replay-menu-toggles` on top of `replay-a-sound`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user, with a picture of the menu: "MAKE THIS SHI JUST GO LEFT AND RIGHT TO TOGGLE ON AND OFF
  I DONT NEED NO SUBMENU")
- Controller, HUD, Other Fisheye and Fisheye Border in the Replay Editor's menu change in place: left / right, and A as right. The popup each
  of them opened is gone. How: research/REPLAY_EDITOR.md 7, "The menu's rows with a value".
- CE only: skate 3 cpp's editor has none of these rows.
- Checked: `replay_editor_camera_tests` (check_menu_values: every row both ways, the border row coming and going, the game's own rows below them,
  with and without Skate.Create) and `mods_builtin` (on the game's real popup movie: the word changes and the highlight stays; that part fails
  on the old code). By a scratch program on the same movie: the changed menu is piece for piece the menu opened afresh, and it does not blink.
- NOT checked: with a pad in a running game.
THE REPLAY EDITOR'S MISSING BUTTON SOUNDS (2026-12-24, branch `replay-a-sound` from CE main a754223d, joined with 14028fe9, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user: "Add it" about A on the first screen, then "Add them all")
- Silent before, with the game's sound now: A on the first screen, play, pause and the clip's end, play from the clip's end, Start (help) and B out
  of it, D-pad up (delete a marker, or the error buzz with none there), the "no more markers" message, A to keep an edited camera, L3 while a
  replay plays, the whole effects panel, and with Skate.Create Y (next tab) and X (Create Key). Keys and addresses: research/REPLAY_EDITOR.md 5.
- L3 is silent while nothing plays, in the game too.
- skate 3 cpp has the same, under the same branch name.
- Checked: `replay_editor_camera_tests` (check_sounds) presses each button with and without Skate.Create; it fails on the old code.
- NOT checked: by ear in a running game.
SKATE 2 PHYSICS: THE LEAN INTO WALLS CORRECTED, SKATE 2'S OWN RULES ONLINE; NOT RIDDEN YET (2026-12-24, branch `s12-skate2`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-skate2`; user: "add skate 1 and 2 phyics make no mistakes"; the coordinating session merges)
- Cause of the higher quarter pipe (1.53 against the port's 1.43 m): not the pump. How far the body is from the board was turned with the board, Skate 2 turns it with the
  skater's own frame (829A0380, 8298EDD4). `research/SKATE2_PHYSICS.md` row 49 and section 5. Only the Skate 2 set changes.
- Checked: `graph_skater.cpp` compiles with the project's flags; the new test function run alone on the real data (20.9 degrees by the skater's frame, 10.1 by the board's).
- That part is merged (5d8da675, in `skate1-2-physics` 7d6e2149: built there, ctest 282 of 282 by the coordinating session). NOT ridden yet: all 24 runs of `measure.py` on skate2
  are queued beside the user's game (`CE_RUN_WHILE_PLAYING=1`), because slides, reverts and landings read the same value.
- New: online no two bodies touch on Skate 2's physics and the ground's contacts have no limit (rows 50, 51); two parts of a fallen body are only tried on each other when their
  boxes meet (section 4, point 6). `DeckProfile::skate2_solver`; Skate 3 and Skate 1 unchanged. Checked: `skater_solve_tests`
  compiled alone and passed (12,161 checks). Merged as b5eac86a (2026-12-25): full build, ctest 283 of 283, stock gate 21 of 21. NOT checked: no fall and no online game ridden.
- Open: one press of the push gains 0.12 m/s more than the port in its last two ticks (section 5, "One press"). Stock Skate 3 has the same fault as row 49 (section 4, point 5):
  not touched, the user decides.
- State: merged into `skate1-2-physics` b5eac86a, not in CE main, not pushed.
SKATE 1 PHYSICS: BUILT, TESTED AND MEASURED; ONE FAULT FOUND AND CORRECTED (2026-12-24, branch `s12-skate1`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-skate1`; user: "add skate 1 and 2 phyics make no mistakes"; the coordinating session merges)
- `research/SKATE1_PHYSICS.md`: 106 rows where Skate 1's skating code does something else than Skate 3's, with both addresses; section 5 where each is built, section 7 what
  is proven and measured, section 4 what is open or only close. CE main 63fdcfcc and `s12-skate2` with Skate 1's own push clips are merged in.
- The fault (row 100, 5f2fc43e): Skate 1 turns the board by force / mass, ours turned it by the force, six times too much on its 6 kg deck. A bump at a wall threw the board
  over and he fell. Equal to Skate 1's machine code on 20,000 cases now; Skate 2 and 3 have the other rule and are unchanged.
- Checked on 5f2fc43e: full Release build without errors or warnings; ctest 283 of 283 with `SKATE1_DATA` = the disc image and `SKATE2_DATA`; `stock_gate.py` against CE main
  479a526d 21 of 21 (Skate 3 bit for bit; run on the Intel chip, which was first proven equal to the RTX on two scripts); 24 hidden pad runs on skate1, no fall; a 41 s ride on
  skate1 (two falls, both explained in section 7) and on skate2 (none). On c3cfda80, which has the same Skate 2 code: `push`, `push-held`, `pipe`, `pipe-pump`, `grind-0.5` on skate2.
- Skipped by themselves in the suite, so not a pass: `grind_vs_rust`, `skate_it_world`, `rwac_global_effects`, `rwac_sampledata`, `jpeg_tests` and parts of the tests that need
  private world records or extracted Create-a-Skater files. None of them is about the older games' physics.
- NOT checked: a player; online with it; other maps than University and San Vanelona; the real Skate 1 beside it (no recording exists).
- After that every rule that had been read only once, in the decompiled text, was read again in Skate 1's machine code and run beside ours where it is arithmetic. Six more
  differences, built with their tests: 101 the ground is looked for further ahead (7c34a98a), 102 and 103 what the board reports about the ground (7ddd0c6c), 104 online no
  skater touches another one, nor a fallen one his own board, 105 at most 80 ground contacts for the board and 80 for the body, 106 two parts of the body that touch push
  each other once a tick, not twice. The rest is the same (section 2, numbers in section 7).
- Rows 101 to 106 in `skate1-2-physics` b5eac86a (2026-12-25): full build without warnings, ctest 283 of 283 with both discs, stock gate 21 of 21, demos recorded on each set verify
  bit for bit. NOT checked: their 24 rides beside the numbers of 5f2fc43e.
- The pumped pipe that gains nothing: the pump works (0.11 m higher), the script's timing and the way back hide it (section 7). A better script is written, not run.
- OPEN: he turns 0.24 deg/s standing still with no stick (Skate 1's own solver does it too on recorded ticks); section 4.
- Only close: poses and trick clips are Skate 3's (pushes run on Skate 1's own), the fall pose, the other skaters' planned air.
- `SKATE1_DATA` must be the disc image. The folder `skate 1 data` has no database: tests skip Skate 1 with it and a game run is on Skate 3's physics.
- State: up to 5f2fc43e merged into `skate1-2-physics` (206721c9, all three sets on); rows 101 to 103 in its 7d6e2149, rows 104 to 106 in 87803b0c. Not in
  CE main, not pushed.
A RENDER STARTS FROM THE LAST TELEPORT (2026-12-24, branch `demo-start-at-teleport` from CE main a754223d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-demo-teleport`; user: "ye build a trial i will say still keep all inputs from start for validation but this
  more for renders so rending doesnt takkkkeee agees yk")
- A demo notes each teleport a run can start again from; that teleport wipes what the skating before it left behind. A render begins at the
  last one at least 5 s before the clip, compares every tick with the recording and goes back to the whole run by itself if one differs.
  Validate is still the whole run. A clip five minutes into a run: 15 to 18 s instead of 39 to 47 s (rough, the graphics card was busy).
- The wipe also happens in play: the grinds' wobble and a few animation picks start their random numbers over at a marker return.
- Every render: no loading screen in its first frames, no trick text left over from before the clip (not Party Play).
- The whole run as before: demos without the marks (recorded before this), Party Play, pedestrians / traffic on, a prop still moving, a
  placed prop or park piece that moved, a bail in the clip that goes back to a spot from before the teleport.
- Checked: `demo_file_tests`; 19 clips of six recordings start short as recorded, all six verify from the load (research/DEMO_FILES.md "A
  render starts from the last teleport"). NOT checked: hand plants, Skate 1 / 2 / It and custom maps, a real session of the user's, the full
  ctest run.
- State: merged into CE main 2026-12-24 (user: "Merge it"), not pushed.
EXPORT ASSETS WRITES THE TEXTURE TOO, WITHOUT ITS SHINE (2026-12-24, branch `export-texture` from CE main 14028fe9, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`; CE New Mods session; user: "make it so i can export just the texture of a asset along side the
  glb strip the alpha from the image too so its clean")
- The launcher's Export Assets: GLB now puts `<name>_diffuse.png` beside the model (as OBJ did), and a third format, PNG, writes just the texture
  (`--export-asset ITEM png OUT`). The picture inside the .glb is the same one.
- The alpha of the game's diffuse maps is the item's shine: written opaque. Cut-outs have a map of their own ("alpha"), except Skate 1's hair,
  which names its diffuse "transparency": it keeps its alpha, and so do pack images (their maker's own).
- A picture that cannot be written is an error now; it used to leave the model without a texture and say nothing.
- Checked: ctest 278 / 278 (-E world_query_candidate); launcher pytest 315 passed (the window-size test, which fails offscreen on main too, left
  out); real exports by the built game of an arm part, glasses, hair, a hat, a deck, shoes, the backpack and a Skate 1 afro: the .png beside,
  the .png alone and the picture in the .glb are the same, and the colour is the game's own byte for byte.
- An item the game colours itself (hair, plain caps) comes out grey, as before: its colour is not in the texture.
- NOT checked: by hand in the launcher window, a pack image, the .glb opened in Blender.
- State: merged into CE main 2026-12-24 (user: "Merge it"), not pushed.
HD TEXTURES: A PACK LOCKED TO THE PLAYER'S OWN GAME FILES, THE WHOLE GAME (2026-12-24, branch `hd-textures`, CE main e4687b9d merged in,
  worktree `.CLAUDE WORKSPACES\skate3-ce-hd-textures`, HD textures session; user: "MAKE A SCE, UPSCALE ALLLL GAME TEXTURES FOR SKATE 3 ONLY
  IF ITS GOOD WELL DO THE REST LOCK IT BEHIND THE HASH OF THE ISO SO IT CANT BE GOT WITHOUT IT")
- A new mod type `hd_textures`: a .sce with sealed larger copies of the game's textures. Each opens only with the bytes of the player's own copy
  of that texture; anything else keeps the game's own. World, sky, objects, skaters and boards; colour only (normals, masks, baked light left
  alone). Tools: `skate3_hd_textures`, `tools/hd_textures/upscale.py`. research/modding/HD_TEXTURES.md has the format, numbers and limits.
- An owner of the game can still open the pictures and pass them on: no lock stops that.
- The whole game is done (user: "do 4x its a seperate pack so its chill"): `HD Textures.sce` 1.0.0 (in build-dist\Distributable mods, git-ignored), 5,144
  textures, 7.2 GB, world 4x, skaters 2x. On eight maps 450 to 900 MB more video memory and the same fps; riding costs about 2 to 3 %.
- Every picture was compared with the original: strong grain (asphalt, gravel) that the model had smoothed is put back (620), three pictures of soft
  edges are left to the game.
- Checked: ctest 278 / 278 (-E world_query_candidate) and launcher 316 / 316 on the merged build (with main a754223d; e4687b9d came in after and touches none of the same code), and hidden runs of it without a pack, with
  the whole one and with damaged ones; on b64334c6 eight maps and two scripted rides; the .sce installed, on and off through the launcher's code.
- NOT checked: by hand, travel between maps, online, cards with little memory, a slow disk, other PCs.
- The upscaler never runs beside the user's game (it maxed out their PC on 2026-12-23).
- The .sce only opens in a game and launcher from this main or later (not in v.0.5.1 or playtest 931377). One file of a GitHub release may have at
  most 2 GB, so the pack would have to be split or go elsewhere.
- State: merged into CE main 2026-12-24 (user: "Merge it"), not pushed. No game texture is in the repo; the work files are in `.CLAUDE WORKSPACES\hd-textures-work`.
ITEM PICTURES MOVE SMOOTHLY (2026-12-24, branch `item-textures`, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`; CE New Mods session; user:
  "it works but its pretty like skippy like why does it stutter when moving it")
- Every step rebuilt the whole skater, on every item but the deck: `patch_character_maps` only knew where the deck's base map was. It knows every
  part's now. A step comes every tick (was every second one) and paints the picture alone over the kept map. How: research/CREATE_A_SKATER.md.
- A tee on the Intel chip, 1280x720, other builds running: a frame with a step 35.6 -> 16.4 ms, one without 15.4; 235 steps where there were 67.
- Playtest 931377 still stutters.
- Checked: ctest 277 / 277 with CE main a754223d in; hidden runs: tee and deck timed old against new; save and reopen (placed, and a skater saved by
  148180), trucks, wheels, two Skate 2 tees, a Skate 1 tee, a drop on a thumbnail that is not highlighted.
- One 82 ms frame on the first move after the start, not on later ones; not the painting. Left alone.
- Hair, broken in 931377: the picture started on the BACK of nearly every cut (at mid height the front is the face), and dark hair went near
  black (the hair program multiplies the highlight by the map as well, so the painted colour counted twice). Both fixed. Seen in hidden runs:
  the short cut, Slicked Back, Mohawk, Emo Long; moved, sized, X Cover, style switched and back. ctest 277 / 277.
- NOT checked: hair cuts under a hat (it starts on their back, all that shows is back and sides), Skate 1 / 2 hair, online with a second player.
THE HDR PAGE WENT WHEN A MOD WAS SWITCHED (2026-12-24, branch `settings-pages-kept` from CE main 63fdcfcc; user: "how did you remove hdr
  wtf?? the option is gone")
- `ModManager::register_mods_screen` emptied the whole settings registry and put back only the mods' pages: after a mod's switch or a preset saved,
  loaded or deleted, Video Settings > HDR and the Render Video settings were gone until the next world load. It now takes out only its own
  (`core:mods`). A page the game adds itself keeps its place after the mods'.
- In playtests 303110, 148180 and 931377 too. HDR itself and its config.ini lines were never touched.
- Checked: `mods_builtin` has the case (fails on the old code), ctest 277 of 277. NOT checked: by hand in the game.
REPLAY EDITOR: D-PAD LEFT / RIGHT GO TO THE CLIP'S START / END (2026-12-24, branch `replay-dpad` from CE main 63fdcfcc, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user: "make it so replay left and right dpad actually work they meant to send you to the start
  and end of the clip")
- They only worked in the edit timeline (after A). The instant replay the editor opens on ignored them, or got the follow camera; the game
  jumps there too (0x82613988 cases 18 / 19): previous / next marker, which with no markers is the clip's start / end, with its two sounds.
- The Advanced Editor's D-pad went between keys only and did nothing without any; the trim's start and end are stops now.
- While a replay plays the D-pad does nothing, as in the game. skate 3 cpp has the same fix (6fda4078).
- Checked: `replay_editor_camera_tests` (check_dpad_jumps) fails on the old code and passes now, built from these files alone.
- Full build and ctest 277 of 277 on main a754223d. NOT checked: the buttons in a running game.
PLAYTEST 931377 (2026-12-24, CE main c3f339c2; user, about custom textures: "hurry up do it and then tell main to rebuild playtest ASAP").
  Replaces 148180 (entry below), from which it differs only by the item pictures' placement.
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-931377.sig). Notes since v.0.5.1: build-dist\discord-931377.md (two
  messages). Not zipped, nothing pushed. Joins 0.3.9 and 0.3.8 servers, as 148180.
- Checked: launcher tests 310 of 310, the .sig against both exes, both releases' build secrets in the exe; ctest 277 of 277 on c3f339c2.
- NOT checked: this exe in a running game, two games together, the official server.
ITEM PICTURES ARE PLACED ON THE ITEM, AS ON THE CUSTOM TEES (2026-12-24, branch `item-textures`, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`;
  CE New Mods session; user: "why does it just swap the texture i mean like how you can with the customizable tshirts on where you can move it around
  the exisiting texture")
- A picture on an item now goes on top of its own texture, on the front at half size, and Adjust Graphic opens at once (sticks move / size, LB / RB
  turn, X whole item / placed). No popup. Edit Clothing and Hair: Adjust Custom Texture and Remove Custom Texture once there is one.
- Entry: `model:material=picture` (whole) or `model:material:turn,size,right,up=picture`; older builds show the item plain online (148180: one turned past a radian at size 1 or more over the whole item).
- Limits: cut at UV seams; one leg / one shoe gets it, both where they share the map. How: research/CREATE_A_SKATER.md "Item textures".
- An item colour brighter than white (the white preset) is no longer cut at 1 where the picture is painted: a white tee went grey under one (148180 too).
- Checked: ctest 277 / 277; hidden runs on the Intel chip: a white tee (move, size, turn, cover, place, reset, the rows, the grid), beanie, pants, plaid
  shirt, hockey jersey, a Marquee pro's tee, shoes, deck, a GIF; the look line passes `online::checked_profile_text`.
- NOT checked: online with another player, a real drag from Explorer (the runs hand the game a file). The rest: the entry above.
- A second picture dropped while Adjust is open only joins Custom Logos (B Change Graphic picks it).
PLAYTEST 148180 (2026-12-24, CE main e76dad64; user: "make sure everything finished is in main merge any upstream shi then rebuild
  playtest just update the notes dont write new ones"). Replaces 303110, which never went out.
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-148180.sig). Notes since v.0.5.1: build-dist\discord-148180.md (two
  messages, 303110's text with the additions). Not zipped, nothing pushed.
- New against 303110: GitHub main 4ff49a74 (Drifty: replay sound at any speed, Graphics Overhaul in the Advanced Editor, skate.Feed's
  changelog), `hat-bald-spot`, `item-textures`, `idle-brake`, `decal-see-through`. Only HANDOFF.md clashed.
- It joins servers built as 0.3.9 or 0.3.8 and no other version, as 303110 did.
- Checked: ctest 277 of 277 on the same commit, launcher tests 310 of 310, the .sig against both exes, both releases' build secrets in the
  exe. The sign-in probe of that build against local servers: 0.3.9 at once, 0.3.8 on the
  second try.
- NOT checked: this exe in a running game (the user was playing), custom textures and the PB ghost in the game (the user wanted the build
  now), two games together, the official server.
THE GROUND UNDER A CAR PARK SHOWED THROUGH ITS ROAD PAINT (2026-12-24, branch `decal-see-through` from CE main 88eccd2d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user, three pictures of DownTown's car park: "bug with decals thell render decals under them it only
  happens with graphics overhaul off"; then "its fixed merge it")
- The game's four `environment.decal2` pieces (a ground with two decals: DownTown's car park 2, Industrial's GiVeR Fest slab 2) had no depth,
  so whatever lies under them and is drawn later painted over them. The depth pre-pass took their `decal2_uv` bit for an actor's look slot and
  skipped them; since the performance batch (35b5a607, in v.0.5.0 and v.0.5.1) the world pass writes no depth for what the pre-pass writes.
- Not only with the overhaul off: the same patch shows with it on, also with the user's own settings. It depends on the camera.
- Only an actor's material has a look slot now (`look_slot`, map_depth.frag, map.frag).
- The PB ghost is see-through again; it had two faults. Since Foliage Season's flag bits (43e5fa8c, in no release) an actor's slots 1 to 3 without
  a colour mask read as none: a solid ghost. And since 35b5a607 a skater swap in place picked the solid triangles for the characters' depth
  pre-pass before the materials had their slots, so what you saw through the ghost was black (by the code in v.0.5.0 and v.0.5.1 too).
  `build_visual_model` gets the slots now (`look_flags`), so after such a swap other people are left out of that pre-pass, as after a load.
- The map shaders compile once more after this. skate 3 cpp has neither fault (no pre-pass, no plant bits).
- Checked: 0 warnings, 274 of 274 tests (without `world_query_candidate`, Malwarebytes). Hidden stills of DownTown.skate, `--fixed-camera
  333.3,79,44 335.8,67,35.6` (the user's third picture) and two more: the patch before, all of CAUTION after, no other pixel differs, with the
  overhaul off, on and on with the user's settings. The old code with only that speed-up off (`SKATE3_PERF_OFF=20`) gives the new picture to the bit.
- The ghost, a hidden Party Play 1-Up round: black dots while only the first fault was fixed; with that pre-pass off (`SKATE3_PERF_OFF=40`) the pool
  shows through it, which is what `look_flags` does for it with the pre-pass on (test_visual_model_update).

NO BALD SPOT IN A CAP'S OPENING (2026-12-24, branch `hat-bald-spot` from CE main 7fb99742, worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`;
  user, a picture of a trucker cap over a Skate 1 cut from behind: "make it not have bold spot")
- Skate 1's hat cuts now reach over a snapback's opening, and the pros' cuts are no longer pulled into the head there by the cap's lining
  (`assets::fit_hair_under_hat`). Under such a hat the scalp is painted in the hair's colour, as Skate 3 does for most of its own cuts.
- Saved skaters that wear another game's item are built once more (`foreign_cosmetics_build_version` 6).
- How it works: research/CREATE_A_SKATER.md "No bare skin in a cap's opening".
- Checked: build without warnings, ctest 273 / 273 (-E world_query_candidate); foreign_cosmetics_tests also with Skate 1's and Skate 2's data, which
  ctest does not give it. In the game (the cosmetic picture tool, the exe before and this one): Skate 1's messy shaggy, clean short and long curly and a
  pro's cut under the trucker cap from behind: skin in the opening before, hair after, no strand through the crown from the sides (long curly: mostly
  painted scalp, its strands end lower). A woman's cap with a pro's cut: hair instead of a brown patch. The cap worn backwards: the forehead as before,
  with a hairline at the opening's top.
- Drawn without the game (the skater's own builder and a script): all 43 Skate 1 and pros' cuts under that cap, nine of them in the six ways to wear
  it, and every hat of the four games with one Skate 1 cut and one pro's cut, old against new. Only caps with an opening changed, and a few whose
  cloth the head pokes through.
- Joined with main 479a526d (the custom items shadowban; only HANDOFF.md clashed): ctest 273 / 273 again, the same picture to the pixel.
- NOT checked: riding with it, online, the user's own skater.

DROP ANY PICTURE ON ANY ITEM AS ITS TEXTURE (2026-12-23, branch `item-textures` from CE main a3fc87cd, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`;
  CE New Mods session; user: "make it so i can drop any custom texture on any item just use the UV map for placement")
- Edit Skater, Custom Logos on: a PNG / JPEG / GIF / MP4 dropped on an item of a list (its thumbnail, else the highlighted one; on Remove Item the one worn),
  or while its Edit Clothing or Hair is open, is stretched over that item's whole UV map. The item's folds, gloss, cut-outs and logos stay; a clear part of the picture shows the item in its colour. A dropped
  picture still joins Custom Logos too, and everywhere else in Edit Skater a drop does what it did.
- Edit Clothing and Hair have one new row: Custom Texture (pick one from the Custom Logos grid) or, once the item has one, Remove Custom Texture. Where that makes
  ten rows (an open jacket with styles) the Colour Code row is left out, as Brow's is.
- It belongs to the item in all its styles, is saved with the skater and is sent online as every custom picture is (an older build shows the item plain).
- How it works: research/CREATE_A_SKATER.md "Item textures"; players: docs/MODDING.md "Custom textures".
- Checked: tests item_texture, item_texture_skater (hair, shoes, pants, top, deck, trucks and wheels of the default skater, built from the game data) and the
  full ctest; a numbered grid and a clear PNG seen on that skater in a processor-drawn picture (edge to edge, letters the right way round).
- Seen in the running game with the first version (d3bace53, hidden runs): top, pants, shoes, deck, trucks and wheels covered edge to edge, the popup, a GIF
  playing on a tee, the Remove Custom Texture row. The fixes after it (887928aa: hats, hair, the thumbnail dropped on, shoes and wheels in the game) have the
  tests only, not the running game.
- NOT checked: online with another player, a real drag from Explorer (the runs hand the game a pointer and a file), save and reopen.
- State: MERGED into CE main e76dad64 (2026-12-24), ctest 277 / 277 there, in playtest 148180. Not pushed.
PLAYTEST 303110 (2026-12-24, CE main 4548460a; user: "make a playtest that can run on 3.9 and current like we did before")
- build-dist\playtest refreshed in place, signed (build-dist\sce-release-303110.sig). Notes since v.0.5.1: build-dist\discord-303110.md (two
  messages). Not zipped, nothing pushed. Holds everything on main, the game side of tournaments and the Custom Items Shadowban too.
- It joins servers built as 0.3.9 or 0.3.8 and no other version: a server released as 0.3.10 needs a new build.
- Build 335803 of the same morning is BAD, do not hand it out: a 0.3.8 server refused it. build/playtest's CMake cache still held the last
  switch-over's fallback 0.3.7; the fallback is no cache entry any more (4548460a).
- Checked: launcher tests 310 / 310; the exe holds both releases' build secrets. With 335803, which differs only in the fallback: two games in
  one Library Exit game on a local 0.3.9 server, the round loaded on both. NOT checked: 303110 itself in a running game, an older build
  and this one together on a 0.3.8 server, the accented chat line there, by hand, the official server.
ONE BUILD FOR THE 0.3.8 AND THE 0.3.9 SERVER (2026-12-24, branch `online-039` from CE main aac24e6b, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`; online session; user: "pulldown wispps new code in 3.9 and then make a playtest that can run on
  3.9 and current like we did before"). research/ONLINE.md "The switch-over build".
- GitHub main 9ec98a5e merged first (6e3c68e8): Wispp's own 0.3.9 port (99a5d7da, his entries below) and Drifty's commits around it. Only
  HANDOFF.md clashed. The Skate 2 port's 0.3.9 physics fixes were all here already (`physics-parity`, `truck-drive-lag`), nothing to port.
- The build signs in as 0.3.9 and, refused there (refuse::BUILD), once more as 0.3.8. The protocol number is 20 in both.
- On a 0.3.8 server it offers what v.0.5.1 does (`challenges_before_039`): there the revert spots, the Hall of Meat battles and the Death
  Races stay this port's own games and Skate 2's own races are not offered. 0.3.9's shared ones would meet older builds that score a
  revert spot as a manual map. And chat takes plain letters only: a 0.3.8 server drops a player who sends an accented one.
- THIS BUILD ONLY: remove every line that names SKATE3_ONLINE_FALLBACK_RELEASE_VERSION once the official server runs 0.3.9.
- The build copies Graphics Overhaul's shipped looks into an emptied folder: `driftys-look.txt`, renamed in dd661e5c, stayed beside its new
  file and `mods_builtin` failed in every build folder older than that.
- Checked: ctest (273 of 274, then `mods_builtin` and the online tests again after that fix, all pass). `skate3_online_probe` against local
  servers: 0.3.9 signs in at once, 0.3.8 on the second try. In games: the playtest entry above.
- State: MERGED into CE main 98c91c60, with 4548460a on top (2026-12-24), not pushed.
THE SKATER BRAKES BY HIMSELF AFTER 10 S WITHOUT INPUT (2026-12-24, branch `idle-brake` from CE main 479a526d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-physics`; Skate 1 / 2 physics session, which found it; user, asked whether stock Skate 3 should do it: "Yes, like retail")
- The game's action graph brakes a skater whose last input is more than 10 s ago (ActionGraphIncludes/onboardgeneral.xml NoInputBrake,
  `TimeSinceLastInput` over 10.0). The viewer always gave it 0. Now GraphSkater counts the time (the NoInput bit, the rule of main.cpp's
  time_since_input_1348) and hands it over.
- Demos: a recording notes `idle_brake 1`; a playback goes by that note only, so older demos play as they were recorded.
- Mission leaders are not touched: their intents replace the pad's, NoInput with them.
- He brakes only if he still rolls faster than 5 m/s then (noinputbrake.xml StartBrake); slower, he rolls on as before.
- Checked on b66b9e80 (Release build without errors or warnings), beside a build of CE main 479a526d. Held push, then no input: bit for bit the same up to 10.00 s
  after the last input, then 5.15 -> 0.08 m/s in 2 s (479a526d: 4.31). A slow roll (2.96 m/s at most): no difference. Demos with 20 s without input, recorded in real time:
  the old build's verifies on the new one (1742 ticks), so does the new one's; the new one's on the old build differs from tick 1020 (the 10 s). `stock_gate.py`
  (branch `s12-refs`): 21 of 21 lines the same, every tick, 3 real demos from November with them. anim_skater_animation_smoke has the 9.9 s / 10.1 s test.
- NOT checked: the whole ctest suite on this branch, by a player, online, Party Play, career missions.
- State: not merged, not pushed.
SKATE 1'S PUSH ON ITS OWN CLIPS, AND A TRACE FOR THE PUMP: WRITTEN, NOT BUILT (2026-12-24, branch `s12-skate2` on `s12-skate1` 97d86cae, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-skate2`; user: "add skate 1 and 2 phyics make no mistakes"; the coordinating session merges)
- Skate 1's clips (codec 3) are decoded for the root, so its pushes no longer run on Skate 3's roots: `skate1_root_keys`, `load_set_roots` in `set_graphs.hpp`,
  `ClipRoots::sampling` in `pose_evaluator.hpp`. Format, proof and what changes: research/ANIMATION_DECODER.md, "Skate 1's clips". This closes row 95 and the open
  point in section 7 of research/SKATE1_PHYSICS.md (s12-skate1's file, not edited here).
- `SKATE3_TRACE_PUMP=1` prints the crouch and the pump per tick, line for line like the Skate 2 port. How to read them: research/SKATE2_PHYSICS.md section 5.
  `tools/physics_refs/ce_run.py` (branch `s12-refs`) takes every `SKATE3_` variable away from a run, so it must let this one through first.
- Checked without a build of the repo (the user was playing): the root's step equals Skate 1's own machine code on all 865 clips; the changed files compile alone with the
  project's flags; `set_graphs_tests.cpp`, compiled alone, passes with all three games.
- NOT checked: any game run. After the build: ctest `set_graphs` (with `SKATE1_DATA` = the disc image, `SKATE2_DATA`), the stock gate, `measure.py --set skate1 --only
  push,push-held`, then `pipe-pump` on skate2 and on the port with the traces on. Expected on skate1: first held push 0.23 0.76 1.36 1.97 2.57 3.17 3.78 4.38 m/s.
- State: committed on `s12-skate2`, not merged, not pushed.
SKATE 2 PHYSICS: BUILT, TESTED AND MEASURED (2026-12-24, branch `s12-skate2` from 956b9f5d with `s12-data` and `skate1-2-physics` 57dd8b63 taken
  in, worktree `.CLAUDE WORKSPACES\skate3-ce-s12-skate2`; session s12-skate2 for the skate 1 / 2 physics coordinator; user: "add skate 1 and 2
  phyics make no mistakes", "keep going")
- research/SKATE2_PHYSICS.md: every place found where Skate 2's skating code does something else than Skate 3's, read in both games' listings: 48 rows
  with both addresses, the effect and where it is built; what is not built, with the reason; what is proven the same; section 5, what was measured.
- Approach: Skate 3's code on Skate 2's numbers (`physics_data::load`, the player's own copy), Skate 2's own trick flow on the board
  (`set_graphs.hpp`, `animation/graph/src/older_graph.cpp`), and a small branch per row. A `GraphSkater` gets its set once in `Paths::physics_set`,
  default skate3. Code asks `StockCollections::physics_set()` (and `own()` for a number only the older game has); settings structs carry a flag that
  is Skate 3's unless `load` sets it. Off the board, bails' clips and getting up stay Skate 3's (note, section 1).
- Was off for players then, on since 206721c9: `physics_choice::in_this_build`. `--physics-set skate2` is the test switch.
- Checked on 618a7656: Release build without warnings; ctest 274 of 275, `world_query_candidate` with it. The one that fails, `online_places_retail`, fails only
  with a Skate 1 copy given (`SKATE1_DATA`), and the same way on builds without any of this; without one it passes. The stock gate of `s12-refs`: 21 of 21
  lines the same, 18,217 ticks, the 3 demos with them. Hidden runs of 41 s on skate2 and skate1; Difficulty Settings > Physics with a scripted pad.
- Measured next to Wispp's port (not the game itself): 116 of 146 values within 1 % or one tick. The pushes were up to 28 % off; cause found
  (row 48: the push reads its speed from the clip's root, and Skate 2 packed its clips coarser). OPEN: a pumped quarter pipe goes 15 cm higher.
- NOT BUILT YET, after 618a7656: row 48 (`load_set_roots`, `PoseEvaluator::roots`) and the 10 s brake for Skate 2 (`time_since_input`), both with tests in
  `set_graphs_tests.cpp`. After the build: `set_graphs`, the stock gate, then `measure.py --only push,push-held,pipe,pipe-pump,grind-0.5` on skate2.
- STOCK FAULT found, not changed (needs a yes): on Skate 3's set nobody brakes by himself after 10 s without input, as both games do; `graph_skater.cpp`
  hands `conditions.time_since_last_input` a 0 there. The note's section 4 lists four smaller stock remarks.
- Test fixes on the way: `grind_tests.cpp` (a flight radius of 0 never ended, a rail's edge under the rail), `online_play.hpp` (a narrowing),
  `pause_submenus.cpp` (up and down reach the Physics row).
- NOT checked: by a player; online with two players on Skate 2; falls, plants and wall rides next to the port.
- State: committed on `s12-skate2`, not merged, not pushed.

THE PHYSICS OPTION: SKATE 3, SKATE 2 OR SKATE 1 (2026-12-23, branch `s12-option` from `skate1-2-physics` 956b9f5d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-option`; user: "add skate 1 and 2 phyics make no mistakes")
- The player's choice, from the menu to every record of a run. All three sets are on. Rules, reasons and tests: research/PHYSICS_SET_OPTION.md.
- Game Settings > Difficulty Settings > Physics; `physics_set` in config.ini; `--physics-set` is the test switch. One set per skater's run: a new
  pick starts him again on the spot once the menu is closed, without a reload since 2026-12-26.
- Demos: `set physics_set` and format 3 for a run on another set; a Skate 3 run's bytes are as before. A missing game or an unknown set is said.
- Records: PBs of another set are sessions of their own; career statistics and high scores are not written on it. Party Play: Skate 3 always.
- Online: everyone skates on their own pick, on any server (since 2026-12-26; before, the host picked for all, with a server branch `physics-set`
  that is not needed any more and was never pushed).
- Checked: built and in the suite with the coordinating session's builds; launcher pytest 306 passed, 1 failed (`test_the_builder_fits_the_window_at_full_size`, as before
  this: offscreen window size); server 944aa8c `cargo test -p skate2-net` 221 passed and a release build. In the running game: the entry of 2026-12-25 above.
- Follow-ups, there before this: Realistic Mod and difficulty runs share PBs and statistics with stock ones; F9 starts again on the Play Mode of the
  start after a change in place; the follow leader keeps the load's Play Mode after such a change.
- State: merged into `skate1-2-physics`, not pushed; the server's branch is local.

SKATE 1 / 2 PHYSICS: THE NUMBERS (2026-12-23, branch `s12-data` from 956b9f5d, worktree `.CLAUDE WORKSPACES\skate3-ce-s12-data`; session s12-data for the
  skate 1 / 2 physics coordinator; user: "add skate 1 and 2 phyics make no mistakes")
- The three games' tuning data compared, all of it: research/PHYSICS_THREE_GAMES_DATA.md (what differs, the ten that matter most, gestures, graphs,
  animation timing, what is OPEN) with every value and every named constant in two .tsv files. Read twice by two readers: no difference.
- `skate3::physics_data` (tools/retail_cache): `load(set, db.big)` = Skate 3's records holding the older game's numbers, read from the player's own copy
  at run time; `ensure(...)` = the skater, board and camera profile of the set in a cache of its own (`<cache>-skate2`, `-skate1`); `problem(set)` = "" or
  one sentence for the menu. A value the older game lacks is a row of `kDecisions` with its evidence, or loading stops.
- Skate 1 and 2 have no Easy / Normal / Hardcore: one set of numbers, so all of Skate 3's modes get it.
- Called by GraphSkater::load and, for the profiles, by main.cpp right after the settings (joined on `skate1-2-physics`).
- Checked at de275d43: the provider and its test program built without warnings (the whole game build was never finished); `physics_data` test with both real copies passed (13,615 Skate 2 and 2,597 Skate 1 values bit for bit); the
  578 files of the stock retail cache byte-identical to a build from before.
- NOT BUILT: the commit after it (three physics_mode values settled from the older games' code; the test runs from the source folder). The full build and
  ctest were stopped part way on 2026-12-23 because the user's PC was overloaded: 197 of the 214 tests reached had passed, 16 had no program yet, and
  `physics_data` failed its six mode lines, the new test against the provider library from before the edit (16:56 against 17:16). Next: one build,
  `ctest -R physics_data` with SKATE1_DATA set, then the whole suite.
- NOT checked: a game run on either set (needs the hooks). OPEN: the rows of section 7 marked OPEN, above all Skate 1's air spin, turning and bail drives
  (logic, s12-skate1), Skate 1's camera (Skate 3's for now).
- State: committed on `s12-data`, not merged, not pushed.
CUSTOM ITEMS SHADOWBAN: A MARKED PLAYER'S CUSTOM STUFF REACHES NO ONE (2026-12-23, branch `item-shadowban` from CE main 7fb99742,
  worktree `.CLAUDE WORKSPACES\skate3-ce-tournament`; online session; user: "allow us to mark a player to not be allowed to show custom stuff
  like textures meshes")
- A fifth ban on the server's moderation page, "Custom Items Shadowban": everyone else sees the player in the game's own clothes, without their
  pack items, characters, logos, tattoos, deck and grip pictures. At once during a game, and for later joiners. The player is told nothing.
  Like the other shadowbans it holds an address, can be lifted, and has a file (`custom-items-shadowbans.json`).
- Server: Rust port branch `item-shadowban` (worktree `.CLAUDE WORKSPACES\skate2-item-shadowban`, from upstream d1e681a, d8338a8 + 2efa565). It
  needs Wispp's server to run it. It merges cleanly with the tournament PR (#51).
- Game: a pack item received earlier in the session was drawn on any player whose look named it. Now only on a player whose manifest lists it.
  Older builds leave such an item on until restarted; what they had not received they never get.
- How it works: research/ONLINE.md "Custom items shadowban".
- Checked: the game builds without warnings, ctest 273 / 273 (-E world_query_candidate); server tests 202, with the tournament branch merged in 220.
- Checked with two hidden games on a local server (the branch's code built as 0.3.8, the release this game signs in to), one player in pack items
  with meshes of their own and pictures on arms and deck: marked on the moderation page, the watcher's game rebuilt that skater without them
  (15,070 vertices and 2 pictures to 7,412 and none); lifted, all of it came back. The page was looked at.
- Pictures of it looked at (2026-12-24): custom tee, headphones, arm and deck pictures; marked, the game's own blue tee, bare arms and a plain
  deck; lifted, everything back.
- NOT checked: a full custom character, two players at different addresses (both test games share 127.0.0.1, so both were marked), an older
  build of this game.
- Upstream's code is versioned 0.3.9 now, not released yet (2026-12-23; latest release 0.3.8). Its servers will turn this game away until
  `_online_release_default` (online/CMakeLists.txt) says 0.3.9 too.
- Merged into CE main (2026-12-24, user: "Merge and pr"); main had not moved, so the merged code is the tested code. Not pushed.
- The server part: https://github.com/skate6743/skate2-rust-port/pull/52, merged by Wispp on 2026-12-24, in server release 0.3.9.

SKATE 1'S S.K.A.T.E. GAMES IN PARTY PLAY AND ONLINE (2026-12-23, branch `skate1-skate` from CE main 0e7c24f8, worktree
  `.CLAUDE WORKSPACES\skate3-ce-tournament`; online session; user: "add the skate 1 skate challenges")
- Nine more S.K.A.T.E. games, San Van's part of the S.K.A.T.E. list on both maps, in the Game row's Skate 1 and in Select Random: Skate Plaza,
  Financial Plaza, Matrix Plaza, Parkade, Community Center, PJ's Mansion, Elementary School, Art Gallery, X Games. Read from the player's Skate 1.
- Skate 3's own S.K.A.T.E. rules at Skate 1's spots, with its try time (12 s, Financial Plaza 15 s), fly-through and marker. Online: only
  Community Edition players with Skate 1 meet in them (keys of this port's own).
- Skate Plaza and Financial Plaza have two spots and both must be ridden in the try: Skate 1's rule too. Their area boxes are not on the disc, so
  nobody is out of bounds there.
- Fixed with it: Skate 1's 26 Spot Battles never drew their arrow (`skate1::SpotData` lost the marker's bytes in the script). They do now.
- Left out: Skate 1's career S.K.A.T.E. games against pros (no story here).
- How it works: research/SKATE1_COMPETITIVE_MAPS.md "Skate 1's S.K.A.T.E. games".
- Checked: build without warnings, ctest 272 / 272 (-E world_query_candidate); hidden Party Play at all nine (fly-through, marker, the try's
  start), a kickflip set at eight of them, Skate Plaza's two spots too; two games on a local server in Matrix Plaza, in step through set, not
  copied and repeated tricks; the S.K.A.T.E. list and a place's page on both maps.
- Financial Plaza: no trick set. Five newspaper boxes stand in the straight line at the top of its stairs and the script pad cannot steer round
  them; whether Skate 1 takes them away for its game is not known.
- NOT checked: a real pad; a whole game to its end; three or four players.
- Merged into CE main (2026-12-23, user: "Yes, merge it"), with main d2084db5 brought into the branch first: build without warnings, ctest
  273 / 273 (-E world_query_candidate), hidden Party Play at Skate Plaza and Parkade again. Not pushed.

MARQUEE ITEMS OF SKATE 2 AND SKATE 1 IN EDIT SKATER (2026-12-24, branch `claude/marquee-s1-s2-8cdaf8` from main 2a1ab563, worktree
  marquee-s1-s2-8cdaf8, side session; user: "with the skate 2 skate 2 dlc and the skate 1 stuff could u also port there marquee items
  into the game pls"). research/CREATE_A_SKATER.md "Marquee items of Skate 2 and Skate 1", research/MARQUEE_SKATE2_SKATE1.md.
- 151 items from Skate 2 and 128 from Skate 1, badges MQ2 / MQ1, built at run time from the player's own `marquee.big` on Skate 3's marquee
  code; the Skate 2 DLC holds no characters. Y filter: shown with the game's row and the Marquee row on. 34 left out by name with the
  reason in the log (`assets/src/marquee_repeats.hpp`), mostly Skate 1 haircuts painted on the pro's own head.
- They are fitted: hair off the scalp with a scalp of its own under it, hats over any hair, waists, hems, open tops, Skate 1 boards' maps.
- Fixed with it, older than these items: a demo opened without a game's files showed a skater without torso or legs; Quick Change wiped the
  saved item of a game that is off; two rings sent a Skate 2 port player the default skater; cloth effects were read on the frame thread.
- Checked: every item photographed and looked at (four sides; on a woman; on the Skate 1 and Skate 2 bodies), rides and crashes with five
  outfits with the validation layer, tests with and without the Skate 1 / 2 files.
- NOT checked: a second PC online (v.0.5.1, the Skate 2 port, a player without the files: by code and unit tests only); side by side with the
  original games; a real controller.
- Known: a held camera or keys cut into the board when it is carried in the same hand (Skate 3's own props do too); tall shoes' tongues lie
  on the trousers; Skate 3's own marquee haircuts still show the scalp, and its marquee clothes do not move.
- State: on GitHub main (2026-12-24; user: "i trust u just push it"). In no playtest yet; the user has not tried it in the game.

LIGHTS ON SKATE 2'S BILLBOARDS NO LONGER TURN INTO WHITE SPLATS IN SNOW (2026-12-24, branch `claude/snow-on-glows-7a0dfc` from main
  2a1ab563, worktree snow-on-glows-7a0dfc; user, with a picture with the Overhaul on and one with it off: "neeed a new chat for a fix to this
  2nd pic is overhaull off"). research/SHADER_LEAN.md 38, research/modding/WEATHER.md "Light cards take no weather".
- Cause: the Overhaul's steps in map.frag took Skate 2's flares (HOST family 43) for ground: the flare's quad lies flat, face up. Snow, rain
  water, lightning and fog added their light to its whole spiky outline, and the night sky dimmed the light itself.
- Fix: one rule, `glow_card` (41, 42, 43 and Skate 1's flares, new family 46): no weather, shade, live light or night tint, and fog only
  takes their light away. So at night New San Van's and Skate 1's flares are bright again (Skate 1's had nearly gone out).
- Checked: before / after stills in clear, snow, heavy snow, rain, lightning, fog and night, sent to the user; Overhaul off 0 pixels
  differ (New San Van, Skate 1); all targets built, no compiler warnings; ctest 275 / 275; validation clean; no GPU cost to be seen.
- TRAP: a build made on this PC has none of Skate 1's and Skate 2's shader programs, and this fault does not show without them. Configure
  with `-DSKATE2_RENDER_BIG=<skate 2 data>/big/render.big -DSKATE1_RENDER_BIG=<skate 1>/big/render.big` for work on those two worlds.
- NOT checked: the user's own billboard (another one of the same kind was used), online, HDR, DLC Parkade's four flares (the pack is not here),
  Skate It in a picture (it has no such materials), Skate 1's flares under open sky in snow (all those looked at hang under a roof).
- State: on GitHub main (2026-12-24; user: "Yes, push it"). ctest 275 / 275 on this version. In no playtest yet.

SAVE DEMO IN THE REGULAR REPLAY EDITOR (2026-12-24, same branch and worktree as Quick Export below, a commit of its own; user:
  "can u also add a save demo button under save replay"). docs/DEMOS.md "Save Demo".
- A row under Save Replay: the whole recording as `<map>-<date>-<time>.s3demo` in the demos folder (the bytes Save Replay packs;
  a loaded demo or replay: a copy, dated now), then Rename Demo's rules (`History::rename_clip`, shared by both) and a line.
- Refused with the reason when a re-run could not repeat the ride (a tainted history, or an "unverifiable" loaded file).
- The popup's B / A bar met the last row past 12 rows (the loaded-demo menu has 16); `ConfirmPopup::update` moves the movie's
  bottom frame down 2 units a row past 12. That fix is in the Quick Export commit, which needs it too.
- Checked: hidden University runs, validation clean: save, name, keep the name, a second save, Load Demo lists them,
  `--demo-verify` on a saved file (927 ticks bit for bit), the refusal (`--lw-skate-with`), a copy of a loaded demo (same bytes);
  full build and ctest; screenshots of the menu with 12 and 16 rows.
- NOT checked: a real controller or window, the mouse on this row (Quick Export's mouse path is the same popup; the naming
  box takes keyboard and pad only, as every typed box does), a copy from a
  loaded `.s3replay`, sharing a saved file with another PC. Saved files have no skate.Reel picture and no "Online" / "Party Play"
  label in Load Demo (F9 / F10 add those in `save_clip`).
- To push Save Demo WITHOUT Quick Export: branch `claude/save-demo-alone-7d8f30` (one commit on 4ff49a74; game and replay tests only).
- State: on GitHub main (2026-12-24; user: "Yes, push both"). ctest 274 / 274 on this version. In no playtest yet.

QUICK EXPORT IN THE REGULAR REPLAY EDITOR (2026-12-24, branch `claude/quick-export-normal-7d8f30` from main 4ff49a74, worktree
  quick-export-normal-7d8f30; user: "add quick export to the regular replay editor"). research/REPLAY_STUDIO.md section 8.
- The editor menu (X) has Quick Export: 30 / 60 fps, Quality Normal / High, Cancel. The trimmed clip as playback shows it (cameras,
  speeds, shake, filters, HUD) into `videos`, with the ride's sound; progress bar on screen only; B / Esc / right click cancels.
- One writer for both editors (`EditorHost::export_begin` / `export_end`). Closing the game mid-export now removes the half file,
  in both editors.
- Checked: Release, all targets, no warnings; full ctest (world_query_candidate left out); hidden University runs, validation
  clean: trim + tripod + follow + 40 % speed exported twice, a cancel, a High one; video frames against the editor's playback
  screenshots; 9.60 s as the editor estimates, 30 fps, AAC track not silent; keyboard only and mouse only; closed mid-export (no
  file); progress bar filmed with SKATE3_CAPTURE_WINDOW=1; the Advanced Editor's export (60 fps, 922 frames, no menus).
- NOT checked: a real controller, a real window or anyone listening to the sound; 60 fps to the end from the regular editor;
  a loaded replay or demo; a controller overlay or filters in the video; playback's sound against the video's by ear.
- Seen, not changed: after scrubbing back, the editor's own HUD stacks the trick name (no export involved; the videos are clean).
- State: on GitHub main (2026-12-24; user: "Yes, push both"). ctest 274 / 274 on this version. In no playtest yet.

SKATE.FEED SHOWS THE NEWEST UPDATE'S CHANGELOG (2026-12-24, branch `claude/skate-feed-changelog-24e767` from main 9ec98a5e; user: "this
  should show the changelog for the newest update"). docs/rendering/PAUSE_MENU.md "skate.Feed".
- Career > skate.Feed did nothing (TU3: EA's web page). It opens the retail `main/webkit` frame now with the newest release's version, date
  and notes where the web view was. viewer/examples/skate_feed.hpp (text to lines, page, screen), tools/deck_viewer/update_check.hpp
  (`Feed`: the newest notes, the kept copy, the date), main.cpp (one request for the row and Check for Updates), pause_menu_host.hpp.
- Asked only when the page opens (so the launcher's Automatic updates switch needs no reading), once a run, on Check for Updates' worker.
  Kept beside the profile (`skate-feed.txt`) for a start with no internet.
- FOUND ON THE WAY, FIXED: Check for Updates said "development build" / "this build is not a release" in every build made here since
  2026-12-23. MSVC 19.51 (14.51.36231) compiles `static const std::string x = c ? f() : y;` as a move of x onto itself, which empties it
  (seen in the exe's code). The build number is read once into `discord_build_id` now. No other line in the repo has that form; do
  not write a new one. Whether the GitHub releases (built on S4M's PC) have the fault is not known.
- Checked: Release, all targets, no warnings; ctest 274/274; hidden runs, validation clean: a short changelog, the longest one (v.0.4.0) to
  its end by D-pad, arrow keys, wheel and RB, offline with nothing kept, offline with the kept copy, an older build, odd text at
  2560 x 1080, one real answer from GitHub, B / Esc / right button / a click on B Back; Check for Updates with an answer and without.
- NOT checked: a real pad in the hand (the stick goes the way of every other menu), a packed playtest build, the PlayStation button picture.
- State: on GitHub main (2026-12-24; user: "Yes, push it"), merged with the replay work (66221551): 0 warnings, ctest 275 / 275. In no playtest yet.
REPLAYS: SOUND AT ANY SPEED, IN QUICK EXPORT AND IN LOADED FILES; EVERY OVERHAUL SETTING IN THE ADVANCED EDITOR (2026-12-24, branch
  `claude/replay-sound-graphics-35f889` from main 9ec98a5e, worktree hair-scroll-stuck-592a6d; user: "can u also make it so sound and all of the
  graphics overhaul things work in replay"). research/REPLAY_STUDIO.md sections 7, 8 and 10.
- Before: sound only for the game's own ride at 1x; slow motion, Quick Export and loaded files silent. The overhaul already showed everywhere,
  but the Advanced Editor's Graphics tab knew nothing of rays, fog look, water, Depth of Field, picked lamp colour, baked reflections, presets
  (with Overhaul On they stayed the game's).
- Sound: both editors play it at their own speed (slow motion slower and deeper; scrub, pause, reverse silent). Quick Export writes it into the
  video. A saved replay carries its ride's sound (`sound.xph`, 6 to 9 MB a minute; an older game ignores it). A demo file or an older replay gets
  it from a hidden copy that re-runs the ride (20 to 24 s for a 16 s ride, up to 3.4 GB; minutes when the clip is late in a long session): not
  for a file marked unverifiable, nor with less than 6 GB of memory free.
- Graphics tab: those settings and a Preset row (shipped and the player's own), in the edit file as "more"; an edit without it loads as before.
- Measured (hidden University runs at 30 frames a second, WAVs and the videos' audio): slow motion 25 % matches the live ride 4 x stretched, 0.96
  to 0.98 (the old build: silence). Landings in a Quick Export are heard 20 to 54 ms after the picture, the same before and after a slow part.
  A replay saved and opened in a fresh game exports with its own sound. Day (Golden Hour) and night (Driiftys Look): play, both
  editors, Quick Export and Render Video the same look (average difference to play 0.03 to 4.9 of 255, cameras lined up).
- Checked: build/game Release, all targets, no warnings; ctest -E world_query_candidate 274 / 274, with new checks in replay_sound_tests,
  replay_studio_tests, demo_file_tests and mods_builtin.
- NOT checked: by ear, with a pad, at the player's own frame rate, online, a ride whose re-run differs, a PC with little memory; the water rows'
  effect on a picture; Render Video from its button (its command line was used). Quick Export has no music or ambience (Render Video has).
- Seen, older, not changed: a game closed during Quick Export leaves an .mp4 that does not open; the normal editor's stick ring can show in the
  Advanced Editor with its panels hidden; the normal editor's first three frames show placeholder text.
- State: on GitHub main (2026-12-24; user, asked whether to try a test build first: "nah i trust u push"). In no playtest yet.
SEVEN MORE GRAPHICS OVERHAUL PRESETS, GOD RAYS IN ALL, NO SUN RAYS (2026-12-24, branch `claude/more-presets-6c6a60` from main bc98ee5d; user: "make some more presets for the graphics overhaul also get rid of sun rays and keep on godrays", "like keep sunrays but dont use any of them in the presets")
- New: Misty Dawn, Summer Haze, Autumn Evening, Winter Day, Cherry Blossom, Blue Hour, Purple Night (four new skies, 4.6 MB). All fifteen
  have God Rays on and Sun Rays off; Sun Rays itself is unchanged. No preset-format change. Table: research/modding/SKY_FILES.md.
- The old eight: Sunny Day, Bright Morning and Overcast got God Rays; Golden Hour 9 and Big Sky 8 in place of their Sun Rays (the sunset
  glow Sun Rays gave is gone: God Rays cannot make it). Driiftys Look: only Sun Rays off.
- Checked: ctest mods_builtin loads all fifteen from the menu (sky decodes, God Rays on, Sun Rays off, lamps lit only at night); full suite 274/274 three runs, build with no warnings
  (mods_builtin failed once in an earlier run: its temp folder is shared with other chats' test runs); hidden pictures at three spots on University and Downtown and
  towards the sun. Graphics card time at
  2560 x 1440, one spot: Purple Night (dearest) 8.9 ms, Red Night 8.8, Sunny Day 4.8; the extra is mostly the lit lamps.
- NOT checked: other maps, by hand with a pad, a packed playtest build, moving footage.
- State: on GitHub main (2026-12-24; user: "also yea sure push").
LAUNCHER: PLAY NO LONGER FAILS WHILE A VIRUS SCANNER READS A FRESHLY COPIED MOD (2026-12-23, branch `launcher-sync-retry` from main 1bb0a5d1)
- Fault: Play copies an enabled mod into a new folder and renames that folder into place. A scanner or indexer still reading one of
  its files makes Windows refuse the rename (WinError 5), and the whole start failed. Seen once, with a mod of a few hundred files.
- Fix: the updater's own cure (10 tries, 0.2 s apart) moved to launcher/backend/storage.py `retry`, used by the updater as before and now
  by `sync_pack_folder` (cosmetics.py: every kind of pack the launcher copies at Play) and `ModManager.install` (mod_manager.py).
- If the new folder still cannot go in, the old one is put back and the error is shown as before. Neither place did that: at Play the
  old copy was deleted, at install the old mod stayed behind under its hidden backup name.
- Checked: launcher pytest 309 passed, 1 failed (test_the_builder_fits_the_window_at_full_size, fails the same way without this change);
  new tests in test_cosmetics.py and test_mods.py fail on the old code. A folder with a file really held open for 0.5 s: a plain rename
  gives WinError 5, `retry` gets it through.
- NOT checked: a built launcher.exe, a real start with a virus scanner at work. Removing a mod still renames once, without a retry.
- State: on GitHub main (2026-12-23).
GITHUB MAIN d2084db5 (TOURNAMENTS, VULKAN 1.2, NO MOTORIZED ...) UNDER THE ONLINE WORK BELOW (2026-12-23)
- A three-way merge, base e94184e0: 16 files both sides had changed, both kept in each. Host Actions' lines in order: Challenge Proposals, privacy,
  Custom Physics, the lobby code, Start a Tournament (`CrossbarFacts::online_*_row()`; crossbar_tests has them all at once).
- Where the two meet: a tournament's game offers no Propose, no proposals line and no Enter Challenge, as it has no Move to Challenge or Start
  Challenge (the server picks its places and runs its matches).
- Checked: Release, all targets: ctest 276 / 277 (freeskate_options_authored_ui needs an exported roster file this PC lacks); challenge_lab
  `--skate2-all` 84 games, 0 failed; race_univ_01 with the Skate 2 port on a local 0.3.9 server to its times.
- NOT checked: a tournament (that server has none: its row stays away); the Vulkan 1.2 mode.
A ROUND'S FACTS GO WITH THE REPLAY FRAMES, AS THE SKATE 2 PORT SENDS THEM (2026-12-23, on top of the entry below; user: "see if skate 3
  community edition now roughly matches what we had in skate 2 rewrite regarding these sendrate scenarios"). research/ONLINE.md, top list.
- The rates already matched: 20 runs a second in the lobby, waiting and watching, 30 while playing, every tick a sample while others
  watch. Only the facts differed: one packet a tick beside the runs. They wait for the run now (`Client::queue`, `Outbox`,
  `Session::send_round_tick`). Protocol and release version unchanged.
- Files: online/include/skate3/online/client.hpp, online/src/client.cpp, online/tests/online_net_tests.cpp (`outbox`),
  tools/deck_viewer/online_play.hpp, main.cpp (one line after the frame's facts).
- Checked: main a97c3e67 with every entry above b64334c6's here on top, Release, all targets: ctest 274 / 275 (freeskate_options_authored_ui
  needs an exported roster file this PC lacks); challenge_lab `--skate2-all` 84 games, 0 failed. Rounds with the Skate 2 port on a local
  0.3.9 server, hidden, every script state compared by tick: race_univ_01 to its times, 15 / 15 (the server took 63 packets a second
  from the two racing players together); hom_univ_01 with this game's bails to its results, 29 / 29, the same final score in both.
- NOT checked: a pause in the middle of a turn (the facts then go alone after 0.04 s).
REVERT MAPS, HALL OF MEAT BATTLES AND DEATH RACES SHARED WITH THE SKATE 2 PORT; RELEASE 0.3.9 (2026-12-23, on top of the entry below;
  user: Library Exit and the spots like it, Hall of Meat and the Death Races must be crossplay; "make sure skate 2 rewrite and skate 3 ce
  locally work on that server version"). research/ONLINE.md "Revert maps, Hall of Meat battles and Death Races shared ...".
- The Skate 2 port's 0.3.9 runs a Skate 3 Spot Battle by its record's manuals rule and manual boxes, and offers the type-33 battles. With the
  user's Skate 2 data this game now shares all of them and the Death Races under the retail key, on Skate 2's scripts; without that
  data its own games stay as they were. A player with the data and one without no longer meet in these modes.
- Release version 0.3.9 (online/CMakeLists.txt): this build joins 0.3.9 servers only, so ship it when the official server is on 0.3.9.
- Chat takes accented letters (user: "add ä and ö to chats on both"): online::CHAT_LETTERS, the Skate 2 port's list; research/ONLINE.md
  "Accented letters". TextKey::character is a char32_t now, and TextEdit moves and deletes by whole UTF-8 characters.
- Rock Blocks: the shared game takes the "(Manual)" row (its record lets manuals connect in the whole spot); "(Revert)" stays this port's own.
- Files: missions skate2_challenge.hpp / .cpp (type 33, the rule, `skate2_challenge_type`), challenge_natives.cpp (the lab rides Skate 2's race
  too); tools/deck_viewer online_challenge.hpp, online_play.hpp, main.cpp; viewer/examples/mission_host.hpp; tools/challenge_lab;
  online/CMakeLists.txt.
- Checked: challenge_lab `--skate2 ... --skate2-all`: 84 games, 0 failed; hom_univ_01, race_univ_01 (12 gates to the finish) and ots_univ_04_ol
  (Library Exit) played headless to their results.
- Built on b64334c6 (Release, all targets): ctest 273 / 274 (freeskate_options_authored_ui needs an exported roster file this PC lacks).
- Rounds between the two games on a local 0.3.9 server, hidden, every script state compared by tick: ots_univ_04_ol (Library Exit) to its
  results, 29 / 29; race_univ_01 to its times, 15 / 15; hom_univ_01, 22 / 22, stopped before its results. Accented chat both ways, seen
  on screen in both.
- NOT checked: a scored line in a revert spot; a scoring bail by the Skate 2 player in a Hall of Meat battle; one of Skate 2's own San
  Vanelona races in the game (the lab runs them).
PROPOSALS, ENTER CHALLENGE, BAIL LIMIT, BORDER TRICKS, S.K.A.T.E. COPY AND A / X RESPAWN PUT ON MAIN b64334c6 (2026-12-23; written on v0.4.1
  87d60b45 from 2026-12-21 on, the six entries below; user: "integrate our fixes to their latest repo there ... without overwriting
  their changes")
- A three-way merge of the 30 files those entries changed, base 87d60b45: 14 places both sides had changed, both kept in each.
- Host Actions' lines: Challenge Proposals, privacy, Custom Physics, the lobby code; each only where the server has it. The hosts read the
  lines' indices from `CrossbarFacts::online_*_row()`.
- `online_challenge.hpp`: a round keeps the tick's frames for S.K.A.T.E. (type 4, the copy) and for Death Race (type 19); sequencecomplete carries both
  UsedSessionMarker and StartTick.
- `crossbar_tests.cpp`: Host Actions with proposals, privacy, Custom Physics and the code at once.
- `assets/src/apt_script.cpp`: a text field answers `length`. The sign-up poster's own test, run for the first time, found its description
  missing: controls/challenge_info shows it only while `mDescription.labelText.length > 2`, and the script runtime knew no such member.
- Checked (scratch build of this tree, MSVC 19.44 Release): the game links with no error; online_net, asset_loading (crossbar_tests on the
  retail menus: Enter Challenge and the Host Actions lines), mission_entry_authored_ui (the sign-up poster), challenge_map_panel,
  score_feed_goofy_dark_catch, online_challenges_lab, online_death_race_eight, online_hall_of_meat, online_one_up_turn, online_one_up_join,
  party_play_*, online_places*, online_boundary, online_trigger_overlap, wipeout_*, scoring_* and challenge_run_tests pass. The menu tests skip or
  are not built without work/retail-ui (fedynamic.big's fe/source files and miscboot.big's English texts).
- The built game and the Skate 2 port signed in to one local server and shared a lobby; proposals were made in it.
- From the user's test of it (Skate 2 port against this game, 2026-12-23): the vote lasts 15 s (`VOTE_MS`; the server's own time must be
  15 s too, the Skate 2 port's `challenge_proposal::TIME`), and the central line "<name> proposed a Challenge." is gone, as it stood on the
  bar's prompt; another player's vote goes to the event log while the prompt is up. Checked:
  online_net passes; built the same evening and seen by the user; full ctest 272 of 273 (freeskate_options_authored_ui lacks an exported
  roster file on that PC).
- NOT checked: the bail limit, the A / X respawn, the border tricks and the copy fix in a round between real games; the `length` fix in the
  running game (its test only). The entries below say what each had not checked when it was written: the game is built now and their test
  blocks have run.
ONLINE + PARTY PLAY: A / X RESPAWNS DURING A ROUND'S BAIL (2026-12-22, no branch: written in the same source copy, handed over as a
  patch on top of the entry below; user: "in spot battles after bailing we can press A to respawn ... without having to wait the 4 to 5
  seconds, so can you do that on skate 3 ce as well"). research/ONLINE.md "A / X ends a bail while the round holds the skater".
- TU3's Spot Battle graph pins the skater as soon as he bails; the hold blanked A / X and ForceBrake kept the ActionGraph from
  forwarding them. In a bail both buttons now pass, and the brake is off while one is down. Nothing changes for a bail without a press.
- File: tools/deck_viewer main.cpp (control_tick's hold).
- Checked in parts: the round host with an ordinary bail (ots_univ_01_ol pins 2 ticks into it, f_1a_01_ots_pj01_books at its end; both
  end the run with the bail); the stock ActionGraph_OnBoard through skate3_anim_action_reference_tests --trace (pinned: no
  WipeOutRecover; brake off for one tick with the press: forwarded, from riding and from walking); manage_recovery (respawn 1.05 s to
  1.65 s into a bail with an early press, 4.05 s to 4.55 s without). clang++ -fsyntax-only of main.cpp: only the known
  collision_audio_output.hpp:1356.
- NOT checked: the game was not built or run, so the press in a real round is unseen. An older demo with A / X pressed in a pinned bail
  plays differently from there on.
ONLINE + PARTY PLAY: COPYING THE SET TRICK IN S.K.A.T.E. (2026-12-22, no branch: written in the same source copy, handed over as a
  patch on top of the entry below; user: "if it's a GENUINE BUG then fix it yes"). research/ONLINE.md "Copying the set trick on Skate
  3's own graph".
- With Skate 2's data linked, a S.K.A.T.E. on TU3's own graph never accepted a copy. Skate.MatchedPattern was an INFERRED guess; it is
  now TU3's (0x82847C08): the set trick's pattern matched and the same spin. Party Play uses it too, so a copy without the set trick's
  spin no longer counts there. Those rounds number tricks by TU3's ids for every player, with Skate 2 data or without.
- Every CE player needs this build to play such a S.K.A.T.E. together. Games shared with the Skate 2 port are unchanged.
- Files: missions challenge_natives.hpp / .cpp (the unused `last_trick` is gone); tools/deck_viewer online_challenge.hpp,
  party_play_host.hpp, main.cpp.
- Checked: two round hosts over each other's facts with the TU3 scoring module (a scratch rig, kept with the patch). The code before this
  refused a clean copy as soon as Skate 2's data was linked (2 of 2 challenges), and the two consoles disagreed when only one had it.
  Now, with the data on both, on neither and on either one: same trick and spin = copied, another trick, another spin or a bail = not, and
  both consoles agree every time. A copy flown to the border counts. Skate 2's own graph gives the same answers as before. Party Play:
  same, other trick, other spin, both with the spin. score_feed_tests, skate3_party_tweaks_tests and skate3_challenge_lab (Party Play
  S.K.A.T.E., Spot Battle, Hall of Meat, 1-Up; --party-all 2 --online: 72 of 72 finish; --skate2-all: 0 of 68 fail) pass.
- NOT checked: main.cpp only went through clang's syntax check (its one error is in collision_audio_output.hpp, not touched). The game was
  not built or started and no real online game was played.
ONLINE: TRICKS FLOWN OUT OF THE PLAY AREA IN S.K.A.T.E. (2026-12-22, no branch: written in a source copy without git, handed over as a
  patch; user: "i can set tricks out of bounds in games of skate ... on the skate 3 ce i get a "Bailed" message without trick setting",
  "you are fixing it in the CE codebase then now"). research/ONLINE.md "Tricks flown out of the play area".
- The online border is a plain teleport to every round (it posted a bail); the ScoreModule resets when the teleport lands (it reset on
  entering 702 and dropped the air); a floor or a long fall ends the air wiped out and is no bail in S.K.A.T.E. (both originals' scripts
  skip IsAPhysicsTeleport), still one in every other game; aircompleted / sequencecomplete carry UsedSessionMarker.
- Files: tools/deck_viewer main.cpp, score_feed.hpp, online_facts_frame.hpp, online_challenge.hpp, party_play_host.hpp; test
  score_feed_tests.cpp (three teleports out of a flip).
- Checked (scratch build, MSVC 19.44 Release, only the scoring / round code, on the owned db.big + TU3 image): skate3_score_feed_tests
  all passed, and its new block fails with the reset put back on entering 702. Two round hosts over each other's facts, the skater
  driven in main.cpp's tick order, on Skate 2's script (m_4a_01_skate_carroll_koston_ol) and Skate 3's (skate_univ_01, skate_dwtn_01):
  out through the border the trick is set and copied (before: "failed because of wipeout"); a floor or a long fall sets nothing, is no
  bail, the turn runs on to its timer. Spot Battles (ots_univ_01_ol, f_1a_01_ots_pj01_books): the border's line counts, no bail.
  clang++ -fsyntax-only of main.cpp: only the known collision_audio_output.hpp:1356.
- NOT checked: the game itself was not built or run (main.cpp's part of it: the border, the floor and the long fall in a real round),
  Party Play's S.K.A.T.E. respawn, a game against the Skate 2 port.
ONLINE: CHALLENGE PROPOSALS (2026-12-21, no branch: written in a source copy without git, handed over as a patch; user: "create a
  challenge proposal logic for game and server ... over half of players agree ... proposal timer should be 10 seconds ... you MUST
  add a host action ... for Enabling proposals and disabling them"). research/ONLINE.md "Challenge proposals".
- A member proposes a challenge or free skate location from the Online Challenge Map (Propose: the host's second choice, another
  member's only one; Select Random too), the members vote on TU3's proposal bar and sign-up poster (D-pad up, A accept, B
  decline, 10 s; 15 s since 2026-12-23), more than half must accept, the host's Host Actions line allows / disables proposals. The server side is the
  Skate 2 Rust port's (its docs/online/challenge-proposals.md); the wire is client message 28 / server message 33 and
  ChallengeOption 4, no protocol number change, shown only on a server that has it.
- Files: online/ protocol.hpp + protocol.cpp + online_net_tests.cpp; tools/deck_viewer online_play.hpp (the session) and main.cpp
  (the map's Propose, popups, bar / poster feed and input, Host Actions, "Proposal Passed!"); assets hud_skate (HudProposalScreen),
  mission_entry (View::online_signup), crossbar_menu (Host Actions' first line); viewer/examples pause_menu_host.hpp and
  mission_host.hpp; tests crossbar_tests.cpp and mission_entry_tests.cpp.
- Checked: clang++ -fsyntax-only on every changed .cpp and on main.cpp with the build's feature defines (no error in main.cpp or a
  changed header; its one error is collision_audio_output.hpp:1356, a clang-only rule in an untouched header). That parse also
  showed `TIME_MS` is a Windows SDK macro, hence `VOTE_MS`. The Enter Challenge entry's main.cpp lines parse in it too.
- NOT checked: nothing was compiled by MSVC, linked or run; none of the new test blocks has run. Open: the build, ctest, and two-
  and three-game runs against a server with proposals. The HOST differences are listed in the research section.
ONLINE: THE TURN'S BAIL LIMIT ON SKATE 3'S OWN GRAPH (2026-12-21, same source copy; user: "after 4 or 5 seconds we force respawned
  if you bailed during your run, implement that into our skate 3 ce as well"). research/ONLINE.md "The turn's bail limit".
- `online_challenge.hpp Host::bail_limit_seconds` gave the limit (S.K.A.T.E. 5 s, Spot Battle 4 s) to a Skate 2 graph's round only;
  it is the game type's on either graph now, as the Skate 2 port sets it. One condition removed; the wipeout's own rule
  (`wipeout_owner.hpp`, after manage_recovery) is unchanged.
- NOT checked: not built, not run (a kept-going bail in a Skate 3 graph Spot Battle ending at 4 s has not been seen).
ONLINE: ENTER CHALLENGE ROW (2026-12-21, no branch: written in a source copy without git, handed over as a patch; user: "if you find
  that it's missing make the topmost button in the menus on skate 3 ce Enter Challenge", "could use the same icon as the Start
  Challenge button"). research/ONLINE.md "Enter Challenge" (under the host's rows).
- The Rust port's 0.3.7 pause row was missing here: `client_message::enter_challenge()` (26) existed and nothing sent it. Added: the
  session's state (left the challenge / asked to enter / the game's phase / all complete), `Session::enter_challenge_offered` and
  `enter_challenge`, the crossbar row (first in the Multiplayer column, Start Challenge's icon, closes the menu, no question), its
  fact and setter, the main.cpp action, and a `crossbar_tests.cpp` block.
- Checked: clang++ -fsyntax-only (C++20, the repo's include folders) passes on crossbar_menu.cpp, challenge_map.cpp, crossbar_tests.cpp,
  online_play.hpp and pause_menu_host.hpp. main.cpp's two added lines were not compiled.
- NOT checked: nothing was built or run (no build directory in that copy). Open: build, ctest, and a two-game run (leave a Spot
  Battle, Enter Challenge, play from the next turn). Seen while reading, not changed: a host who left the battle still has the
  Start Challenge row, which the server ignores while the battle plays.

EDIT SKATER: A LIST NO LONGER STANDS STILL WHILE AN ITEM LOADS (2026-12-23, branch `claude/hair-scroll-stuck-592a6d` from main d2084db5; user: a
  list stood still on one item for a long time while scrolling). research/CREATE_A_SKATER.md "Item scrolling".
- Cause: a Left / Right row wears each item it passes, and Edit Skater took no key until the new skater was on screen (as TU3). The items' files had
  to wait for a busy disk: in a normal game 11 items in a row took 0.8 to 5.2 s each.
- Fix: the keys go through, the newest pick is built next, a build that has taken 250 ms is given up for a newer one, Finish waits for the last pick.
  Also: going back to the worn item before its neighbour's preview was in left the neighbour on show; a build that fails lets go at once (was 10 s);
  a pack item's cloth links are packed without looking through every full octet (same lanes; not timed in the game).
- Measured (hidden, 30 quick presses on Right, each file made 200 ms slower): before 15 steps, now 30. On the normal disk 30 steps, 30 skaters shown.
- On a disk that slow the skater changes only when the presses stop: the ones passed by are given up. The row moves with every press.
- Checked: build Release; ctest 273 / 273 (-E world_query_candidate) with the new `item_scroll`, which fails with the old key lock put back.
- NOT checked: by hand with a pad; on a really slow disk (made up: `SKATE3_CAS_READ_DELAY_MS`); the item grids (Hats and so on) and Finish right after
  a pick in the running game (Finish: only in `item_scroll`). Nothing is read ahead: on a busy disk an item still shows late.
- State: on GitHub main (2026-12-23).

A PICKED HAIR COLOUR IS SEEN AS PICKED ON EVERY CUT (2026-12-23, same branch; the fix itself is 34afb9ca). research/modding/CUSTOM_COSMETICS.md
  "Recolouring and hex colours".
- Cause: since 41535ed0 the Hair slot stored every pick squared, which is right only for the game's own hair program. A Marquee cut (tinted whole) and
  a hair with its own PBR maps take the colour as it is, so there a pick came out much too dark.
- Fix: `cac::takes_program_tint(part)` asks the worn part; the sliders, the code row and a typed code use it (`CreateSkaterScreen::program_tint`).
- Checked: ctest `custom_cosmetics` (new: the game's own hair, a Marquee cut, a hair with PBR maps); in Edit Skater, hidden: `#B8703A` typed for a
  Marquee cut was a dark red before and is a copper now.
- NOT checked: a hair with PBR maps in the running game (only the test); the sliders by hand. A colour picked for such a hair between the two commits
  keeps its dark tint: pick it again.
- State: as above.

DRIFTY'S GITHUB MAIN e94184e0 MERGED (2026-12-23, branch `drifty-merge-dec23b` from CE main ab2c18e0, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user: "then push")
- Drifty's 26 commits since b64334c6: HDR output, foliage seasons that differ, Street Lamps Auto off by day, picked colours seen as picked, street
  objects solid on foot only while they are there, sound while tabbed out (entries below).
- Four files clashed; both sides only added lines and both are kept: HANDOFF.md, vk_renderer.hpp (`Options`: `vulkan`, then `hdr`), debug_viewer.cpp
  (passes both in that order), playtest_config.hpp. Everything else is Drifty's change to the line.
- Where the two sides meet without a clash: the HDR pass calls `VulkanCompat`'s functions as every pass does, so the Vulkan 1.2 mode has it too; the
  HUD's HDR brightness (`ui_push.pad[0]`, ui.frag) and the tilt of Skate 2's HUD (`in_w`, ui.vert) use different fields.
- Fixed with it: three launcher tests did not expect the HDR rows that had joined their sample file (they fail on e94184e0 alone too).
- Checked: build without warnings, ctest 273 / 273 (-E world_query_candidate), 25 recording tests on skate 3 cpp's research/private, launcher pytest 305
  passed + test_the_builder_fits_the_window_at_full_size, which fails offscreen on main too. The joined renderer on a software Vulkan driver, validation
  on, Skate 2's HUD in eight pictures, as 1.3 and as a 1.2 card without dynamic rendering, HDR off and asked for: 0 messages, 0 pixels different from the
  pictures made before the merge.
- NOT checked: the whole game (the user was playing, so no hidden run); HDR on an HDR screen in the 1.2 mode; other graphics cards.

NO MOTORIZED DIFFICULTY (2026-12-23, branch `no-motorized` from CE main 0e7c24f8, worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user:
  "remove the moterized difficulty completly from the game if the game reads the dif value for it set it just to easy")
- Retail numbers its difficulties 0 Easy, 1 Normal, 2 Hardcore, 3 Motorized, 4 Test. Nothing in the port could pick 3 (Play Mode, Party Play and
  --physics-mode stop at 2, online sends no difficulty, and the game starts on Easy whatever the save says), but its name, its description and its
  physics were still loaded. Now every list by that number has Easy in place 3: the menu's texts, the pop heights (`read_deck_profile`), air,
  grinds, surfaces, bails and `physics_mode_key`. The lists keep their five places, so 0, 1, 2 and 4 mean what they meant.
- A saved 3 reads as Easy: `save_hooks::read_startup_profile`, and the startup viewer, which refused a save with it.
- The word stays only where retail's own data is meant: the profile cache's raw copy of the five records (its reader puts Easy in place 3), the
  tests on recordings of retail, research/.
- Checked: build without warnings, ctest 272 / 272 (-E world_query_candidate), and 25 of the recording tests ctest skips in a CE worktree, run on
  skate 3 cpp's research/private: all pass, so Easy, Normal and Hardcore did not move. The air, surfaces and bail tests expect Easy in place 3.
  NOT run: grind_vs_rust (no University.skate here; the recording's grind numbers for Motorized equal Easy's), the startup viewer on a save with a 3
  and the game itself (the user was playing).
SKATE 1 / 2 / 3 PHYSICS: MEASURED ON b5eac86a (2026-12-25, branch `s12-refs`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-s12-refs`, session s12-refs; user: "add skate 1 and 2 phyics make no mistakes", "just look at the source code
  from wispp skate 2 and tukkas skate 1 ez bro")
- `tools/physics_refs/`: `stock_gate.py` = has stock Skate 3 moved, `measure.py` = the same pad inputs in CE and in Wispp's Skate 2 port,
  `worked_out.py` = the games' own formulas with the values in the player's own files. Results: `research/PHYSICS_THREE_GAMES_MEASURED.md`, section 4.
- No emulator and no recomp build, by the user's choice: no number comes from a real Skate 1 or Skate 2 running. The doc says how strong each is.
- The port does not repeat itself (CE does, to the bit): hold a value against the port's lowest and highest of several runs, never against one run.
- Skate 2 set: matches the port in ollies, flips, held push, roll-out, manual, powerslide, landings, grind loss, falls, the carve (at truck tightness 0.3) and which jump locks on the kerb. Single pushes differ from the port by a fault of the port (its clips do not stop at their end;
  with that one rule in a copy it pushes like the set). Only close: ollie turn (+0.6 %), quarter pipe. A run that begins in the air ends 2 ticks before the port's from any height: its start, not the fall.
- Row 49 puts skater and board right on a wall (board 10 degrees off before, 1 to 2 now), but not the height: rolled still 2 to 6 cm above the port. OPEN.
- Skate 1 set: turn in an ollie, roll-out, push limit and manual angle match its own formulas; the rest has nothing to be held against.
- The landing offset CE leaves out: up to 29 cm on the animated board, yet 19 flat landings stay within 1.1 mm and 0.8 degrees of the port.
- Without a saved record the skater is goofy and A pushes mongo. `measure.py` runs `feet-regular-A`, `feet-goofy-X` (ordinary), `feet-regular-X`, `feet-goofy-A` (mongo) set the stance themselves. The ordinary push
  is weaker (2.18, not 3.17 m/s) in the port and in stock too. Regular and goofy differ because all three games swap their two push tables for a regular skater: theirs, so it stays.
- Getting off while rolling: fall reason 29 beside a wall and on a bank is in the port too, and as often: 7 of the 32 rides both have, in the port and in the set (exe `eb587a78`, 2026-12-27); so is the board's
  loss of speed in that tick. Reason 27 (2 of the set's 18 wall rides) is no fault either: same formula, same hip turn (53.9 degrees), and the port falls by it too
  from a start 6 cm further along (it reads 122, allowed are 120; 1 of the port's 10 rides, 3 of the set's 10). Which ride falls hangs on the tick he meets the wall.
- The landing fix 3bc35de4 runs, but leaves the quarter pipe as it was: eight rides from four starts and five landings in the curve the same bit for bit, a landing on a 26 degree bank 2 mm higher.
  On that bank the impact takes 1.88 m/s against the port's 1.84 (one pair); how far he rides on scatters too much in both. The first mongo push there is 3.05 against 3.17 m/s: the known dropped rest of the clip.
- A standing skater who turns on the spot: a back wheel on the joint of two road triangles, in stock and the port as well. The Skate 1 set's slow 0.26 degrees a second is Skate 1's own.
- The Skate 2 set on `d5127991` ends in a straight fall with its own camera; fixed by 92877a01 (merged).
- Next, if wanted: the first goofy X push a few ticks later (2.045 against 2.09 to 2.12 in the port); the Skate 1 carve at 0.3; wipeouts, footplants, reverts, wall rides, stairs and fakie next to the port.
- Merged into `skate1-2-physics`, not in CE main, not pushed.

MUSIC PLAYS ON WHEN YOU PUSH TOO EARLY AFTER GOING BACK (2026-12-23, branch `pp-music-pause` from CE main a3fc87cd, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`; user: "can you add a minor cooldown on pausing your music after restarting cause its so easy to press
  teleport back and then press a too early and pause your music")
- LB + A is the Media Controls mod's play / pause, and it took every A while LB was down. Now, after LB + D-pad Up (Better Party Play's round again,
  Go To Marker), every A is the skater's until LB is let go: they push, the music plays on. No timer: a reset holds the skater for about a second,
  longer than a short cooldown, and LB + A works again as soon as LB is pressed anew.
- The same accident from the other side: an A held to push when LB goes down stays the skater's (before, LB + D-pad Up while pushing paused at
  once). 0.15 s of slack, so LB and A pressed together still pause when A lands first.
- `modding::MusicButton` (windows_media.hpp), asked once a frame by main.cpp's pad read; checks in tests/rendering/mods_check.cpp; the rule is in
  research/modding/MEDIA_CONTROLS.md.
- Checked: build without warnings, ctest 272 / 272 (-E world_query_candidate). NOT checked yet: in the game (the user was playing).
- Merged into CE main 2026-12-23 (user: "Merge it now"), not pushed.

TOURNAMENTS (2026-12-23, branch `tournament` from CE main b64334c6, worktree `.CLAUDE WORKSPACES\skate3-ce-tournament`; server: branch `tournament`
  from Wispp's origin/main dbc36a2, worktree `.CLAUDE WORKSPACES\skate2-tournament`; online session; user: "a tournement mode it should allow a pre
  lobby where host can either click a button and it will generate brackets or can do it manually with a ui onscreen where they drag the UI, host can
  also mark comentators")
- A host turns its game into a tournament (Host Actions, Start a Tournament): up to 32 players and the commentators, double elimination, one against
  one, one match at a time, best of 1 to 7, the game and place per round or per match. Shuffle draws the bracket, or names are dragged (mouse or pad).
  Who waits skates or watches. A commentator plays no match: LB / RB change the player, Y flies free, X goes back to the player.
- Starting one needs `Tournaments.sce` (user: "add it as a sce tho that shows it cause most people don't need this"): a plugin pack whose mod only
  shows Host Actions' row (plugins/tournaments); the code is the game's, and whoever joins needs no pack.
- The server runs it and needs the new build (0xB0 / 0xB1, connect feature bit 1); on an older one nothing changes and nothing is offered.
- Games: 1-Up and the Spot Battles. Best Trick and Jam are not online games of this port.
- A 1-Up plays all of its rounds or one ("1-Up Rounds" in a bracket round's or a match's settings; user: "On 1ups all all rounds and specific
  rounds"): the lobby's Round Lock, carried by the setting's `round_lock` byte. Server and game must both be from here on: the byte is new.
- How it works, the screens, the test aids: research/ONLINE.md "Tournaments"; the messages: the server's docs/online/tournaments.md.
- Shared code it touches: `DebugViewer::set_player_hidden` hides the player's body as well now (before, whoever hid the player had to clear his pose,
  and without a posed player nobody's body is drawn); the debug camera's flight is helpers (`manual_cam_*`) both cameras use.
- Checked (local server, hidden runs): 37 in one game with 36 bot players (the bracket, the Player List's 36 names, Host Actions' Start a Tournament);
  13 with a commentator (LB / RB, the free camera, back to the player, the others drawn, a late joiner's match); two real games: a 1-Up tournament
  to its champion, and a Spot Battle whose winner went on to the next match; the older servers (0.3.8.2) still take this game and its items, and
  offer no tournament. A 1-Up locked to round 2, then a final on all rounds. Host Actions with and without the pack. ctest 272 / 272 with main
  be2d281d merged in, the server's 18 new tests.
- NOT checked: real players over the internet; dragging with a real mouse or pad (the screen's own test does it); Leave Challenge in a match; a
  player who drops out and comes back in a real game (the server's tests do it). 37 in one game made the test server send 1.8 MB/s.
- State: merged into CE main on 2026-12-23 on the user's word ("Merge it add it as a sce"), not pushed. The server's side is a pull request to
  Wispp (skate6743/skate2-rust-port, branch `tournament` of the l-S4M-l fork); until his server has it, nothing is shown.
OLD PROCESSORS: 7 FPS IN PLAY ON AN I7-3770K (2026-12-23, branch `old-cpu-fma` from `merge-three-dec23` 9ca6fed3, worktree
  `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user, with a player's log: "bug low fps on decent ish hardware like 7fps")
- The log (playtest 563566, i7-3770K, RTX 3060): menus at 60 fps, play at 2.5 to 8. The slow frames ran the most physics ticks a frame may (8) and took
  up to 399 ms, about 48 ms a tick; a tick has 16.7. The graphics card, the shaders and the mods had no part in it.
- Cause: that processor has no FMA3 instruction (Intel Core before the 4th generation of 2013, Pentium and Celeron for years after, AMD before
  Piledriver). The solver's four-lane route asked for it and fell back to one lane at a time, each through the C library's `fmaf`, which is software there.
- Fix: `fast::fmadd` (src/vmx_reference_fast.hpp) takes the instruction where there is one, else `once_rounded` (the same bits in SSE2); the four-lane route
  needs SSE4.1 only. In the playtest exe the C library's `fmaf` is replaced too (end of src/vmx_reference_fast.cpp), for the hundreds of other std::fma.
- `SKATE3_TEST_NO_FMA3=1` makes this PC act as such a processor (the C library's functions too). A tick at University that way: 12.5 ms before, 1.9 now
  in the playtest exe; with the instruction 1.1 to 1.2, unchanged (research/PERFORMANCE.md 25).
- Checked: ctest 270 of 270; again with SKATE3_TEST_NO_FMA3=1 (the two solver tests skip their identity checks then: the shared C library's software
  `fmaf` differs from the instruction in NaN bits and in the sign of a zero after an underflow). Both pop research demos (28864 and 23165 ticks) verify
  bit for bit that way, so such a PC skates and verifies the same physics.
- NOT checked: a real processor without FMA3. The player's worst frames work out to about 7 ms a tick now.
- State: joined with CE main 567c2701 and merged into CE main 2026-12-23 (user: "Yes, and cpp too"), not pushed. skate 3 cpp has the same fix (branch `old-cpu-fma` there).

VULKAN 1.2 MODE FOR OLDER GRAPHICS CARDS (2026-12-23, branch `vulkan-1-2` from CE main 89b2923a, worktree
  `.CLAUDE WORKSPACES\skate3-ce-vulkan-1-2`, side session of the CE main session; user: "have it as a render option default vk 1.3 but
  have it so yk older pcs can play it")
- For cards whose last driver stops at Vulkan 1.2: GeForce GTX 600 / 700 (Kepler), Radeon HD 7000 to R9 300 and Fury. Switch: `vulkan` =
  auto / vulkan_1_3 / vulkan_1_2 in config.ini, launcher Settings > Game "Vulkan version", `--vulkan WORD`. auto = 1.3 where the card has it (a 1.3
  card always goes first), else 1.2; "1.3" on a card without it also gets 1.2. README's minimum card is now Vulkan 1.2.
- How: render/vulkan_mode.hpp picks card and parts (tested without a card). src/vulkan_compat.hpp is the renderer's base class, its functions
  have Vulkan 1.3's names: on 1.3 the driver's own, on 1.2 the extension's, or what 1.2 always has: render passes + framebuffers, 1.0
  barriers / submits, states left in the pipelines. All come from vkGetDeviceProcAddr: the exe imports no 1.3 function any more, so it
  starts on an old vulkan-1.dll. The log's `VULKAN` lines say which way runs. Pipeline libraries stay off on 1.2.
- Shaders: NOT a second set. The 1.3 files are byte for byte as before (53 compared); src/spirv_vulkan12.hpp rewrites them as they are loaded
  (SPIR-V 1.6 to 1.5; `discard` stays demote with the extension, else ends the pixel). Saves ~11 MB and a second Weather pack.
- Checked, RTX 4070 Ti SUPER, fixed camera at the spawn, against an exe of 89b2923a's code: default mode 0 to 3 px (1 level) on University, San
  Vanelona (Skate 2) and Skate 1's, pause menu, profile page, Edit Skater, the user's settings, 4x MSAA. Imitated GT 730 (1.2.175) and R9 390
  (1.2.170) (VK_LAYER_KHRONOS_profiles, from gpuinfo.org reports; R9 390 on University only): the same 0 to 4 px. Each extension hidden alone
  and all at once (`SKATE3_VULKAN_WITHOUT="VK_KHR_dynamic_rendering ..."`): 0 px, but without extended dynamic state 0.03 to 0.6 % (leaf edges
  and coplanar walls: the game's older leaf path). Validation with sync validation: only the PRESENT_AFTER_WRITE the old exe has too.
- Speed (University spawn, 1440p, the user's settings, by turns, the PC not quite idle): default mode 478 to 537 fps in 8 runs (median 517, GPU
  0.76 ms) against the old exe's 456 to 527 (508, 0.77 ms). 1.2, two runs each: 504 and 530 with extensions, 504 and 513 as a GT 730; with no
  extension at all 214 and 231.
- Tests: ctest 268 / 268 (without world_query_candidate); new `vulkan12` (the picker, the flags, every shader through the rewrite + spirv-val
  vulkan1.2). Launcher 304 passed, 1 failed (test_the_builder_fits_the_window_at_full_size, offscreen: fails on CE main too).
- NOT explained: (1) one early run on 1.2 lost the device (VK_ERROR_DEVICE_LOST at the map's second frame, nvlddmkm 153; another session's game was
  running, and this PC logged 12 such faults in the 6 days before); none in over 150 runs since. (2) 2 of 130 stills as a GT 730 differed from
  the rest; they were overwritten before anyone looked, the next 100 were all 0 px, also with a changed exe and with the processor busy.
- NOT checked: any real old card (needs a tester: does it start, look right, how fast, how long the first shader compile takes), AMD at all, online,
  Skate It, HDR / exclusive full screen on 1.2. Intel (UHD 770): one still on 1.2, 0 px to the old exe, stand-in shaders only.
- Open: a card without extended dynamic state draws at under half speed (no culling in the rasterizer, no depth pre-pass; `shortcut:` in
  draw_scene). An auto PC with a 1.2 card plus a newer 1.3 processor chip still picks the chip: choose Vulkan 1.2 in the launcher.
- Found, not from this branch: with pipeline libraries off (every AMD / Intel card on 1.3 too) Skate 2's lit signs are dark until the map's
  whole shader set has compiled (compile_map_pipelines: a variant makes no glow cards of its own there).
- Joined with CE main b64334c6, then a87e6f30 (Drifty's graphics card compatibility, the RTX 50 fix, Skate 2's HUD tilt): his card list, log and SKATE3_GPU stay; `card_lacks()` lets
  in every card with 1.2; vulkan_card_score puts a card with 1.3 first, but not a mere program (Dozen, a processor driver) before a real card with
  1.2; `vulkan_available()` asks vulkan-1.dll for vkCreateRenderPass2 (1.2) instead of vkQueueSubmit2. gpu_cards.tsv has a GT 730 and an R9 390
  (reports 18932, 28229) and gpu_card_limits holds the game against them: everything it asks for is there.
- Checked again on the joined code, against an exe of the hardening checkout (main + the three small merges after it): default mode 0 to 6 px on
  the three maps (2 levels at most), menus 0, Edit Skater 5 px; as a GT 730 0 to 7 px, Edit Skater only the "Compiling shaders" bar; every fallback alone and all at once
  as before, no new validation message; the too-old-card message. Speed: main 526 / 536 fps, joined 527 / 537, as a GT 730 527 / 537. ctest 271 / 271.
- State: merged into CE main on 2026-12-23 on the user's word ("Merge it"), not pushed.
JITTERY SOUND WHILE TABBED OUT: FIXED (2026-12-23, branch claude/tabbed-out-audio-e1fa6b, worktree eloquent-swanson-f50490, side session of Core: S3CE;
  user: "when tabbed out of our game the audio can get jittery sounding start a new chat to fix that"). research/SOUND_PROGRESS.md "2026-12-23".
- Cause: 43 ms of sound were queued on the device, and for minutes at a time Windows takes sound in bites of 60 ms from a stream that short: 17 ms of
  silence in every 60. A plain silent stream without the game shows it too. A busy program in front could also keep the sound thread from running.
- Fix: 85 ms queued while another program's window is in front, 43 ms as before in front (no added delay there), switched while it plays without a
  gap; the engine's, music's and Replay Editor's output threads run at time-critical priority. The 30 frames a second cap is untouched.
- Also: on Windows 10 the opt-out of efficiency mode failed as a whole (it has no timer part): it asks again without that part. Not tested on Windows 10.
- Checked on the real device with the sound at 0 (University: push, ollie, grind, music, ambience; two rounds), times the sound ran dry, before -> after:
  visible behind another program 1 / 2 -> 0 / 0, covered 33 / 25 -> 0 / 0, minimised 10 / 28 -> 0 / 0; processor full 115 / 188 -> 0 / 0.
  Merged with the foliage seasons (14f98828): full build 0 warnings, ctest -E world_query_candidate 271 / 271. The window states were measured before that merge, which touches no sound code.
- NOT checked: by ear; with the game in front (no run took the focus: by the code it keeps the 43 ms, and `audio_out_tests` holds it to that); why
  and when Windows changes to 60 ms bites, so whether it can happen in front too (`last_run.log`: "AUDIO_ENGINE output: ... ran dry K times"
  tells); the Replay Editor's own sound tabbed out (same change, by reading).
- State: on main, pushed 2026-12-23 (user: "push hdr and sound fix and trees now"), with the preset file renamed to driiftys-look.txt.
FOLIAGE SEASONS THAT DIFFER, AND SNOW ON THE WINTER TREES (2026-12-23, branch claude/foliage-seasons-9bb90d, side session of Core: S3CE; user:
  "can u make the trees actually change with the foliage season stuff summer and spring do the same thing and i want the snow on winter
  trees"). research/modding/FOLIAGE_SEASON.md.
- Cause: the tint found leaves by the lit pixel's green over red, which missed most of Downtown's and Industrial's main tree, and mixed in at
  0.66; it only looked at two tree effects, so University's hill pines and every plant of Skate 1 never changed.
- Now: a plant is known by its texture's name (`render::plant_kind`: leafy, evergreen, wood; flag bits 16..17 of a world material, so read a look
  slot through `visual_material_flags::look_slot`), a leaf by its own texel. Spring light yellow-green, Summer deep green, Autumn gold / orange
  / red by place with pines, palms and most hedges green, Winter withered leaves and dark pines with snow on the upper side of leaves and
  branches and patches on one side of the trunks. Skate It's trees too. Original and Cherry Blossom are the code they were.
- The season code is in the shader only while one of the four is on (map.frag OFF_SEASON, bit 27 of the frame mask). `SKATE3_SHADER_SALT` had that
  bit and moved (research/SHADER_LEAN.md).
- Tried and left out: bare winter trees (the leaf cards have no branches painted behind the leaves).
- Checked: build/game Release, all targets, no warnings; ctest -E world_query_candidate 270 / 270 (new: `test_foliage_season_plants` in
  rendering_scene, every season by name in mods_builtin). Hidden runs, pictures of every season before and after: University's plaza,
  Downtown (three spots, one at night), the plaza at night and at sunset, two spots in Skate 1, a forest in Skate 2 (its painted mountains had
  turned white: rock is no plant now). GPU, Downtown's trees, 1440p, Original, main and this running at the same moment: 3.02 / 3.50 ms (best
  window / median) against 3.00 / 3.66, this one still on a shader set with the season code in; the set without it has less code. Runs one
  after the other said nothing (main alone 1.6 .. 4.3 ms: other work on the card).
- NOT checked: by hand and in motion (the snow hangs on the texture, so it should not swim); what a season itself costs on the GPU; Winter with the
  Weather mod's snow falling; Skate It in a picture; that Original and Cherry Blossom are the same to the pixel (by reading they are);
  --validation; mirrors and water, the Replay Editor (the same shader); DLC maps and parks. Baked Cube Maps' pictures keep the original trees.
- State: on main, pushed 2026-12-23.
STREET LAMPS AUTO: OFF BY DAY (2026-12-23, branch claude/lights-auto-6cad09, side session of Core: S3CE; user: "the toggle auto for the
  lights dont work they just stay on"). research/modding/STREET_LAMPS.md, last section.
- Cause 1: Auto's rule was a switch at one Sky Brightness step: off at -1, fully lit at -2, whatever the sky picture. Sunny Day at -2 (blue sky,
  sun, shadows) had the University's 64 nearest lamps lit, and London's painted lanterns.
- Cause 2: the shipped Moonlit Night and Red Night looks set Street Lamps to On, and a sky picked after them kept it. The user's own settings
  were Moonlit Night's, one step darker.
- Fix: off down to -2, coming on at -3 (dusk, 0.68), fully lit from -4 down. One rule (`render/host_sky.hpp` host_lamp_dusk /
  host_lamp_strength) where there were five copies; the shaders get the strength in host_lamp_params.y. The two looks are on Auto.
- Not the cause: the Lamp Editor and Glow Painter put the saved mode back on closing (tested), a map change starts them off.
- A night sky still lights the lamps on Auto, as it should: with Moonlit Night showing, Auto and On look the same.
- Checked: build/game Release, all targets, no warnings in anything touched; ctest -E world_query_candidate 270 / 270 (new cases in
  host_graphics_sky_files: the rule; mods_builtin: every shipped look, leaving Glow Painter). Hidden runs with --validation, 0 messages:
  University and London (Skate It, Glow Painter lanterns) before and after, day, dusk and night, On by day, Off at night, On -> Auto from the
  menu and from the Advanced Editor's Lamps row, both at once. The night looks look the same as before.
- NOT checked: by hand; the skater's lamp shadows and the lamp shafts at dusk (-3) in motion. `host_night()` (neon, water, fog at dusk) keeps
  its old numbers, so at -2 those still draw as at night.
- State: merged into main and pushed 2026-12-23.
INVISIBLE BUT SOLID STREET OBJECTS: FIXED (2026-12-23, branch claude/nifty-sammet-e8089f, side session of Core: S3CE; user: "alltough some
  dmos spawn in the game but invisible with collition and its rlly annoying", which maps: "Skate 3 maps"). research/WORLD_DMOS.md section 6.
- Cause: the copy of the world used on foot and by the respawn held every street object of the map as solid, spawned or not: online on a Skate 3
  map (they are taken away; 24 of 24 around the arrival stayed), and offline in the busiest parts of Downtown, where more than the 49 objects
  retail keeps live are near (up to 45 at once). On the board it was right.
- What that did on foot: you stood on, stepped onto and landed on things that are not there (a missing quarter pipe deck carried the skater like the
  real one), and walked squeezed beside them. It was NOT a wall for a walk into a thin object: a missing bench, rack, barrier or vending machine let him
  through before too, as an object's body does the blocking. So if the user still walks into something invisible, it is another bug: ask which.
- Fix: a street object is solid on foot only while it is spawned (`BoardWorld::StreetObject`, `show_street_objects`), switched in the census turn.
- Retail's full pool ported with it (826B9D58, 82C4A130): with 49 live, a new object takes the place of the one with the lowest priority, from
  the game's own data (benches, rails, ramps first, rubbish bags last, less with distance). Before, the first 49 kept their places until
  100 m away. So at Downtown's plaza the benches around are there now and some small rubbish close by is not. PROVISIONAL: without
  retail's camera part (an object in front of the camera counts more), as a demo does not keep the camera for every tick.
- Also: travelling to another Skate 3 map while online now takes that map's street objects away too (one flag served every map).
- New dev switch: `SKATE3_DMO_SOLID_CHECK=N` lists, every N frames, objects within 75 m that are solid and not drawn, or drawn and not solid.
- Checked: build/game Release, all targets, clean; ctest -E world_query_candidate 269 / 269 (new cases in `world_dmos_census` and
  `board_world_split_query_runs`). Hidden runs on foot, before and after: Downtown 45 -> 0 and 20 -> 0, two more Downtown places, four in
  University, two in Industrial and AGPark 0 -> 0; pictures of a Downtown bench that was solid and not drawn, now drawn. Two teleports in
  Downtown and a travel from University: 0. Skate It X Games: 0. A real online game on a local
  server (throwaway key): 24 -> 0. Walk, run, sprint, jump and grab at objects that are there: old build
  against new, 20 runs (trash can, bench, bike rack, barrier), identical in every position and state.
- Ruled out: opacity stuck at 0 (0 hits in every run), missing textures (the five objects the log names are drawn), the switch to a map's own shaders (the Downtown bench and a University bin are drawn after it), live look swaps (they never renumber the
  objects' materials, by reading), challenge props (drawn and
  solid from the same list; on foot they stay solid for up to a second after they go, until the next copy), Skate It (none of the 14
  levels keeps the collision of an object it does not draw).
- NOT checked: by hand; the official server; a second player; a demo recorded in a busy part of Downtown on an older build (other objects are live there now,
  so it can drift). `respawn-timer-bugs` has the census that stands still after a respawn: until it is merged, objects around the
  new place are missing there (on foot too now, instead of invisible and solid).
- Frame time, Downtown's plaza on foot, uncapped, two rounds in turn: 4.29 / 4.80 ms before, 4.45 / 5.43 after. The census itself went from 0.01 to
  0.11-0.13 ms a frame on average, 3.5-3.8 ms in a frame that swaps objects (32 in 900 frames, 1 before); one 24.8 ms prop upload in one
  round. Only where more than 49 objects are near; elsewhere the census changes as often as before. The new check costs nothing when off.
- Open, as before: an object knocked away stays solid on foot at its old place until it is at rest.
- Merged with origin/main b64334c6 (4ab19573; only HANDOFF.md clashed) and checked again on the merged code: build/game Release, all targets, clean;
  ctest -E world_query_candidate 270 / 270; main's rule against this one: University online on a local server 24 -> 0, Downtown's plaza 45 -> 0; at
  objects that are there (bench, bike rack, barrier; walk, run, jump, grab) 12 of 12 runs identical. One grab differed at first: the PC was
  full and the old build's first world copy landed at frame 185 instead of 0..15; three repeats of each build were identical.
- Together with HDR (next entry), built and checked by the hub chat (Core: S3CE) on b64334c6: build/game Release, all targets, no warnings; ctest -E world_query_candidate
  271 / 271; Downtown's plaza on foot: 0 solid and not drawn in 45 of 45 readings; University with HDR off and on, Downtown with HDR auto: --validation 0 messages, pictures right.
- State: on main, pushed 2026-12-23 15:23 with HDR.
HDR OUTPUT, AND WHY NVIDIA CLIPS LOOK WRONG (2026-12-23, branch claude/unruffled-wescoff-e63c19, side session of Core: S3CE; user: "i want you to
  work on full hdr support because when playing on rpcs3 all my clips would look terrible and overexposed when clipping with nvidia", "make sure
  it auto toggles on or off if user has hdr on and also calibrates itself to the users calibration already"). research/HDR_OUTPUT.md.
- Game Settings > Video Settings > HDR (the last row, opens its page; user: "put it in video settings"), the launcher, config.ini `hdr` (auto by default / on / off), `hdr_white`, `hdr_peak`, `hdr_hud`; `--hdr`. Auto follows Windows' HDR
  on the window's screen, while playing too. White is Windows' SDR brightness, the peak the player's own Windows HDR Calibration.
- Up to white the picture is Skate 3's as before; above it shows what the last colour step (x 1.41) used to cut off. The scene and its pipelines are
  untouched (one line of noise in map.frag, off in SDR): no new world shader variants. The passes after it have a second, 16-bit set (vk_renderer.cpp
  `HdrPost`, `swap_hdr`), then hdr_output.frag. S4M's slim pipelines can merge over it: marks `==== hdr ====`.
- Render Video, screenshots, thumbnails and photos are the SDR picture whatever the screen shows.
- Clips, proven on the user's own (08:56): with Windows' HDR on, NVIDIA's desktop recording is an HDR file, an SDR game in it at 400 nits where players take 203
  as white (overexposed), its range tag wrong besides. HDR off in the game does not help; Windows' HDR off (Win+Alt+B) should (inferred from the older
  clips: SDR, not overexposed), and the game follows. The NVIDIA App has no SDR / HDR choice.
- Checked (RTX 3070, driver 621.40, hidden runs): HDR off against the exe before, tick-paced stills, 0 of 921,600 pixels different: University, DownTown,
  StartPark (parks' post effects), University with Golden Hour. A screenshot taken with HDR on: 0 different from HDR off (with Live Reflections: 1 to 2 of 255 in the glass). The 10-bit image the screen
  gets (`SKATE3_HDR_DUMP`) against the SDR picture, below white: mean 0.3 .. 0.6 of 255, 99.9 % under 2.7 (University, Golden Hour, a park, San
  Vanelona); where SDR is pure white, up to 778 nits. HDR switched on and off four times in play, the HDR page, the Replay Editor, 70 % resolution
  scale: right. --validation in every HDR run: 0 messages. GPU time, University 1440p, two rounds in turn beside other chats' games: before 3.03 / 2.94 ms, HDR
  off 2.76 / 3.02, HDR on 3.12 / 3.15. build/game Release, all targets, no warnings; ctest -E world_query_candidate 269 / 269 (new: `hdr_output`).
- Checked on the user's screen (DXGI Desktop Duplication): an SDR and an HDR window side by side give the same light up to white (400), then the HDR one goes on past 1100.
- Merged with main b64334c6 (S4M's slim shaders, faster compiles, the RTX 50 fix; 2026-12-23): one code conflict, bloom_pass (his smaller area and the HDR pipeline, both kept).
  map.frag is main's and the HDR noise's two lines; the character generator is as 65c6224c left it; HDR on asks for the same shader sets as HDR off. Checked on the merged build
  (RTX 3070): all targets clean, no warnings, ctest -E world_query_candidate 271 / 271; HDR off against a build of plain main: University, StartPark and Golden Hour 0 pixels
  different, DownTown only the HUD ring's fade (main differs from itself there as much); HDR on right at Golden Hour and in the park, --validation 0 messages; no
  speed difference with HDR off (research/HDR_OUTPUT.md 6). NOT checked: an RTX 50 card.
- NOT checked: how it looks to the eye (the user judges); Windows' HDR switched or the window moved to the other screen while playing (the same
  code as the setting's switch); Skate 1's and Skate It's worlds, movies, the Advanced Editor's Replay FX, a fisheye, Hall of Meat's bones and Render
  Video in HDR (the last is SDR by construction); an AMD or Intel card; the launcher's window (no PyQt5 here: only its file reader was tested); an NVIDIA clip.
- Open: a clip of the game itself (full screen, HDR off in the game) with Windows' HDR on; Auto HDR for rpcs3.exe tried off.
- The user on the menu screenshot ("that pic looks far too bright"): plain Skate 3 at noon with the mods off, as bright in the build before any HDR work (42.7 % average light in
  both). Then: "oh then dont worry as long as the hdr works as intended idc". Nothing changed for it.
- State: on main as one commit, pushed 2026-12-23 15:23 with the invisible street objects fix (user: "nvm i want you to push both at 3.23"). Combined checks: the entry above.
PICKED COLOURS ARE SEEN AS PICKED: DARK CUSTOM HAIR NO LONGER TURNS BEIGE (2026-12-23, branch dark-custom-colours, worktree
  skate3-ce-dark-colours; user: "Do this task here: Fix dark custom hair colours turning beige"). research/modding/CUSTOM_COSMETICS.md
  "Recolouring and hex colours".
- Cause: a picked #RRGGBB was used as the shader's tint, and the character programs end on a square root: every picked hair, skin and masked
  clothing colour was seen lighter than its code, and near black landed on the grey hair preset with its bright highlight.
- Fix: only the picker translates (sliders, code row, typed code); the record keeps the tint, so saved skaters, setups, saves and online peers
  look exactly as before. Items tinted whole (pack items, shoes, decks) were right and are unchanged.
- The highlight of a dark hex colour keeps the picked hue (`colour_tones`): it took the nearest preset's ratio per channel, which made near
  black olive and dark brown orange. Only saved custom colours whose old code was under #333333 change by this, to the truer highlight.
- Checked: ctest custom_cosmetics (new: near black dark in both tones, a preset's own tint keeps its two tones); in Edit Skater, hidden.
- Not checked: the skin and clothing sliders by eye in the game (same code path as the hair).
- State: on main, pushed 2026-12-23 after HDR and the street objects fix. On top of those two: build/game Release, all targets, no warnings; ctest -E
  world_query_candidate 271 / 271. In the game on the hair, man and woman: near black, dark brown, blonde, red beside the game's black and brown.
DRIFTY'S GITHUB MAIN f91263c9 MERGED (2026-12-23, branch `drifty-merge-dec23` from CE main 340e7dc2, worktree
  `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user: "merge driftys commits then push main")
- Drifty's 30 commits since aa9de6c3: graphics card compatibility (AMD, Intel, a full card, a lost card), Shader Safe Mode, other players' trucks,
  boards and pros, the Graphics Overhaul's rays in the Replay Editor and parks, launcher rows (entries below).
- Built twice, once on each side, and joined:
  - Other players' trucks. A player whose game sends the lean is drawn with it; one whose game sends level trucks (every build up to v.0.5.1) with
    Drifty's lean from the wheels. Settled per player (`OnlineBoard::trucks_sent`); research/ONLINE.md "Both, merged".
  - The stamp's ink read: `rtx50-character-reads`' gradients, Drifty's own pair (`stamp_dx`, `stamp_dy`) is gone.
- What the merge needed beside the conflicts (vk_renderer.cpp):
  - `start_likely_set` (`fast-compile`) starts nothing where `map_sets_allowed` says no (a card lost right after a switch): that set could never draw.
  - `start_map_set` and the perf sweep take Drifty's step count and thread share (`CompileSteps`, `map_variant_workers(sets)`). `MapPending`: `steps`,
    then `slim_programs`.
  - Kept layouts are Drifty's whole base set (`RetainedMapPipelines::base`), which holds `char_depth` too.
- ONLINE_DRAW lines: `trucks` is the lean drawn (degrees), `tilts` the one worked out from the wheels (radians).
- research/SHADER_LEAN.md: Drifty's section 35 is 37 now (35 and 36 were taken), with the cause of the RTX 50 crash at its top.
- The loading screen's "Compiling shaders" (Drifty's) follows Mods > Other > Shader Compile Notice too.
- Checked (hidden runs, RTX 4070 Ti SUPER): build clean, ctest 270 / 270 (-E world_query_candidate), launcher tests 305 / 305; the picture at the start
  of University, Mega Park, San Vanelona (Skate 1) and DownTown is the same as on 340e7dc2 (0 pixels differ); `--validation` at University 0 messages.
  A lost card right after the switch (SKATE3_TEST_DEVICE_LOST=1): the note is written and the next start stays on the base set and starts no other.
  Two games on the local 0.3.8 server, one carving, one watching: the lean drawn is the rider's own (mean 0.06 degrees off, worst 1.2);
  with the released v.0.5.1 as the rider the lean from the wheels goes the right way on both trucks (where both are known: 1 degree off at the front, half
  a degree at the back). Left as it is: where a lifted wheel touches down it can jump by up to 13 degrees in one frame (2 in 20 s).
- ctest: cas_dlc_tests, mods_builtin and video_writer_tests can fail while another worktree runs its tests (one temp folder name for all): set TEMP
  to a folder of your own for the run.
- NOT checked: AMD and Intel cards, an RTX 50 card, a card that is really lost, playing by hand.
- For everybody the first start of the next build compiles the shaders once more (Drifty's marks are a new pipeline cache name).
- State: on CE main and GitHub.
THE DEBUG CAMERA AND THE PARK EDITOR PUT YOU DOWN IN YOUR OWN STANCE (2026-12-23, branch `debug-cam-stance` from CE main 340e7dc2,
  worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "spawning from debug cam puts you in goofy most times btw")
- B / Esc in the F2 debug camera asked for foot 0, and foot 0 is goofy (1 = regular, `natural_checkpoint_stance`): a regular skater came out
  goofy every time, a goofy one right. TU3's leftover Manual Cam passes the same 0 (827A0984), so it had been ported as it was. Now it asks
  for the skater's own stance, as the Challenge Map, Party Play and a challenge's start do.
- Leaving the skate.Park editor had the same 0, for the skater and for the session marker it leaves there. TU3 makes a NEW skater at that
  point and asks for no stance (park_editor/entry_exit.md 3.6: the "FootForward 0" is only the new Actor's field), so his own there too.
- Demos: the teleport's foot is in the file, so older ones still play back as recorded.
- Checked: ctest 268 / 268 (-E world_query_candidate), no warnings. Hidden runs, a regular and a goofy skater, read from the push that follows
  (A: B_PUSH_INTO regular, B_MONGO_PUSH_INTO goofy). Debug camera from riding forward, fakie, switch, on foot and on foot after a fakie landing:
  main's code always goofy, now his own. Leaving the StartPark editor, then Go To Marker: the same, and the HUD's SWITCH sign is gone. A demo
  with a debug camera put-down in it, recorded by main's code and by this one: each verifies on both.
- NOT checked: with a controller. The user's own skater is goofy (it was right for them before), so it shows with a regular one.
- State: MERGED into CE main 2026-12-23 with the other two of that day's three (user: "Merge all three"; joined build: ctest 270 of 270,
  the pop research demos, the debug camera and the Skate 2 HUD checked by hidden runs), not pushed. skate 3 cpp's main.cpp has the same three lines (12228, 16173, 16181 at f0e13de5).
RTX 50 CRASH FIX: THE SLIM CHARACTER SHADER'S TEXTURE READS (2026-12-23, branch `rtx50-character-reads` from 0e907bfc = release v.0.5.0,
  worktree `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user: "FIRST MAJOR BUG fix this ... push out new playtest to github
  with only that fix")
- What players saw: v.0.5.0 loses the graphics card (VkResult -4) within a few frames of the switch from the base set to a map's trimmed
  shaders. Logs from an RTX 5060 Ti (621.47, DownTown) and an RTX 5070 (621.24, University). A player's AI traced it to the characters' slim
  pipeline; `SKATE3_PERF_OFF=10` (hex) turns that one off in v.0.5.0.
- Cause: `SKATE3_PC_MATH` made the character programs' reads plain `texture()`, which finds its own mip, inside the material switch: 50 there
  and 51 in the skate.Park switch (counted in the trimmed SPIR-V). They found that gradients taken inside the switch crash as well.
- Fix: map.frag main() takes the gradients of both UVs and of the park's projected lightmap before the program runs (`s3_uv_dx`, `s3_uv_dy`,
  `s3_projected_dx`, `s3_projected_dy`), and tools/generate_character_shader.py `early_gradients` hands them to all 198 reads. A read at
  anything else, or at a UV the program has changed, stops the build. In the trimmed SPIR-V both switches now hold 0 such reads and 0 derivatives.
- The world programs still read that way (`s3_world_tex`); nobody has reported them, and the player's card ran with them on.
- Checked: build clean, ctest 268 / 268 (-E world_query_candidate). Old exe against new, one still each at University, DownTown, San Vanelona,
  Skate 1's San Vanelona, Maloof Money Cup and MegaPark (skate.Park programs) on the trimmed shaders: 1,119 to 1,722 of 921,600 px differ, 1 to 13
  by more than 8 levels. `--validation` 0 messages at MegaPark and in Skate 1.
- NOT checked: an RTX 50 card. This PC has an RTX 4070 Ti Super, where v.0.5.0 never crashed: an owner has to confirm it.
- State: released code + this fix only = playtest 552564, published on GitHub as v.0.5.1 (2026-12-23). MERGED into CE main (2026-12-23, user:
  "Merge it"), not pushed.

GRAPHICS CARD COMPATIBILITY SWEEP: AMD, INTEL, NVIDIA (2026-12-23, branch claude/modest-shamir-575fe2, side session of Core: S3CE; user:
  "swarm the game for compatibility issues for amd cards intel cards anything to avoid this type of this"). research/GPU_COMPATIBILITY.md:
  what the game needs, how the brands differ, every finding, the open ones, the testers wanted and a message to paste.
- Fixed: a full AMD card no longer ends the game (what does not fit goes to the PC's memory); shader compiles without libraries (AMD, Intel)
  share the threads and memory, keep each finished shader, try a failed set once more, and their bar counts what is done instead of
  standing at 95 %; the game starts on Windows N; a lost window surface is made again; pipelines kept for another texture layout were
  destroyed while kept; the Advanced Editor's look pictures were uploaded beside a frame being drawn; prop updates in order; a card is
  checked before it is picked (`SKATE3_GPU=N`); a damaged map pack is refused; three small shader edges.
- Shader Safe Mode: a game ended in Task Manager while it compiled put that card and driver on the slow compiles until the next driver. Now a crash
  the crash handler saw turns it on at once, an ending with no trace only twice in a row; old marks are dropped once (`shader_safe_mode.hpp`,
  ctest rendering_scene). Tried live: ended twice, crashed once.
- An exported video's process ends when the video is written (it waited for the shader sets: 261 s, now 50 s).
- Logs: every card in the PC, `GPU_LOST` / `GPU_FAULT` for a lost card on any brand, `CRASH code= in <file>` for a crash in any DLL, on disk every second.
- New: `render/card_limits.hpp` (every size the renderer asks of a card) and ctest `gpu_card_limits` against 28 real cards (`tests/rendering/gpu_cards.tsv`).
  A size that grows with a map or a setting belongs there.
- Checked (RTX 3070 only): build/game Release, all targets, clean, no warnings; ctest -E world_query_candidate 269 / 269; two fresh reviews of the
  changes, their points repaired. Hidden runs with Vulkan validation, 0 messages: University pretending to be an RX 6600, RX 580, RX 9070 XT, Steam
  Deck (Windows driver), Arc B580, UHD 630 and GTX 1650 (Khronos profiles layer, their real limits, no shader libraries), San Vanelona as an Intel
  N95 and an RX 6600; Golden Hour, every overhaul setting at its highest with 8x MSAA, rain and snow (without the Weather pack's falling
  drops), Performance Mode, Edit Skater, the Replay Editor and the Advanced Editor, the park editor, Skate 1's map, travel to another map and
  back on a per-map texture layout. Synchronization validation: no hazard at University in play and in both editors. A card pretending to be full
  after 700 MB; a pretended lost card; a forced crash; a 24 s video exported with the card's encoder and the software one. Pictures old against
  new, University (overhaul on, off) and DownTown: 0 pixels different but the shader notice's bar. GPU time, University 1440p with Golden Hour, three rounds in turn beside other chats'
  games: 5.75 ms, 5.85 before (medians; no difference beyond the noise), 5.86 with SKATE3_DEVICE_FAULT=0.
- NOT checked: any real AMD or Intel card (none here); the RTX 50 crash (another chat's); by hand. The compile times on AMD and Intel are unknown.
- State: pushed to main.
RTX 50 CARDS LOST RIGHT AFTER THE SHADER SWITCH: A SAFETY NET, AND TEXTURE READS MARKED AS VULKAN WANTS (2026-12-23, branch
  `claude/sharp-torvalds-6ce5e0`, side session of Core: S3CE; user: "look into this a good friend of mine has updated his game and he
  says 'even after i reset everything up i still get this. it flashes both my screens black then everything on my desktop goes blank'").
  research/SHADER_LEAN.md section 37.
- Two testers on playtest 563566 (RTX 5070 driver 621.24, RTX 5060 driver 621.1) lose the card (VkResult -4). The full log: the base set draws
  fine, two or three frames after `MAP_VARIANT using off=0xb6380139` the card is gone. CAUSE NOT PROVEN.
- First suspect: 563566 holds renderer work that is not on GitHub ("slim" world and skater pipelines, 24 pipelines a set where main has 16;
  linked from another PC's tree on 2026-12-22). They exist only in a compiled set and draw most of the crash frame. Whoever has
  that code: please push it or hand it over. Not the lamp volume (not in that set, not drawn by day).
- Fixed on the way, a real mistake in every build so far: no texture read of the map shaders carried the NonUniform mark Vulkan asks for.
  Harmless on a 3070; RTX 50 cards take texture handles another way. Marked now for every shader the game loads
  (render/spirv_nonuniform.hpp; `SKATE3_NONUNIFORM_MARKS=0`: as before). The shaders compile once more after this update.
- Safety net (render/map_set_guard.hpp): a card lost within 5 s of the switch to a compiled set keeps the next starts on the base set with
  that card, driver and build, and the log says so. Deleting local/cache/map-set-lost.txt tries again.
- For the tester now, no new build: `SKATE3_MAP_VARIANTS=0` plays on the base set; then `SKATE3_LEAN_WORLD=0` alone tells whether the slim
  pipelines are it; `SKATE3_GPU_CHECKPOINTS=1` names the pass; Windows' `nvlddmkm` events name the fault. All read by 563566 (checked).
- Checked on a scratch copy of 563566 (RTX 3070, the tester's settings, the same set): no crash, spirv-val clean, `--validation` with
  synchronization and GPU-assisted checks found nothing that explains it (one old finding: the reflection cube, bound but not read).
- Checked here: build/game Release clean; ctest -E world_query_candidate all passed on the merged tree (`rendering_scene`: the marks and the
  guard's file). Marks off against on in one exe: the same picture, no measurable GPU time. A pretended loss (`SKATE3_TEST_DEVICE_LOST=1`)
  ends the run as the tester's did; the next start stays on the base set, says so and exits clean.
- NOT checked: anything on an RTX 50 card, so neither change is a confirmed fix. A real lost card (only a pretended one).
- State: pushed to main.
LAUNCHER: THE SQUASHED UPDATES ROW; PAGES SCROLL INSTEAD OF SQUASHING (2026-12-23, branch `claude/gifted-faraday-900a99`, side
  session; user: "when in the launcher settings the button to ubdate and its tabs are smushed").
- Cause: Settings > Launch had no scroll area, so Qt squeezed the Updates row once the search box and the Roll back row made the tab
  taller than the window. It, Home and Export Assets now scroll (`gui/widgets.py` `scroll_area`, asks only for the least height a page
  needs, so Home's activity list shrinks first). "Check now" sits on the right like the other buttons, its result under it; setting rows
  are 3 px tighter above and below, so Launch fits the default 1200 x 750 window at 100% without scrolling.
- Checked: off-screen pictures of the Launch tab at smallest / 1200x750 / 1200x773 / maximised, 96 / 120 / 144 DPI (`QT_FONT_DPI`),
  with and without Roll back, long status, search; Game, Developer and the other pages. New test in `tests/test_update_dialog.py`
  (fails on the old code). Launcher tests, real Windows platform: 3 `test_wheel.py` tests fail, the same on the old code; off-screen
  platform: they pass and `test_the_builder_fits_the_window_at_full_size` fails, also the same on the old code.
- NOT checked: a built launcher.exe, or a real display set to 125% / 150%. Open (not this bug): at 125% and up in the smallest window
  the sidebar's buttons cover part of the logo, and some Home and Cosmetic Builder texts are cut off sideways.
- State: pushed to main; players get it with the next launcher build.
CHALLENGE PACKS: ROUND STARTS, DESCRIPTIONS AND PICTURES TAKEN OUT AGAIN (2026-12-23, side session of Core: S3CE; user: "Take them out")
- 918c34ff and fd9e0ddb are reverted: a pack's "starts" / "description" / "picture" / "worlds", the Challenge Maker keeping them, and the
  hiding of pack challenges whose world is not installed (such a row is listed again in Party Play, and Start does nothing). The code, its
  tests and what was checked: those two commits. The challenge pack format and every online key are as before them.
- State: pushed to main.
ANOTHER PLAYER'S DECK KEEPS ITS PICTURE IN PLACE (2026-12-23, branch `online-board-mesh`, side session of Core: S3CE; user: "sometimes online
  if somone has a modified board the board texture can apear skewed and missplaced on there board", "when spectating").
  research/ONLINE.md "Another player's deck keeps its picture in place".
- Cause: your own game puts the picked deck's picture on Skate 3's stock board; the watching game put it on the picked deck's own mesh, which
  the picture is not laid out for. So it came and went with who wore what: the 53 marquee decks (the pros' boards in Edit Skater) had grip on
  the underside and a griptape picture stretched over both sides, a Skate 1 deck its graphic turned end for end. Other decks were right.
- Now other players' boards are the stock board with their pictures on it, as on their own screen (`CasLiveSkater::board_for_puppet`; the PB
  ghost's board too). Nothing on the wire changed: only the person WATCHING needs the new build.
- Checked: build/game Release clean; ctest -E world_query_candidate 268 / 268 (new: `puppet_board`, five of six deck meshes failed it before).
  Hidden games on a local server: owner and watcher side by side (a marquee deck with its own grip, a Skate 1 deck), one watcher with
  six players on different boards, players changing boards, leaving and joining late; deck pictures of every shape, a GIF, grip colours and pictures.
- NOT checked: by hand; an MP4; pack decks, wheels and trucks; LB + B on this build; the official server.
- Pros (branch `online-pro-board`, user: "Yes, add it"): another player's pro rides his own board, not the stock one; so does one with the same look as
  yours (the same pro, the same created skater), which the game never built before. Checked: ctest 268 / 268, a hidden
  game with six scratch riders (four pros, swaps between pro, created and stock). NOT checked: by hand; two real games with a pro.
- Open: other players' shoes lost their picture in these runs (plain white, the owner sees the stripes), with and without this fix.
- State: pushed to main.
OTHER PLAYERS' TRUCKS TURN, EVERY BOARD'S WHEELS ROLL (2026-12-23, branch `online-board-parts`, side session of Core: S3CE; user: "the
  trucks and wheels dont move for people online when u spectate them"). research/ONLINE.md "The other players' trucks turn".
- Trucks: never moved before. The watching game now works each truck's tilt out from where that player's wheels are (the audio record
  every build already sends) with Skate 3's own formula, the one the player's own board is drawn with; the wheels go with their truck.
- Wheels: one board's measurements were read once and used for everybody, so one player on a board without wheel bones (a custom item
  board) stopped everyone's wheels until the next map load. Each player's board is read for itself now, again when they change it.
  With normal boards the wheels did turn before; stock wheels are plain white, so it hardly shows.
- Nothing on the wire changed: only the person WATCHING needs the new build. A game that sends no audio record: wheels only.
- Checked: build/game Release clean on the merged tree (origin 86bef7d3); ctest -E world_query_candidate 267 / 267 (`board_wheel_spin`: the
  same matrices as the player's own board for the same wheels). Hidden games on a local 0.3.8 server: five different boards at once,
  a board changed mid-session, forwards and backwards, airs, teleports, LB + B between players, a real rider spectated, a 1-Up round.
- NOT checked: by hand; against a Rust port player; grinds close up. Not there: the trucks' compression and the landing's deck wobble.
- State: pushed to main. The scratch fake-rider client is in the hub's side-session notes, `online-board-parts`.
GRAPHICS OVERHAUL IN THE REPLAY EDITOR AND PARKS: SUN, GOD AND LAMP RAYS, DEPTH OF FIELD (2026-12-23, branches `go-replay-editor`, `go-parks`,
  worktree .CLAUDE WORKSPACES\skate3-ce-gfx2, side session of local_64223dc8; user: "can u make it so the games graphics overhaul sun rays and
  stuff show in the replay editor", then "Add them to parks"). research/modding/ATMOSPHERE.md "In the Replay Editor and skate.Park worlds".
- Cause: the normal editor draws with Skate 3's editor post effects (ice_postfx), and four overhaul passes were left out whenever those ran:
  Sun Rays, God Rays with the lamp shafts, Depth of Field, Ambient Occlusion. Sky, fog, lighting, shadows, lamps and season always showed; the
  Advanced Editor and exported videos had the rays already.
- Fix: that condition is gone (vk_renderer.cpp). So they also stay on in the other frames with those post effects: skate.Park worlds, Party Play
  and online scenes, the zombie filter, a Hall of Meat bail's picture (the rays went out for the bail). The park editor itself has no Depth of
  Field (ParkItems::editing: with no skater to focus on it blurred the place being built). Overhaul off: nothing changes.
- Checked (hidden University runs, scratch settings): Golden Hour and Driiftys Look, play against the editor paused, playing, scrubbing, Free and
  Advanced Tripod cameras, and play after leaving it; Depth of Field with 4x MSAA; Ambient Occlusion with a test exe that forced it on; a video
  rendered with the command the editor starts; the overhaul off: 0 pixels different from before (paused). --validation: only the known 3D image
  message. Cost: the same as in play (measured beside a running game only: ATMOSPHERE.md).
- The Replay Editor part (84219b01, on 835b4b77): build/game Release, all targets, clean; ctest -E world_query_candidate 267 / 267. No new test: the change is one
  condition on the GPU passes, which no test draws.
- NOT checked: by hand; Ambient Occlusion on a real Skater XL map; the bail, zombie and Party Play frames on screen; Render Video from the editor's
  own menu to the end (the real pad's B / Back cancels it in a hidden run too, wait_covered reads pad 0: not changed here).
- Checked, the parks (hidden runs, Golden Hour, before the park editor's change): Industrial's shafts through its roof opening, play and the Replay
  Editor the same (it had none before); Starter and Mega unchanged under their roofs; DownTown with Depth of Field and 4x MSAA, --validation:
  only the known 3D image message.
- The parks' part (0b409c42, pushed on "just push", its checks finished after): build/game Release, all targets, clean, no warnings; ctest -E
  world_query_candidate 267 / 267; the park editor sharp with Depth of Field on; Industrial with the overhaul off: 0 pixels different from before,
  in play and in the Replay Editor.
- State: pushed to main.
VERBOSE LOGGING ALSO NAMES WHAT WAS BEING DRAWN WHEN AN NVIDIA CARD IS LOST (2026-12-22, main, Core: S3CE; user: "Add it", after a
  tester's "vkWaitForFences failed (VkResult -4)", playtest 563566, RTX 5060, driver 621.1)
- Verbose Logging turns on the GPU markers that only SKATE3_GPU_CHECKPOINTS=1 did (vk_renderer.cpp). A lost device then ends
  last_run.log with `GPU_CHECKPOINT` lines: the frame and the pass each stage last reached. NVIDIA only (VK_NV_device_diagnostic_checkpoints);
  another card logs that it is missing. docs/MODDING.md, research/SHADER_LEAN.md.
- The tester's crash: cause NOT found. The log we were given stops during the load, before the crash, with no error up to there. That
  build already has the texture pool (e243d531) and the 1024-wide material bank (bee1e5d1). Next: the whole log, what they were
  doing, whether it repeats, and whether it still happens with Graphics Overhaul off.
- Checked: build/game Release clean; hidden University runs, 900 frames each: `GPU_CHECKPOINTS on` with --verbose-log, no such line
  without, both exit 0; ctest -E world_query_candidate 267 / 267.
- NOT checked: the lines after a real device loss (none was forced: the user was playing on this PC's card); an AMD or Intel card.
- State: pushed to main.
SKATE 1: EVERY DECAL REPEATS (2026-12-22, branch `skate1-decal-wrap` from CE main c055666c, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user, a picture of the X Games MegaRamp: "this is meant to be a
  strip of decals i assume something todo with your uv clipping")
- The red strip asks for four MEGARAMP logos and drew one. Skate 3's rule (a decal is clamped unless its shader is a tileable one) ran on
  Skate 1's materials too, except the effects that name a Wrap sampler. Skate 1's own source gives a sampler its effect does not name the
  Wrap as well, and its disc names no clamp for a decal: research/SKATE1_WORLD.md 6.
- world_district.cpp: no decal clamp for Rx2Layout::skate1; the per-effect exception (`decal_wrap`, `__skate1_decal_wrap`) is gone;
  generate_world_shader.py: a Skate 1 `decal` takes the repeat sampler. 258 of the 2,277 decal materials were clamped; 74 surfaces look
  different: that strip, rows of ripped posters, building stains, the Regs logo row, some graffiti.
- Checked: ctest 268 / 268 (-E world_query_candidate); the loader read all three games: Skate 1 2,277 decals, none clamped; San Vanelona
  (Skate 2) 3,118 of 3,118 and University 758 of 1,650 clamped, as their files say; the four logos calculated onto the user's picture from the
  disc's texture and corners (the one drawn copy lines up, correlation 0.94). NOT checked: stills in the game (the user was playing), by hand.
- State: MERGED into CE main 6277bdc1 (2026-12-22, user: "Merge it"; same tree as the tested branch), not pushed. Not in playtest 563566.
  skate 3 cpp has no Skate 1 map, nothing to port.
DEMOS KEEP THE MODS > OTHER SWITCHES THAT CHANGE A RUN, AND V.0.5.0'S DEMOS ITS SLIDES (2026-12-23, branch `demo-mod-options` from CE main
  c055666c, worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; found by the pop research session on two demos of
  2026-12-22 that came up "not verified" from tick 20939; user there: "tell bug sesh to do it")
- A playback always ran with Skate Out of Bounds, No Invisible Walls and No Board Magnetism off, and the file did not say they were on. Now
  the header holds them (`set mod_options`) and a round event each change; playback, Validate and renders use the file's, and the result
  names the ones that were on.
- An older build's file says nothing: where its playback parts from the recording near a rule of one of the three, it plays again from its
  start with that switch on, the fewest first. research/DEMO_FILES.md "The Mods > Other switches a run had on", with the checks.
- v.0.5.0 (build 563566) and v.0.5.1 (552564) have the old slide order that slide-ground-frame put right, so their demos could fail on
  the next build (the two did, from tick 7019). Their demos and TAS projects play back with their own order (main.cpp
  `demo_late_slide_ground`, by build number: ANOTHER RELEASE CUT FROM THEIR CODE MUST BE ADDED THERE).
- Found on the way: Party Play's waiting players were solid only in the first Party Play map after the game started (a `static` that
  outlived its map); now in every one.
- Checked: ctest 268 / 268 (-E world_query_candidate), no warnings, --validation 0 messages. Both demos verify, and so do two of the user's
  personal bests of that evening (the one tried on main fails there from tick 14939); new recordings verify in one play, older ones in one
  to three; renders, the editor's Validate, a TAS new run, the longest end notice; Party Play's map swap (the second map's waiting players:
  solid, on main not).
- NOT checked: with a controller; online; an official build's sealed new demo (a dev build cannot seal).
- Tell players: demos of v.0.4.0 and older stopped verifying with v.0.5.0 (its physics fixes), not through this; 13 of 13 tried. v.0.4.1 has
  the older physics too, none of its demos was there to try.
- Open, not started: Barrier Break (S.K.A.T.E. in Party Play) is not in a demo either (by reading only).
- State: MERGED into CE main 2026-12-23 with the other two of that day's three (user: "Merge all three"; joined build: ctest 270 of 270,
  the pop research demos, the debug camera and the Skate 2 HUD checked by hidden runs), not pushed.
SKATE 2'S THEATRE SIGNS LIGHT THE STREET (2026-12-22, branch `skate2-sign-lights` from CE main 32c3386a, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user, at the downtown theatre's marquee at night: "these textures
  on skate 2 can you make them give off light")
- `modding/data/lamps/SanVanelona.txt`, new: 18 golden lamps in front of the marquee's bulb strips (front, side, courtyard) and in the
  two tall Deco signs. Data only. They follow the street lamp settings (Street Lamps, Lamp Brightness) and can be moved in the Lamp Editor.
  research/modding/STREET_LAMPS.md, last section.
- The user approved the brightness on a calculated preview ("Looks good", after "it looks a little too bright brosk" at twice this).
- Checked: ctest 268 / 268, with a check for the new list; before / after stills in the game at five places and with God Rays on; the
  front costs 0.20 ms a frame (705 -> 616 fps at 1440p), the side street 0.39 ms (869 -> 650). NOT checked: AMD / Intel cards.
- State: MERGED into CE main 2adee571 (2026-12-22, user: "Merge it"), not pushed. Not in playtest 563566.
SLIDES AND POP SET-UPS READ THIS TICK'S GROUND AGAIN (2026-12-22, branch `slide-ground-frame` from CE main ff46b563, worktree
  `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user: "Fix the slide")
- `physics-parity` (2007d586, this morning) gave Slide and GroundAnimation the previous tick's ground, as for normal riding. TU3's Slide 82D3A890
  and GroundAnimation 82D33DB8 run their reckoning before the board, so both read this tick's: the slide's manual frame and collision normal,
  the pop set-up's drag and collision normal. Found while checking the port's code for Wispp's writeup.
- Measured one tick at a time against new TU3 recordings: a slide with the balance held, mean board error 0.048 -> 0.003 m/s, 0.107 -> 0.017
  rad/s; plain slides were exact and stay exact. N1 (62 Hz, 8 ms) moves on the 4 ticks that still differed from TU3. research/PHYSICS_PARITY.md row 9.
- Checked: ctest 268 / 268 (-E world_query_candidate); lines ps1, ps2carve, ps3carve_r46, nmpop, loop2, N1. NOT checked: by hand, online, a pop
  set-up on a slope (the flat lines do not change), old demos.
- In playtest 563566 the old order is still there. skate 3 cpp main had the same mistake (762067f4); fixed there in f0e13de5, not pushed.
- State: MERGED into CE main 74075cff (2026-12-22, user: "Merge it"; same tree as the tested branch), not pushed.
THE OTHER PLAYERS' TRUCKS LEAN ONLINE (2026-12-22, branch `online-trucks` from CE main ff46b563, worktree
  `.CLAUDE WORKSPACES\skate3-ce-custom-physics`, online sync session; user: "trucks dont animate online with the other players they just stick")
- Two faults: this game sent its truck bones level, and it drew another player's whole board on the deck's one matrix. Both sides fixed; the
  bones were on the wire already and the Skate 2 Rust port fills them, so no protocol or server change. research/ONLINE.md "The trucks lean".
- An older build still sends level trucks: its players' trucks stay still until they update. A Skate 2 player's should lean at once (by the
  Rust port's source, not run).
- Checked: ctest 268 / 268 (-E world_query_candidate); two hidden games on the local 0.3.8 server, one carving, one spectating: the roll drawn
  is 0.08 degrees from the rider's own on average (worst 3.6, peaks 11), stills looked at; a build without this watches a new one as before.
- NOT checked: by hand, a Skate 2 Rust player, flips and grinds. The PB ghost's trucks stay level (its demo track keeps the deck only).
- State: MERGED into CE main bdca579f (2026-12-22, user: "Yes, merge it"), not pushed. Not in playtest 563566.
SKATE 2'S HUD IS TILTED, AS IN SKATE 2 (2026-12-22, branch `skate2-hud-tilt` from CE main ff46b563, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug list session; user: "also on skate 2 ui, its not like tilted like it is in retaikl")
- HUD Style > Skate 2: the trick display, the S.K.A.T.E. column and the online event log are panels turned 11.25 degrees with their left edge
  nearer; the objective card, leaderboard, tutorial, score to beat and the vote are the mirror image. Its middle pieces, Skate 1's HUD and
  Skate 3's stay flat. The numbers and where Skate 2's default.xex has them: research/modding/HUD_STYLE.md, "The tilt".
- `assets::tilt_skate2_hud` (assets/hud_style.cpp) turns what AptPlayer::render drew, before Movable HUD places it. `UiVertex` has a new last member
  `w` (how far away, 1 = flat, the default) that ui.vert uses to draw the pictures in perspective: code that makes UI vertices need not set it.
- Checked: ctest 268 / 268 (-E world_query_candidate; mods_builtin has the numbers, tilted in Skate 2's HUD only, the same look on 21:9); drawn on the
  processor at 16:9, 21:9 and 4:3 and looked at; against an Xbox 360 playthrough the leaderboard's bar has the same slope to 0.3 degrees and
  the same place to 2.5 pixels at 1080p.
- In the game (hidden, 1080p): the trick display in free skate and Party Play 1-Up's score and leaderboard looked at, `--validation` 0
  messages; Skate 3's trick display and pause menu are pixel for pixel CE main's. NOT checked: online, a graphics card other than NVIDIA.
- While the user plays, the real renderer can be checked without the graphics card on a software Vulkan driver (VK_DRIVER_FILES = the
  vk_swiftshader_icd.json in Chrome's folder): it drew the same HUD pictures there, 0 validation messages.
- Left out: Skate 2 also dips these panels when the skater lands. Seen, not touched: Skate 2's HUD has its letters in Helvetica (its
  miscboot.big), here they are Skate 3's Futura; and in every HUD Style, on a screen wider than 16:9 with 16:9 HUD Area off, the S.K.A.T.E. column
  and Party Play's score to beat stay at their 16:9 place (RetailScreen::global answers the menus' edge offset).
- State: MERGED into CE main 2026-12-23 with the other two of that day's three (user: "Merge all three"; joined build: ctest 270 of 270,
  the pop research demos, the debug camera and the Skate 2 HUD checked by hidden runs), not pushed.
CUSTOM MESHES STAYS OFF AFTER A RESTART (2026-12-22, branch `custom-meshes-setting` from CE main 3817aacd, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user: "Fix it")
- Mods > Other > Custom Meshes was saved to config.ini (`online_custom_meshes`) but never read back, so every start had it on. main.cpp now
  takes it from the file at the config load; a choice made in play still wins on the next map. No other key of the file had this.
- Checked: ctest 268 / 268; with the file saying off, the row shows On in the old build and Off in this one; the pad turns it off and it is saved.
- NOT checked: another player's custom character online with it off after a restart.
- State: MERGED into CE main 488303d7 (2026-12-22, user: "merge it"), not pushed. Not in playtest 563566.
PLAYTEST 563566 (2026-12-22, CE main 0e907bfc; user: "make sure everything is in main then make playtest")
- build-dist\playtest refreshed in place (tools/make_test_folder.py), signed: build-dist\sce-release-563566.sig matches both exes. Notes since
  v.0.4.1 (= build 125727, main b5a03530): build-dist\discord-563566.md (two messages). Not zipped, nothing pushed. Holds everything on main, so every "not in playtest
  125727" below is in this one.
- Checked: the launcher's tests 304 / 304 in its build; the playtest exe hidden and muted from a throwaway folder outside the repo: starts from
  the ISO alone, 900 frames at University, clean exit, the picture looked at. NOT checked: by hand, online, updating from an older build.
DRIFTY'S GITHUB MAIN aa9de6c3 MERGED (2026-12-22, CE main session; user: "make sure everything is in main then make playtest")
- His 8 commits since our push a758ca09: online Death Race and Hall of Meat, the bail's screen effect and bones x-ray, stumbles and bails, the
  name prompt (his entries below). Conflicts: HANDOFF.md, graph_skater.cpp / .hpp and main.cpp, all "keep both"; `physics-parity` and he had made
  the same run-out direction fix.
- Added on top: launch_draw (viewer/src/debug_viewer.cpp) copies FrameParams::bones and bone_indices for the render thread, as every other list
  of a frame; it drew from the vectors the next frame rewrites. A new list in FrameParams needs the same copy.
- Checked: build clean, ctest 268 / 268 (-E world_query_candidate); a hidden bail in Hall of Meat mode (`0 launch 2 90 22`,
  SKATE3_TEST_HOM_MODE=1) with SKATE3_RENDER_THREAD_DELAY_MS=20: score, blue picture, red flash and the broken feet drawn; `--validation` 0
  messages there and at the start of DownTown and San Vanelona. NOT checked: an online Death Race or Hall of Meat round on the merged build.
- State: on CE main, not pushed.
RENDER: SHADER COMPILES TWO TO THREE TIMES SHORTER (2026-12-22, branch `fast-compile` from CE main 684d337d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user: "can you work on compile time please speed it up alot")
- research/SHADER_LEAN.md section 36 has every part, its bit in `SKATE3_COMPILE_OFF` and the times. In short: each shader is cut to what its set
  can run before the driver sees it (renderer/src/spirv_trim.hpp), the baked reflection probes are compiled only on a map that has a
  pack, a thread for each of a set's shaders, a smaller stand-in, no quick set, and a map's last set starts during its load
  (`local/cache/map-sets.txt`).
- From the first frame to the map's own look with nothing cached: University 11.7 -> 4.9 s, Skate 1 12.0 -> 6.5, Skate 2 at night 17.3 -> 7.3; after an
  update 1.5 (University) and 2.6 (Skate 2); everything cached: ready before the first frame (2.4 s after it before).
- Every player compiles once more on the first start of a build with this (the shaders changed), as with any shader change.
- Checked: ctest 266 / 266, `--validation` 0 messages over two map changes from nothing cached, stills of eleven places against CE main (nine the
  same file, two at most 2 levels of 255 off), the frame rate the same (University 1135 and 1137 fps, Skate 2 at night 667 and 690).
- NOT checked: AMD, Intel, a PC with few cores or little memory.
- Mods > Other > Shader Compile Notice (config.ini `shader_notice`, on by default; user: "make it so the user can toggle off the compile shader
  thing"): off, the "Compiling shaders" words and bar are not drawn; the shaders compile as before. Seen: the row flipped by the pad and saved, the
  notice there and gone in a cold start; ctest 266 / 266.
- Found there: Custom Meshes forgot Off at every start; fixed on `custom-meshes-setting` (entry above).
- State: MERGED into CE main b9781113 (2026-12-22, user: "Merge it"), not pushed. Not in playtest 125727. Together with review-follow-up: ctest 266 / 266,
  `--validation` 0 messages at University and after travel to Skate 2.
REVIEW FOLLOW-UP (2026-12-22, branch `review-follow-up` from CE main 684d337d, worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, the "bug shi"
  side session). Found by the reviewers while self-review-dec22 went to skate 3 cpp (cpp main 52944c6c).
- State: MERGED into CE main 9a14dc21 (2026-12-22, user: "Yes" to merging it), not pushed. Not in playtest 125727.
- A controller profile on the PC keyboard holds nothing while a chat line / name is typed, nor until its keys are let go (pad_typing, at the
  pad read). The old check compared slot_source with "Keyboard"; it is "Keyboard, <profile>", so X pressed A and Enter pressed Start.
- Play Mode / Call Skater after a Challenge Map trip drop --mission-inspect: he was put back at the trip's destination.
- skate.Park: colour / style "apply to all" with a fresh piece in hand takes its Undo step.
- A game folder with a name in another alphabet stops the start with "move the game to another folder" (prepare(), tested).
- Checked: ctest 265 / 265; the Undo step in a hidden StartPark run of this build (the exact old colour comes back, the placed piece stays).
- Not checked: typing with a keyboard profile, Play Mode / Call Skater after a trip.

SELF-REVIEW OF THE FIRST THREE DAYS AFTER THE RELEASE (2026-12-22, branch `self-review-dec22` from CE main b0ec2a1d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, the CE main session's "bug shi" side session; user: "just check your code and look for bugs").
  35 commits of that session read again by reviewers whose findings others tried to disprove; the ones that held are fixed.
- Files named in another alphabet (Russian, Japanese, emoji on an English PC): path::string() throws on them. One in the maps, Custom Font,
  gamedata or DLC folder kept the game from starting; in the demos list, or dropped on the window, it closed it. Now left out or listed;
  use platform/include/skate3/io/plain_name.hpp (`plain_name`, `name_text`) for any name that comes from a folder a player fills.
- Draw order (replaces the order of "THE MAP'S BLENDED TRIANGLES AFTER THE SKATER AND THE BOARD" below, which put glass and water over hair
  edges and Skate 1's posters over a skater at their wall): solid map, props, Skate 1 decals, the characters' solid parts, map blends that
  write depth, blends behind the skater, fading props, the characters' soft edges, blends in front of the skater, glow cards, the dropper's
  held piece. The skater's box is known only with dynamic shadows on; without, every blend counts as behind.
- skate.Park "apply to all" (Style, Colour): as TU3, the whole park with the WARNING question; No and B put every piece back. A picked
  group takes the choice and survives the quick menu (INFERRED for colours); Undo with a group picked empties the group. HOST: an Undo
  step from the catalogue too, and cancelling a piece held meanwhile keeps a confirmed choice.
- Updates: an update asked for in the game always ends in the game again (unsigned release, failed or cancelled download); quitting does not
  wait for GitHub; Roll back is offered and refreshed after a half-done update.
- Return spots (Edit Skater, Quick Change, last position): the skater's own place on foot, the ground under him after a fall; no spot 1000 m
  up when the board is far away; Challenge Map trips are saved; a spot without ground gives the map's start. Challenge Map to a custom map
  whose file is gone stays here and says so (it closed the game).
- Replay Editor: a pause that is not recorded (online menus, the dropper) is a cut and its sound stays in place; an online round that starts
  under the editor closes it properly; a demo opened after another takes nothing over from it; the newest edits are listed first.
- Demo files, TAS projects and input clips: a full disk no longer leaves a cut-off file in place of a good one. The reader in build-dist has to be built again after the merge.
- Launcher: a hidden game that cannot start gives the page's buttons back; Cosmetic Builder does not open a pack with fields its form lacks.
- With `perf-squeeze` (b5cb6bf6): this entry's draw order stays; the characters' opaque runs go through perf-squeeze's `character_runs`, and its
  depth pre-pass of the characters and its opaque world pass stand as they were, before the props.
- State: MERGED into CE main `a294f10c` + `35489e53` (2026-12-22, user: "merge it"), not pushed. Not in playtest 125727.
- The two together: build clean, ctest 265 / 265, `--validation` 0 messages at the start of University, DownTown, San Vanelona and Skate 1's city (10
  at University before 35489e53: the blend pipelines' cull mode was set after the bind); stills against perf-squeeze alone at University, San
  Vanelona and Skate 1 (0 to 49 px over 8 levels) and against this branch alone at University and DownTown (125 and 190 px, in reflections and on
  far detail); 1440p frame time at University as perf-squeeze alone (0.95 ms). NOT checked there: Performance Mode, Edit Skater, a parked car.
- Checked: build without errors, ctest 265 / 265, launcher 303 and one that needs a real screen (it fails off screen on CE main too). Hidden
  runs: a map file with a foreign name (CE main ends at once; this starts and names it in the log), a demo with one opened in the Replay
  Editor and left again, "apply to all" with Yes and with No, the marker and the spot through Edit Skater, Quick Change's Style in place, the last
  position on another map, on a map that is gone and with no ground under it, replay sound (as loud as CE main's, on time). The same picture as CE main at the University
  start, DownTown, San Vanelona, Skate 1's start and a parked car; a skater before glass 6 px, a hair edge; a Skate 1
  window sign 45 m away no longer shows over the head of a skater 1.3 m before it (4 px; from 28 m and nearer the pull is too small).
- NOT checked: an update that fails or is cancelled end to end, a really full disk, an online round that starts under the Replay Editor, a Windows
  account whose name has such letters, footage recorded with a Party Play pro on show (read only: it keeps the run's joint order).
- Left as they are: a second press while the object dropper loads misses its sound; Skate 3 DLC worlds are not kept as the last position;
  a game folder with such letters (the exe has no UTF-8 code page; the start now says so).
RENDER: A BATCH OF SPEED-UPS, EACH ON A SWITCH: 1.7 TO 2.3 TIMES THE FRAME RATE; NVIDIA START-UP CRASH FIXED (2026-12-21 / 22, branch
  `perf-squeeze` from CE main 374ffb69, worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user: "make the
  game run better squeeze all the performance try and add as much shi first then compare ... make all stuff you change togglable in so
  you can disable them and measure difference instead of making like loads of build")
- research/PERFORMANCE.md section 24 has every part, its switch, its gain and what was dropped. In short: a slim world and character shader
  for plain materials (map.frag `s3_slim`), pipelines of their own for a map's four largest programs and its sky, the opaque world drawn a
  pipeline after another behind the depth pre-pass, the characters in that pre-pass, painted glow only where it is seen, the translated
  programs in a PC GPU's arithmetic (native_math.glsl), the host building the next frame while this one draws (`wait_inputs`), Skate 1's
  colour grade without draining the GPU.
- Measured (1440p, hidden, uncapped, RTX 4070 Ti SUPER, this branch against CE main): Overhaul off University 643 -> 1291, DownTown 673 -> 1398,
  Skate 2 557 -> 1101, Skate 1 587 -> 1100; Overhaul on University 518 -> 1166, DownTown 558 -> 1301, Skate 2 489 -> 1029, Skate 1 505 -> 984; on,
  street lamps lit University 352 -> 619, Skate 2 392 -> 750; on, live reflections University 502 -> 1141, Skate 2 470 -> 886; on, 1280x720
  University 967 -> 1649, Skate 1 885 -> 1601; Performance Mode University 1040 -> 1180, Skate 1 1202 -> 1310 fps.
- The CPU, which is the limit now: the physics tick's contact rows and row builders four lanes at once (bit-identical), HUD movies no longer
  search every sibling of every clip each step, and four small things done every frame for nothing: a tick alone costs 0.78 ms instead of 1.15.
- The shader cache file is written only when it grew: with everything cached a map runs on its own shaders 0.8 to 1.6 s sooner.
- Crash fixed: two shader compiles starting at once as the first of a launch could crash NVIDIA's driver (0xC0000005 in nvoglv64.dll; the user's
  own game on 2026-12-20 and a test run here). One tiny compile now goes first, alone (`set_up_driver`, research/SHADER_LEAN.md 35).
- Switches (HOST, environment): `SKATE3_PERF_OFF=<hex>` (3fff: all off), `SKATE3_PERF_SWEEP` (tries by turns in one run), `SKATE3_PERF_SHADERS`.
- Checked: nine trick scripts the same tick by tick before and after the CPU part, ctest 265 of 265 (without world_query_candidate), launcher 298 of
  298, the validation layer (0 messages, three places), pictures on / off and against CE main at 14 places and looks and in Performance Mode, Swap
  Skater and Edit Skater with each draw held up 40 ms, the crash fix in the game under cdb twice.
- NOT checked: AMD and Intel GPUs, PCs with few cores, a full online lobby, long play by hand.
- State: MERGED into CE main `b5cb6bf6` (2026-12-22, user: "Merge it"), not pushed; main's code is the tested one (dbfac590) byte for byte. Test
  folder `.TESTING BUILDS\Skate 3 Community Edition - More FPS` (build 319275). The next build of a checkout makes the world and character
  shaders again, and each map compiles its shaders once more on the first visit.
PARTY PLAY REMEMBERS ITS SETTINGS (2026-12-21, branch `party-play-remember` from CE main 374ffb69, worktree
  `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, CE New Mods session; user: "make the party play [...] remember your settings")
- The setup page kept the players, each player's skater, a 1-Up's round and Infinite Rounds only until the game closed. They are now
  saved on each change with the difficulty, cutscenes and names that already were (local/mod-data/party-play-plus/storage.txt:
  `players`, `skater1`..`skater4`, `round:<challenge>`, `endless`), with Better Party Play off too, and read when the page opens.
  The challenge is still picked on the map each launch. Online: nothing to copy, those choices are the lobby's Host Options.
- Checked: party_play_setup_units; two hidden launches (3 players, player 2 Jason Dill, Infinite Rounds on; the second opened with them).
- State: MERGED into CE main d034b15b with the two entries below (user: "Merge all three"; build clean, ctest 265 / 265), not pushed.
WATER CAUSTICS ONLY AT OPEN WATER (2026-12-22, branch `ce-new-mods-dec21`, worktree `.CLAUDE WORKSPACES\skate3-ce-replay-cam`, CE New Mods
  session; user, with a picture: "theres a bug with the water shader caustics show up on items that have no water around it [...] at the
  top by observatory facing down the ditch on the wall to the left")
- The shore field (vk_renderer.cpp build_ocean_field) took every wall crossing the sea's height as shore. University's sea level is its
  reservoir (217.87 m), whose dam is the ditch's left wall; the Industrial's sea plane runs on under the land, and its dry dock lies at
  sea height. Now the field finds the open sea (the plane's cells in patches bounded by the crossings, but for patches mostly under solid
  ground), and the shore reads as far from 2.75 m behind it. No shader change. About 0.2 s more on a map load with a sea.
- Checked: before / after stills of the ditch's pillars and the dry dock (caustics gone) and of the Industrial's seawall (kept).
  A first try (505c055c, "within 4 m of the water") did not fix the ditch and is taken out again on this branch: do not merge
  `water-caustics-dry`. NOT checked: Skate 1 / Skate 2 / Skate It maps; the very spot in the user's picture was not found.
ADVANCED EDITOR: KEYED CAMERAS NO LONGER SNAP OR SHAKE (2026-12-21, branch `replay-cam-jitter` f5a793bf, same worktree and session; user:
  "advanced replay editor, the keyframes camera movement are jittery?")
- Follow keys turned with the hips' direction of travel, which fell back to the game camera's when the skater slowed: snaps of up to half
  a turn. The heading (replay/studio subject_track.cpp) now counts only above 1 m/s, is held through stops and smoothed over 0.3 s each
  way; with smoothing 0 the hips are averaged over a centred 0.2 s each way, so Orbit, Follow, Tripod and Head keys no longer copy every dip.
- Measured on hidden runs of clip_ride: Follow's largest eye step off its line 377 -> 22.5 mm, Orbit's 31.9 -> 11.4 mm. Free keys were
  smooth. NOT checked by eye.
PHYSICS PARITY WITH THE REAL GAME, ONE TICK AT A TIME (2026-12-21 / 22, branch `physics-parity` from CE main 374ffb69, worktree
  `.CLAUDE WORKSPACES\skate3-ce-physics-parity`, side session of the CE main session; user: "look for physics difference in TU3 compared
  to ours as summit is still off"). MERGED into CE main 2007d586 (2026-12-22, user: "Merge into main"; same tree as the tested branch, so not
  rebuilt: main's dev exe is older). Not pushed, in no playtest yet.
- Method, table of every difference and the numbers: research/PHYSICS_PARITY.md (`--tu3-words` / `--tu3-force`, tools/recomp_trace_mod/tu3_words.py).
- Fixed: the velocity a landing tick reads; an extra ground update and stale body spin on take-off; pump / crouch in the state's Update; the
  ground frame of manual balance, heading, drag and pump (last tick's; a revert this tick's); truck steering on a state change; the arm layer
  held through its fade (tail grab hand 118 mm off -> under 6); the run-out clip after a dark landing picked by the way the skater faces.
- Checked: ten lines against TU3 recordings, same physics state on every tick; ten free lines, ticks in a different state 143 -> 5 (N1 137 -> 4);
  N1 at 60.94 Hz over 8 pad phases, every air on TU3's ticks 6 of 8 (main 4 of 8); ctest without world_query_candidate 264 of 264 (the long-path
  scan failed once on tu3_words.hpp, fixed and rerun alone).
- Watch: N1 at 60.94 Hz phase 0 no longer Nate-pops (TU3 does not either); Driifty's second clip lands on 421 (main 414, his video about 400).
- Branch, worktree and test build deleted 2026-12-22 (user's word). Test build for Driifty was build 936712, made BEFORE the manual frame, truck,
  revert, arm and run-out fixes.
- Open: ps2carve slide-out body up to 49 mm, 1-2 mm board pose offset in the air, the off-board start line, NPC skaters' truck re-steer. Not
  checked: feel by hand, online, old demos / TAS files. In skate 3 cpp main too: 762067f4 (2026-12-22, with truck-drive-lag; 301 -> 4 ticks).

ONLINE: ARROWS AND SCORING BOXES WITHOUT THE CAREER CATALOGUE (2026-12-21, branch `s2-boards-mq-hair-colour` from CE main 374ffb69,
  worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "scoring boundairies for some people on online dont work
  they work on PP tho", "Box isn't drawn", "it only happened for 2 people i know of"; no log from either)
- The only difference found between the two draws that depends on the PC: main.cpp loaded the indicator textures (trail_textures, without
  which draw_indicators draws nothing) only with the career's challenge catalogue up, or in a Party Play scene. A game whose catalogue did
  not build (log: "MISSION_CATALOG retail build failed") had no arrows and no boxes online, both in Party Play. Every scene loads them now.
- The log's `ONLINE_CHALLENGE scoring boxes drawn N` now says if the switch is on and if the textures are missing.
- Checked: ctest 265 / 265 (build\game Release); a two-player round on the local 0.3.8 server (ots_univ_01_ol, one player started with no
  catalogue, `--mission-bundle none.s3mission`): CE main's exe draws that player no arrow and no box while its log says "scoring boxes
  drawn 1", this branch's draws both (pictures).
- NOT proven to be those two players' cause: if they saw the blue arrows online it is something else, and their next log says which.
- MERGED into CE main e97c7317 (2026-12-22, user: "Merge it"; first build together with physics-parity: clean, ctest 266 / 266), not pushed. Not in playtest 125727.
EDIT SKATER: THE HAIR COLOUR ON MARQUEE CUTS (2026-12-21, branch `s2-boards-mq-hair-colour` from CE main 374ffb69, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "make it so the hair on marquee can be recoloured")
- A marquee cut's program (default_hair) has no colour input, so the Hair colour changed the brows and the beard only. Now a cut is an
  item tinted whole: a colour picked for it tints its map, greyed first (assets::marquee_hair_to_grey) so black hair takes a light colour.
  A preset's name in the record is not a pick: skaters from before keep the pro's colours, unless their hair colour was a hex one.
  Left from the first swatch brings the cut's own colours back. research/CREATE_A_SKATER.md "The Hair colour on a marquee cut".
- Checked: foreign_cosmetics_tests (the tint line, a preset's name, the greying); the greying on all 35 cuts' maps by eye; ctest
  265 / 265 (build\game Release); 12 cuts in the game's own skater preview, own colour + blonde, red, blue, white, dark brown (pictures).
- Known: Big Black's "hair" is a chain, Lizard King's has a moustache and goatee: both take the colour. Pure black strands stay dark.
- NOT checked: the colour row's left-from-the-first step, an online peer on an older build (it takes the line and tints the cut's own
  dark map).
- MERGED into CE main e97c7317 (2026-12-22, user: "Merge it"; first build together with physics-parity: clean, ctest 266 / 266), not pushed. Not in playtest 125727.
RENDER: THE MAP'S BLENDED TRIANGLES AFTER THE SKATER AND THE BOARD (2026-12-21, branch `blend-after-skater` from CE main 50c9cdfd,
  worktree `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user, with a picture of a parked car: "render bug still, exists car
  tires seem to skip depth checks like players board is behind the wheel and you can still see it")
- Cause: vk_renderer.cpp drew the map's blended set (alpha mode 2, no depth write: a car's tyres with their alpha edge, glass, water)
  inside the world pass, BEFORE the skater and the board, so a board behind a tyre was drawn over it afterwards. Now that pass is drawn
  after the board (the world's view projection, vertex buffer and push constants restored, unculled as map.frag expects), so blended
  surfaces cover what is behind them, as opaque ones do. The DMO ghosts and park foreground items keep their place.
- Checked: a tick-paced still at University's spawn (follow camera, skater in view), CE main's exe against this branch's: 0 px differ.
  ctest 265 / 265 (build\game Release).
- NOT checked: the parked car itself (no car found near a spawn; the user checks it in game); blended surfaces in front of the skater
  (glass, fountains, glow cards) now cover it, as they should, unseen in a picture.
- MERGED into CE main cd500260 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
CALPLEX BEARD: THE USER'S BEARD MODEL AS A PROPS ITEM (2026-12-21, branch `beard-prop` from CE main 6e93b6ce, worktree
  `.CLAUDE WORKSPACES\skate3-ce-beard-prop`, side session of the CE main session; task: "Make the beard model in ... beard model.blend a
  prop cosmetic ... so a skater can wear it in Edit Skater"; user: "render a proper preview image make into a SCE called Calplex Beard")
- Started fresh from CE main, not on the shelved `marquee-beard-prop` (504f2723: Chris Haslam's marquee beard in game code; this is
  the user's own mesh, so a pack, like the CE Props). research/modding/CUSTOM_COSMETICS.md 2c "the beard".
- Pack (outside the repo, as ce_props): `Custom textures\models\Calplex Beard.sce` + `calplex_beard_pack\`, made by
  tools/blender/cosmetic_props.py (Blender 5.2) from the .blend + `beard_spec.json` beside it: "Calplex Beard" in Edit Skater >
  Accessories > Props, one entry per gender. The user installs it (launcher Import SCE + tick); nothing was put in their game folder.
- cosmetic_props.py: `"under": "Head"` weights an item only from that joint and the ones under it (the beard's hanging part was on
  Spine3 / the shoulders: now 88-96 % Jaw). main.cpp: `--cosmetic-thumbnail-size N` (HOST diagnostic; default 256) for the 512 pack picture.
- Checked: build/game Release clean; ctest -E world_query_candidate 265 / 265; the game's pack check and the launcher's (0 warnings); hidden dev-exe runs on the
  default skater: front / side / back head shots of both genders (sent to the user), Props grid: the tile first, A wears it.
- NOT checked: riding / animation with the beard (jaw-follow measured on the weights only), with a hat or hood, online; the Blender kit
  add-on's SKIN weights (kit.py) would put a beard on the neck the same way (not changed).
- MERGED into CE main 64691492 (user: "merge its code changes into main"; build clean, ctest 266 / 266), not pushed. The pack itself
  (Calplex Beard.sce) is in build-dist\Distributable mods (git-ignored), not in the repo.
STUMBLES AND BAILS AS SKATE 3: DARK CATCHES NO LONGER TWIST THE SKATER, BAILS OUT OF A STUMBLE NO LONGER LAUNCH (2026-12-22, branch
  `bail-physics2`, side session of Core: S3CE; user: "do a deep dive and repair on the bailing physics and the tripping when landing in a dark
  catch like it feels like wrong and sometimes in bails your far more likely to shoot off instead of just bailing normally"). research/BAILS.md
  section 9 has the TU3 code addresses, the recordings and the before / after tables.
- Dark catch: a stumble's direction was measured from the board's sideways axis in animation space, so it hung on the compass direction the
  skater rode in (clips 85-179 deg off, some turned into full bails). It is the skater's own forward now, as TU3: 3-5 deg in every direction,
  the same as the real game on the same pad line (8 landings). The 2026-12-12 exception for dark landings (`dark_runout`) is gone.
- Launches: a stumble steps up a ledge with its whole speed turned upward (TU3 too). When it became a bail there, the rag doll kept that
  speed. TU3 starts such a bail within 2 m/s of the walking velocity (82D3B748 -> 82BE75B0); the port never passed that velocity on. Rise
  1.9-2.5 m before, 0.2-0.4 now, 0.2 in TU3.
- Also live now: the run-out's off-board launch (Update5) and its publication 82DB6E18, which the jump-out choice reads.
- Checked: ctest -E world_query_candidate 266 / 266 plus online_play_pose run directly; wipeout_rust_tests has three recorded TU3 bails, the
  off-board test 48 headings. Until the first on-foot tick eleven scripts match the old build tick for tick (landings, grinds, dark
  slides, bails while riding, so their Hall of Meat scores). The user's mods change nothing.
- NOT checked: by hand; Hall of Meat rounds bailed out of a stumble (they start slower now); TU3's bails out of grinds, plants and
  movable objects. The Rust port has the same wrong axis.
- State: pushed to main.
ONLINE ASKS A PLAYER STILL CALLED "SKATER" FOR A NAME (2026-12-21, branch `online-name-prompt` rebased on da8ba46f, side session of
  Core: S3CE; user: "add a thing that says when u go to first play online that if there name is skater it prompts them to change it")
- Going online with no name of your own (empty, not valid, or Skater in any case) opens the game's text entry first: "Pick a name
  other than Skater (type or D-pad)". Keyboard types it, the D-pad spells it. A saves it (config.ini online_name, as Edit Skaters'
  Change Name) and signs in with it; an empty name or Skater keeps the prompt up. B = signed out, back at the menu with the
  sign-in's own cancelled popup; the next online pick asks again. research/ONLINE.md "Still called "Skater"".
- One gate, Session::sign_in (online_play.hpp): the Online Challenge Map row, a map opened signed out, and the straight-online launch
  options. The rule is net::own_nickname (online/src/protocol.cpp). Test aid: --menu-input padbtn= takes UP / DOWN / LEFT / RIGHT.
- Checked: build\game Release (worktree) clean; ctest -E world_query_candidate 267 / 267 (online_net has the name rule). Hidden games
  with scratch profiles against a dead local address: typed, pad, B and again, launch with online_challenge, a 16-letter name, a
  player called Rob (never asked), a run without popups (Skater, as before).
- NOT checked: by hand with a real keyboard / controller; another player seeing the name on a live server (the connect line has it).
- State: pushed to main.
ONLINE DEATH RACE ON SKATE 3'S OWN SCRIPT, HALL OF MEAT'S RETAIL BATTLES (2026-12-21, CE main; side session of Core: S3CE; user: "i want you
  to do a full sweep and implementation of both the hall of meet and deathrace game modes online pls ask any clarifying questiosn").
  research/ONLINE_HOM_DEATHRACE.md has the sweep, the user's answers (retail's script; both Hall of Meat lists, retail first; retail
  rules only; up to 8 players) and what was built.
- Death Race: retail's 11 online races (race_univ_01..04, race_indu_01..03, race_dwtn_01_ol / 02 / 03_ol, Danny Way's) run on TU3's
  race_shared under this port's own key, so Community Edition players only: grid, gates, places, rematch and the race times table.
  The Skate 2-graph race stays behind `--online-skate2 ...race`.
- Hall of Meat: with Skate 2 data the retail battles no longer leave the list; the spots shared with Skate 2 PC follow under their own
  heading. The round scores bone + bonus, as Party Play and the HUD (it sent the bone score alone).
- Scoring and HUD check (user: "can u pls overlook the scoring system and hud for hall of meat and deathrace pls"; section 7 of the note,
  from TU3's code): the race's places and gaps are live and follow Skate 3's rules (leader "--", others "+gap", a finisher's time; they
  stood at 0:00.00); race times in hundredths, DNF without one (online); all 8 players get a board row in every online mode (was 6);
  the online Hall of Meat bail screen has its bonus rows (speed, drop, air, duration, rotation). Hall of Meat's scoring was right.
- Death Race gates after the user's own test race ("some of the gates for the deathrace are floating"; section 8 of the note): a gate
  now fills its trigger box as Skate 3 (and the career race here) does, in the ribbon and colour the script gives it (finish red); a
  landed trick no longer stops the race script's handler (missing StartTick); a deleted group's gates go with it.
- Hall of Meat's screen effect and bones x-ray (user: "u need to add the hom screen effects and the blones xray effect"; section 9 of the
  note, from TU3's code and data): on a bail the picture goes blue with the score or the seconds, pinches at its edges and flashes red
  when a bone breaks; the hurt bones show through the skater (white sprained, red broken) with Skate 3's sound for each. On in every
  Hall of Meat game (online, Party Play, career, custom maps) and free skate's Hall of Meat mode; the broken-bone slow-motion camera
  now follows the same rule online and in the career.
- Checked: build/game Release clean on the merged tree (origin a758ca09); ctest -E world_query_candidate 267 / 267 (new:
  online_death_race_eight, online_hall_of_meat; online_challenges_lab now plays the races too). Two hidden games on a local 0.3.8 server
  (throwaway key): race_univ_01 to the race times table, both games on the same round ticks, places 1 / 2; hom_univ_01 three rounds, a
  scored bail every turn, the same results on both, rematch. Both run again after the HUD fixes, screenshots looked at; the race board of
  eight by skate3_hud_colour_check (run by hand).
- Checked, the screen effect and the bones (2026-12-22): two-game battles for the picture; the bones, the red flash and the switch-off on a
  replayed copy of the user's own 81,521 bail (--demo-play, SKATE3_TEST_HOM_MODE=1; the score came out the same), all 58 joints found with
  no bind difference; --validation: only the older 3D image layerCount message; about 0.3 ms a frame. hom_bail_bonus also loads the
  bones and finds every bone's sound record. The scripted throw (SKATE3_ONLINE_TEST_BAIL) hurts no bones, whatever its speed.
- Fixed after the first push (d3a858e5): the bone sounds were silent. Their records' sound is in the Hall of Meat bank (HOMTrigger), which
  the port's menu sounds did not read (pause_menu_host.hpp dispatch_sound); the bank is one of Skate 3's five sets at random now, not
  always HOM_Set_1. Checked on the same replay with its sound recorded (--audio-out wav:): one crack, at the first bone; all five sets'
  sounds 24..26 are audible through the same path. ctest 267 / 267.
- Played by the user (2026-12-22, online against a test client, an 83,322 bail with the bones, the flash and the crack): "brilliant".
- NOT checked, the same: career / Party Play / custom map bails on screen, a side by side with the console.
- Open: the Replay Editor on a Hall of Meat demo shows the bonus rows' points beside the wrong labels (the file is right: all rows appear in
  one frame there, one by one in play); the career's Hall of Meat challenges still have no bail score screen (main.cpp, hud_homscoring).
- NOT checked: by hand beyond one race the user rode against a test client; more than two games at once (eight racers only in the lab); a player leaving mid-race; the list with Skate 2 data
  (shared heading) on screen; the official server. Not drawn: the race finish camera.
- The Rust port is at 0.3.9 upstream; this client speaks it since 2026-12-23 (first entry).
- State: pushed to main.
DEMOS CARRY WHO RECORDED THEM, SEALED; A PRIVATE READER (2026-12-21, branch `demo-owner-id` from CE main 3f69096e, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "make demo files include id that is sent off to servers normally get
  so we can catch people who are cheating in party play, make a local exe file drag it on gives the hwid and username ... private tool")
- Every run's history header gets `owner <hex>` (main.cpp before history.begin): the online name and the machine's hardware IDs
  (online::hardware::local(), the digests the sign-in sends and hwid-bans.json holds), sealed to the moderators' public key
  (online/demo_owner.hpp: X25519 + HKDF + ChaCha20-Poly1305, the online library's own code; fresh per run). Every clip of the run carries
  it; a re-saved demo keeps its recorder's line; the seal covers it; older builds skip it.
- Reader: online/tools/demo_id.cpp -> skate3_demo_id.exe, copied with its secret key (demo-id.key, made with --new-key; NEVER in the repo)
  and a README into CE main's build-dist\demo-id (private)\ (ignored). Drag demos on: name, IDs, ban match if hwid-bans.json is beside
  it, a paste-ready ban entry. research/DEMO_FILES.md "Owner line".
- Checked: online_net_tests, demo_file_tests; a hidden Party Play 1-Up (--online-name DemoIdTest) saved a PB demo whose owner line the
  tool read (DemoIdTest + 2 IDs); a ban file holding one ID read "BANNED already". ctest 265 / 265 (build\game Release).
- NOT checked: an online-session demo (same header path); the server's real hwid-bans.json (the tool reads the format moderation.rs
  writes). docs/DEMOS.md does not tell players demos carry this (the user's call).
STREET LAMPS FROM A VOLUME, THE SKATER'S LAMPS; SKATE 2 AND SKATE IT UNDER DYNAMIC LIGHTING (2026-12-21, branch `lights-perf` from CE main 9998c581,
  worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user: "the lights driiftys added drop your fps
  by near 100-200fps depending on the area theres gotta be a better way", "skate 2 ... rendering is like so much worse after the
  shader rewrite", "so measure before and after with skate 2 lights as thats where its heavyest", "Do the skater with a
  comparison photo")
- Skate 2: with Dynamic Lighting on its programs kept the baked light's colour (the chromaticity map), the shade's blue under
  any sky. They read a neutral colour while Dynamic Lighting lights the pixel (tools/generate_world_shader.py bridge, map.frag
  s3_world_s2chroma_*): the spawn's ground 65 / 77 / 98 -> 72 / 72 / 73 (66 / 66 / 65 before the rewrite). research/SKATE2_WORLD.md 3g.
- Skate It (found on the way): with Dynamic Lighting on every level drew grey; it keeps its colour table's colour now.
  research/SKATE_IT_WORLD.md 7.
- Street lamps: their light on the world comes from a volume drawn once a frame (lamp_volume.vert / .frag; map.frag
  host_lamp_volume) where each pixel looped over every lamp in reach. It is read per cell of the lamp grid, in the cells in view
  with 6 lamps or more, and only in frames where that saves more than filling it costs. 1440p, lamps on, GPU ms a frame, old
  loop -> as built: University spawn 3.15 -> 2.87 (317 -> 348 fps); Skate 2's densest places (user: "measure before and after with
  skate 2 lights as thats where its heavyest") 2.46 -> 2.21 (407 -> 453 fps) at (236, 361); DownTown's and Skate 2's spawns keep
  the loop (no change). (The place first reported as Skate 2's densest, (418, 319), has no ground: the skater fell in a loop
  there with nothing else in the picture, so "the whole lamp cost is the skater" was not of real play.) The
  frame block and the lamp functions moved into renderer/shaders/frame_block.glsl and host_lamp_reach.glsl (both shaders include
  them). research/PERFORMANCE.md 23 has the measurements, what was tried and dropped, and what is left.
- The skater's lamps (map.frag host_dynamic_lamps / host_lamp_far, lamp_volume.frag parts 4 .. 6, vk_renderer.cpp build_lamp_grid
  / fit_lamp_volume): his pixels walk only the lamps that can reach his bounds, read no highlight inputs where none does (both
  exact: same file as before), and while 8 or more lamps beyond his 4 strongest reach him they keep per-lamp light for those 4
  and take the rest from the volume (a slight tint on him at the University's densest lamps, 2.8 % of the frame's pixels over
  2 of 255, the most 37; next to nothing at DownTown's and Skate 2's). Old way -> new in one run, the skater on the ground:
  University's densest lamps 3.20 -> 2.90 ms (313 -> 344 fps), DownTown's 3.31 -> 2.91 (302 -> 344), Skate 2 (298, 897) 3.11 ->
  3.00, Skate 2 (236, 361) 2.17 -> 2.04 (461 -> 490), University spawn 2.92 -> 2.81, DownTown spawn unchanged.
- Switches: SKATE3_LAMP_VOLUME=0 / ab / all / world, SKATE3_FORCE_OFF_AB=<hex>, SKATE3_LAMP_PARTS_AB=<bits> (4 / 8 / 40 the
  skater's three changes the old way, + 100 in every window); SKATE3_LAMP_STATS=1 also lists where a map's lamps stand closest
  and how many reach the skater. A spawn for a measurement is a place only if the log's `WORLD arrival grounded at` changed
  its y and no ROUND_RESPAWN follows.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265 (CE main c16e5627 merged in). Tick-paced stills against
  the builds before: University by day on the user's settings, Skate 2 with the mods off and DownTown's spawn by night are the
  SAME FILE; the University spawn by night differs by at most 2 of 255 in a few pixels (the world's lookups regrouped). The
  world's volume against the old loop at night: University 0.2 .. 0.27 of 255 a channel on average (2.7 % of the pixels over 2),
  from 22 m up 0.2 .. 0.34, Skate 2 (236, 361) 0.03. The skater's lamps old way against new: research/PERFORMANCE.md 23. No
  validation message in any run. Pictures for the user: side-session notes `skater-lamps-before-after-*.jpg`.
- Not checked: by hand with a pad, so nothing in motion (the skater's far lamps ease in over 30 frames; his 4 per-lamp lamps
  change as he moves); the launcher's tests (untouched); AMD / Intel GPUs (the fill draws a 3D image's layers from one draw, six
  ranges of them as six targets: a device without shaderOutputLayer or with under 6 colour targets keeps the loop); the
  volume's look on a custom map and in a skate.Park; other dense places than the ones measured.
- State: merged into CE main 2026-12-21 (the user: "Merge it"), not pushed. Test folder (made before the merge): `.TESTING BUILDS\Skate 3 Community Edition - Lamps and
  Skate 2 Lighting`, build 912234 (the user's game data copied in, updates off; its hidden smoke run exited clean).
SKATE 2 MAP NO LONGER CRASHES ON INTEL / AMD GPUS (2026-12-21, branch `skate2-bank-width` from CE main 3b938d21, worktree
  `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user: "ive got reports from 2 users now that loading into skate 2
  crashes there game", tester log on an Intel N95 / UHD Graphics: `vkCreateImage(texture) failed (VkResult -1)` in the map's textures)
- Cause: the world material bank (`__native_world_inputs`, 96 words a material) was 256 texels wide, so San Vanelona's 43,725 materials
  made it 16,397 rows tall: past the 16384 that Intel and AMD take (maxImageDimension2D; NVIDIA takes 32768). Now 1024 wide
  (viewer/src/retail_world.cpp both banks, renderer/shaders/map.vert's 7 texelFetch reads); the words are linear, so nothing else moves.
- vk_renderer.cpp: a texture bigger than the GPU takes now fails naming it and its size, instead of the driver's out-of-memory.
  The NATIVE_WORLD line prints the bank's size.
- Checked (hidden, scratch profile, build/game Release on NVIDIA): San Vanelona loads, `input_bank=14816 (1024x4084)` (4100 rows after
  the visual map's copies), SHUTDOWN clean, validation_messages=0. ctest 264 / 264 (worktree tree, configured before local / private).
- NOT checked: on an Intel or AMD GPU (none here).
- MERGED into CE main bee1e5d1 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
EDIT SKATER: A MARQUEE CUT UNDER A HAT (2026-12-21, branch `marquee-hat-hair` from CE main 25260063, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "is it possible to use the same deforming target the backpack uses to
  stick the mesh to the body to get like the skate 1/2 MQ hair to always go under the hat", "build it get screenshots of loads of
  different ones")
- A marquee cut has no hat cut, so under a hat that asks for hat hair the skater lost it (Correct's fallback). Now Correct keeps it
  (create_skater.cpp CorrectHair) and the live skater presses it in under the hat as worn (`assets::fit_hair_under_hat`, run in
  cas_live_skater.hpp after the backpack fit; by hair + hat + head): squeezed along directions from the skull's middle into the room
  under the hat less 4 mm, layers in order; over the band's 15 degrees the squeeze fades to none at the edge, under the band the cut is as
  it is (user, of a fringe left with skin bare under a beanie: "by the edge smooth it through ... as long as it's clipping on the
  underside"). Hats asking for no hair (Skate 3's folded and bobble beanies) still take every cut off, as retail does.
  research/CREATE_A_SKATER.md "A marquee cut under a hat".
- The cosmetic picture tool waits for a shader set to finish compiling before a picture (user: "its cause the shader aint compiled");
  new HOST diagnostics SKATE3_PREVIEW_HAT=<picture name>, SKATE3_PREVIEW_LIST=1, SKATE3_NO_HAT_HAIR_FIT=1, SKATE3_HAT_HAIR_EDGE=<bins>.
- Checked: foreign_cosmetics_tests (synthetic cap with an opening). Pictures: the 33 men's marquee cuts under 14 hats (Skate 3 fitted
  cap, backward, New Era, two beanies, bucket, helmet, fedora, five panel, castro; a Skate 2 cap; three marquee hats), front and back,
  and the 2 women's under the women's cap (session notes hat-hair\). ctest 265 / 265 (build\game Release).
- NOT checked: in a real game session / online (the same build path); Skate 1 / 2 cuts are unchanged (they have their own hat cuts).
  Known look: very dark short cuts (ai skater 08, Ray Barbee) show as a flat dark band at the nape under a cap.
- MERGED into CE main 3b938d21 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
CUSTOM PHYSICS: THE HOST LETS REALISTIC MOD PLAY ONLINE; PARTY PLAY STOCK (2026-12-21, branch `custom-physics` from CE main c16e5627,
  worktree `.CLAUDE WORKSPACES\skate3-ce-custom-physics`, side session of CE main; user: "add a host option where people can allow custom
  physics, still force physics modes in party play, so people that want to play with realistic mod on online can but host has to allow
  it", "add it to wispps server", "Stock in Party Play", "make it so this still works with the current server version and will just
  show up when the server updates and allows it")
- Server side (needs Wispp): Rust port branch `custom-physics` (34d5355 + 9e6d11c on upstream 0.3.9 3fdf82a, worktree
  `.CLAUDE WORKSPACES\skate2-custom-physics`, not pushed): challenge option CUSTOM_PHYSICS = 3, the game's, any phase, told to every
  joiner (off too); the moderation panel's new Client column (Skate 3 / Skate 2). cargo test -p skate2-net --lib 180 / 180.
- CE: Host Actions gets Allow / Disable Custom Physics (between Make Session Private and the lobby code) only once the server has said
  the option's state; on today's server there is no line and play is stock. realistic_sync: in a game the Realistic Mod's request when
  the host allows it, else stock; Party Play: always stock (the scene, from its first tick). research/ONLINE.md "Custom Physics",
  research/modding/REALISTIC_MOD.md, docs/MODDING.md "Recordings and online". Test aid env SKATE3_ONLINE_TEST_CUSTOM_PHYSICS=<s>.
- Checked (hidden runs, local servers, test names): two games on the custom-physics server: the host stock until it allowed (its
  --realistic tuning on at tick 623), a later joiner heard it on joining (on at tick 11); the menu line read Allow, A sent it, then it
  read Disable; on the 0.3.8 server Host Actions had no such line; a Party Play run with --realistic had no tuning at all.
  Build clean, ctest 265 / 265 (this fresh tree has no online_skate2_grafts; nothing here touches it). Shots: session notes
  custom-physics-*.png.
- NOT checked: play by hand; a change mid-round; the panel page in a browser (its unit test renders the column).
- MERGED into CE main 44f38860 (user: "ye merge and push to my fork then do the PR"; build clean, ctest 266 / 266), not pushed. The
  server branch is pushed to the user's fork (l-S4M-l/skate2-rust-port `custom-physics`); the user opens the PR to skate6743/skate2-rust-port
  themselves (a suggested body: session notes custom-physics-pr-body.md). The line shows for nobody until Wispp merges and deploys it.
PB LEADERBOARD: A 1-UP'S ROUNDS ARE SESSIONS OF THEIR OWN (2026-12-21, branch `pb-1up-rounds` from CE main 22ed79b0, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "for 1ups, pbs should do by round")
- tools/deck_viewer/main.cpp pb_frame: a 1-Up's run goes into the session "<mode>|<challenge>|<map>|round N", titled "<title> Round N".
  N is the 1up script's `vars.CurrentStartIndex` (the round's start spot, from 1; online's Round Lock pins it); a Better Party Play
  round choice plays its spot as the only one, so N is the choice. The ghost and the pause menu's PBs follow the round's session.
  research/modding/PB_LEADERBOARD.md "What a session and a run are".
- Checked: lab `--one-up-online` (1up_univ_01, 1up_dwtn_04): CurrentStartIndex 1 1 1 2 2 2 3 3 3, locked 2 throughout. Hidden solo
  Party Play 1up_univ_01, All Rounds, kickflip pad: "Round 1" 165 / 165, "Round 2" 754 / 930 / 562, "Round 3" 887 / 946 / 797, each
  ranked in its round, the ghost's run start in the round's session; `--party-round 2`: both runs in "Round 2" at round 2's spot. The
  overlay's sessions list shows the three rounds (notes pb-1up-rounds.png). ctest 263 / 264 in a fresh build tree (mods_builtin's random-weather odds check, then it passed alone twice; pb_book_units passes).
- NOT checked: an online 1-Up (same code path, round from the same variable); 1-Up runs saved before this stay in their old all-rounds
  session (no migration).
- MERGED into CE main 57ad4e29 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
ONLINE HARDENING: TWO INPUT CHECKS (2026-12-20, branch `online-hardening`, worktree `..\.CLAUDE WORKSPACES\skate3-ce-online-hardening`, side session
of CE main; user: "look over all our netcode and wispps")
- A review of the online code and of the files players share. Two changes: a `.blend` map is exported with Blender's `--disable-autoexec`
  (viewer/src/custom_map_world.cpp `custom_map_export_command`), and a glb's counts, offsets and strides are whole numbers of at most 2^32 - 1
  (assets/src/custom_cosmetics.cpp `whole`). Nothing in `online/` changed.
- Checked: build\game Release, `cmake --build build\game --config Release --target skate3_full_character_tests skate3_map_pack_tests -- /m:8`
  (BelowNormal); both pass with their new cases (full_character test 6, the `.blend` command in map_pack_tests). maps\ExamplePlaza exported by
  hand with Blender 5.2 and the new flag: "S3MAP OK", 476 triangles, as without it.
- NOT checked: the game exe was not built or run from this worktree; skate3_custom_cosmetics_tests (needs game data) not run; Blender 4.2 not tried.
- The findings and their reasons are in the session notes (online-security-audit-2026-12-20.md), kept out of the repo until a fixed build ships.
- State: MERGED into CE main ac91c07b (user: "merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
DRIFTY'S GITHUB MAIN MERGED; HIS SHIPPED GRAPHICS PRESETS LOAD (2026-12-20, CE main session, on main; user: "Merge and rebuild")
- origin/main 87d60b45 (Drifty's 10 commits since our push 6d5fc71e: shipped sky presets + Red Night + Driiftys Look, Glow Painter
  paint for Skate It / Rob's Fantasy Plaza / Parkade / Community Center / San Van, Instant Marker Teleport, the replay editor's
  retail lens + Other Fisheye row, pooled map texture memory for Intel Arc, Scoring Box walls) merged as 9998c581. Conflicts:
  HANDOFF.md (both kept); docs/MODDING.md (his Better Party Play row with Bounding Box Walls, our PB Leaderboard row without Y).
- Fix after it (modding/src/builtin_mods.cpp load_preset): `go-reflection-source` writes a `reflections` key that his shipped
  presets (and any preset saved before it) lack, so "every written key present" refused them ("Invalid preset"; mods_builtin
  "Loading the shipped Big Sky ..." failed). A preset with `live_reflections` now passes; read_appearance already maps it.
  mods_builtin passes (twice alone).
- State: on main, not pushed.
REPLAY EDITOR: OPENS ON THE GAME CAMERA (2026-12-20, branch `replay-game-camera` from CE main 2bca374e, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "make game camera the default when you open replay editor
  instead of follow camera even when youve not selected the camera type like when its like this before you edit the time line")
- replay/editor/src/editor_screen.cpp open(): TU3's OnLoaded SetupOrbitCam (a Follow Camera over the take) is left out, so the
  instant replay and a fresh edit timeline show the take's default camera, the game's. The sticks in the instant replay still
  bring up the follow camera, and the camera menu is unchanged. An unedited Game Camera clip is replaced without asking (TU3's
  check_camera_overwrite), so replay_editor_camera_tests now starts its Advanced Free key from the Game Camera.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 265 with only replay_editor_camera_tests failing (written for
  the Follow start), which passes after its update; hidden demo run: the editor's REPLAY_FRAME reads cam 3 (game), was cam 0
  (follow).
- State: MERGED into CE main 2e74b376 (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
THE OBJECT HUD (SESSION MARKER PROPS) IS DRAWN (2026-12-20, branch `marker-props` from CE main d53f4f8d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "adding props to your session marker doesnt work at all, even
  the ui doesnt popup for it")
- Off the board holding RB on a prop, the object HUD (hud2/actionoverlay2 state 4: Upright Object / Reset Objects / Add to or
  Remove from Session-Marker) was never drawn: mission_host->fill clears the entry model every frame before the menu draws,
  and the HUD set its view after the draw (main.cpp), so the overlay only ever saw `hidden`. The D-pad actions themselves worked.
  Now its params are kept (`dmo_hud_view`) and put back after the fill while it is up (a sign-up's own view wins).
- Unchanged, as TU3: the HUD shows only while a prop is grabbed / qualified (RB); Add does nothing for an Object Dropper spawn
  (null asset id, 82899F64), only its sound plays.
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (with `location-tabs-flat` on a throwaway merge); the
  old marker_bin.txt script (University bin, hidden): before, mid-grab picture with no overlay
  while the log said `DMO_HUD up`; after, the overlay drawn (Upright Object / Reset Objects / Remove from Session-Marker), the
  bin saved to the marker and back on Go To Marker (pictures: session notes marker-hud-before.png / -after.png).
- State: MERGED into CE main 47d5f630 (user: "Merge both"; build clean, ctest 266 / 266), not pushed.
CHALLENGE MAP: THE SKATE 1 AND SKATE IT TABS LIST THEIR TELEPORTS DIRECTLY (2026-12-20, branch `location-tabs-flat` from CE main
  8aaf7c7c, worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "for skate 1 and skate it you dont gotta
  list it like this where its a sub option you can just list the teleports on the challenge map list directly leave skate 2/3
  like it is tho")
- mission_host.hpp populate_map (==== location tabs ====): the Skate 1 tab lists San Van's places under its section headers
  (Spots ...) and the Skate It tab its levels, instead of one "San Van (34)" / "Skate It (14)" row to open. Skate 3, Skate 2 and
  Custom Maps tabs, and a map with one game only, as before.
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (with `marker-props` on a throwaway merge); hidden
  University runs with SKATE1_DATA / SKATE_IT_DATA on the user's ISOs (read only): the Skate 1
  tab opens on Spots / Art Gallery, Cathedral, City Hall ...; the Skate It tab on Barcelona, Community Center, Danny Way's Mega
  Park ... (pictures: session notes map-tab-skate1-flat.png / map-tab-skateit-flat.png); A, A on Barcelona travels to Skate It's
  Barcelona.
- State: MERGED into CE main 6792c1cc (user: "Merge both"; build clean, ctest 266 / 266), not pushed.
DISCORD STATUS: THE INVITE BUTTON GOES TO THE NEW SERVER LINK (2026-12-20, branch `discord-invite` from CE main e14fee6f,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "update the discord link in the RPC to link to this
  https://discord.gg/6TwX3RkGuw")
- The Discord status's button (the game's tools/deck_viewer/discord_presence.hpp playtest_invite_url and the launcher's
  launcher/backend/discord_presence.py PLAYTEST_URL) now opens https://discord.gg/6TwX3RkGuw (was discord.gg/CKrTgvYRrY); the
  game's test expectation too. The button's label is unchanged.
- Checked: skate3_discord_presence_tests passes; launcher tests/test_discord_presence.py 5 passed. The game exe itself was not
  rebuilt here (the main build after the merge picks it up).
- State: MERGED into CE main ab4d5d27 (user: "merge discord invite"; build clean, ctest 266 / 266, launcher discord tests 5 / 5), not pushed.
PARTY PLAY: THE CHALLENGE MAP IN THE PAUSE MENU SWAPS THE GAME (2026-12-20, branch `pp-challenge-map` from CE main 888e5638,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "make it so while in party play you can access
  challenge map too to swap the challenge without having to leave PP")
- The "#Party Play" pause menu's challenge column has a Challenge Map row under Restart Challenge (crossbar_menu.cpp rows()).
  In a party it opens Party Play's own map (PauseFrontEnd::open_party_map, as the Party Play row and Change Settings do;
  challenge_map.cpp): a pick opens the setup page with the party's players and settings kept, and Start Party Play travels to the
  new game and starts it there. B on the map goes back to the party's pause menu. Nothing else changed.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 265 (video_writer_tests crashed once beside the others, then
  passed alone twice); hidden University party of ots_univ_01_ol: pause, Challenge Map ("FE FE push party map"), Spot Battle,
  Arbor Ledge, its confirm, the setup page (Challenge: Spot Battle: Arbor Ledge), Start Party Play: "PARTY_PLAY travelling to
  ots_dwtn_06_ol (DownTown ...)" and the new party started there. Test aid note: while a party's ready screen is up, --menu-input
  presses go to it, not the menu (the run used --party-flag press_a=0).
- State: MERGED into CE main e14fee6f (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
OBJECT DROPPER OPENS WITHOUT THE BOARD, AND WITH ITS SOUND (2026-12-20, branch `dropper-open` from CE main 56d3a645, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "if you dont got your board in your hand or on it you cant open
  object dropper also theres a sound when you open object dropper thats missing")
- Off the board without it (a kickout, a runout, a board left behind), LB + B did nothing: flow 122's stop check and start ring
  read the board's body (main.cpp world_spawner::tick's Frame), which rolled on (no stop within 4 s) or, 30 m away, is hidden 1000 m
  up (no start spot). TU3 reads the local Actor (vt+0x10 / +0x14 / +0x18, Actor::GetVelocity 82592940). Now the Frame is
  local_skater (the board while on it or beside it, else the skater's body; LocalSkater gained `away`) and, when away, the facing
  is the skater's own animation root At axis.
- The edit entry's sound (PhonelistHUD::ReceiveInput 826682B0 mask 64: GlobalFEPlaySound 0xF338B735 before flow 121 / 122, as the
  Reset All Props row already played it) now plays on LB + B in the open world and in a park: the record is sp_object_dropper.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265; hidden University runs: the scripted kickout (ollie_kickout.txt, the skater ends standing NoBoard 5.7 m from the board)
  then LB + B (--dropper-open-at): flow 122 speed^2 0.00004, start spot, PushState(55), the dropper opens at the skater; with sound
  (--audio-out null) FE_SOUND_PLAY sp_object_dropper sample 303; standing on the board still opens at once.
- State: MERGED into CE main 352346d9 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
CHALLENGE EDITOR: MOUSE + KEYBOARD GUI, WAITING SPOTS BY SEAT, TEST / RETURN TO EDIT, PACK AS .SCE (2026-12-20, branch `challenge-maker`
  from CE main 56d3a645, worktree `.CLAUDE WORKSPACES\skate3-ce-challenge-maker`; user: "right so were gonna make this a proper gui,
  firstly hide the player character completly and put the user in freecam with WASD controls ... in the menu that currently pops up for
  challenge maker, have that allow you to pack your challenges into a SCE for distribution to other clients"). Builds on Drifty's
  Challenge Maker (73582c66, c680a75b, 7f27b511, b4abdccc). Details: research/modding/CUSTOM_CHALLENGES.md "The Challenge Editor";
  docs/MODDING.md "Challenge Maker (in the game)".
- Game Settings > Mods > Custom Challenges > Challenge Maker > Open Editor (replaces Place in World): skater hidden, free camera (hold
  right mouse: look + WASD / Q E / Shift), left the type (switching keeps what is placed; Reset Options clears it) and the key set
  (Blender / Substance / Maya / Custom: click a row, click the box, press the key; saved in the mod's storage), right what the type needs
  (Start, Waiting Spot 1-4, Scoring Boundary but for a 1 Up) with name / turn time / Save / Exit under it, gizmo on the picked one (move
  arrows, rotate ring, scale handles for the boundary only), Test bottom left (saves, Party Play with the Party Play page's picks; in
  the game Return to Edit or Esc ends it and reopens the editor where it was). S.K.A.T.E. and Hall of Meat are on the type lists now.
- Format: optional `"waits"` (up to 4, by seat; `"wait"` still written as the first) -> Host::Custom::waits -> the waiting locators'
  spawn slots. Online key adds `/waits=` only when a pack has them (existing packs keep their keys).
- Page (user, same day: "remove all of these except open editor ... also remove save and play and save"): Challenge, Open Editor,
  Delete (kept: the only way to delete one), Pack as .sce. Pack as .sce (user: "allow me to select multiple custom challenges that ive
  made, use the same kinda UI thats use for custom random selections") opens Select Random's Custom Selection card on the saved ones
  (all chosen at first; A / click choose, X all / none, Tab search); Y (Pack) names it and writes `<name>.sce` with the chosen ones beside
  the packs' folder (stored ZIP: info.json, thumb.png, mod/challenges.json; pack and challenge ids from the name). Pad Y on that card
  was not read before (its Search / Save Current did nothing on a pad); it is now.
- Editor, later the same day (user: "for the time limit in the editor, have it so i can type the in there alongside the arrows ...
  double clicking makes it change from fullscreen disable that while in the editor ... inbetween the arrows in the gimble render a
  square ... and a ball in the centre that moves around all, make the gimble lines thicker maybe like 3px wide"): the Time Limit box
  between < > takes seconds or m:ss (Enter; Esc drops it); move squares (two axes) and a centre ball (the camera's plane) on the
  gizmo, its lines drawn three wide (~3 px); main.cpp turns double-click fullscreen off while any Lamp Editor panel is up.
- Engine hooks (HOST): LampEditorPanel free_layout / shapes / lines / camera / hide_player / lock_cursor; ModPad keys / mouse_dx / dy /
  wheel / typed; ModHost party_running / maker_leave_test / maker_pack (with ids) / maker_pick_pack (maker_show gone);
  PartyPlaySetupScreen::start_at; PauseMenuHost::test_party_play / open_pack_picker (request_party_play gone).
- Checked: build/game Release clean (/W4 /WX); ctest -E world_query_candidate 264 / 265 (mods_builtin's random-weather odds check
  failed once under -j 6, passed alone twice); challenge_packs (seats written / read back, Pack as .sce's ZIP). Hidden University runs
  (--challenges-dir scratch): the editor opens (debug camera, skater hidden), Reset Options, type switch, start + 2 waiting spots +
  boundary placed by clicks, saved (file: wait + waits + spot), screenshot looked at; Test: saved, Party Play with the page's picks (1
  player, Better Party Play), travelled, the box and 3 start / wait locations placed, its ready screen came up. After the page trim
  and the Pack card: build clean, ctest -R "challenge|mods" 22 / 22 (challenge_packs: packing only the chosen ids); after the time box /
  gizmo squares and ball / fullscreen switch: build clean, the same 22 / 22. Not seen in a game: the gizmo's new handles, line width
  and the typed time.
- NOT checked: Return to Edit / Esc back into the editor (the user's game started before that run); by hand: WASD / mouse look,
  orbit / pan / zoom drags, gizmo drags, key capture (hidden runs have no real keyboard or mouse); a packed .sce through the launcher's
  Import SCE (only the unit test's ZIP checks); four players on four seats; online with seats.
- Pack card in a game (hidden University run, dev exe, two scratch challenges): the trimmed page's Pack row opened the card (2
  challenges), A left one out, pad Y opened "Name the Pack", accepted -> the .sce held only the chosen one; screenshot of the card
  looked at ("Pack as .sce: 1 of 2 Chosen", the left-out one dim, A Choose / X Choose All / Y Pack / B Back). Its "Packed: <whole
  path>" note ran past the page's edge: now "Packed: <file> (in <folder>)" (follow-up commit on `challenge-maker`).
- Follow-up (user: "make it so the dot to move shi in the gimble is to the plane kinda how blender has the snap base thing to faces
  other wise its extremely hared to tell where they are cause the gimble has no depth cues"): the gizmo's centre ball snaps the item
  onto the collision under the mouse (ModHost::raycast, as placing; the boundary stands on it; over the sky it stays), was the plane
  facing the camera. Then (user: "also the scale gimble is missing the squares and centre circle too"): the scale gizmo has squares
  (two of the box's axes) and a circle round the centre (all three), sized by the mouse's screen distance from the centre. On
  `challenge-maker`, merged in 62f548f0.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Challenge Editor` (CE main checkout), build 851481 = `challenge-maker`
  f9631a16 (CE main 8aaf7c7c + the Packed note fix + the ball snap / scale squares and circle; refreshed in place: 642146, 487344,
  851481; the user's own state there - challenges made while testing, profile, PBs, config.ini, mod-data - checked byte-identical
  after each; My version's data NOT copied over it again). sce-release-851481.sig beside it. No hidden run of its exe.
- Hidden runs (dev exe, after f9631a16): the ball drag took the Start to the ground under the mouse (301.1, 75.0 -> 295.9, 74.0);
  the move gizmo's squares / ball drawn; with vk=S on a placed boundary the scale gizmo's circle and squares drawn (screenshots looked
  at). Not dragged in a run: the scale squares / circle (the measure is the mouse's screen distance from the centre).
- State: MERGED into CE main d53f4f8d (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not yet seen in a game: the typed time, the fullscreen switch, Return to Edit, a launcher import of a packed .sce. The Packed note fix and the gizmo follow-up (c2375821) MERGED into CE main 62f548f0 (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
PB LEADERBOARD: ALWAYS EVERY SESSION; NO Y SWITCH, NO VIEW LABEL (2026-12-20, CE main session, on main; user: "remove the this session
  for PB, just have it be all sessions constantly and remove the text saying all sessions")
- viewer/examples/pb_overlay.hpp: open() with no key shows every session (it no longer picks the session being played); a key (the
  Party Play map's session rows) shows that session's runs with B back to every session. Action::switch_view, its Y hint / mouse
  button and the "ALL SESSIONS" / "THIS SESSION" header label are gone; Links::session too (pause_menu_host.hpp no longer sets it;
  set_pb_state still keeps pb_session_, now unused). The --pb test command "y" is gone (main.cpp). Crossbar PBs helper: "every score
  of each session". docs/MODDING.md PB Leaderboard row updated.
- Checked: main build clean, ctest -E world_query_candidate 266 / 266. Not looked at in a run.
- State: committed on CE main, not pushed. No playtest has it yet.
ONLINE: A CE SKATER'S POSE GOES OUT AS OFTEN AS THE SKATE 2 PORT'S (2026-12-20, branch `online-pose-rate` from CE main ea256717,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "write up from wispp make online look better",
  Wispp's SKATE3_ONLINE_POSE_RATE_FIX.md)
- Change 1 (the main one, as the Rust port's online_tick_frame): while this game's skater plays a round a run spans
  PLAYING_INTERVAL (2) ticks, not 3; while the others watch it (Online.SwitchCamera last named this game's player: a turn
  game's own turn) every tick carries the pose and camera, 60 a second instead of 20. online_challenge.hpp Host:
  local_plays() / local_followed(), camera_player_ starts at -1 (none until SwitchCamera); online_play.hpp Session:
  set_local_round, `sample` in send_local (pose, twist, camera, still frame), the port's rule that a watched run's later
  samples carry its first tick's audio floats; main.cpp sets it each frame. No protocol, wire or server change.
- Change 2: a drawn frame that ran two or more ticks sent only its last; the live tick loop now sends each tick that another
  tick follows in the frame (online_send_between: the tick's pose from build_character_pose(1, false), its bodies and camera,
  as tas_keep_tick reads them there). The camera matrix code is one lambda (online_set_camera) for both sends.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265. Online (local server, test names, hidden): SKATE3_ONLINE_FRAME_LOG on a hidden run at ~30 fps (two ticks a frame): 4871
  ticks sent 1..4871 with no gap (before: one a frame); free roam 1 tick in 3 a sample; a solo Spot Battle: from its start
  1 in 2 (runs of 2).
  Two hidden games on the local server in a 1-Up (A hosts, B joins, turn based), each: on its own turn EVERY tick a sample,
  on the other's turn 1 in 3, 1 in 2 for a moment as a turn starts (before its SwitchCamera); 8122 / 8119 ticks, no gap.
  Not checked: by eye from another game, a Skate 2 port client watching, a real frame rate under 60 by hand.
- State: MERGED into CE main 732a3545 (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
HAWAII FIVE-UP NO LONGER LOADS TO A BLACK SCREEN (2026-12-20, branch `hawaii-five-up` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "hawaii 5 up as a 1 up is broken asf online and on pp it just
  loads to a black screen?")
- Cause: Hawaii Five-Up (1up_dwmc_01, Danny Way's Hawaiian Dream) keeps its round spots `_1up_dwmc_01_startlocator_round_1..5` /
  `waitlocator_round_1..5` only in the DLC world's own Sim stream (DLC_DW_MegaCompund's cSim cells), not in a mission group. The
  locator index Party Play and online read (assets park_world_data.cpp load_mission_spatial_index) held mission groups only, so the
  round's teleport found nothing ("PARTY_PLAY teleport: no location ...") and setup_run waited for good under the fade.
- Fix: the index also reads each DLC pack's world streams' Sim locators, after every mission group (a group's copy of a name wins).
  +58 locators, the index load 0.94 -> 1.09 s (on the party's / online round's loading worker, as before).
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (merged with `replay-sound` on a throwaway branch);
  skate3_challenge_lab --spatial: the 10 round locators were MISSING, now found; a hidden Party Play run of 1up_dwmc_01
  (2 players): both placed, the round's "Player 1 ready! Press A" over the world (was black with the HUD). Not checked: an online
  round of it (same index: online_challenge.hpp load()), the later rounds by hand.
- State: MERGED into CE main 9e140bd2 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
THE REPLAY EDITOR PLAYS THE GAME'S SOUND (2026-12-20, branch `replay-sound` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "also replays dont play audio")
- It never had any: the editor drew the recorded poses only (research/REPLAY_EDITOR.md listed audio replay as not ported).
- Now (viewer/src/replay_sound.hpp): while the game records replay frames, the audio engine's voices (rwac/audio_engine.hpp,
  before the host sources: music and the world ambience are not recorded) and the other continuous streams
  (AudioCapture::stream: AEMS / contacts / grain when they run apart) go into a ring on the recording's clock (it only runs
  while frames are captured), each captured frame's history tick marked on it. Each stream's block goes in at the time of the
  state it was rendered from (its queue's lead learnt as it goes).
- In the editor on this game's own recording (its live run, or a played demo's run; not a demo / replay loaded from its file,
  which keeps no sound): while the playhead runs at 1x forward, a stream of its own (replay_sound_output.hpp) plays the ring
  from the playhead's place, re-placed when the playhead jumps. Paused, scrubbing, slow motion, reverse: silence. Meanwhile
  the held game's world voices are gated off (main.cpp set_world_open), so the held loops no longer play under the editor;
  music and ambience play on live.
- Memory: the ring is 5 min 10 s of stereo PCM16 (~60 MB), allocated when the game first records (`shortcut:` in the header).
- Test aid: a demo launch (--demo-play) now hands the rest of a --menu-input script after "|" to the demo's scene, as a map
  travel does.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265 (new replay_sound_tests: placement within a block of the rendered time, holds, a new scene, silence outside);
  hidden demo run (University buffer demo, 22 s, music off) into a WAV: the editor scrubbed to the start and played shows the
  ride's sound again, onset correlation 0.73 / 0.83 for the two halves at the same lag (43.68 / 43.66 s: 1x, no drift); the
  editor paused is quiet. Not checked: by ear, the picture's sync measured in game, a live (not demo) ride, the Advanced
  Editor (it plays through the same playhead), online.
- State: MERGED into CE main ea256717 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
VERBOSE LOGGING'S SWITCH ON THE LAUNCHER'S GAME TAB (2026-12-20, branch `verbose-game-tab` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "move verbose out the dev tab as if you look at bug
  reports branch thats actually gone now")
- `verbose_log` is one of config.ini's own settings now (after `fullscreen`), not a `[dev]` key: the launcher sorts a key into Settings >
  Game or > Developer by its section. The game writes the key into a file without it at its start (as vsync and fullscreen); the
  launcher adds it to an older file too (game_settings_panel.py GAME_KEYS_ADDED), never a second line of it.
- Checked: the launcher's tests 297 passed; full build exit 0, ctest -E world_query_candidate 264 / 264; a hidden run on an older
  config: the key and its comment written above the first [section]. Not checked: the launcher window by hand, the launcher exe
  (not rebuilt). `launcher-settings-search` (in test-dec20, not in main) also edits game_settings_panel.py and its test: expect a
  small merge there.
- State: MERGED into CE main 6212307b (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
MODS > OTHER: LINES CLOSED UP; VERBOSE LOGGING IN THE LAUNCHER ALONE (2026-12-20, branch `other-page-tidy` from CE main 746c4d0c,
  worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "verbose logging have it as a toggle in the
  launcher only also make the spacing on the other thing closer please as its getting a bit filled")
- The Verbose Logging row is out of Mods > Other (tools/deck_viewer/main.cpp); the launcher's switch, config.ini `verbose_log` and
  `--verbose-log` stay, read at the game's start (the switch then moved to Settings > Game: the entry above).
- A settings grid taller than the screen closes its lines up to fit, text with them (pause_menu_host.hpp render_settings_grid,
  "closer lines"): Mods > Other's eleven lines a side ran about 100 units past a 720-high screen (title cut off, buttons at the
  edge); now 12 units spare above and below (lines 62 -> 51, text 0.82). A card that fits, and a page with its own line height, as before.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 264; a hidden run's picture of the page before / after (the
  session notes folder: other-page-before-after.jpg). Not checked: the mouse on the closer lines by hand, the Party Play setup page
  (it fits, so it should be unchanged).
- State: MERGED into CE main (fast-forward from 746c4d0c; user 2026-12-20: "Merge it"). Not pushed; no playtest has it yet, and
  the launcher exe was not rebuilt.
VERBOSE LOGGING AND THE SHADER COMPILE TRACE (2026-12-20, branch `verbose-log` from CE main bc94102a, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "im getting reports from people of there shader
  compile just getting stuck can you add verbose logging option in the settings and it adds like alot of debug shi we might need
  but also add in there shader compilation messages so i know what causes it")
- Always in the log: `SHADER_COMPILE` lines (the system, each set's start, what still runs every 30 s), flushed at once.
- Verbose Logging (config.ini `[dev] verbose_log`, `--verbose-log`, the launcher's Settings > Developer; its Mods > Other row was
  taken out again: the entry above): every
  library and pipeline as it begins and ends, RENDER_STATS / GPU_PASSES, a VERBOSE line every 10 s, the log flushed every second.
  research/SHADER_LEAN.md 34 (how to read a stuck log); docs/MODDING.md "Other".
- Checked: Full build exit 0, ctest -E world_query_candidate 264 / 264 (the config key's round trip is in other_settings_tests; the VERBOSE line then moved out of the controllers' block, main.cpp only, and the dev exe was rebuilt); the launcher's test_game_settings 5 passed. Cold hidden runs at University (640 x 360, mods off, a shader salt each): the plain log has 6 SHADER_COMPILE lines (the system, four starts, one still-running at 30 s) and no VERBOSE or RENDER_STATS line; with --verbose-log 189 SHADER_COMPILE lines, 5 VERBOSE, 15 RENDER_STATS; a third run switched the row on through the menu (OTHER verbose logging on, a VERBOSE line 10 s later, verbose_log = on written into its config.ini). All exit 0, validation 0.
- Not found: why testers' compiles stick (none reproduced here). Next: a tester's log with Verbose Logging on.
- State: MERGED into CE main (fast-forward from bc94102a; user 2026-12-20: "Merge it"). Not pushed; no playtest has it yet: the
  testers get it with the next playtest build.
SKATE.PARK STYLE "APPLY TO ALL" NO LONGER SOFTLOCKS (2026-12-20, branch `park-material-all` from CE main bc94102a, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "choosing an objects material and selecting "apply to all" softlocks the game"). MERGED into CE main 5d42a364 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- The quick menu's Style list: X applied the style, then returned true. For a RetailScreen that means "leave", but TU3's ReceiveInput 1
  only means "handled", so the host popped the screen without closed(). The editor stayed in mode 6 and ignored every key. Now X applies
  to every held or grouped piece and the list stays up, like the colour grid's X; B keeps the applied style (pause_submenus.cpp).
- Checked: a hidden StartPark run (catalogue, hold a quarter pipe, Properties, Style, preview Industrial, X, B, B, X). Before the fix,
  "FE pop overlay" came at X and every later key read mode 6. After it, the menu stays until B and the editor answers the last X (mode 2).
LAUNCHER SETTINGS SEARCH; COSMETIC BUILDER AND DEVELOPER MODE ALWAYS ON; BUILDER DEFAULTS TO THE GAME SHADER (2026-12-20, branch
  `launcher-settings-search` from CE main bc94102a, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "in settings in the launcher add
  a search make it index everything also make the cosmetic builder and remove devoloper mode toggle and just have it on always like dont
  even put in the config just force it always to true in the code", "ye always have the cosmetic builder there also have the default
  cosmetic builder be the game shader not the pbr one"). MERGED into CE main e1324c92 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- Settings: a "Search settings" box over the tabs (main_window.py _search_settings, widgets.py filter_setting_rows). It matches a row's
  name, description, config key and choices, hides emptied cards, section titles and tabs, and switches to the first tab with a match.
  GameSettingsPanel applies it again after a config.ini reload.
- Developer mode is gone from the launcher (no toggle, no settings.json ui.developer_mode, no --developer-mode passed). Cosmetic Builder
  and Export Assets are always in the sidebar; the Developer tab keeps the [dev] settings. The game's PauseMenuHost::developer_mode() is
  true in code (Ctrl+C item codes in Edit Skater); --developer-mode is still accepted (a no-op).
- Cosmetic Builder: a new item's Shading is "Game's own shader" (BuilderItem.shading = "game"). Packs and projects made before keep theirs.
- Checked: launcher pytest 297 passed offscreen plus the window-size test on the real platform (it fails offscreen on CE main too: no
  fonts). New tests cover the search and the default; the developer-mode tests are now "always there". Picture: the "fps" search leaves
  Game with its four rows. NOT checked: the launcher exe rebuilt (build.bat), or the game run with the new flag.
"SAVED YOUR PB" SHOWS OFFLINE TOO (2026-12-20, branch `pb-notice-offline` from CE main bc94102a, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "saved pb text thing only works in online you need to render the chat box to show it just dont allow the user to type in it while
  you in party play"). MERGED into CE main 9d7e7e3b (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- The PB auto-demo's line went to the chat box only in an online game, otherwise to the event log movie, which never showed. It now goes to
  the chat box everywhere (main.cpp finish_saves). The chat box is drawn offline too; typing still needs the online server's chat, so
  nobody can type in it in Party Play. The online code cleared the chat box every frame while online was on and no game was running; it
  now clears only when a game is left, so an offline line stays.
- Checked: a hidden University run with SKATE3_TEST_PB_DEMO=300 shows "Saved your PB: Test PB" at the top left (its demo was deleted
  after). NOT checked: an online session left and rejoined (the clear on leaving).
GRAPHICS OVERHAUL: THREE REFLECTION SOURCES, SIDE BAR; WEATHER: SIDE BAR, WEATHER FADE (2026-12-20, branch `go-reflection-source`
  from CE main bc94102a, worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "pick between our
  new cubemaps the games old ass cubemaps and live reflections", "make it so the graphics overhaul shows up as a side bar and hides
  the overlays so you can see the game when changing it", "do the same with weather please, and allow the user to toggle fade
  between weathers in the weather settings")
- Reflections row (Enhancements, Water): Live / Baked Cube Maps / Game Cube Maps. Baked: no live cube, the baked probes over the
  game's cube maps where the map has a pack. Game: the game's cube maps alone, no probes, wet ground reflects the sky without the
  screen trace. research/modding/LIVE_REFLECTIONS.md "The three sources"; docs/MODDING.md.
- Side bar: `HostSettingsScreen::side_bar` (Graphics Overhaul's and Weather's pages): the retail list at the left edge at three
  quarters of its size, the pause blur and dim left out (pause_menu_host.hpp), the mouse's boxes moved with it (apt_move_drawn).
- Weather Fade (Weather page, On by default): Off settles a changed weather at once (WeatherSystem::update).
- Checked: Full build exit 0, ctest -E world_query_candidate 264 / 264 on the final sources (the Reflections row, Weather Fade and the side bar are in mods_check, the fade in weather_tests). Pictures of the three sources dry and in rain and of both side bars: the session notes folder (reflection-sources-glass.jpg, reflection-sources-rain.jpg, side-bar-before-after.jpg).
- Not checked: the cost of each source (not measured), the mouse on the side bar by hand, a controller run of the pages, the
  Weather page's side bar with the mod switched off (built, no picture: the user's game came up), AMD / Intel. CE main's own
  tree counts 265 tests, this worktree 264.
- State: MERGED into CE main c4481b02 (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet. Test folder
  `.TESTING BUILDS\Skate 3 Community Edition - Reflections and Side Bar`, build 507826 (2026-12-20, user: "just make a test
  folder"): the user's game data copied in, launcher repointed, updates off; launcher pytest 297 passed; smoke SHUTDOWN clean
  presented=900, validation 0 (its first start compiles the shaders once: the map shader changed).
SLOW WALK STEP ONTO THE BOARD: NO FAKIE FLIP / BAIL FOR REGULAR (2026-12-21, branch `rollin-mount` from origin/main 87d60b45,
  worktree .CLAUDE WORKSPACES\skate3-ce-rollin; user: "when in reg and sometimes pretty rarely in goofy when doing a slow walk to a roll
  in ... throws u in fakie or makes u glitch out and bonce a little"; their demo `broken roll ins.s3demo`).
- Cause: the 500 -> 100 ground mount (StepIntoMount) placed the root on the Biped's reckoning, not the ground reckoning TU3's
  PhysicsGround Update completes first; a regular skater's root came out 180 deg off, GroundAnimation spun the deck round: fakie or a
  bail. Fix: main.cpp `ground_entry_root` (shared with the air landing); `--host-mount-reckoning` = the old order.
  research/MOUNT_STANCE.md "The slow walk's step onto the board".
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263; the user's demo (goofy and regular headers) and
  scripts/offboard_step_mount.txt x3 timings in both stances (regular: bail -> rides forward; goofy unchanged); per-tick state hashes
  equal to origin/main on clip_ride / walk remount / air mount / drop pickup (Nate pops and landings untouched).
- Not checked: by hand; no TU3 recording has a step-on.
- State: pushed to main 86364510 after 14:00 (user: "dont push anything untill 2pm"), rebased on e2c9cfbb.

EDIT SKATER: SKATE 1 DECKS LISTED ONCE, CLEAN IN THE MENU, WORN IN GAME (2026-12-21, branch `skate1-board-dedupe` from origin/main 87d60b45,
  worktree .CLAUDE WORKSPACES\skate3-ce-s1boards, side session of local_64223dc8; user: "make sure there arent dirty and clean copies of the
  same board in the skate 1 board tab just show the dirty in game and clean in edit skater"). research/CREATE_A_SKATER.md "Skate 1's worn decks".
- Skate 1's big_cac.xml pairs 75 decks (FE.inGameMatVar on the clean `board_<x>c_material` names the worn `board_<x>_material`); CE listed both.
  pair_skate1_twins (foreign_cosmetics.cpp) puts them in Skate 3's words (worn one IsUsedInGame, each the other's AlternateMaterialName), so the
  retail list filter and Correct (GetInGamePart / GetDisplayOnlyPart) do the rest. display_twins (create_skater.cpp): a saved worn copy loads as
  its clean twin. Skate 2 and Skate 3 decks already carry those fields (no copies there; nothing changed).
- Checked: build/game Release clean (no warnings), ctest -E world_query_candidate 263 / 263 (foreign_cosmetics: the pair, the list count, a saved
  worn deck); hidden runs (scratch profile, cosmetics_sources skate1): Decks list 158 entries before, 83 after; picked Alienworkshop Bk02c,
  record.txt holds 807b (clean), the in-game profile 807a (worn); a tick-paced kickflip on University shows the worn graphic. Pictures: notes
  folder skate1-boards-dedupe.jpg.
- Not checked: a real old save holding a worn copy (unit test only); online with a second client; replays. The Edit Skater preview does not swap
  in hidden runs ("could not swap the skater in place", same on the old build).
- State: pushed to main after 14:00 (user: "dont push till 2" pm), rebased on 997c5a99.

GRAPHICS OVERHAUL: MENU TIDY, PRESETS FIRST (2026-12-21, branch `go-presets-top` from origin/main 87d60b45, worktree
  .claude/worktrees/go-presets-top; asked through the CE main session, user: "in the graphics overhaul could u put presets at the top
  pls dont push anything yet tho till 2", "clean up the menus a little re arrange things and make sure the tabs dont get too bloated").
- Graphics Overhaul's page: Presets, Sun & Shadows (Dynamic Lighting / Shadows, Sun Temperature), Light Rays (the 2026-12-14 rays page,
  renamed from "Lighting"), Street Lamps (lamps, Lamp Brightness / Temperature, Light Bloom), Sky, Fog (its six rows), Water (Live
  Reflections no longer repeated there: Enhancements has it), Depth of Field, Enhancements, Editing Tools. Rows themselves unchanged.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263 (mods_check walks every page in the new order).
  A hidden screenshot of the page was not possible: the Mods panel opens (host= menu input) but is not in the --screenshot capture;
  mods_check's visible-text dump of the page is the evidence. Not checked: by hand.
- State: committed on the branch; not pushed before 14:00 (user's word).

GRAPHICS OVERHAUL: DRIIFTYS LOOK PRESET (2026-12-20, branch `hdri-presets`; asked through the CE main session, user: "can u add my current
  graphics overhaul settings as a preset"). research/modding/SKY_FILES.md "Shipped looks".
- His gamedata mod-data storage.txt (read only) as a shipped preset; his 16k Qwantani sky is the shipped Moonlit Night.exr (same HDRI).
  Depth of Field, Surface Detail and Ambient Occlusion are not part of presets.
- Checked: build/game Release clean, ctest -E world_query_candidate 264/264, hidden University shot. State: pushed to main.

GRAPHICS OVERHAUL: RED NIGHT PRESET (2026-12-20, branch `hdri-presets`; user: "make a red night preset where all the lights are red and the
  sky is dark as fuck", "more red"). research/modding/SKY_FILES.md "Shipped looks".
- Skies re-saved as DWAA (15.5 -> 7.8 MB, visually the same, the game's reader checked); Red Night stays ZIP.
- Seventh shipped look: red street lamps at full, a very dark red-tinted copy of the Qwantani night sky (Red Night.exr, 1.3 MB), heavy fog.
- Checked: ctest mods_builtin; hidden University shot. Not checked: other maps, by hand. State: pushed to main.

INSTANT MARKER TELEPORT (2026-12-20, branch `hdri-presets`, worktree .claude/worktrees/hdri-presets; user: "add instant marker teleport
  to other mods pls too", "Skip the marker hold", "and none of the static stuff when teleporting just make it instant"). research/SESSION_MARKER.md.
- Game Settings > Mods > Other: Instant Marker Teleport (off by default; config.ini instant_marker_teleport, --instant-marker-teleport).
  On: the first held tick of LB + D-pad up returns (SessionMarker::host_instant), progress 0 so no static; once per hold, safe / 0.5 m /
  challenge rules unchanged. Off = retail.
- Checked: build/game Release (but tools/neon_dump, broken on origin/main); ctest -E world_query_candidate 264/264 (session_marker_tests
  and playtest_config_tests cover it); hidden University runs, a 3-frame LB + up tap: teleports with the option, nothing without.
- Not checked: by hand, the static's absence on screen, demo playback (the option is not in a demo's header), online.
- State: pushed to main.

REPLAY EDITOR: RETAIL 10 MM, "OTHER FISHEYE" ROW (2026-12-20, branch `replay-10mm-retail` from origin/main e243d531, worktree
  .claude/worktrees/replay-10mm; asked through another session, user: "add back the original 10mm camera in replay not the current one
  but have the one in the game now be a toggle called other fisheye", "i mean in replay editor").
- The normal editor's lens under 24 mm is retail's again: a plain perspective, FOV 2 atan(15.96 / lens) (10 mm = 115.8 deg vertical),
  no lens pass (evidence: research/REPLAY_EDITOR.md, the lens paragraph). The CE fisheye is now the menu's "Other Fisheye: On / Off" row
  (after HUD, default Off, session only like Fisheye Border; Fisheye Border shows only while it is On). Render Video: --render-other-fisheye.
- Test hook: SKATE3_TEST_EDITOR_OTHER_FISHEYE=0|1 (beside SKATE3_TEST_EDITOR_LENS / _BORDER). The dev exe needs --physical-skater for
  a hidden demo's editor to get recorded frames.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263; hidden --demo-play University at 10 mm, Other Fisheye off
  (straight lines, full frame) and on (the round fisheye as before). Not checked: by hand with a pad (the row itself), Render Video.

GRAPHICS OVERHAUL: SIX SHIPPED SKY PRESETS (2026-12-20, branch `hdri-presets` from origin/main, worktree .claude/worktrees/hdri-presets;
  asked through another session, user: "make some graphics overhaul presets to ship using the hdris i got in my downloads").
  Details: research/modding/SKY_FILES.md "Shipped looks".
- Game Settings > Mods > Graphics Overhaul > Presets lists Sunny Day, Golden Hour, Overcast, Moonlit Night, Big Sky, Bright Morning
  beside the player's own (modding/data/graphics-overhaul: Poly Haven CC0 skies at 2k half EXR, 14 MB; docs/licenses/PolyHaven-HDRIs-CC0.txt).
- Checked: build/game Release (all but tools/neon_dump, already broken on origin/main: missing world_district.hpp); ctest -E world_query_candidate
  264/264 after the mods_builtin fix; hidden University shots of each look.
- Not checked: other maps, by hand, a packed playtest build. Left out: hdri-skies.com 751 / 763 / 809 (redistribution unconfirmed).
- State: pushed to main.

SCORING BOXES: BOUNDING BOX WALLS (2026-12-20, branch `scoring-box-walls` from origin/main 6d5fc71e, worktree
  .claude/worktrees/box-walls; asked through another session, user: "make a thing for the scoring boxes so there are like walls u can
  see ... same colour as the box ... a toggle called like bounding box walls ... change the oppacity"). research/PARTY_PLAY.md 31.
- Game Settings > Mods > Better Party Play: Bounding Box Walls (off by default) and Wall Opacity (10-90 %, 30 to start with), under
  Scoring Boxes. The box's faces in the outline's colour; off = as before.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263 (mods_builtin checks the new rows); hidden Party Play at
  The Kink with walls at 30 % and 70 % (pictures in the shared notes folder), SHUTDOWN clean, validation 0.
- Not checked: by hand, online rounds (same draw call), the view from inside a box.
- State: pushed to main.

PLAYTEST 665924 (2026-12-19, CE main 170687ff; user: "right as long as everything is in main, par the pi thing rebuild playtest please").
  Rebuilt in place from everything in CE main (all but pi-equals-1) plus GitHub main 73e7d8b5 (Driifty: every marquee item for
  female skaters, research notes), merged as 170687ff. A first rebuild (441757, 9072f869) came before that merge and was replaced.
- Checked: build/game Release clean, ctest -E world_query_candidate 265 / 265; launcher pytest 297 passed; .sig valid, both exe
  hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-665924.md (two messages), since V.0.3.4; 671478's and 441757's notes / .sig moved to the shared notes
  folder. On a playtest build, Check for Updates offers the newest GitHub release (as the launcher's Check does).
- State: PUSHED to GitHub main 6d5fc71e (user: "Push it"; GitHub had nothing new; key / md scans clean). Not published.
GO TO MARKER AFTER A HAND PLANT LAUNCH NO LONGER FLINGS YOU BACK (2026-12-19, branch `handplant-teleport` from CE main b6ce297c, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "he handplants then goes to his marker then it like spawns him back to the hand plant"). MERGED into CE main 51a029dc (user: "Merge both"; build clean, ctest 265 / 265), not pushed.
- A hand plant launched on the ground kept its launch bit and anchor through a bail (the HandPlant state never entered, so its exit reset
  never ran); the first ground tick after Go To Marker's teleport entered HandPlant toward the old coping. Teleporting's Enter now drops it.
- Checked: the user's "Hand Plant bug" demo (Skate It test folder 276649) replays bit for bit on its own commit f496a831; with the fix on
  that commit the respawn at the marker stays put and the run departs from the recording at tick 51867 (where it used to enter HandPlant).
  skate3_deck_viewer Release builds on this branch (CE main). Not checked: by hand, other plant types (FootPlant / Boneless) through a teleport.
SKATE IT MAPS: SKATE IT'S 14 LEVELS (WII) FROM THE PLAYER'S DECRYPTED DISC OR DOLPHIN EXTRACT (2026-12-19, branch `skate-it-maps` from
  CE main c59f59e4, worktree .CLAUDE WORKSPACES\skate3-ce-skate-it, side session of the CE main session; user: "were gonna add skate it
  support i manged to get a copy off my Wii so we can add the maps", "add just the maps from the game"). MERGED into CE main 2fad43ae, 2a5e13c1 (main.cpp LF again) and 7ec4e2be (user: "right make sure everything is in main"; build clean, ctest 265 / 265 with skate-reel), not pushed.
- CE main 22fef132 merged into the branch (2026-12-19, for the CE main session: "right make sure everything is in main"): conflicts in
  main.cpp, playtest_config.hpp (both: skate_it_data + main's safe_mode), mission_host.hpp / pause_menu_host.hpp (main's Game row
  now sorts pack games by pack, 5 Custom Challenges / 6 Smokey's Challenges, keyed on the pack group: Skate It is game 7 the same way,
  group "Skate It", after Skate 3), HANDOFF.md (every entry kept). Main's location tabs already give Skate It its own Locations tab
  (fe:skateit_ ids / group "Skate It" / DIST_Sk8it_). Main's PB rollaway tail (2 s more demo for cc_ games, which end at the timer)
  skips cc_skateit_ (they have the 2 s window). Checked: build/game Release clean, ctest -E world_query_candidate 263 / 263 (+ an
  online_places_tests case: Game 7 lists only Skate It's games, not under Custom Challenges or Skate 3); hidden runs: Party Play map
  Game row All -> Skate 2 -> Skate 3 -> Skate It -> Smokey's Challenges; online the same; the offline map's tabs Skate 3 / Skate 2 /
  Skate It (14) / Custom Maps. Open: main's last position does not keep a Skate It level (last_position_map).
- config.ini [maps] `skate_it_data` (env SKATE_IT_DATA): a decrypted Skate It Wii disc image or the folder Dolphin's "Extract Entire
  Disc" writes (the user picked "Decrypted ISO or folder"). CE holds no Wii key and decrypts nothing; an encrypted image is refused
  with a Dolphin hint (game, launcher). The 14 levels (Skate It's own names: Barcelona, Community Center, DIY Park, Library, London,
  Matrix Plaza, Danny Way's Mega Park, Paris, Plan B Warehouse, Rio, Elementary School, Shanghai, Spillway, X Games) join the world
  directory and the Challenge Map's Locations list as a category "Skate It" (one entry a level, one row at its own
  freeskate_spawn_locator, MapDistrict::group as the Skater XL maps); a row travels there. Formats, TEV findings and what is drawn:
  research/SKATE_IT_WORLD.md; the TEV notes with code addresses: CE side-session notes skate-it/tev.md.
- Code: assets/skate_it_world.{hpp,cpp} (new: data lookup, world table, stream reader, GX meshes / textures / materials, collision
  header move, DMO objects), game_volume.cpp (a decrypted Wii image mounts as a disc image), world_district.cpp
  load_skate_it_district (+ process_sim: the Wii collision header, 132-byte rail segments; rails kept once), viewer
  DistrictStream::skate_it / find_district_stream / load_native_district (+ the start put on the ground by TU3's arrival ray),
  world_directory.hpp, deck viewer playtest_config + env + Locations, renderer visual_map.cpp (the cull flag of a material without a
  retail block), launcher Skate It row and pickers, tools/installer_manifest.json, tests/rendering/skate_it_world_tests.cpp.
- Made for the user, outside the repo: `ISOs\skate_it_decrypted.iso`, renamed `ISOs\skate_it.iso` by the user (the encrypted dump
  is no longer in ISOs; the test folder's config follows the new name) (the user's own DolphinTool `extract -g` + a script putting the files back
  at their FST offsets; Dolphin reads all 4,029 files back byte-identical). Temporary: `.CLAUDE WORKSPACES\skate-it-extract` (the
  extract; can be deleted).
- Checked: build/game Release clean (`cmake --build build\game --config Release -- /m:8`, BelowNormal); `ctest -E
  world_query_candidate` 262 / 262 pass; skate3_skate_it_world_tests 36 checks (synthetic) and 78 with SKATE_IT_DATA = the decrypted
  ISO (all 14 levels read whole, 0..1 of 52..227 diffuse / lightmap references unresolved); launcher pytest 289 pass. Hidden runs
  (--hidden --mute-audio, scratch profile and config, the decrypted ISO): every level loads at its spawn (contact sheet in the CE
  side-session notes, skate-it/skate-it-14-levels-spawns.jpg) and a 360-tick scripted ride (3 pushes, turns, an ollie) rides with no
  bail and no fall on 13; Shanghai's ollie lands against the rock ledge 7 m ahead of its spawn (no ollie: clean). University ->
  Paris by its Locations row travels and arrives.
- Shading (2026-12-19, second commit; user: "make a test build then do the shading so i can play this"): Skate It's TEV colour,
  clamp(map7[lightmap] x diffuse x 2), with map7 the level's own lightmap colour table: RECOVERED from main.dol (512 x 4, the CPU fill
  0x802810C4 from colours B / C / D and a level read from the level's collection of db/skater.vlt) and read at run time
  (assets/skate_it_world read_skate_it_lightmap_lut / texels, SkateMaterial::host_lightmap_ramp, visual_map.cpp, map.frag's foreign-
  lightmap ramp path: a 512-wide ramp = Skate It, one lightmap tap, blue byte v -> texel 2v, x 2, / 1.41). The sunlit ground no
  longer washes out and each level carries its own tint (CE notes skate-it/shading-before-after.jpg). research/SKATE_IT_WORLD.md 5.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Skate It`, build 525244 = 55c8ad28 (+ CE main, Select Random's Skate It, online Skate It free skates; 276649 = 58b5e4f5 the 2 s and waiting spots; 721643 = b1c15ea7 the first-launch buttons; 609845 = e8db3b5a the Game rows; 458685 = d68e9744; 973699 = 82ddc165 score attacks; before: 104236 = 03c72c79 water + screens, 790407 = a604cf8f)
  (tools/make_test_folder.py, the user's
  game data copied from My version, its config.ini skate_it_data = ISOs\skate_it.iso, launcher updates off). Its exe,
  hidden on scratch copies of that config and profile: University start -> the Rio row -> Rio drawn through dist_sk8it_rio's table.
  After the shading: build/game Release clean, ctest -E world_query_candidate 262 / 262, skate3_skate_it_world_tests 43 (synthetic) /
  98 (the ISO: every level's table read), all 14 spawns re-shot (CE notes skate-it/skate-it-14-levels-shaded.jpg).
- Water and video screens (2026-12-19, third commit; user: "add the water and the video screens"): RECOVERED from main.dol (CE
  notes skate-it/tev.md "Water, jumbotron, flash"; research/SKATE_IT_WORLD.md 5 "Water and video screens"). Water (waterfx: Rio's
  sea; waterfx_lm: Shanghai, London): common.rg2's water.Texture / water_light1.Texture (GX RGBA8, now decoded) read by name, the
  level's water inputs (C0..C2, the screen-projection scale, scroll scales and speeds: class 0xE1C7D7C8FE27D9DF, the level's
  collection) in the colour table's second row; HOST family 44, map.frag skate_it_water runs the three TEV stages (screen-projected
  highlight, indirect-warped scrolling ripples). Jumbotrons (X Games, Plan B, Rio): the frame before, as the Wii's EFB copy (the map
  texture "__video_screen" that record_video_screen refills; HOST family 45 takes bloom's gain back). `flash` stays out: not a class
  main.dol knows, it is the X Games mission arrows.
- Checked (water / screens): build/game Release clean; ctest -E world_query_candidate 262 / 262; skate3_skate_it_world_tests 46 (synthetic, + RGBA8, the water row) / 124 (the
  ISO: every level's water inputs, common.rg2's two textures, London's own river colour); hidden shots one at a time (CE notes
  skate-it/water-and-screens.jpg): Rio's sea drawn blue with moving ripples, the Rio / X Games / Plan B screens show the live frame the
  right way up. NOT seen in a shot: London's and Shanghai's water (waterfx_lm: the same stages + the dif_lm lightmap path; every
  spawn tried was walled off or off the map).
- Challenges (user: "are there any challenges that are in skate it that we can port", then "just do the score attacks do them as
  session spots"): CE notes skate-it/challenges.md (169 playable). Ported: the 39 score attacks, read from the disc at run time
  (assets/skate_it_world read_skate_it_score_attacks) into an in-memory pack "Skate It" (challenge_packs.hpp skate_it_pack, added by
  load: Party Play lists, games, online): 19 Best Trick + 13 Best Line as Session Spots, 7 Hall of Meat as Hall of Meats, their own
  titles / starts / round times, scored anywhere, waiting at the start. research/SKATE_IT_WORLD.md 5; docs/MODDING.md. Checked:
  skate3_skate_it_world_tests 127 with the disc (39 read, each placed / timed / titled); hidden Party Play runs: Paris "Flying High"
  on ots_dwtn_02_ol with TimeLimit 20 + CumulativeScoring (Round 1 ready in Paris), Rio "A Real Treat" on hom_univ_03 (Round 1 ready).
  ctest -E world_query_candidate 262 / 262. The Party Play map's Game row has "Skate It" (user: "add the filter for skate it challenges so
  i dont have to scroll for eternity"; pause_menu_host.hpp fill_party_map: a pack row in a Skate It world; hidden run: All Games -> Skate 2
  -> Skate 3 -> Skate It lists only the Skate It rows); the Online Challenge Map's Game row too (mission_host.hpp kOnlineGames 5, main.cpp
  the pack's game; hidden run on the local server: 136 pack games, Skate 2 -> Skate 3 -> Skate It -> All Games). Not played through a turn; photo / film / race challenges not ported (need ~25 objective functions or new mechanics).
- Waiting spot + 2 s (user: "add the 2 second thing skate 3 has at the end of challenges", "the other players in a online
  session ... start the spawn move them out the way"): Skate It games keep Skate 3's 2 s after the timer (Party Play and online
  cut_at_timer off for cc_skateit_); the waiting players stand at the level's nearest sign-up / observer / crowd locator 4 m+ from
  the start. Checked hidden: Party Play (2 players) and online (local server): RUN_END 2.03 s, waiting skater 21 m off in Paris.
- Select Random + online free skate (user: "select random needs skate it", then the Skate It levels in the online Freeskate tab,
  "only have 1 spawn per map"): the Select Random popups (Party Play and online) have a Skate It game (cc_skateit_ / the Skate It
  pack group); the online map's Freeskate tab lists the 14 levels under "Skate It", one free skate each (online_play.hpp
  skate_it_free_skate: "skateit_free_<map stem>", a key of this port's own, players at the level's freeskate_spawn_locator and round
  it), in the Game row's Skate It too. Checked: online_places tests (+ the free skate's key / title / world and its row by filter);
  hidden runs: both popups list Skate It; on the local server a Paris free skate travels there, makes a game, arrives at its start.
- Last position keeps Skate It levels (user: "make last position keep skate it levels too"): main.cpp last_position_map takes
  assets::find_skate_it_world of the map's stem; the shipped safe_mode text names Skate It. Checked: hidden University start with a
  last-position.txt naming Sk8it_Paris.skate: "LAST_POSITION start map Sk8it_Paris.skate", started at the saved spot.
- Launcher fix (4cdac23a, a tester's launcher.log on build 609845: KeyError 'skate_it_iso' / 'skate_it_folder'): the first-launch
  window's CHOOSERS had no Skate It entries; added, and test_every_row_button_opens_a_chooser checks every row button has one
  (launcher pytest 290 pass). Testers need a build made after it.
- PROVISIONAL / open: the TEV clamp sits before CE's tone chain; the unlit classes (dif, skybox) use CE's stand-in at exposure 1; the
  specular / environment / detail terms and the shadow variant are not drawn; the water's scroll speed assumes 30 frames a second
  (the game's cadence not traced) and its indirect component order is INFERRED; the DMO objects (player-placed in Skate It) are left
  out; no location photos for the rows; not hand-played with a pad. Two hidden games at once lost the GPU device twice
  (vkQueueSubmit2 -4): one at a time they pass.

SKATE.REEL: MY REPLAYS LISTS DEMOS AND SAVED REPLAYS (WITH PICTURES); THE LAUNCHER'S REEL PAGE (2026-12-19, branch `skate-reel` from CE main c59f59e4,
  main 22fef132 merged in; worktree .CLAUDE WORKSPACES\skate3-ce-skate-reel; side session of the CE main session; user: "make skate
  reel work have it show demos and replays with demos having a little icon next to them and then also show all replays in the
  launcher under a seperate tab, that also lets you export demo, delete rename or render from the launcher"). MERGED into CE main b6ce297c (user: "right make sure everything is in main"; build clean, ctest 265 / 265), not pushed.
- In game: Create > skate.Reel > My Replays (the retail browser) lists the demos (demos\ and its folders, PBs too) and the saved
  replays (.s3replay, replay-edits\), newest first (replay/studio reel.hpp). Each thumbnail is a card
  (mod_icons reel_card_texture: name, map, length; a red dot in a white ring before a demo's name; the UI grain). The panel shows
  Uploaded = date, Location = map, Tags = Demo / Replay + length (retail leaves a local replay's panel "-": research/PAUSE_SUBMENUS.md).
  A opens it: a demo as the PB list does (main.cpp watch_demo, now shared: this map's in the editor at once, another map's after
  "Go there and watch it?"), a replay as Load Replay (StudioScreen::open_project_file; another map's as a demo's since 2026-12-24); the
  pause stack closes first. X: ID_MEMCARD_PROMPT_DELETE_REPLAY [No, Yes], then to the Recycle Bin. Fixed on the way: CommonBrowserScreen::refresh() set the
  window index 8x too large past 8 items (My Parks' delete too).
- Launcher: a Reel page (sidebar, after Saved Skaters; gui/reel_page.py, backend/reel.py): the same list with the same dot, map,
  length, date; Export Demo (a replay's ride as .s3demo), Rename (the game's Rename Demo rule), Delete (asked, Recycle Bin), Render
  (skate 3.exe --hidden --audio-out null --demo-child --demo-play ... --render 1920x1080 --fps 60 into gamedata\videos; progress
  from its lines, Cancel Render writes "cancel"; a replay's ride unpacked, with its Advanced edit + trim or its take + trim).
  docs/DEMOS.md "skate.Reel and the launcher's Reel page".
- Checked: build/game Release clean (merged tree); ctest -E world_query_candidate 262 / 262 (replay_reel_tests new); launcher pytest
  294 passed, 1 failed: test_the_builder_fits_the_window_at_full_size, which fails on CE main too. Hidden runs (University, scratch
  folder, crossbar route Create > skate.Reel > My Replays): 3-4 items listed with the dots, the panel filled, A on a demo -> the
  Replay Editor alone on it (944 recorded frames), A on a replay -> its ride in the editor, Y -> the question, Yes -> deleted and the
  list re-read. The launcher's render command run for real (dev viewer in place of skate 3.exe, 640x360): a 32 s mp4 in
  gamedata\videos, progress lines read; cancel -> "nothing was kept". Screenshots in the shared notes folder (skate-reel-*.png).
- NOT checked: by hand with a pad / in the playtest exe; the launcher page by hand (its tests + an offscreen screenshot only; a
  render from the page itself); a demo of another map (the travel question) from My Replays; more than 8 items (the window step).
- Pictures (user: "Add thumbnails"): a frame drawn without the HUD (request_capture; that one frame shows no HUD) as a 320 x 180 JPEG
  (main.cpp reel_thumbnail, ~15 KB): F9's first frame (kept until the clip saves), F10 / a challenge's last run / an auto-saved PB at
  the moment they save (the writing worker waits for it, 3 s at most), Save Replay's editor frame (put into the manifest on a worker,
  the file written again). Kept in the file: demo header line "thumb <hex>" (older builds skip it; the seal covers it), project
  manifest "thumb". My Replays draws it behind the card's text (darkened under it, a 1 px shadow); the launcher's rows show it 96 x 54
  with the dot in the corner. Files from before keep the plain card / a dark tile. Checked (hidden): F9 and F10 demos saved with
  their pictures (no HUD), My Replays showing them, the F9 one opened in the editor; Ctrl+S in the Advanced Editor (SKATE3_STUDIO_INPUT)
  saved a replay whose manifest picture is the scene without the editor's panels; ctest 262 / 262, launcher pytest 294 (+ the same
  pre-existing failure). After merging main baea7baa (pb-notice: save_clip's top_left): build clean, hidden F9 / F10 / auto PB
  (SKATE3_TEST_PB_DEMO) all saved with pictures (~15 KB). Not checked: by hand (the one-frame HUD blink at F9 / F10 / Save Replay); a seal on a file with a picture
  (dev builds cannot seal: by construction it covers the line).
- Open: older files have no picture (a hidden copy per map could make them: not done). Renaming or deleting a demo in demos\PBs
  from the launcher leaves its PB without the demo. One capture at a time: a capture another feature asks for in the same frame
  leaves that save without a picture.
- Main 22fef132 merged in (replay-names: Name Replay renames the .s3replay after Save Replay). My Replays and the launcher list a
  replay by its file's name (not the manifest's saved name), so a named replay shows that name (replay_reel_tests / test_reel.py
  already list a file whose manifest name differs). Save Replay's picture is written into the file on a worker; Name Replay's rename
  now waits for it (main.cpp replay_picture), so the old name is not written back beside the renamed file. After this merge: build/game
  Release clean, ctest -E world_query_candidate 263 / 263, launcher pytest 294 passed + test_the_builder_fits_the_window_at_full_size
  (fails on main 22fef132 too). Not checked: a hidden or hand run of Save Replay > Name Replay with the picture.
PB DEMO WATCHED DURING PARTY PLAY SHOWS ITS OWN SCORE (2026-12-19, branch `pb-demo-score` from CE main 22fef132, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "when a demo is played back from the pb leaderboard the score doest show up on the party play it works in normal replay editor"). MERGED into CE main ad2abae0 (user: "Merge both"; build clean, ctest 265 / 265), not pushed.
- The Replay Editor kept a live Party Play round's HUD (Score 0 / 0, its leaderboard) over a demo file; now the demo's HUD notes play
  and the round's HUD waits until the editor is left. The Back replay of the live run keeps the live HUD as before.
- Checked: skate3_deck_viewer Release clean; hidden Party Play run (The Kink), Back, Load Demo of a test PB demo whose leaderboard note
  says 5,672: the editor shows "S4M 5,672" (shared notes pb-demo-score.png). Not checked: by hand from the PB list, an online round.
QUICK CHANGE: STYLE / POSTURE TAKE EFFECT IN PLACE (2026-12-19, branch `quick-change-style` from CE main e82bd1df, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "with the quick change shi it didnt update the style inplace, it works when going into edit skater but not in quick change"). MERGED into CE main 562e4c26 (user: "Merge it"; build clean, ctest 263 / 263), not pushed.
- The riding style (the animation's skater name, read by IsProSkater on the graph's transitions) and the posture (latched at Play Begin)
  showed only after a spawn, which Edit Skater's return gives. A Quick Change that changed Style or Posture now puts the skater back on
  its board in place once the menu closes. Style back to Normal also clears the old style now (GraphSkater::set_customisation).
- Checked: skate3_deck_viewer Release clean; anim_skater_animation_smoke (new style 0 check) passes; hidden run: pause > Edit Skaters >
  Quick Change > Style right (0 -> 1), out: "QUICK_CHANGE applied ... style 1", "WORLD location teleport to 308.615,74.15,-438.935 on board",
  "back on its board in place" (private\cas record.txt put back after). Not checked: by hand, the look of each style.
POP PARITY ON DRIIFTY'S RPCS3 CLIPS: FIXES MERGED, WORK INCOMPLETE (2026-12-19, side session of the CE main session; user: "merge
  the fixes in, mark as incomplete tho in the notes theres still stuff off"). Notes + videos: side-session-notes/<CE main>/
  pop-recordings-rpcs3.md (d3 / d4 side-by-sides). The three fix entries below are merged (ca4b8cb4); nothing left on `truck-drive-lag`.
- Method (needed to compare at all): sample Driifty's logs at 60.94 ticks a second (Smokey's comp menu v4 online speed on RPCS3 =
  16410 us, research/ONLINE_SPEED.md), not 62; try pad phases 0 and 8 ms; pin the skater (SKATE3_TEST_STYLE=0 standard style,
  SKATE3_TEST_POSTURE=2): test scripts that copy the user's live save picked up their style change mid-session and looked like
  nondeterminism. CE is deterministic (--state-hash bit-identical across runs, uncapped and capped).
- Where it stands (his inputs, Skate School): his No Comply + 360 Flip Dark Catch Nate pop clip plays through in CE main and in
  playtest 671478 (Nate pop 89 / 90 ticks); his N1 Nate pop happens only with the fixes (playtest 671478: an ordinary pop).
- STILL OFF (open):
  - N1: the landing tick into the nose manual (line 194) comes out of the step 0.3 deg flatter and 0.06 m/s faster than TU3's
    (RestoreVelocity equal), carried into a nose manual ~1 deg steeper and a revert that loses 0.17-0.23 m/s less; the manual target's
    noise term differs on a manual's entry tick (-0.019 rad, one tick). After the Nate pop CE does not do his second Nate pop.
  - The new clip's Nate pop lands ~14 ticks later than Driifty's (CE 414 vs ~400).
  - The TU3 recomp bails his No Comply where his console, CE and the playtest land it (54 vs 57 ticks): the recomp is not a reliable
    reference for knife-edge pops.
  - Scoring names: CE calls N1's dark-catch air "FS Shifty Tail Grab FS Half-Cab", his HUD "Dark Late Heelflip FS Half-Cab".
  - Not checked: a feel check by hand, online, old demos / TAS files after the physics changes.

GAME FILTER: CUSTOM CHALLENGES AND SMOKEY'S CHALLENGES (2026-12-19, branch `game-filter-packs` from CE main 7e07cb46, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "add the filter options on filtering by game for custom challenges and smokeys
  challenges (only add that if its installed)"). MERGED into CE main cebd692f (user: "Yes, merge it"; build clean, ctest 262 / 262), not pushed. research/ONLINE.md (The Game filter), research/modding/CUSTOM_CHALLENGES.md.
- The "Game: <name>" row of the Online Challenge Map (mission_host.hpp) and the Party Play map (pause_menu_host.hpp fill_party_map)
  now also offers Custom Challenges (5: every challenge pack's games but Smokey's) and Smokey's Challenges (6: a pack group that
  starts with "Smokey's Challenges"), each only while the map lists such games. A pack's game still shows under its world's game too.
- Checked: build clean, ctest 261 / 261 (online_places_retail: Custom Challenges offered without Smokey's, Smokey's only with its
  pack, each lists only its own, a Smokey's game still under Skate 2). Hidden online run (local 0.3.8 server, Custom Challenges mod
  on): A on Versus > Spot Battle > Game goes All Games, Skate 2, Skate 3, Custom Maps, Smokey's Challenges, All Games (no other
  pack installed: no Custom Challenges); Smokey's lists only "Smokey's Challenges: Skate 2 Custom Spots" (shared notes
  game-filter-smokeys.png).
- Not checked: the Party Play map's Game row in a run (no menu-input way there; the same logic); a real second pack in a run.
TAKE-OFF KEEPS TU3'S LAST GROUND HEADING (A TICK OLDER) (2026-12-19, branch `truck-drive-lag`, worktree .CLAUDE WORKSPACES\
  skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "keep going on the revert and dark
  catch gap"). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md; proof: research/NOCOMPLY_SPEED.md (last Fix paragraph).
- Driifty's revert into a dark catch: CE's board spun up 2.4 deg late on the first GroundAnimation 103 tick and 6 deg by the launch.
  The animation (local board frame, heading alignment) was identical; the world hook target was 5.66 deg off on every 103 tick
  because CE's frozen reckoning heading was the deck after the last ground tick's step, TU3's the one before it (TU3 runs the
  ground reckoning in the state's Update on the previous PhysOut, so CE's last ground update is TU3's first 103 update, which keeps
  the heading). `GraphSkater::undo_takeoff_heading_step` at the 103 selection (main.cpp root redo) and on the graph's first takeoff
  tick (NPC leaders); `--host-reckoning-order` = old. Diagnostic lines KNOWN_AIR_EXIT / GROUND_ENTER (one per landing).
- Checked (hidden, Skate School online speed): 103 targets within 0.33 deg (was 5.66), yaw through 228-232 within 0.06 deg (was up to
  6.5); N3 equal to TU3; N4's last air 46 / 0.86 (TU3 47 / 0.88; was 45 / 0.84); University lines unchanged (loop 2 with its no
  comply too). N1 phase 8 still bails the Nate pop (air 66 vs 68): next cause = the landing tick 194 into the nose manual (CE 0.3 deg
  flatter, 0.06 m/s faster out of the step; RestoreVelocity equal), carried through the nose manual (1 deg steeper) and revert (+0.17
  m/s), so the dark catch launches faster and its air drifts 1-4 deg in yaw. Also seen: the manual target differs on a manual's
  entry tick (noise term, -0.019 rad at 204), one tick only.
- NOT checked: ctest (graph_skater.cpp is only in the viewer), a playtest feel check, online. Old demos / TAS can play back differently.
  Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed; the Driifty test build 707023 does NOT have this.

TWO FLICKS IN ONE TICK: THE FIRST ONE'S GESTURESPEED STAYS, AS TU3 (2026-12-19, branch `truck-drive-lag`, worktree
  .CLAUDE WORKSPACES\skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "Yes, keep going"
  on the pop out of the nose manual). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md.
- Driifty's pop out of a nose manual launched 0.07 m/s higher in CE: its jump strength was 0.27 vs the real game's 0.1426415 (Processed
  +2624) = the manual JumpHeightOverride (GestureSpeed x 0.27) with GestureSpeed 1.00 vs 0.528. That tick two right-stick patterns
  completed: N_360InwardHeelflip (0.528, skater.pat) then Fingerflip (1.00, skater_fingerflip.pat).
- TU3 listings: the manager 826962D8 posts every hit, the listener 8259B878 queues them, the Fill (8259B0B8..8259B7D4) inserts Trick /
  name / GestureSpeed with 82455030 -> 82472CD0 = hash_map::insert, which leaves a present key alone. CE's IntentMap::insert overwrote.
  Fix: animation/input/src/gesture.cpp keeps the first GestureSpeed; unit check "two flicks in one tick" (anim_input_unit PASS 817).
- It is common (4-7 ticks a run in Driifty's lines: a flick plus a Fingerflip or late flip). Checked, Skate School, online speed: N1's
  first air now equals the real game (41 ticks, rise 0.51, lands 194; was 42 / a tick late) and every state matches up to the Nate pop
  at 296; N3 equals the real game in all three airs (was 48 / 0.69 and 0.47). University lines unchanged from the steering fix.
- Still open: N1 phase 8 Nate pop air 64 vs 68 and bails (the revert from 215: deck 1 deg, speed -0.16 m/s; dark-catch takeoff yaw up to
  +6 deg at 229-235); N4's last air 45 vs 47. Not changed: the Realistic Mod's flick-speed reader (graph_skater.cpp ~1730, last event).
- NOT checked: full ctest, a playtest feel check, online. Old demos / TAS files can play back differently. Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed.
- Test build for Driifty (user: "make a test build to send to driifty please"): main baea7baa merged into the branch (2592ac2a), test
  folder `.TESTING BUILDS\Skate 3 Community Edition - Driifty Pop Fixes`, build 707023 (sce-release-707023.sig), clean gamedata (not
  the user's save). Hidden smoke from the folder alone on Driifty's N1 line: nose-manual pop strength 0.142641 / vy 3.196 = TU3. Not zipped.

STEERING ONE TICK EARLY: TRUCKS NOW DRIVEN BY THE PREVIOUS TICK'S TARGETS (2026-12-19, branch `truck-drive-lag` from CE main 6c1b4d0e,
  worktree .CLAUDE WORKSPACES\skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "Yes, dig in"
  to why CE's Nate pop launches lower). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md.
- Found with the real game (recomp trace mod, blocks) and CE on the same pad scripts: CE's truck targets are equal to TU3's value for
  value and on the same tick, but CE's board yawed one tick earlier (onset and release; ~1.2 deg heading lead per turn, ~5 % on long
  holds). TU3's truck drive frames are rebuilt after the engine step, so its step uses the previous tick's targets.
- Fix: main.cpp hands the lab the previous tick's graph truck targets (`truck_targets_applied`), same in physical_leader.hpp;
  `--host-truck-same-tick` = old. README (truck steering paragraph).
- Checked (hidden, University default-save spot, posture 2): a held left stick now matches TU3's yaw rate tick for tick (0.06 0.21 0.41
  0.62 0.79 0.92 vs 0.05 0.22 0.41 0.62 0.79 0.92; release decays on the same ticks); powerslide + carve, ollie into a nose manual,
  pop out of a nose manual: 0 state differences; the friend's N1 line (60 Hz) 1 tick off on one landing (was 0), loop 2 unchanged (1).
  Driifty's N1 at Skate School, online speed: phase 0 now gives TU3's ordinary pop (was a board-first pop + bail); phase 8 still bails the
  Nate pop's landing: next cause = the board launch of the pop out of the nose manual (0.07 m/s more vy in CE, lands a tick late:
  research/NATE_POP_TIMING.md 18.2).
- NOT checked: ctest (no test runs the viewer; physical_leader.hpp is only in main.cpp), a playtest feel check, online sync.
  Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed.

ONLINE PHYSICS: THE 0.1 ANIMATION BLEND CUT-OFF (2026-12-19, branch `online-blend-cutoff` from CE main 13eb3300, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "wispp has got some changes for online physics we should add"). MERGED into CE main
  2d70bc11 (user: "Yes, merge it"; build clean, ctest 262 / 262), not pushed.
  research/ONLINE_PHYSICS.md (row 5).
- Wispp's Skate 2 Rust row "Online animation blend cut-off": TU3 drops a blend child under 0.1 weight for every skater in a network
  game (0.01 for the local player offline), from the pose mix and from the tags. CE already had both uses (PhaseBlend) and the switch
  (SkaterAnim bit 27, AnimationState::cull_threshold) but always set it to local. Now GraphSkater::set_online_blend (main.cpp, each
  tick, from DeckLab::online(): Online Physics on and in an online game or Party Play) sets the bit before each advance. The
  ONLINE_PHYSICS log line names it.
- Demos (user: "make it mark new demos from this point on so old demos can still be verified and rendered"): a recording notes
  `online_blend 1`; a playback (verify or render) takes the cut-off from that note only, so older online demos keep 0.01.
- Checked: build clean, ctest 261 / 261. An online free skate on the local 0.3.8 server (research/demo/clip_long.txt, demo recorded):
  `ONLINE_PHYSICS on at tick 10 ... the 0.1 animation blend cut-off`; the branch's demo verified bit for bit on the branch (2521 ticks)
  and differed from tick 12 on the CE main build (13eb3300), so the cut-off changes the online run. Offline is unchanged by construction
  (bit 27 set as before).
- Old demos: an online demo recorded on CE main 13eb3300 (only `online_physics 1`) verifies bit for bit on this build (2521 ticks);
  a new one carries `online_blend 1` and verifies too. The old one renders (--render 640x360, 15 s) with the 0.01 cut-off.
- Not checked: by hand online; a fastplant / ground dismount on screen; Party Play.
ONLINE SPECTATE: LB + X SPAWNS YOU ON THE PLAYER YOU WATCH; PLAYER LIST > SPAWN ON PLAYER (2026-12-19, branch `spectate-spawn` from CE main
  632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "lb X to spawn on player when on spectate (add the button in the rb
  menu too, when teleporting take the player out of the spectate too)"). MERGED into CE main 1b91b50e (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/ONLINE.md (LB + X).
- LB + X while spectating in an online free skate: your skater goes to that player (on board, his camera's heading, the location
  teleport's ground ray) and the spectating ends. Player List (Multiplayer column) > a player > "Spawn on Player" (under Spectate) does
  the same. Refused during your own round.
- Checked: skate3_deck_viewer Release clean; two hidden clients on a local 0.3.8 server: the client, spectating the host and moved 20 m
  away, lands on the host's spot (169.72, 64.03, -199.12) after LB + X. Not checked: a real pad, the Player List row in the movie.
NAME REPLAY AFTER SAVE REPLAY (2026-12-19, branch `replay-names` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "being able to name replays like you can demos"). MERGED into CE main dd7fe267 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/REPLAY_EDITOR.md (Name Replay).
- The replay editor's Save Replay now opens "Name Replay" on the saved file's date name: A / Enter renames it, B / Esc keeps it, then
  the "Saved <name>" line. Checks as a demo name (no \ / : * ? " < > |; an existing replay's name refused).
- Checked: skate3_deck_viewer Release clean (built with pb-rollaway and fullscreen-launch merged in a local test branch); hidden run
  (Skate.Create editor: X menu, Down, A): "REPLAY renamed replay-2026-12-19_15-45-26.s3replay to My Kickflip.s3replay", pictures of the
  entry and of "Saved My Kickflip"; a second save left with B kept its date name. Not checked: by hand, the Advanced Editor's Ctrl+S.
PB DEMOS OF SKATE 2 WORLDS AND CHALLENGE PACKS RUN 2 S PAST THE RUN (2026-12-19, branch `pb-rollaway` from CE main 632dd4ed, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make skate 2/ smokey demos extend demo into the 2s so you can see the rollaway when auto demos are recorded").
  MERGED into CE main 10e727dd (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/modding/PB_LEADERBOARD.md (Rollaway tail).
- Auto Save PB Demos: a run in San Vanelona (or a Skate 2 DLC world) or a challenge pack's game (Smokey's: cc_) saves its demo 2 s after
  the run ends, so the rollaway is in it. A scene that ends first saves what it has.
- Checked: skate3_deck_viewer Release clean; hidden runs with SKATE3_TEST_PB_DEMO: San Vanelona 4 s clip (1758 to 1998), University 2 s.
  Not checked: a real PB run of a Smokey challenge or a Skate 2 challenge.
CONFIG.INI FULLSCREEN: START IN WINDOWED BORDERLESS FULLSCREEN (2026-12-19, branch `fullscreen-launch` from CE main 632dd4ed, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "add fullscreen launch option in the launcher where the game always launchest windowed borderless").
  MERGED into CE main 1fd79f11 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed.
- `fullscreen = off` in config.ini (after resolution; the launcher's game settings page lists it as Fullscreen). On: the first window
  (the loading screen's, carried into the game) starts borderless over its monitor, as Alt+Enter makes it; Alt+Enter still switches.
  A config.ini without the key gets it written once at start. Hidden runs never.
- Checked: skate3_deck_viewer Release clean; a hidden run's older config.ini gained `fullscreen = off` with its comment. Not checked: a
  visible window with it on (hidden runs only here).
LAST POSITION IN ANY MAP; SAFE MODE (2026-12-19, branch `resume-maps` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it save
  position for like custom maps and skate 1/2 maps so closing the game puts you back in the map, add a safe mode in the launcher settings
  thats off by default ..."). MERGED into CE main bbcffe85 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/SPAWN_FIXES.md (Last position in any map).
- The game starts back where you last skated in custom maps and Skate 1 / Skate 2's San Vanelona too. config.ini [maps] safe_mode = off
  (launcher: Safe mode): on = only Skate 3 maps are reloaded. A last map that is not installed any more starts at University's start.
- Checked: ALL_BUILD Release clean with location-tabs, update-check and marker-through-cas merged (local test branch), ctest 262 / 262; hidden starts of University with a last-position.txt naming San Vanelona: "LAST_POSITION start map SanVanelona.skate", the skater at 786.14, -59.34, 882.69; with safe_mode = on: "not reloaded (safe mode: Skate 3 maps only)", the University start; naming C:\gone\Old Park.blend: "is not installed any more", the University start. Not checked: a real custom map or Skate 1 start, the launcher's page.
CHALLENGE MAP: LOCATIONS IN ONE TAB PER GAME (2026-12-19, branch `location-tabs` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "split
  map locations by game into different tabs (tell the skate it session about this too), only on normal challenge map not online").
  MERGED into CE main 0e137627 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/CHALLENGE_MAP_PANEL.md (Locations split by game). The skate-it-maps session was told (its group
  "Skate It" gets the Skate It tab).
- Offline map only: tabs Skate 3 / Skate 2 / Skate 1 / Skate It / Custom Maps for the games that have locations; one game: the retail tab.
- Checked: ALL_BUILD Release clean with the other batch branches merged (local test branch), ctest 262 / 262 (the mission_map_catalog test with its new tabs check is not built in this worktree: no private/missions/University.s3mission); a hidden free skate run (Skate 1 / Skate 2 data and Skater XL maps configured), pause > Challenge Map: tabs Skate 3 (districts and DLC parks) | Skate 2 (New San Van 37) | Skate 1 (San Van 34) | Custom Maps (Skater XL Maps 97), shared notes location-tabs.png. Not checked: a teleport from the new tabs (the rows are the same), the career map's Active / Completed tabs with them.
OPTIONS > CHECK FOR UPDATES IN PLACE OF SIGN IN TO EA NATION (2026-12-19, branch `update-check` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "check updates in the game replace sign in/out of ea nation display the version number as the subtext, if there is a update ask
  the user if they want to update with skate 3s yes/no modal then if they say yes restart and load back into the game"). MERGED into CE main 6a73aceb (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. tools/deck_viewer/update_check.hpp (header comment).
- The Options row reads Check for Updates; subtext "Version <tag> (build N)" (or "Version: build N"). Picking it asks GitHub (the
  launcher's release list) and answers in Skate 3's popup; Yes runs launcher.exe --update-and-play <pid> and closes the game: the launcher
  waits, installs (no second question), starts the game again, which resumes at the last position. Online sign-in stays automatic.
- NEEDS a launcher build with this branch's launcher/ changes for Yes to work (the game's side alone only checks).
- Checked: skate3_deck_viewer Release clean (with marker-through-cas, local test branch); ALL_BUILD + ctest 262 / 262 with the batch's other branches, update_check unit test passes; launcher pytest test_updater + test_update_dialog 13 passed, main.update_and_play parses; a hidden run (SKATE3_TEST_UPDATE_CHECK=1, --build-id 123456) asked GitHub: "V.0.3.4 (build 372339) is out (this build is not a release). Update now? ..." in Skate 3's No / Yes popup (shared notes update-check-popup.png). Not checked: Yes end to end (a launcher build with this branch, a real update and the restart into the game), the row and its subtext in the Options tab by hand.
SESSION MARKER KEPT THROUGH EDIT SKATER (2026-12-19, branch `marker-through-cas` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "going in
  and out of edit skater gets rid of your marker btyw"). MERGED into CE main e82bd1df (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/SESSION_MARKER.md (Kept through Edit Skater).
- The marker is carried across the map reload after Edit Skater (and Play Mode / Call Skater reloads of the same map).
- Checked: skate3_deck_viewer Release clean (with update-check, local test branch); a hidden run: marker placed at 308.60, 74.29, -438.92 (--marker-test), pause > Edit Skaters > Edit Skater (SKATE3_SCENE_INPUT), Finish, back on University: "MARKER kept from the last run of this map at 308.603,74.2875,-438.923 on board" (private\cas put back after). Not checked: by hand, Play Mode / Call Skater reloads, Go To Marker after the return.
PBs ROW IN EVERY PAUSE MENU (2026-12-19, branch `pbs-row-always` from CE main baea7baa, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "make the pb leaderboard always be in the menu"). MERGED into CE main 9f28fb18 (user: "Merge both"; build clean, ctest 262 / 262), not pushed. research/modding/PB_LEADERBOARD.md (Opening it).
- The crossbar's PBs row (while the PB Leaderboard mod is on) now also in every offline mode: right under the Party Play row (free
  skate's Career > Main, 8 rows: the movie's most), else at the end of the first column. Party Play / online placement unchanged.
  With no session going (free skate) it opens on the list of all sessions. Mod page, config.ini comment and docs/MODDING.md say so.
- Checked: skate3_asset_tests + skate3_deck_viewer Release clean; asset_loading passes with the crossbar retail flow run (Career 8
  rows, CareerPark 7, FreePlay 6, FreePlayPark 6, PBs under Party Play); a hidden free skate run's pause menu shows "PBs" under Party
  Play with its trophy icon (shared notes pbs-row-free-skate.png). To run the crossbar retail flow in this worktree: work\retail-ui
  (a junction to skate 3 cpp\work\retail-ui) and build\game\generated\tu3\tu3-mapped.bin (from skate 3 cpp\build-main).
- Not checked: by hand; picking the row in free skate (the same request the Party Play row sends).
REPLAY EDITOR: TRIGGER SCRUB AT MOST 3 S OF FOOTAGE A SECOND (2026-12-19, branch `replay-scrub-speed` from CE main baea7baa, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it so the triggers scrubbing in replay editor is based on tickspeed as if you
  on higher fps the the scrubbing is really fast"). MERGED into CE main f77a478c (user: "Merge both"; build clean, ctest 262 / 262), not pushed. research/REPLAY_EDITOR.md (Timeline keys).
- Not the frame rate (measured, hidden runs holding LT with the editor's rpad= test pad): the normal editor 0.295 of the take a second
  at 30 fps, 0.279 at 710 fps; the Advanced Editor 1.483 / 1.498 s a second. TU3's scrub is 0.005 of the TAKE a tick whatever its
  length, so the kept recordings (replay-keep-footage: up to the 2-minute buffer) scrubbed up to 36 s of footage a second.
- Now the normal editor's LT / RT go at most 3 s of footage a second at full pull (3 / 60 / length a tick, editor_screen.cpp tick):
  a take under 10 s scrubs as TU3. The heads' stick moves (LB + sticks) keep TU3's 0.005 of the take (not asked).
- Checked: skate3_replay_editor_camera_tests (new check_trigger_scrub: 120 s take 5.87 s in 2 s at 30 fps, 5.81 at 240; 5 s take
  2.94 / 2.91) and skate3_deck_viewer Release clean; hidden run (a 20.8 s take, 30 fps): 0.1418 of the take a second = 2.95 s a
  second (0.2952 = 6.1 s before). Not checked: by hand with a pad.

"SAVED YOUR PB" AT THE TOP LEFT; DEMO NOTICES NO LONGER STICK IN PARTY PLAY (2026-12-19, branch `pb-notice` from CE main 4b18645a,
  worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "saved your pb sometimes gets stuck on the screen and can we make it show
  up like where the old chat thing was"). MERGED into CE main baea7baa (fast-forward, user: "Merge it"; build clean, ctest 262 / 262), not
  pushed. research/modding/PB_LEADERBOARD.md (Auto Save PB Demos).
  up like where the old chat thing was"). Merged into CE main (fast-forward to baea7baa), not pushed. research/modding/PB_LEADERBOARD.md (Auto Save PB Demos).
- Stuck: Party Play has no challenge host (main.cpp `if(!party_play_arg.empty())mission_entries_enabled=false`), and the central
  text's 3 s hide lived in the challenge block, so a demo notice (PB, F9 / F10, Rename Demo, the HUD tape's) never left there. A
  scene without a challenge host now hides it itself at central_hide_at (not over a Party Play message: party_central_hide).
- Auto Save PB Demos: one line "Saved your PB: <name>" once the file is on disk (no "Saving your PB ..."), at the top left where
  the online event log was: the chat box (grey) in an online game, else the event log movie (hud2/hud_online_eventlog2, 20 s).
  save_clip / PendingSave `top_left`. Test hook SKATE3_TEST_PB_DEMO=<presented frame> (Auto Save PB Demos over the last 2 s).
- Checked: skate3_deck_viewer Release clean; hidden Party Play runs (University Spot Battle, --party-play ots_univ_01_ol:player):
  F10's notice "HUD_CENTRAL hidden (no challenge host)"; the test PB's line at the top left, still there after the round reset.
  Pictures: shared notes pb-notice-top-left.png. ctest not run (only main.cpp changed).
- Not checked: online (the chat box line); by hand with a real PB; the line under the Movable HUD's moved event log.

SPECTATE NOTICE OFF BY DEFAULT, A CONFIG.INI KEY (2026-12-19, branch `spectate-notice` from CE main c59f59e4, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "turn off "you are spectating" text by default add it as a config only edit";
  the text: "when you start spectating someone, it says summit like you are spectating PERSON"). Details: research/ONLINE.md
  "Spectate notice: off by default".
- The "Watching <name>: B to stop, LB + B for the next" line when online spectating starts (Player List > Spectate, LB + B) is
  off unless config.ini says `spectate_notice = on` (playtest_config.hpp: the key, its comment in the shipped file, the reader;
  main.cpp: online_watch_notice returns early, and Player List > Spectate's own push of the line checks it too). No menu row. The end lines ("Stopped watching", "The player you watched is gone",
  "Nobody to watch right now") are unchanged.
- Checked: build/game Release clean; ctest -E world_query_candidate 261/261 (playtest_config_tests: the default file has it off,
  "on" reads).
- Also checked: two hidden games on a local server, A pressing LB + B: "watching RandomUiB", A's shots after it show no line.
- NOT checked: Player List > Spectate in a run (same flag); spectate_notice = on in a run.
- State: merged into CE main 84ad58ce (user: "Yes, merge it"); main builds clean (a first try hit a missing .obj while other
  builds ran in the same tree; the rebuild was clean), ctest 262/262; not pushed; playtest not rebuilt.
REPLAY EDITOR KEEPS ITS FOOTAGE; LOADED REPLAYS SHOW THEIR SKATER (2026-12-19, branch `replay-keep-footage` from CE main c59f59e4,
  worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "footage should go back in replays after closing and reopening not like
  clear the line so to speak", "make replays save skaters", "the skater gets swapped in demos tho"). MERGED into CE main 6c1b4d0e
  (user: "Merge it"; build clean, ctest 262 / 262), not pushed.
- Leaving the editor no longer clears the recording (TU3: DataSysMan::ResetSystem): reopening shows the footage from before plus what
  was played since. A demo / saved replay shown in place (Load Demo, Load Replay, the Advanced Editor's projects) now puts the game's
  own recording aside and leaving the editor gives it back (Recorder::load / restore, capture.hpp; EditorHost's two exits).
- Such a demo draws the skater it was recorded with (its header's profile, built as a played demo builds him: main.cpp
  demo_skater_model, now shared by launch_player_skater and demo_recorded_joint_names), swapped in place (swap_drawn_skater:
  DebugViewer::replace_character, as the Free Play picker swaps); leaving the editor puts the player's (character_model) back. Not in
  Party Play. Needs the scene's live data: every game that can go online keeps it (online puppet slots); with online off the swap is
  refused and the player's skater shows, as before. The board stays the player's. research/REPLAY_EDITOR.md (R Exit).
- Checked: build/game Release clean; ctest -E world_query_candidate 261 / 261 (recorder_tests: load / restore); hidden run (University,
  --online with the run's config on 127.0.0.1:9): Back at frame 600 opened 599 recorded frames, Load Demo "Zerm broken" showed its
  own skater, leaving the editor put this game's back, Back at frame 1500 opened 1371 recorded frames (kept). Pictures in the shared
  notes (replay-keep-footage.png).
- Not checked: by hand; Load Replay of a .s3replay (same path as Load Demo in place); a demo of another map (travel, then the same
  path); Skate 1 / 2 worlds. Seen, not from this change: the movie's "Estimated Video Length" shows the value of the previous query.

FIRST VISIT TO A MAP: THE QUICK SET BEHIND THE WHOLE BASE SET (2026-12-19, branch `shader-groups`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user 2026-12-18: "loading into map, like skate 1 the fps is
  horrible, and then you reload the map in some kinda way and it like almost doubles the frame rate")
- Cause (their log): since the program census each map compiles its own set on its first visit, and the whole base set (every
  block in) drew for that long: 52.5 s in Skate 1. They went through Edit Skater and came back to the finished set.
- Change, `renderer/src/vk_renderer.cpp` only: the quick set also behind the whole base set and drawn in its place (or an earlier
  map's set of the mask that holds the quick programs); the "Compiling shaders" notice then too; the character library shared
  across the game bits. research/SHADER_LEAN.md 33.
- Checked: Skate 1 with the base set cached and the mask's sets cold: the base set draws 12.7 s instead of 45.1 s (GPU 5.72 ms
  a frame on it, 3.5 to 3.8 on the quick set, 3.5 to 4.3 on the own set); final stills the same file as CE main's dev exe at
  Skate 1 and University; full build exit 0, ctest -E world_query_candidate 261 / 261 (this worktree; CE main's own tree counts 262).
- Not checked: travel between maps in one run, a Skate 2 map, the quick set in motion, AMD / Intel. Open: an NVIDIA driver thread
  busy for the first 17 minutes of their run (SHADER_LEAN.md 33, "seen on the way").
- State: MERGED into CE main 4b18645a (user: "Merge it"; build clean, ctest 262 / 262), not pushed. Before: committed on
  `shader-groups` (68f7fe83, then main c66b9530 merged in: 261 / 261 again), waited for
  the user's word. Test folder `.TESTING BUILDS\Skate 3 Community Edition - First Visit Fix`, build 373761 (2026-12-19, user:
  "Build it"): the user's game data copied in, launcher repointed, updates off; smoke SHUTDOWN clean presented=900, validation 0.
  Their copied shader cache already holds Industrial's and Skate 1's sets: the change shows on a map not visited since 671478.
REPLAY EDITOR: FISHEYE BORDER ROW, SHARPER FISHEYE (2026-12-18/19, branch `replay-fisheye-border` from CE main 92bd61fb, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it so the black area around this is togglable also, the rendering of the
  character looks low res"). Merged into CE main (c66b9530, user: "Ye merge ir"), not pushed.
- The editor menu's new "Fisheye Border: On / Off" row (HOST, after HUD; EditorModel fisheye_border, EditorHost::fisheye_border,
  session only). Off: a full-frame fisheye (camera_rig.hpp full_frame_half: the field narrowed until the corners are 70 degrees off
  the middle). Render Video passes it on (--render-fisheye-border-off). The HUD row's popup is now on_off_popup (both rows).
- Sharper: a fisheye frame whose middle is stretched past 1.25x is drawn at twice the size (DebugViewer lens_supersample ->
  FrameParams::replay_fx.supersample -> ensure_render_targets; at most the 200% scale, 8K at most); a video frame drawn at twice
  its size is halved before it is written. 10 mm: 3.4x stretch -> 1.7x (border on), 1.1x (off). The Advanced Editor's Fisheye
  gets it too. research/REPLAY_EDITOR.md (the lens paragraph).
- Test hook: SKATE3_TEST_EDITOR_LENS=<mm> / SKATE3_TEST_EDITOR_BORDER=0|1 (beside SKATE3_TEST_EDITOR_HUD).
- Checked: build/game Release clean; replay studio tests (full_frame_half); hidden --demo-play runs at 10 mm, border on (2560x1440
  internal, round edge as before) and off (full frame); Render Video 1280x720 at 10 mm border off: a 1280x720 file, full frame.
  Not checked: by hand with a pad (the row, the zoom crossing 24 mm: one resize hitch each way); a before / after of the blur
  (no old exe with the hook); the Advanced Editor's Fisheye; Render Video with the border on or with render supersampling.
EDIT SKATER: EVERY MARQUEE ITEM FOR WOMEN (2026-12-19, branch `cas-hair-both-genders` from origin/main 715fee2d, worktree
  .claude/worktrees/cas-both-genders; user: "can u make it so the hair that works on the guys like sammys and shingos hair is also able to
  but put onto female skaters", then "i dont want any filters i just want all the marque items for women too").
- update_parts_list: a female skater's lists keep every marquee part (source marquee) whatever its gender, always; men unchanged.
- Hair: the host already moves marquee hair onto the female skeleton and head (marquee_rebind, "onto Skate 3's female head").
- A man's marquee top on her: her own arms (CorrectTorso) and the Both Genders fit over her undershirt (cas_live_skater cross_gender).
- Checked: build/game Release clean; ctest -E world_query_candidate 261/261; hidden female runs: Body Mods > Hair "Sammy Hair Sammy"
  and Shingo's hair on her head (no clipping seen), Chris Cole Shirt with arms_female_bicept.
- Not checked: marquee pants / hats / shoes on her, by hand, online.
- State: pushed to main.

PLAYTEST 671478 (2026-12-18, CE main 409208d8; user: "rebuild playtest"). Rebuilt in place: 904809 plus Play Mode in place
  (7cbcf004) and the Skate 1 decals / Dynamic Lighting fix (merge 409208d8). GitHub had nothing new.
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262 (the merged tree's first build); launcher pytest 288
  passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-671478.md, since V.0.3.4; 904809's notes / .sig moved to the shared notes folder.
- State: PUSHED to GitHub main 3c524698 (user: "Push it"; GitHub had nothing new). Not published.

PLAY MODE CHANGES IN PLACE (2026-12-18, CE main session, in CE main; user: "small bug do it here", "changing difficulty reloads the world")
- Game Settings > Play Mode no longer reloads the district: physics_mode changes once the menu closes and the mode-keyed settings the
  load read are read again (GraphSkater::set_physics_mode: ground / pumping / push limits / height override, the Realistic Mod's
  mode-keyed stock; main.cpp: KnownAir mode, grind lock, the surface profiles and ground stock, the deck force offset, the speed
  wobble). Later loads keep it (g_play_mode_chosen -> --physics-mode). The run's history is tainted from that tick (its header has
  the start's mode). Party Play keeps the reload (its physics are the party's).
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262; hidden University run (--menu-screen GameSettings,
  select, right): "PLAY_MODE normal (in place ...)", no travel, 900 frames, SHUTDOWN clean. Not checked: by hand; riding feel
  against a fresh Normal load (the same loaders and keys); a map travel after the change.
SKATE 1: DECALS WRAP, DYNAMIC LIGHTING NO LONGER BLACK (2026-12-18, branch `skate1-dark-decals` from CE main fe02d29b, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters, session local_381e03af; user on build 904809: "skate 1 map is extremenly dark", "also skate 1
  these decals get fucked up royally", "also lamps dont light the ground now").
- Not today's changes: the old exe (CE main before a25e36d7) and 904809's code draw the same at the same spots; both came with the
  shader rewrite (Skate 1 on its own programs, in 372339 too).
- Decals: tools/generate_world_shader.py: a Skate 1 program's `decal` sampler is repeat or clamp by the material's FLAG_DECAL_CLAMP (the
  effect's wrap, Skate1MaterialRule::decal_wrap), not clamp for all. research/SKATE1_WORLD.md 6.
- Dark: map.frag Dynamic Lighting decodes a Skate 1 / 2 program pixel's lightmap itself (it read 0 = deep shade), and a Skate 1 program
  takes the live light as light^0.66 (measured to meet Dynamic Lighting off). research/SKATE1_WORLD.md 6, numbers there.
- Checked: hidden runs with a snapshot of the user's settings (Aurora night sky -2, exposure -1, fog medium, Dynamic Lighting on):
  Library night / day and Warehouse, against Dynamic Lighting off; the mural mound by day (notes: skate1-mural-before-after.png,
  skate1-night-before-after.png). tests/rendering/host_graphics_check.cpp's map.frag text check updated.
- NOT checked: the user's lamp post (no position; painted lamps light the Warehouse street's ground after the fix); the long graffiti
  bank in their screenshot (same fix as the mound); Skate 2's programs under Dynamic Lighting (they take the decode fix, not the 0.66).

PLAYTEST 904809 (2026-12-18, CE main e89892bf; user, through the performance bugs session: "if it's got all branches in and GitHub
  pulled down make playtest", then here: "Merge both"). Rebuilt in place from e89892bf: today's shader compile change, baked
  reflections and compile split part A (dd11a533; no reflection packs shipped: only University / DownTown are baked, dev cache),
  Drifty's 4 GitHub commits (merge 5ed35b5c: Challenge Maker Place in World + Place list, research script cleanup; HANDOFF.md
  conflict, both kept), ce-bugs-dec18 (merge 8148a219), demo-blend-export (merge 2dfced34; renderer declarations conflicted, both
  kept) and e89892bf (blend_export's opens through skate3::io: long_paths_runtime_opens failed after the merge).
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262; probe signed in to a local 0.3.8 server; launcher
  pytest 288 passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-904809.md, since V.0.3.4 (GitHub tag on f27379b2, the 2026-12-17 push). 372339's notes / .sig moved to
  the shared notes folder. First start of this build compiles the map shaders once (the map shader changed).
- Not checked: Export to Blender, the Weather / Christmas lock and the Place in World by hand; Wispp's official server.
- State: PUSHED to GitHub main 78b1239c (user: "Push it"; GitHub had nothing new). Not published.

SHADER COMPILE SPLIT, PART A: THE CHARACTERS' HALF, THE PARK CENSUS, THE QUICK SET (2026-12-18, branch shader-groups, worktree
  .CLAUDE WORKSPACES\skate3-ce-shader-census, side session "performance bugs"; user: "start on splitting the pipelines so we can
  compile really fast").
- Done (research/SHADER_LEAN.md 32): a frame's set holds the characters' `skatepark` programs or their `default` twins, not both
  (mask bits 30 / 31 from park_flags.x); the world census follows the same flag; behind the stand-in a quick set (the few
  programs that shade nine tenths of the world's triangles) compiles beside the whole one and draws until it is ready.
- Checked (cold, this PC, hidden runs): University's whole set 41 s -> 21 s; San Vanelona's 35 s -> 32 s with 93 % of the world
  right after 16 s; MegaPark 13 s. tick-paced stills with the frame's whole set in use, this build against CE main a067f4de's, at University, MegaPark (a park frame) and San Vanelona, the skater in view: the PNG files are byte-identical in all three. The stand-in, the quick set and the whole set side by side: the session notes folder, shader-quick-set-stages.jpg. Full build, ctest -E world_query_candidate 260 / 260.
- Not built: per-group pipelines (the world's opaque clusters and the characters drawn by program group). A set's three
  libraries are level now (20 / 21 / 20 s at University), so that is what going lower takes: about 12 to 15 s, for a rework of
  the world and character draw loops. The user's call.
- State: merged into CE main 2026-12-18 (user: "Ye merge that"; fast-forward, first commit aaaa818a). Not pushed. No playtest or
  test folder holds it yet: the first start of a build with it compiles its shaders once from scratch.
SHADER COMPILES: SHORTER, SIDE BY SIDE, KEPT ACROSS A QUIT (2026-12-18, branch shader-census, worktree .CLAUDE WORKSPACES\skate3-ce-shader-census,
  side session "performance bugs"; user: "compilation seems to take a while even on my cpu", then "shader compilation doesnt save so
  you have to redo sometimes and it should not take as long as it does, make it use like as much cpu as you got").
- Done (research/SHADER_LEAN.md 31): a frame's shader set is compiled with the world programs the loaded map's materials name
  (map.frag s3_programs words, the generator's guarded cases, vk_renderer.cpp map_programs); the frame's set, the whole base set and
  a new mask's set compile side by side (map_pending, map_compile_slots) instead of one at a time; the cache file is written as
  each shader ends and when the game closes mid-compile.
- Checked (cold, this PC, hidden runs): University's frame set 74 s -> 41 s, everything 192 s -> 117 s; San Vanelona's frame set
  over 200 s (269 s in the user's log) -> 35 s; a restart after a close mid-compile had the frame's set in 68 ms; stills with the
  census on and off byte-identical; full build exit 0, ctest -E world_query_candidate 258 / 258.
- Not checked / open: the priority change in real play; AMD / Intel; Skate 1 maps. One shader is still one driver thread (a set
  uses 3 threads): using more means splitting the world shader into program groups with their own pipelines, a change of the
  world draw loops, not made. After a merge every PC compiles once more (the map shader changed).
- State: merged into CE main 2026-12-18 (user: "Merge it"; fast-forward, first commit a25e36d7). Not pushed. No playtest or test
  folder holds it yet.
REPO CLEANUP: OLD ONE-OFF SCRIPTS REMOVED (2026-12-18, branch `cleanup-unused`, worktree .claude/worktrees/cleanup-unused; user: "can u go through and clean up all the old unused stuff in the project")
- Removed 49 one-off research/ scripts that patched HANDOFF.md / MISSION_SYSTEM_AUDIT.md once during the 2026-11-08/09 mission audit (append_*, finalize_*, repair_*, refine_*, fix_*, restore_append_handoff, final_audit_checkpoint); nothing referenced them. The build_*.py index builders and the CSVs stay (cited by research/MISSION_SYSTEM_AUDIT.md). Removed docs/rendering/ROOT_INTEGRATION.patch (already applied to the root CMakeLists.txt). Old text: git history.
- Kept on purpose: compare_*_reference tools (made the research/*-native.json parity evidence), tools/private_build_bundle.py (docs keep it for old checkouts), SETUP_NATIVE_SHADERS.cmd (still the character-shader path), snapshot_audit / verify_audit_preservation (PROJECT_MEMORY rule), tools/test_*.py not wired into ctest.
PACKS LOCK THEIR MODS, [maps] KEYS ADDED, STICK IN THE REPLAY X MENU (2026-12-18, branch `ce-bugs-dec18` from CE main 9e65cb4f, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters, session local_381e03af; user: "packs like the xmas pack and weather pack dont let you use then
  until youve downloaded the relavant packs" / "the launcher still doesnt add the skate2_data/skate1_data things into the config if they are
  not there" / "replay editor navigation the anagalog stick doesnt work to move only the dpad does specifically the like replay settings where
  you press X").
- Packs: ModHost::pack_missing (main.cpp: no Weather pack / no Christmas pack found at launch). Game Settings > Mods greys the entry out
  ("Weather (Needs Weather Pack)", "Christmas (Needs Christmas Pack)", before the Graphics Overhaul check) and ModManager::Impl::start
  never starts it, whatever config.ini / mods.txt say. Launcher (gui/main_window.py _builtin_blocked, now a reason string): the same cards
  greyed, switch disabled, unless the profile has an enabled pack of that type or gamedata\weather|christmas holds a folder of the
  player's own (no .sce-launcher.json).
- [maps] keys: bundled_game.restore adds the defaults' missing [maps] lines (skate2_data, skate1_data, ...) as it did [mods];
  GameSettings.add_missing skips a key any section already has (older files kept skate2_data above [maps]). Runs at launcher start in
  a bundled game folder only.
- Replay X menu: EditorScreen::pad gives an open popup / the help FE keys 12..15 from the editor's own records: D-pad OR left stick,
  repeating while held (was D-pad edges only).
- Checked: launcher pytest test_bundled_game / test_game_settings / test_game_files / test_mods_ui 40 / 40; mods_check (packless
  manager) and editor_camera_tests (spy help screen) extended.
- NOT checked: in game by hand (the greyed cards, the stick in the X menu); a config.ini with no [maps] section at all gets nothing.

PLAYTEST 372339 (2026-12-17, CE main 516572e1; user: "once the edit skater thing looks good merge and rebuild playtest", then on
  GitHub's commits: "Merge, then build"). Rebuilt in place from 516572e1: Edit Skaters card (ad95c2fd, narrow card merge 516572e1), the
  0.3.7 fallback removed (532e50b8: builds join the 0.3.8 server only), flat hair / skin after a load (fd0a1a4e), Drifty's 8 GitHub
  commits (merge c4e92d79: Challenge Maker, Both Genders filter, lamp colour, God Rays at night, double click fullscreen; only
  HANDOFF.md conflicted, both sides kept).
- Checked: build/game Release clean, ctest -E world_query_candidate 260 / 260 (fd0a1a4e and again at 516572e1); probe signed in to a
  local 0.3.8 server (build 5144b12a); launcher pytest 286 passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean
  presented=600, validation 0, "online: release 0.3.8".
- Notes build-dist\discord-372339.md, since V.0.3.2 (GitHub tag on 3a60ee2d, the 2026-12-16 push). 997639's notes / .sig moved to the
  shared notes folder.
- Not checked: Wispp's official server on 0.3.8 (local server only); Drifty's features by hand; the user's edited card art (pending).
- State: PUSHED to GitHub main f27379b2 (user: "Push it"), with Drifty's a5019f48 (Hawaii Five-Up in Party Play, DLC worlds
  find their challenges) merged first: build clean, ctest 260 / 260. a5019f48 is not in playtest 372339. Not published.

BAKED REFLECTIONS: PROBES OF THE WORLD, READ BY THE WET GROUND AND THE SHINY MATERIALS (2026-12-17 / 18, branch
  `baked-rain-reflections` from CE main a72e2125 with main fd0a1a4e merged in, worktree .CLAUDE WORKSPACES\skate3-ce-shader-rewrite
  (the folder keeps the shader rewrite's name), session "performance bugs"; user: "scope time needed for you to generated nice
  high quality baked reflections for the rain, it would get packed into the games file, you could make it work with the dynamic
  lighting by sampling the word brightness hdri average color and sun color multipied by the reflections", "Build the trial",
  "we also wanna add these reflections to the shiny items when graphics overhaul is on"). MERGED into CE main 2026-12-18 on
  the user's word ("eh seems good merge it"); not pushed, in no playtest. Details: research/modding/WEATHER.md "Baked reflections".
- What it is: probes (the world seen from points 24 m apart over the ground: its lit picture, its lightmap view, its distances)
  baked by the game itself from its Live Reflections cube (SKATE3_BAKE_REFLECTIONS, tools/bake_reflections.py) and read at run
  time (map binding 26, the 7 x 7 probes round the camera). With Live Reflections (the default with the Graphics Overhaul) the
  live cube is read toward the point the probes' distances give, for the wet ground's off-screen part and every shiny
  material's cube lookup; without it the wet ground shows the probes' own pictures, relit, where it showed the clouds.
- The packs are NOT in the repository. 2026-12-18: probes are 128 a side now (31 KB, was 511 KB; stills at 512 / 256 / 128 show
  no difference) and a bake covers the whole connected ground: University 2,381 probes 74 MB, DownTown 3,267 probes 102 MB, both
  in the main checkout's `local/cache/reflections/` (a test folder: `gamedata\cache\files\local\cache\reflections`). The other
  23 maps are NOT baked (the bake was stopped: it ran on the GPU while the user played). No pack: no change anywhere.
- Checked: ctest reflection_probes; stills old / new at the University spawn in rain (the game camera, looking down, with and
  without the on-screen reflection), with Live Reflections off, with Dynamic Lighting on, and the glass building in clear
  weather; `--validation` 0 messages; cost about +0.05 ms in rain and +0.1 ms facing glass at 1440p (one quiet pair).
- Checked 2026-12-18: a walk across probe borders in rain (2 x 60 stills, no seam), `--validation` 0 messages, full build, ctest
  260 / 260. No clean cost number for Live Reflections on / off yet (the one taken ran beside the user's game).
- Open, the user's calls: where the packs ship (with the game: about 0.5 to 0.8 GB for all worlds; or baked on each PC), lamps
  at night in the probes' own pictures. Not done: the other maps' packs (bake only while the user is not playing), AMD / Intel.
SHADER SETS AFTER A LOAD: THE NEAREST KEPT SET DRAWS, AND "COMPILING SHADERS" WITH A BAR (2026-12-17, branch `standin-nearest-set`
  from CE main 532e50b8, worktree .CLAUDE WORKSPACES\skate3-ce-standin-fix, session "performance bugs"; user, on the merged shader
  rewrite: "the hair and skin on shader rewrite works fine on first boot but when loading in after its like it defaults to
  performance mode looking hair almost", "after playing for a bit it fixed itself", "if it was just shader compilation thats fine
  but you need to report that to the user maybe add a loading bar when shaders are compiling"). In CE main (fast-forward) on the
  user's word of the same day, on the before / after picture: "cool put ts in main". Not pushed; not in a playtest yet. Details:
  research/SHADER_LEAN.md 30.
- What it was: the stand-in shader set (the simple start-up shaders) drawing after loads, for as long as the new place's or
  setting's own set compiled: 40 s to 4.5 minutes each time in the user's run (their test folder's last_run.log), because no kept
  set covered the new frame mask and the whole base set (370 s there) was not in yet.
- Now: (1) where nothing covers the mask and the base is still the stand-in, the kept set nearest the mask draws meanwhile (the
  blocks it lacks are not drawn until the mask's own set is in; another game's kept set lends its skater alone); (2) while a frame
  draws with less than its own shaders, "Compiling shaders" and a bar show under the FPS counter's place (an estimate by the last
  compile's time; not in rendered videos). Diagnostics SKATE3_HOLD_BASE_SET=1, SKATE3_NEAREST_SET=0.
- Checked: this branch's own dev build; before / after stills inside the compile window after a load (MegaPark -> University,
  University -> Skate 2's San Vanelona), the log lines of each, no notice at a normal start nor once the set is in; full build,
  ctest 258 / 258 (-E world_query_candidate). Not checked: AMD / Intel; the bar is an estimate, not a measured progress.
EDIT SKATERS: ONE CARD, ONLINE NAME (2026-12-17, branch `edit-skaters-card` from CE main 2515b1ea, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skaters; user, on a photo: "remove the stars in yellow and the brighter bit outlined in red", "also
  remove team skaters we dont need em and remove team name", "name of the skater should be your online name too, pull it from the online
  name and then changing name changes that").
- TeamManagementScreen::fit_edit_menu (assets/src/pause_submenus.cpp): mPlayerCards' player_1..4 hidden and player_0 moved to player_2's x;
  the six faint stars (mPlayerCards' unnamed children, one symbol) hidden; the lighter bar under the menu is mColor.mBacker: hidden, and
  mColor's other shape stretched down to the bar's bottom so the card is one colour to the footer; the bar's X New Team Name hidden. X does
  nothing now, left / right too (they moved onto the teammate cards).
- Narrow card (user, a photo of the middle column: "squish the ui too so its only like this send the bg if you need and ill edit it"):
  assets/art/other_panel/edit_skaters_card.png (720 x 1506 = 240 x 502 UI units at 3 px a unit; cut from the full card's 4K capture,
  the left 200 px + the right 520 px joined where the torn edges match; the user may send an edited one) is embedded with other_panel.png,
  loaded by PauseMenuHost into TeamManagementScreen::card_art and drawn as panelParts' image_override, squeezed to 240 units around the
  stage's middle; panelShadow / panelGakBlue / panelGakYellow / panelPatternFill and mColor hidden; buttonHelp right-aligned in its footer.
  Without the art the full-width card above is kept.
- Online name: TeamManagementScreen::online_name / rename_online (PauseMenuHost members, set in main.cpp at each load). The player's name
  shows config.ini online_name when set; Change Name takes only the server's characters, and an accepted name goes to online_settings,
  Session::rename (the next sign-in uses it; a session signed in now keeps the old name) and config.ini online_name (save_setting).
- Checked: hidden runs (--menu-screen MyCareerTeam, scratch config.ini online_name = ClientTest): one card in the middle named ClientTest,
  no stars / bar / team cards / X; right, right, left change nothing, down goes to Change Name; the narrow card at load, after B (gone,
  the crossbar back) and reopened from the crossbar (fades in narrow from its first frame). NOT checked: typing a new name (no typing
  test aid); the player's real portrait in the card.
MENUS BY MOUSE AND KEYBOARD (2026-12-17, branch `ui-mouse-keys` from CE main 4e4b8db2, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods;
  user: "make every UI mouse and keyboard navigatable", then "naw let the mouse actually select items too"). Details: research/MENU_MOUSE.md.
- Mouse on the game's own menus: the APT player records where each named part drew (apt_record_drawn); viewer/examples/menu_mouse.hpp
  maps the shared controls (menu_picker / crossbar / Game Settings / Edit Skater rows, teammate cards, tabs, button prompts, value
  arrows). Hover moves the highlight, a click selects, the wheel steps, the right button is B. The host's settings grid (Mods > Other,
  Party Play setup) reports its cells the same way. Screens that read the pad themselves get clicks as pad presses.
- Keyboard: over a menu Enter is A (no longer Start) and Esc is B; in play Esc opens the pause menu.
- Checked: build/game clean; menu_mouse_units (new); ctest 259 / 259; hidden runs: crossbar rows / categories / Profile's B prompt /
  wheel / right button, Mods > Other across both columns, Edit Skater rows, Esc / Enter / Esc / Esc by posted keys.
- 2026-12-17 (user, on the test build: "i should be able to click here and it select it"): Edit Skater's thumbnail grids (T-Shirts and
  the rest: mThumbnails.mThumb<n>) take hover and click, moving by rows and columns; the colour swatches (Skin / Hair / Edit Clothing,
  controls/highlight_color) move one step a frame and never press A there (A is the screen's Accept); those screens' rows light the row
  itself, not its label. Checked in hidden runs (T-Shirts bottom right tile -> Edit Clothing; Skin: Hue, then a swatch).
- Main's Custom Selection card keeps its own mouse (random_picker_mouse): the menus' mouse is off while it is open.
- Not checked: the pad-press screens (a challenge's start card, results, rewards, Party Play) in a run; slider notches have no
  click-to-set; the Replay Editor is left to its own input.
- State: merged into CE main 93ea3310 (user: "Merge it"); merged tree builds clean, ctest 259/259 (the @file test aid now opens through
  skate3::io for long_paths_runtime_opens); not pushed; playtest not rebuilt.

TAS HUD: A VIEWED TICK KEEPS ITS PARTY PLAY UI, THE LOWER HUD ABOVE THE EDITOR, A DEBUG READOUT (2026-12-17, branch `tas-hud` from CE
  main a72e2125, worktree .CLAUDE WORKSPACES\skate3-ce-tas, TAS session; the user: "i still dont got the skate 3 party play UI when i
  change inputs, or rerunning also i want some debug info, like have i landed the speed im going ... where the FPS counter normally goes").
  docs/TAS.md (Going back, Debug info).
- Why the UI went: a kept picture on screen (scrubbing, editing, after Re-run) cleared the whole HUD (PauseMenuHost host_overlay_only),
  and over the game the editor (y 328..720) covers the Party Play HUD's lower half (timer, score bar, leaderboard, trick display).
- Each tick's picture (tas_host.hpp ViewFrame) keeps the trick display's record, the party's ChallengeHud (shared while equal: the struct
  has a defaulted ==) and timer, and a Readout. A viewed tick puts them on the HUD movies (main.cpp party block, demo_hud::trick_feed);
  PauseMenuHost keeps the HUD layer (host_overlay_hud) and drops the live menus / end cards; seeks still show no HUD.
- assets::set_hud_lift(editor top): with the editor over the game, every HUD element whose centre is below it is drawn the same height
  higher. Readout: PauseMenuHost::set_tas_readout at the FPS counter's place under the TAS bar; Ctrl+D / right-click View > Debug info.
- Checked (hidden, the user's Industrial 1-Up file, filmed): the HUD lifted over the editor live; tick 1143 viewed: its timer 17, 680 pts,
  the trick display's "Dark Late Heelflip 180 935"; tick 874 after Re-run: its own HUD; Ctrl+D off / on; TAS tests pass.
- Found, NOT this branch: the user's Industrial file (build 675736) desyncs at tick 111 on current main too (it then bails at 1537, 0 pts).
- MERGED into CE main on the user's "looks good put it in main" (main merged into the branch first: demo-seal 835b1e63; the
  merged tree rebuilt and checked hidden). Not pushed; not in a playtest yet. Not checked: real mouse / keyboard, Beside /
  Pop out with the new HUD. Worktree .CLAUDE WORKSPACES\skate3-ce-tas kept for more TAS work.

DEMO SEALS MERGED: OFFICIAL BUILDS SEAL LIVE DEMOS (2026-12-17, branch `demo-seal` from CE main a72e2125, worktree
  .CLAUDE WORKSPACES\skate3-ce-demo-seal, CE main session; the user: "they should be sealed, with checksums so if someone makes a custom
  build it cant be verified on ours"). Players' text: docs/DEMOS.md "Seals"; format: replay/demo demo_file.hpp "seals".
- Save: a clip ends with `seal <hex>` = HMAC-SHA256 (BCrypt) of every byte before that line, keyed with online::demo_seal_secret()
  (release_gen: SHA-256 of "skate3 community edition demo seal\0" + the release key, as the map pack key; all zero without the key).
  Only the clips of a run begun sealable (main.cpp history_seal): not --hidden / --frames / --screenshot / --menu-input /
  --script-input / --record / --virtual-pad-input / --tas, nor with any SKATE3_TEST_ variable set. TAS exports are never sealed.
- Play / verify: check_seal at load (DEMO SEALED / DEMO NOT SEALED). A seal that does not match (an edited file, another build's
  key) makes the demo "not verifiable" everywhere the re-run's verdict shows (demo_report, the end notice, --demo-verify's exit
  code 2 and closing message, the Replay Editor's Validate). NO seal still verifies, with a warning ("verified, but not sealed",
  could be suspicious; exit code 0): the user, 2026-12-17: "allow old demos to still be verified atm just warn the user that it
  was before seals and so could be suspicous" (a `shortcut:` in main.cpp demo_seal_warning: make no seal block once old demos
  are gone). A build without the key gives the same warning. Old builds skip the seal line (a newer build's line).
- Checked: demo_file_tests (a seal holds; one byte changed, another key, the line removed and a non-sealable history fail),
  ctest 258/258, 0 warnings. End-to-end, hidden: a scripted 12 s recording is saved unsealed ("clips not sealed (a scripted /
  test / TAS run)"); --demo-verify of it: VERIFIED + the NOT SEALED warning, exit 0; the same file sealed by Python's own hmac
  (key from the build's generated online_release.inc, never printed): DEMO SEALED + VERIFIED, exit 0 (the BCrypt seal matches an
  independent HMAC); that copy with one header byte changed: NOT VERIFIABLE ("the seal does not match"), exit 2.
- NOT checked: a live pad recording in a visible game (hidden runs never seal, by design); the playtest exe.
- Limits (told to the user): the key is inside the official exe; an input tool outside the game feeding a virtual pad is sealed;
  plugin mods (signed) can place the skater (recorded as teleports).
- MERGED into CE main 835b1e63 on the user's "Merge it" (main had not moved: the merged tree is the tested branch tree,
  ctest 258/258 there). Not pushed; not in a playtest yet. Worktree .CLAUDE WORKSPACES\skate3-ce-demo-seal can go.
DEMO TO .BLEND EXPORT: --export-blend BUILT, FIRST VERSION (2026-12-17, branch `demo-blend-export` from CE main a72e2125, worktree
  .CLAUDE WORKSPACES\skate3-ce-demo-blend, side session of the CE main session; the user: "start research for making it demos can be
  exported to .blend file where all the camera settings transfer and the rendered mesh, use the frustum culling ...", then "Start building").
- What: `skate 3.exe -demo-play clip.s3demo --export-blend DIR` renders the demo (the video too) and writes DIR\clip.blend through Blender
  in the background: the camera keyed every frame, the world triangles the view cull drew (by retail model; far proxy and sky apart),
  lightmapped emission materials, the best streamed textures, the player as mesh + PC2 vertex cache (CPU skinning + cloth), the sun.
  research/DEMO_BLEND_EXPORT.md section 0 (what is in, code map, checks, sizes); docs/DEMOS.md "Export a demo to Blender".
- Checked: ctest blend_export_tests (9); assembler on Blender 5.2 + 4.2; a hidden University export (22 s clip: 219 objects, 260 k
  triangles, 618 textures, 655 camera keys, ~300 MB) and frames 100 / 300 / 500 rendered in Blender beside the game's video.
- Then (user: "dont worry about other skaters however the character rendering it looks shiny try and make bsdf setup look like skate 3s,
  also test skate 1 and 2 very important"): the skater shaded by the game's own character lighting (`S3 Character Shading`, matte, the
  game's tone curve); each game's world light (Skate 2 chromaticity x 4.5 + its per-area fog, Skate 1 colour ramp + distance haze, no
  tone), the world exposure keyed per frame (`S3 Exposure`: Skate 1 / 2 meter theirs). Skate 1 + Skate 2 demos exported and compared
  with the game's video: within ~3-8 % brightness (research/DEMO_BLEND_EXPORT.md 0 "Checked"; shared notes demo-blend-skate1-skate2.png).
- Then (user: "Add the button"): the Replay Editor's Export to Blender row (after Render Video in a demo's editor menu): Render Video's
  job with --export-blend into blender\<name>\ beside videos\, cover "Exporting to Blender", its own message. Checked in a hidden run
  (SKATE3_TEST_DEMO_RENDER + SKATE3_TEST_DEMO_RENDER_BLEND=1): the copy rendered 116 frames, Blender built the scene, the editor left.
- NOT done: other skaters / peds / traffic (user: not needed), props, tree sway, UV scroll, lens FX, weather, bloom;
  --render-take and DLC maps not tried. main.cpp touched in 6 places (flag, sink, render end): merge after `demo-seal`. Not merged, not pushed.
SHADER REWRITE MERGED: EVERY WORLD MATERIAL OF SKATE 1 / 2 / 3 ON ITS GAME'S OWN SHADER PROGRAM (2026-12-17, branch `shader-rewrite`
  from CE main 0a484e0e, worktree .CLAUDE WORKSPACES\skate3-ce-shader-rewrite, session "performance bugs"; held from 2026-12-14, the
  user: "start a permanent separate branch with it marked as do not merg until explicitly said"; merged on the user's word of
  2026-12-17: "after youve fixed that looks good to me merge it into main"). Details: research/SHADER_LEAN.md (1 to 28),
  research/PERFORMANCE.md (17 to 22). The branch's own full entry: `git show 2087d671:HANDOFF.md | sed -n '1,148p'`.
- What it is: the translated Xenos pixel programs of all three games (61 Skate 3 + 28 Skate 2 + 42 Skate 1) draw every world
  material (each load prints `WORLD_PROGRAMS <n> materials run a game's own program; without one: none`); the translator's dead
  fetch cases folded (tools/shader_fold.py); the world material bank as a storage buffer; the five shader modules with translated
  programs sealed in the exe, opened with the player's own big/shaders_final.big (renderer/src/sealed_shaders.*); first boot on a
  stand-in set and per-game shader sets; Skate 2's and Skate 1's auto exposure, sky and water; the arena video screens; tree /
  alpha performance (the leaves' depth pre-pass, the frame cull halved).
- Build inputs: CMake SKATE2_RENDER_BIG / SKATE1_RENDER_BIG (defaults `Native build\skate 2 data\data\big\render.big` and `Native
  build\skate 1 data\data\big\render.big`, found from SKATE3_FILES); without one, that game's world keeps map.frag's stand-in paths.
- Last fixes before the merge (2087d671; user 2026-12-17): University's entrance sign (the one mesh there without a TEXCOORD1 drew
  a strip of its lightmap page in the letters, the same on main before; it takes no lightmap now: white letters where the console
  draws them black, the user's choice, "keep it white like you have") and Skate 1's glare cards
  and light cones, blended as their effect's blend state says (the X Games lights were cut out at half alpha).
- Checked at the merge: the merged tree (main 35e2a1d1 + the branch) builds whole, ctest 258 / 258; University, San Vanelona and Skate 1's
  world load with `WORLD_PROGRAMS ... without one: none`; `--validation` 0 messages with a warm cache (1 on the first start of a
  new build: the stand-in set's depth pre-pass, known, "not invalid"); stills of the sign and of the X Games lights on the real
  set (notes folder of local_21432801: sign-and-xgames-lights-before-after.jpg).
- Open: nothing compared with real-game pictures; AMD / Intel untested; the first start after a new build compiles the real shader
  set for 1 to 5 minutes (the start-up set draws meanwhile); the HOST simplifications of SHADER_LEAN.md 25 / 26; not in a playtest
  build yet (test folder "Skate 2 Shaders" = build 495809); not pushed. Decided by the user 2026-12-17, not open: Skate 1's glass
  and fence families (blend state ..._NoBloom) stay cut out at half alpha ("fine cutouts ... the glasses look cool blacked out").
SELECT RANDOM: SMOKEY'S CHALLENGES BACK IN A SESSION; CUSTOM SELECTION OF THE MAPS (2026-12-16, branch `random-custom-select` from CE
  main 3a60ee2d, worktree .CLAUDE WORKSPACES\skate3-ce-random-select; user: "add smokeys challenges back to the random map selection,
  also allow the user to pick out a "custom selection" where your able to disable specific maps"). Details: research/ONLINE.md
  "Select Random: Smokey's Challenges back in a session; Custom Selection".
- The host's Select Random keeps the challenge packs' games (Smokey's Challenges) with others in the session again; only custom maps
  stay out (241fde4d had dropped both).
- Both Select Random popups (Online Challenge Map, Party Play map) have a Custom Selection row: A opens a card of its own (the
  house settings card, the game's list look; user: "make a custom UI element try and follow the skate 3 style"): a game's
  challenges two to a line, enabled ones glowing, disabled ones plain (no On / Off words), the cursor the game's chevrons; A one,
  X all of the game, LB / RB the game, B back. Off maps are kept in local/select-random.txt.
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (this fresh build tree); two hidden games on a local
  server: the host's popup with a second player lists Challenge Packs (193 games); the card toggled 2 maps + a game of 24 -> 167;
  shots: enabled ones glow, disabled ones plain, the chevron cursor, the LB / RB hint pictures.
- 2026-12-17: the cursor's chevrons point in; 15 tight lines (32 units); a search bar at the top (click / Y / Tab -> the house
  "Search" entry; results across every game); the mouse on the card; a Presets row: the current choices saved under a typed name
  (A load, X delete, Y save; local/select-random-presets.txt). Checked in the hidden duo (search, save / load / delete a preset).
- NOT checked: the Party Play popup's Custom Selection in a run; a real pad; a real mouse (scripted pointer only).
- State: merged into CE main 4ad45579 (user: "Yes, merge it"); main builds clean, ctest 259/259; not pushed; playtest not rebuilt.

CS:GO CHAT BOX (2026-12-17, branch `chat-box` from CE main 3a60ee2d, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user:
  "change chats, so its a proper chat with chat history, and a chat box the gold standard looks wise in my opinion is csgo", then
  "still do top left btw").
- The online chat is a host-drawn box at the top left (viewer/examples/chat_box.hpp, drawn with the PB overlay's CeListKit; the
  Movable HUD moves it as the Online Event Log element). Closed: the newest lines over the game, shadowed, each 12 s then fading
  (CS:GO's hud_saytext_time). Open (T): a see-through dark box with the history (last 200 lines; mouse wheel / Page Up / Down) and a
  "Say:" line under it. Enter sends, Esc closes, the pad keeps playing.
- Typing stays on assets::TextEdit (caret, Shift selection, key repeat, Ctrl+A / C / X / V) fed from the window's key queue; the
  sk8popup "Lobby Chat" prompt is gone (the user's ask overrides the popup rule for chat only).
- Names take the player's slot colour: HUD Colours > Online Name Colour Boxes when picked, else CS:GO's yellow, purple, green, blue,
  orange, then pink, teal, red. Joins, leaves, host and location changes are grey lines in the same feed; the retail event log movie
  is no longer fed online (cleared as before). online_play Event gains `slot`; a chat Event's text is the bare line.
- Checked: build/game clean; chat_box_units (new: wrapping, sending, the 200-line cap, the fade); ctest 258 / 258; two hidden clients on
  the local server (nm_chat.ps1 in the ce-new-mods notes): join line, B's line, A types a 110-character line in the box and sends it,
  both feeds show it wrapped, names yellow / purple.
- Not checked: by hand with a real keyboard (mouse wheel, Page Up / Down, selection drawing), a 21:9 screen, the Movable HUD editor
  with the box, HUD Style Skate 1 / 2.
- State: merged into CE main ceb85235 (user: "Merge it"); not pushed.
IN-GAME CHALLENGE MAKER: 1 UP, SESSION SPOT, MANY, REVERT (2026-12-17, branch `challenge-maker`, worktree .claude/worktrees/challenge-maker;
  user: "a in game challenge maker that i can make my own session spots 1ups and many and revert maps if i want in game").
  Details: research/modding/CUSTOM_CHALLENGES.md "The in-game Challenge Maker"; docs/MODDING.md "Challenge Maker (in the game)".
- Game Settings > Mods > Custom Challenges > Challenge Maker: name, type, start / waiting spot / spot centre (where the skater stands on
  A), spot size, time limit, Save, Save and Play (Party Play at once), Delete (A twice), edit a saved one. Saved as the challenge pack
  `my-challenges` in the packs' first folder (gamedata\challenges from the launcher), the format every pack has.
- Format: new type `manual_spot` (Many = manual map, SetManualAndWalkAsConnector true) and optional `spot`; online keys of existing packs
  unchanged. Party Play's lists are read again after a save / delete; the Challenge Map and online lists at the next launch.
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (a first run had mods_builtin's "Sun Temperature warms
  sunlight independently of the lamps" fail once; not seen again); challenge_packs (save / read back / edit / delete);
  launcher test_challenges 8 passed; hidden University runs: made + saved + reloaded + played a 1 Up (20 s runs), a Session Spot
  (cumulative, three turns, leaderboard), a Many (manuals keep a combo going) and a Revert (manuals do not keep); Party Play's list
  shows a challenge saved after it was opened (SKATE3_PARTY_TRACE). Delete: unit test only.
- Not checked: by hand with a pad; online with another player; the Challenge Map listing after a restart; custom (.blend) maps' worlds.
- Place in World (same day; user: "more like the glow painter tho where i can move the camera arround placing things"): a maker row
  flies the debug camera (its controls unchanged) with a Lamp Editor panel; A drops the picked Start / Waiting Spot / Spot Box at
  the crosshair (camera heading); Y opens the Place list on the left (camera still: D-pad picks, left / right sizes the box), B back to the page; markers drawn in the world (ModHost::maker_show, main.cpp DebugDraw). A mod's camera
  request now opens the debug camera even with Control Settings > Debug Camera off. Checked: hidden University runs (camera opens,
  three drops logged, box sized to 28 x 24 x 28 m, markers seen in shots, B reopens the page). Not checked: by hand with a pad.
EDIT SKATER: BOTH GENDERS FILTER (2026-12-17, branch `cas-both-genders` from main 3e469af2, worktree .claude/worktrees/cas-both-genders;
  user: "add an option in the clothing filters to show the opposite gender's items too"). Details: research/CREATE_A_SKATER.md "Both Genders filter".
- The Y Filter popup (core:cas/filter) gains a last row, Both Genders (Off; off again at every Edit Skater start). On: Merchandise lists
  also list the other gender's items; Body Mods never. Y now opens the Filter on every Merchandise list. Off = retail's lists.
- Retail's own Filters menu (31) is unreachable in TU3's option table, so the row is on the host popup.
- A Skate 3 top of the other gender takes the skater's own arms of its cut (CorrectTorso) and is fitted like a Skate 2 top (fit_garment
  over the skater's gender's undershirt / arms / jeans). Pants bring their own gender's legs (retail GetLegForPants), unchanged.
- Checked: build/game Release (clean); ctest -E world_query_candidate 257/257; hidden runs: male T-Shirts 274 -> 322, female 237 -> 322,
  women's long-sleeve tee worn on the man (no skin through the collar after the fit), men's White Tank on the woman with her own arms.
- Not checked: hats / glasses / pants / shoes of the other gender, by hand with a pad, online, in game after Finish.
- State: committed on the branch, merged into main, pushed.

GOD RAYS AT NIGHT: SHAFTS UNDER THE STREET LAMPS (2026-12-16, branch `claude/god-rays-trees-32e3d2`; asked through the CE main session,
  user: "i also want the godrays to effect the lamps at night"). Details: research/modding/ATMOSPHERE.md "At night".
- Under the God Rays toggle: a dark custom sky with Street Lamps on draws lamp_rays.frag shafts instead of the sun's.
- Checks: build/game Release clean, ctest -E world_query_candidate all passed, hidden night captures at University (LAMP_RAYS, 11 lamps).
- Not checked: played by hand / in motion (the set of 16 changes as you move), custom maps' lights, a custom lamp colour in game.

GRAPHICS OVERHAUL: CHERRY BLOSSOM FOLIAGE SEASON (2026-12-16, branch `claude/cherry-blossom-57d5f4` from main 426b88fc; user:
  "i want cherry blossom trees like in where the tree season changes are"). Details: research/modding/FOLIAGE_SEASON.md.
- Foliage Season (Graphics Overhaul > Enhancements, and Replay Studio) gains Cherry Blossom (`foliage_season` cherry_blossom = 5):
  map.frag's season tint, pale-to-mid pink varying smoothly by world position, trunks untouched. Other seasons unchanged.
- Tint only: pines turn pink too. A real look needs blossom textures for broadleaf leaf cards; no leaf-fall effect to reuse (no petals).
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (mods_check: Cherry Blossom reaches the renderer and
  persists); hidden University / DownTown / Industrial shots, heavy fog, Christmas lights on; GPU cost within noise.
- Not checked: a night sky (no night HDRI here), by hand in the menu.
- State: committed on the branch; merged into main locally 2026-12-16, not pushed (user: "dont push anything").

LOCATION PHOTOS FOR EVERY TELEPORT (2026-12-16, branch `location-photos` from CE main 88a18cf5, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "generate a photo for every teleport location on skate 1/2/3 and it's dlcs if it
  doesn't have one", "dont do the parks", "do it at skate 3s res", then took the photos in a photo-mode test build: "ok photos done,
  pack them in"). Details: research/CHALLENGE_MAP_PANEL.md section 6.
- Skate 2 rows (New San Van and its DLC worlds) show Skate 2's own photos where it has one.
- The 60 rows with no photo in any game (23 Skate 1, 35 Skate 2 DLC, 2 Danny Way; not skate.Park, custom or Skater XL rows) show
  the user's photos: assets/art/location_photos, 512 x 256 JPEGs packed as RCDATA LP_<name>. The exe grows by 1.81 MB.
- More later: the photo mode lists only rows with no photo (SKATE3_LOCATION_PHOTOS + SKATE3_LOCATION_PHOTOS_MANUAL=1, the test
  folder's Location Photos.bat), then tools/render_location_photos.py --from-renders <folder>.
- Checked: build clean; ctest 258 / 258; hidden runs: the Cathedral (Skate 1) and Poolside Kill (Community Center) panels show the
  photos; photo mode with --physical-skater: no skater, overhaul off, the row's name at the top left.
- State: merged into CE main (user: "Add the photos"); not pushed.

PLAYTEST 997639 (2026-12-16, CE main a6534e7b; user: "can we make a playtest that will work on the old and the new server", then "Add the
  photos"): 927735 plus location-photos (merge a6534e7b, ctest 258 / 258). Rebuilt in place; launcher pytest 288 passed; .sig valid (both
  exes); smoke SHUTDOWN clean presented=600, validation 0; release 0.3.8 with the 0.3.7 fallback secret (927735's probe signed in to a
  local 0.3.7 and 0.3.8 server; the online code is unchanged since). Notes build-dist\discord-997639.md (since 280748 = v.0.3.1);
  927735's notes / .sig moved to the shared notes folder. Not published, nothing pushed.

ONLINE SWITCH-OVER BUILD: 0.3.8 FIRST, 0.3.7 WHEN REFUSED (2026-12-16, CE main session; user: "can we make a playtest that will work on
  the old and the new server as he hasnt updated atm, well only do this this build and next well be on the new server")
- Wispp's 67a8d98 raised the Rust port to 0.3.8 (Cargo.toml): the build secret is the 0.3.8 one now, so _online_release_default is 0.3.8.
- shortcut, THIS BUILD ONLY: SKATE3_ONLINE_FALLBACK_RELEASE_VERSION 0.3.7 (online/CMakeLists.txt) puts that release's secret in too; a
  server that refuses protocol 20 (refuse::VERSION, before sign-in) gets one more connect as protocol 19 with that secret and a Hello
  without hardware IDs (run_client, set_wire_version, release.hpp fallback_build). Remove all `shortcut:` lines naming it once the
  official server runs 0.3.8 (next build).
- Checked: ctest 258 / 258; skate3_online_probe signed in to a local 0.3.7 server (s2srv037build, build baa9205a: "signed in as
  ProbeOld", no hardware IDs) and a local 0.3.8 server built from 67a8d98 (build 5144b12a: "2 hardware IDs").
- NOT checked: the official server (not probed as the user), a real game online through the fallback.

CLEANUP 2026-12-16 (branch `cleanup-1216` from CE main a18c5a79, CE main session; user: "clean up test builds and anything else
  thats not in use, also clean up the codebases notes/unused code")
- This file: every finished, merged entry is now a footnote (1b91b13f; 641 KB -> 70 KB; pointers checked). HANDOFF_NEW_CAREER.md removed.
- Code (504da29a): 23 unused functions and 24 unreferenced files removed (list in the commit). ctest 257 / 257 in the worktree, 0 warnings.
- Career story + living-world test paths (user: "Remove both"; branch `cleanup-features`): RetailCareer, kCareerStory, the story's
  milestone / teammate / Preset Skaters screens' drivers, story teleports / movies / cutscene cast, --career-*, --play-movie,
  --test-milestone / --test-teammate, wrap_career, dlc_link (+ its ctest dlc_link_challenges; config.ini dlc_challenges_all is a retired
  key now) removed. KEPT (the challenge bridge and online use them): the catalogue, ChallengeBridge, high scores, story_nis / scene
  info, restore_career, grant_story_rewards (user 2026-12-02: "keep the references ... online wise rely on career challenges").
  Living world: --lw-test-ai/cars/peds/walk, --lw-camera-ai/car, --lw-list-clips, SKATE3_LW_CLIP_PROBE / _LINKS and the test actor
  vectors removed; --living-world, the ambient population and Call Skater stay (old demos with `living_world 1` still replay).
  Checked: Release build 0 warnings, ctest 257 / 257 in the worktree, hidden University run with --lw-skate-with danny_way (clean
  SHUTDOWN, LIVING_WORLD bound, log kinds as CE main's). Left for later: pause_menu_host's now-unreached milestone / teammate screens
  and the story_movie / map_tutorial_wait leftovers in main.cpp.
- Outside the repo: CE .TESTING BUILDS kept only Location Photos (waits for the user) and Skate 2 Shaders (shader-rewrite, HELD);
  every merged worktree and 58 merged branches deleted; only main, location-photos, shader-rewrite (+ this branch) remain.

CHALLENGE MAP REOPEN FIX (2026-12-16, branch `map-reopen` from CE main dcf3e53a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip;
  user: "teleporting to a place the challenge map doesnt reset its selection so going back into the menu sometimes gets you stuck
  on the challenge"). The career map's model is not filled again on open, so a map closed inside a district's list (Teleport,
  Start) or a search came back in that list with no list above it: B could not reach the districts until a district load. Fix:
  ChallengeMapScreen::close() puts the model back on its top list at that row. Checks: hidden run before / after (old: reopened in
  Downtown District's list, B dropped only the title; fixed: the districts, Downtown highlighted, one B leaves); a crossbar_tests
  check, run with the cpp checkout's work\retail-ui + tu3-mapped.bin linked in (CE has neither, so ctest skips it): 1753 passed.
- State: merged into CE main (user: "Merge it"); not pushed.

SKATE 3 DLC GAMES ONLINE; TU3'S MANUAL BOXES (2026-12-16, branch `online-dlc-maps` from CE main dcf3e53a, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "skate 3 dlc maps are not on online and the map park this that has a manual
  zone isnt there so idk if any other maps with manual zones have it set the same"). Details: research/ONLINE.md "Skate 3 DLC games
  online; manual boxes online", research/PARTY_PLAY.md section 35.
- DLC maps: the online list kept only the three districts' games. Now a pack's online game (Spot Battle, 1-Up, S.K.A.T.E., Hall of
  Meat) is listed when this install has its world's map: 15 here (Maloof 2010 NYC 3, The Art Gallery 6, After Dark 3, Danny Way's
  Mega Compound 3; Danny Way's park has no map here), on the map stem its free skate places use, keys as the base game's.
- Manual zones: CE never ran TU3's manual boxes (ManualWalkConnectInSpotVolumes). sm::ChallengeDatabase::manual_boxes; Party Play,
  online and the career host now let manuals keep the combo going inside them (Park This / Splitter / Concrete Playground: their
  scoring boundary; Planter Madness / Grinds of Destiny: the spot box; the career's Own the Spots at indu_01..05 too). Rock Blocks
  kept as the user's two rows (Revert / Manual), no box.
- Checked: build clean, ctest 258/258 (party_play_tweaks: the boxes; online_places_retail: a DLC Spot Battle row with the packs);
  hidden Party Play of Splitter (enter / leave the box per player); two hidden clients on the local 0.3.8 server at The Art Gallery
  (ots_artg_01_ol: travel, game 1, same seed, four turns on the same ticks) and at Splitter (each client's box lines on its turn).
  NOT checked: a real pad holding a manual across a box's edge; a career Own the Spot in game; the Versus rows on screen.
- State: merged into CE main as c3d44d6e (user: "yes"; main ctest 259 / 259); not pushed.

PARTY PLAY CHANGE SETTINGS FIX (2026-12-16, branch `pp-change-settings` from CE main ec4a3870, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; a player's report: "Complete a game of party play, go to settings, hit play. Better party
  play doesn't work and now play as a pro skater"). Change Settings reloads the district and opens the setup page at load, before
  the first frame told the new menu Better Party Play is on: the page dropped The Legend and 1 player, and kept those picks for
  the launch. Fix: main.cpp sets the switch before the load's --menu-screen (as PB Leaderboard). Built; not run (user playtests). Merged into CE main (user: "Merge it"); not pushed.

ONLINE 0.3.8 / PROTOCOL 20 (2026-12-16, branch `online-038` from CE main ec4a3870, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-038;
  user: Wispp's server update needs a new release so people keep playing online). Details: research/ONLINE.md "Protocol 20".
- PROTOCOL_VERSION 19 -> 20; Hello carries the machine's hardware IDs (online/src/hardware.cpp, a port of the Rust port's
  hardware.rs for Windows: HMAC-SHA-256 digests of MachineGuid and SMBIOS system UUID / serial / board serial, the Rust key, so
  the same IDs as the Rust game). A 0.3.8 server refuses a sign-in without them.
- Release version left at 0.3.7: Wispp's 0d9c701 still has Cargo.toml 0.3.7 (the secret's version). Check the v0.3.8 tag when
  it is released; if Cargo.toml says 0.3.8, raise _online_release_default in online/CMakeLists.txt before the release build.
- Checks: ctest 258 / 258 (online_net_tests: digests vs Python hmac, the Rust SMBIOS / placeholder cases, this PC's 2 IDs pass the
  server's flaw check, Hello bytes). RUN: local skate2-server from 0d9c701 with the release key: the new probe signs in ("signed in
  as ProbeNew ... 2 hardware IDs"); main's protocol-19 probe is refused (code 1). Not run: a game (hidden or real) online on it.
- State: merged into CE main (fast-forward to 7e061d4f; main ctest 259 / 259), not pushed; release playtest on hold for the user's
  additions (2026-12-16). A protocol-20 build cannot join the CURRENT official server (19) until
  Wispp updates it, so release it when the server switches.

GITHUB MAIN 426b88fc MERGED (2026-12-16, CE main 128ae54a; user: "Pull them in"): Drifty's No Board Magnetism (Mods > Other) and
  Trick Packs (tricks .sce) + Impossibles converter. HANDOFF conflict only, both sides kept. Main-checkout ctest 259 / 259. GitHub
  release v.0.3.1 = build 280748 (the user, 2026-12-15): the next Discord notes start from 280748. Not in a playtest; not pushed.

PLAYTEST 280748 (2026-12-15, CE main 9d49bad4; asked by bug shi on the user's word "merge into main then tell main to rebuild
  playtest"): adds skate2-hud-popups (b9bf781e, CE New Mods, user: "Merge it") and manual-maps-online (9d49bad4, Rock Blocks
  (Manual) online; Planter Madness / Grinds of Destiny (Manual) removed) to 433026. Main-checkout ctest 259 / 259 at 9d49bad4 (the
  first compile of the removal); make_test_folder build 280748 (launcher pytest 276 passed); .sig valid (both exes match);
  hidden smoke exit 0, SHUTDOWN clean presented=600, validation_messages=0. Discord notes build-dist\discord-280748.md (since
  844859 = v.0.3.0); 433026's notes / .sig removed from build-dist (copies in the shared notes folder). Not pushed.

FOOTNOTES: OLDER ENTRIES, FULL TEXT IN GIT (newest first)
- IMPOSSIBLES TRICK PACK (2026-12-16) - f9362f96 L129-143; research/TRICK_MOD.md; GitHub 3d67e428 reverted it (the Impossibles
  converter stays off main), 1d21070e put Trick Packs back generic (no pack in the repo); merged into CE main 2026-12-16
- TRIM 2026-12-16: every entry below down to the 2026-11-29 trim's lines is from a18c5a79 (HANDOFF.md before this trim).
- HANDOFF_NEW_CAREER.md, the separate new-career / profile-setup handoff (Codex, 2026-11-01; CE has no story): removed in the
  2026-12-16 trim, full text `git show a18c5a79:HANDOFF_NEW_CAREER.md`; research/NEW_CAREER_PROFILE_SETUP.md
- MANUAL MAPS ONLINE (2026-12-15) - a18c5a79 L58-70; research/ONLINE.md
- PLAYTEST 433026 (2026-12-15) - a18c5a79 L72-79
- PLAYTEST 880260 (2026-12-15) - a18c5a79 L81-87
- MANUAL MAP SPOTS (2026-12-15) - a18c5a79 L89-97; research/PARTY_PLAY.md
- HOST OPTIONS ANYWHERE + COPY LOBBY CODE (2026-12-15) - a18c5a79 L98-105; research/ONLINE.md
- SKATE 2 HUD BIG-TRICK POPUPS (2026-12-15) - a18c5a79 L106-114; research/modding/HUD_STYLE.md
- SAVED SKATERS IN THE LAUNCHER (2026-12-15) - a18c5a79 L115-128; research/SKATER_SETUPS.md
- QUICK CHANGE (2026-12-15) - a18c5a79 L129-154
- RENDER VIDEO: NO FPS COUNTER / NOW-PLAYING CARD; THE REPLAYED TIMER NO LONGER SEE-THROUGH (2026-12-15) - a18c5a79 L156-163; research/DEMO_FILES.md
- ONLINE: A LOBBY MOVE OR A ROUND'S LOAD PULLS THE PLAYER OUT OF EDIT SKATER (2026-12-15) - a18c5a79 L165-175; research/ONLINE.md
- ROCK BLOCKS (2026-12-15) - a18c5a79 L177-189; research/PARTY_PLAY.md
- PLAYTEST 844859 (2026-12-14) - a18c5a79 L191-194
- SMOKEY'S CHALLENGES END AT THE TIMER, NO 2 S (2026-12-14) - a18c5a79 L196-206; research/PARTY_PLAY.md
- CFSS IMPORTER: A PAINTED FACE NO LONGER FAILS THE WHOLE IMPORT (2026-12-14) - a18c5a79 L208-218
- PLAYTEST 245557 (2026-12-14) - a18c5a79 L220-222
- EDIT SKATER: THE OTHER GENDER'S SKATER NO LONGER LOST; TWO SAVED-SKATER (2026-12-14) - a18c5a79 L224-250; research/CREATE_A_SKATER.md
- PERFORMANCE MODE: EDIT SKATER'S COLOURS ON THE PLAIN PATH, THE CHEAP WAY (2026-12-14) - a18c5a79 L251-264; research/PERFORMANCE.md
- LAUNCHER: IMPORT SEVERAL .SCE FILES; DROP THEM ON THE WINDOW WITH AN OVERLAY (2026-12-14) - a18c5a79 L266-277
- CFSS IMPORTER (2026-12-14) - a18c5a79 L278-308
- DEC14 FIXES: SKATE 2 ROUND NEVER ENDS; RANDOM MAP "SOMEWHERE THIS GAME DOES NOT HAVE"; BACKPACK CRASH (2026-12-14) - a18c5a79 L310-335
- PLAYTEST 875419 (2026-12-13) - a18c5a79 L337-339
- SKATE 2 DLC: SCHOOL AND PARKADE SPOT BATTLES HAD NO SCORING BOUNDARIES (2026-12-13) - a18c5a79 L341-356
- WATER SHADER OFF: THE SEA WHITE AFTER A MAP SWITCH; CLOTH AND PROPS AFTER A JUMP (2026-12-13) - a18c5a79 L358-380
- SPRAY, SPLASHES, TRACKS AND PRINTS IN THE REPLAY EDITOR (2026-12-14) - a18c5a79 L382-393; research/modding/WEATHER.md
- LIGHTNING IN REPLAYS: THE STRIKES FOLLOW THE TICK ON SCREEN TOO (2026-12-13) - a18c5a79 L395-405; research/modding/WEATHER.md
- NO OBJECT DROPPER IN PARTY PLAY (2026-12-13) - a18c5a79 L407-415
- NO BOARD MAGNETISM TOGGLE (2026-12-15) - a18c5a79 L432-443; research/MOUNT_STANCE.md
- SKATE 2 PLACES ONLINE: A TURN NEVER ENDED AFTER A BAIL (2026-12-15) - a18c5a79 L445-467; research/ONLINE.md
- ONLINE FREE ROAM TOGGLE: NO PLAY AREA IN ONLINE FREE SKATE (2026-12-14) - a18c5a79 L469-477; research/ONLINE.md
- ONLINE SPECTATING: LB + B WATCHES THE NEXT PLAYER (2026-12-14) - a18c5a79 L479-487; research/ONLINE.md
- NO INVISIBLE WALLS TOGGLE (2026-12-14) - a18c5a79 L489-507
- GRAPHICS OVERHAUL: GOD RAYS (2026-12-14) - a18c5a79 L509-519; research/modding/ATMOSPHERE.md
- GRAPHICS OVERHAUL: SUN RAYS (2026-12-14) - a18c5a79 L521-539; research/modding/ATMOSPHERE.md
- DLC: DANNY WAY'S HAWAIIAN DREAM DID NOT LOAD FOR SOME PLAYERS (?) - a18c5a79 L541-557
- WATER SHADER OFF: SAN VANELONA'S SEA DREW WHITE IN PLACES (2026-12-13) - a18c5a79 L559-569
- STRETCHED LIMBS (2026-12-13) - a18c5a79 L571-591
- SKATE 2 CHALLENGES: POINTS STOP AT THE END OF THE RUN TIMER (2026-12-13) - a18c5a79 L593-605
- GRIP: A GIF GRIP PLAYS FROM THE GAME'S START; UNLIMITED FREES A CUSTOM LOGO ON THE GRIP (2026-12-13) - a18c5a79 L607-621
- A DARK CATCH LANDED WITHOUT A FLICK-OUT OFTEN BAILED FULLY; NOW IT STUMBLES (2026-12-12) - a18c5a79 L623-637 (its exception replaced by the real cause, 2026-12-22 entry)
- LOAD DEMO OF ANOTHER MAP: A TRAVEL THERE AND ITS RECORDED FRAMES, NOT A FULL RELOAD AND A RE-RUN (2026-12-13) - a18c5a79 L639-654; research/DEMO_FILES.md
- WEATHER IN REPLAYS: THE DROPS, RIPPLES AND CLOUDS FOLLOW THE TICK ON SCREEN (2026-12-13) - a18c5a79 L655-669; research/modding/WEATHER.md
- TAS TOOLS: RIGHT-CLICK MENU WITH KEYS, NAMED MARKERS, SAVED INPUTS, RE-RUN OF THE WHOLE TAKE, CONTROLLER CAM, CTRL+SHIFT+X, AND THE BAR (?) - a18c5a79 L671-693; research/TAS.md
- F10 "SAVE YOUR LAST RUN" SAVED THE WRONG ROUND OF A SOLO PARTY PLAY: A ROUND GOING ON BEAT THE ONE THAT ENDED, LB + UP ATTEMPTS (?) - a18c5a79 L695-711; research/DEMO_FILES.md
- POP RECORDER FOR OTHER PLAYERS: THE TU3 TRACE MOD RECORDS THE PAD AS THE GAME READ IT, EVERY FRAME, THE CAMERA, AND KEEPS FULL (?) - a18c5a79 L712-742; research/SESSION_MARKER.md
- THE GAME FAST-FORWARDED WHEN A SLOW PC'S FRAME RATE ROSE: THE TICK LOOP OWED THE TIME PAST ITS 8 TICKS A FRAME; NOW DROPPED (?) - a18c5a79 L744-753; research/ONLINE_SPEED.md
- USER'S LIST 2026-12-12: DELETE PBS, GRIP GIF HELD STILL WHILE MOVED, LOOSER BOARD GRAPHIC LIMITS, SKATE 2 DLC ON THE CHALLENGE MAP, (2026-12-12) - a18c5a79 L755-784; research/modding/PB_LEADERBOARD.md
- CHAIN AND EARBUD WIRES WENT BUBBLY WHEN WIGGLED: A ROPE'S TUBE POINTS EACH HELD BEHIND THEIR OWN DRIVER PLANE; ROPES NOW MOVE BY (?) - a18c5a79 L786-800; research/CLOTH_HAIR.md
- SKATE 3 DLC FREE SKATES ONLINE: THE DLC WORLDS' FREE SKATE PLACES ARE ON THE ONLINE CHALLENGE MAP (2026-12-12) - a18c5a79 L802-821; research/ONLINE.md
- GRIPTAPE GIFS / VIDEOS PLAY (?) - a18c5a79 L823-835; research/CREATE_A_SKATER.md
- CHAT INVISIBLE WITH THE SKATE 2 HUD (?) - a18c5a79 L837-850; research/modding/HUD_STYLE.md
- SELECT RANDOM ON THE ONLINE CHALLENGE MAP (2026-12-12) - a18c5a79 L852-882; research/ONLINE.md
- DRIFTY'S GITHUB MAIN MERGED INTO CE MAIN (2026-12-12) - a18c5a79 L884-892; research/REPLAY_EDITOR.md
- PARTY PLAY SELECT RANDOM; FIRST PERSON BHOP ONLINE AS A T-POSE (2026-12-11) - a18c5a79 L894-915
- FOLIAGE: THE EARLY ALPHA TEST AND THE ALPHA-TESTED DEPTH PRE-PASS (?) - a18c5a79 L917-940; research/PERFORMANCE.md
- EDIT SKATER ITEM SWITCHES: ONE ~40 MS FRAME EACH, NOW THE SKATER'S PART OF THE UPLOAD ALONE, ONLY CHANGED TEXTURES UPLOADED, THE MAPS (?) - a18c5a79 L942-960; research/CREATE_A_SKATER.md
- PB LEADERBOARD: EVERY SCORE OF A PARTY PLAY / ONLINE SESSION, BEST FIRST, WITH THE RUNS' DEMOS, IN A SEE-THROUGH OVERLAY (2026-12-11) - a18c5a79 L962-1019; research/modding/PB_LEADERBOARD.md
- OLD SHADER CACHES ARE DELETED AT START-UP (2026-12-11) - a18c5a79 L1021-1028; docs/rendering/WORLD_MATERIALS.md
- ONLINE: SKATE 3'S DOWNTOWN NORTHWEST HAS A KEY OF ITS OWN (2026-12-11) - a18c5a79 L1030-1037; research/ONLINE.md
- PERFORMANCE PASS: THE WORLD SHADER'S UNUSED CODE OUT OF ITS REGISTERS (?) - a18c5a79 L1039-1058; research/PERFORMANCE.md
- REPLAY EDITOR IN ONLINE FREE SKATE (2026-12-11) - a18c5a79 L1060-1070; research/REPLAY_EDITOR.md
- SWAP SKATER / EDIT SKATER: THE SKATER BUILDER'S CACHES HAVE A MEMORY LIMIT (2026-12-11) - a18c5a79 L1072-1087; research/SKATER_SETUPS.md
- THE LIVING WORLD IS REMOVED: NO PEDS, TRAFFIC OR AI SKATERS IN THE OPEN WORLD (?) - a18c5a79 L1089-1116; research/LIVING_WORLD.md
- ONLINE PHYSICS: TU3'S NETWORK-GAME PHYSICS IN ONLINE GAMES AND PARTY PLAY, A TOGGLE IN MODS > OTHER; ANTI-ALIASING MOVED TO VIDEO (?) - a18c5a79 L1118-1141; research/ONLINE_PHYSICS.md
- SCORING BOXES TAKE THE HUD COLOUR (2026-12-11) - a18c5a79 L1143-1152; research/PARTY_PLAY.md
- GRAPHICS OVERHAUL: DEPTH OF FIELD AND MORE FOG SETTINGS (2026-12-11) - a18c5a79 L1154-1166; research/modding/ATMOSPHERE.md
- REPLAY EDITOR IN FREE PLAY AND ONLINE FREE ROAM (2026-12-11) - a18c5a79 L1168-1182; research/REPLAY_EDITOR.md
- PENCIL STACHE GOATEE: A NEW FACIAL HAIR STYLE FROM THE USER'S REFERENCE PHOTO (2026-12-11) - a18c5a79 L1184-1202; research/CREATE_A_SKATER.md
- SMOKEY'S CHALLENGES ONLINE: THE PACKS' SESSION SPOTS ARE ONLINE GAMES BETWEEN CE PLAYERS WITH THE SAME PACK (2026-12-10) - a18c5a79 L1204-1225; research/modding/CUSTOM_CHALLENGES.md
- SMOKEY'S CHALLENGES ARE SESSION SPOTS (2026-12-10) - a18c5a79 L1227-1243; research/modding/CUSTOM_CHALLENGES.md
- SKATE 1 MAP RAN UP TO ~100 FPS BELOW SKATE 2: THE FAR CITY IS SKATE 1'S OWN PROXY WORLD NOW (2026-12-10) - a18c5a79 L1245-1265; research/SKATE1_WORLD.md
- SKATE 1 CHALLENGE TITLES: "THE WALRUS" -> "The Walrus" (2026-12-10) - a18c5a79 L1267-1274
- CUSTOM PICTURES NO LONGER SMEAR ACROSS CLOTHES AT SHALLOW ANGLES OR SMALL SIZES (2026-12-10) - a18c5a79 L1276-1291; research/CREATE_A_SKATER.md
- BETTER PARTY PLAY'S SCORING BOXES IN ONLINE ROUNDS TOO (2026-12-10) - a18c5a79 L1292-1299; research/PARTY_PLAY.md
- SMOKEY'S CHALLENGES CLEAN-UP: NO ROUNDS, NO SKATE IT MAPS, NO SKATE 2 OFFICIAL SPOTS, THE SESSIONS AS SPOT BATTLES (2026-12-10) - a18c5a79 L1301-1315; research/modding/CUSTOM_CHALLENGES.md
- BEARD COLOUR OF ITS OWN; A HAIR COLOUR LEAVES BROWS AND BEARD ALONE (2026-12-10) - a18c5a79 L1317-1331; research/CREATE_A_SKATER.md
- PEDS / CARS: SKATE 1 / 2 MAPS RUN THEIR OWN PEDS AND TRAFFIC WITH THE LIVING WORLD OFF; MODS > OTHER > PEDS / CARS (2026-12-10) - a18c5a79 L1333-1345
- COLOURED GRIPTAPE KEEPS THE TAPE'S SCRATCHES (2026-12-10) - a18c5a79 L1347-1360; research/CREATE_A_SKATER.md
- CUSTOM PICTURES BETWEEN PLAYERS; GIF AND AV1 ON EVERY CUSTOM PICTURE (2026-12-10) - a18c5a79 L1362-1381; research/ONLINE.md
- SKATE 2 DLC FROM THE LAUNCHER'S PACKAGES (2026-12-10) - a18c5a79 L1383-1394; research/SKATE2_WORLD.md
- EDIT SKATER: THE OTHER GENDER'S OUTFIT IS KEPT BETWEEN RUNS (2026-12-10) - a18c5a79 L1396-1405; research/CREATE_A_SKATER.md
- SCORING: STATIONARY TAKE-OFF READS THE DAMPED COM VELOCITY (2026-12-10) - a18c5a79 L1407-1416; research/SCORING_1TO1.md
- SHADER SAFETY: LIBRARIES ON NVIDIA ONLY, A CRASH GUARD (2026-12-10) - a18c5a79 L1418-1428; research/PERFORMANCE.md
- DEMOS: RENAME DEMO AFTER A SAVE (2026-12-09) - a18c5a79 L1430-1440
- MOVABLE HUD: 16:9 HUD AREA (2026-12-09) - a18c5a79 L1442-1456; research/modding/MOVABLE_HUD.md
- LAUNCHER: SUPPORT US BUTTON (2026-12-09) - a18c5a79 L1458-1462
- LAUNCHER: THE .CEA PATCH RUNTIME REMOVED (2026-12-09) - a18c5a79 L1464-1483
- FIRST PUSH AFTER A MARKER RETURN WHILE ROLLING WAS UP TO 0.3 M/S FASTER (2026-12-09) - a18c5a79 L1485-1501; research/SESSION_MARKER.md
- 1-UP TIME LIMITS: A STALLED PLAYER, AN UNANSWERED HOLD (2026-12-09) - a18c5a79 L1503-1515; research/ONLINE.md
- RESOLUTION + RESOLUTION SCALE; WORLD SHADER SPLIT MEASURED (2026-12-09) - a18c5a79 L1517-1528; research/PERFORMANCE.md
- SKATE 2 DLC WORLDS AND CHALLENGES IN PARTY PLAY AND ONLINE (2026-12-09) - a18c5a79 L1530-1544; research/SKATE2_WORLD.md
- ONLINE: WHOLE-MAP FREE SKATES (2026-12-09) - a18c5a79 L1546-1560; research/ONLINE.md
- PERFORMANCE MODE HAIR: ONE ALPHA-TESTED PASS (2026-12-09) - a18c5a79 L1562-1569; research/PERFORMANCE.md
- CE BUGS 2026-12-09: GENDER SWITCH KEEPS THE BOARD, REMOTE WHEELS ROLL + FLOOR SHADE, EDIT SKATER TURNS EVERYWHERE, PRESET COLOURS DON'T (2026-12-09) - a18c5a79 L1571-1609; research/CREATE_A_SKATER.md
- WEATHER: CHEAPER RAIN, SNOW AND CLOUDY (2026-12-09) - a18c5a79 L1611-1624; research/modding/WEATHER.md
- WEATHER: THE WHEELS, TRUCKS AND SHOES ARE BURIED IN DEEP SNOW'S LAYER (2026-12-09) - a18c5a79 L1626-1641; research/modding/WEATHER.md
- ONLINE CHALLENGE MAP: A GAME FILTER, CUSTOM MAPS IN THEIR TYPES' LISTS, A WHOLE-MAP FREE SKATE A CUSTOM MAP (2026-12-09) - a18c5a79 L1643-1660; research/ONLINE.md
- SKATE 1 + SKATE 2 PEDS AND TRAFFIC ON THEIR OWN MAPS (2026-12-07) - a18c5a79 L1662-1685; research/LIVING_WORLD.md
- MODS LIST UI OVERHAUL: CARDS WITH THE LAUNCHER'S ICONS, AN ICON GRID ON Y, THE MOUSE (2026-12-08) - a18c5a79 L1687-1718
- GRAPHICS OVERHAUL: STREET LAMPS NO LONGER SHADED IN DAYLIGHT (2026-12-09) - a18c5a79 L1720-1737; research/PERFORMANCE.md
- SCHIZO SHXSTA: THE SHXSTA CHEAT RANDOMISES BOARD FLIPS AND SHOWS A LABEL OVER THE HEAD (2026-12-09) - a18c5a79 L1739-1751; research/CHEAT_CODES.md
- OBJECT DROPPER DOES NOT PAUSE TIME: THE SKATE.PARK EDITOR TICKS THE GAME TOO (2026-12-09) - a18c5a79 L1753-1767; research/OBJECT_DROPPER.md; open: the kept skater still collides while unspawned (a piece placed on his spot, a prop dropped on him); his sounds
- SKATE OUT OF BOUNDS TOGGLE (2026-12-09) - a18c5a79 L1769-1777
- BACK FOOT NO LONGER FLOATS ON BANKS (2026-12-08) - a18c5a79 L1779-1790; research/FOOT_FLOAT.md
- CHRISTMAS DECORATIONS: TREES, HANGING LIGHTS AND CHRISTMAS.SCE (2026-12-05) - a18c5a79 L1792-1817; research/modding/CHRISTMAS.md
- PARTY PLAY SKATE 2 SPOTS: THEIR OWN MARKERS (2026-12-08) - a18c5a79 L1819-1829; research/PARTY_PLAY.md
- FIRST PERSON BHOP: A FUN MOD AS A PLUGIN (2026-12-08) - a18c5a79 L1831-1864; research/modding/PLUGINS.md
- LAUNCHER: THE COSMETIC BUILDER NO LONGER CLOSES THE LAUNCHER; ANY UNEXPECTED ERROR IS LOGGED AND SHOWN (2026-12-08) - a18c5a79 L1866-1883
- PARTY PLAY 1-UP: "PRESS A TO START" NOW WORKS (2026-12-08) - a18c5a79 L1885-1896; research/PARTY_PLAY.md
- WEATHER: AFTER RAIN IS A CLEAR SKY OVER DRIED GROUND WITH PUDDLES LEFT, ITS OWN WETNESS SLIDER (2026-12-08) - a18c5a79 L1898-1918; research/modding/WEATHER.md
- RAM: THE 10 GB WAS THE MAP SHADER'S DRIVER COMPILES AND THE CHALLENGE VAULTS' SCHEMA COPIES (2026-12-08) - a18c5a79 L1920-1934; research/PERFORMANCE.md
- SKATE 2 TRUCKER CAPS: OPTION 3 (2026-12-08) - a18c5a79 L1936-1945; research/CREATE_A_SKATER.md
- FULL CHARACTERS: A WHOLE SKATER FROM A GLB, ITS OWN SKELETON, BODY MODS > CHARACTERS, STREAMED ONLINE (2026-12-08) - a18c5a79 L1947-1967; research/FULL_CHARACTERS.md
- CUSTOM CHALLENGES + SMOKEY'S CHALLENGES PACK (2026-12-09) - a18c5a79 L1969-1983; research/modding/CUSTOM_CHALLENGES.md
- HUD STYLE MOD (2026-12-09) - a18c5a79 L1985-2002; research/modding/HUD_STYLE.md
- CUSTOM FONT MOD (2026-12-08) - a18c5a79 L2004-2016; research/modding/CUSTOM_FONT.md
- EVERY SPOT BATTLE RUN GETS ITS 2 S, THE LAST ONE TOO (2026-12-07) - a18c5a79 L2018-2027; research/PARTY_PLAY.md
- MUSIC DISPLAY: LONG LINES END IN "...", AND THE CARD AND THE MEDIA QUICK MENU TAKE HUD COLOURS (2026-12-08) - a18c5a79 L2029-2041; research/SOUND_PROGRESS.md
- LAUNCHER AUTO-UPDATER FROM GITHUB RELEASES, SIGNED (2026-12-08) - a18c5a79 L2043-2068; docs/TEST_FOLDER.md
- BETTER PARTY PLAY: SCORING BOXES ON / OFF (2026-12-07) - a18c5a79 L2070-2080; research/PARTY_PLAY.md
- ONLINE: THE MARKER SETS ITSELF IN THE LOBBY (2026-12-08) - a18c5a79 L2082-2095; research/ONLINE.md
- ONLINE: LOBBY CODES, SESSION LIST (2026-12-08) - a18c5a79 L2097-2106; research/ONLINE.md
- ONLINE: SKATE SCHOOL AND SKATE 1'S SAN VAN AS FREE SKATE LOCATIONS (2026-12-07) - a18c5a79 L2108-2118; research/ONLINE.md
- CLOTH WIGGLE ON THE GAME TICK (2026-12-07) - a18c5a79 L2120-2129; research/CLOTH_HAIR.md
- PLAYER LIST: NO OVERLAP AFTER KICK / MAKE HOST / SPECTATE (2026-12-07) - a18c5a79 L2131-2140
- MOVABLE HUD: THE MUSIC DISPLAY MOVES TOO (2026-12-07) - a18c5a79 L2142-2151; research/modding/MOVABLE_HUD.md
- THE HELD BOARD'S TRUCKS NO LONGER LEAN IN EDIT SKATER (2026-12-07) - a18c5a79 L2153-2159; research/CREATE_A_SKATER.md
- ONLINE 1-UP: THE SCORE BAR SHOWS THE SCORE TO BEAT AT EACH RUN (2026-12-07) - a18c5a79 L2161-2174; research/ONLINE.md
- RENDERED CLIPS LOAD THE WORLD'S DETAIL AROUND THE CAMERA (2026-12-07) - a18c5a79 L2176-2184; research/DEMO_FILES.md
- ONLINE KICK WORKS AGAIN: THE PLAYER LIST'S KICK CONFIRMATION IS NO / YES (2026-12-07) - a18c5a79 L2186-2197
- A CONTROLLER LOST ON A BAD CONNECTION COMES BACK WITHOUT A REPLUG (2026-12-07) - a18c5a79 L2199-2211; research/RPCS3_PAD_HANDLERS.md
- SWAP SKATER HOVER CRASH (2026-12-07) - a18c5a79 L2213-2229; research/PERFORMANCE.md
- ONLINE NAME COLOUR BOXES (2026-12-07) - a18c5a79 L2231-2243; docs/MODDING.md
- CAMERAMAN IS BACK: GAME SETTINGS > CAMERAMAN DRAWS THE FISHEYE LENS IN PLAY (2026-12-07) - a18c5a79 L2245-2261
- THE END OF A RUN LASTS TWO REAL SECONDS WITH ONLINE SPEED ON; RETAIL CHECK: THE TIMERS COUNT TICKS (2026-12-07) - a18c5a79 L2263-2283; research/PARTY_PLAY.md
- ONLINE 1-UP: A PLAYER WHO JOINS A 1-UP IN PLAY IS TAKEN IN (2026-12-07) - a18c5a79 L2285-2312; research/ONLINE.md
- MOVABLE HUD (2026-12-07) - a18c5a79 L2314-2329; research/modding/MOVABLE_HUD.md
- DEERMAN BALACLAVA: A PROP, NO MORE CRASH (2026-12-07) - a18c5a79 L2331-2341; research/CREATE_A_SKATER.md
- GESTURES DURING THE 3-2-1 (2026-12-07) - a18c5a79 L2343-2350; research/PARTY_PLAY.md
- ONLINE 1-UP: A LAGGING PLAYER NO LONGER HOLDS YOUR TURN; PARTY PLAY'S 3-2-1 AFTER A RESET (2026-12-07) - a18c5a79 L2352-2391; research/ONLINE.md
- RENDER VIDEO NO LONGER ENDS STUCK (2026-12-06) - a18c5a79 L2393-2411; research/DEMO_FILES.md
- EDIT SKATER: A ON THE CIGARETTE'S SMOKE ROW CONFIRMS (2026-12-06) - a18c5a79 L2413-2421; research/CREATE_A_SKATER.md
- ONLINE PROTOCOL 19 (2026-12-06) - a18c5a79 L2423-2443
- CIGARETTE SMOKE: HALF SIZE, A SMOKE ROW IN EDIT SKATER (2026-12-06) - a18c5a79 L2445-2453; research/CREATE_A_SKATER.md
- GRIPTAPE COLOUR AND GRAPHIC IN EDIT SKATER (2026-12-07) - a18c5a79 L2455-2468; research/CREATE_A_SKATER.md
- EYEBROW COLOUR PICKER AND 24 MORE FACIAL HAIR STYLES (2026-12-07) - a18c5a79 L2470-2483; research/CREATE_A_SKATER.md
- ONLINE RELEASE 0.3.7 ON ITEM-STREAMING (2026-12-06) - a18c5a79 L2485-2492; research/ONLINE.md
- ITEM-STREAMING BROUGHT UP TO CE MAIN, READY TO MERGE CLEANLY (2026-12-06) - a18c5a79 L2494-2505; research/ONLINE.md
- COSMETIC KIT: A BLENDER ADD-ON TO MAKE CUSTOM COSMETICS (2026-12-06) - a18c5a79 L2507-2522; docs/COSMETIC_KIT.md
- HUD COLOURS: ONLINE / REPLAY / HALL OF MEAT ART + HEX CODES (2026-12-06) - a18c5a79 L2524-2536; research/BUGFIX_NOV30.md
- THE ONLINE JOIN FREEZE: ANOTHER PLAYER'S SKATER NO LONGER RE-UPLOADS THE MAP (2026-12-06) - a18c5a79 L2538-2559; research/ONLINE.md
- ONLINE REVERT MAPS ARE COMMUNITY EDITION ONLY (2026-12-06) - a18c5a79 L2561-2582; research/ONLINE.md
- DEMOS KEEP WHAT THEY WERE RECORDED IN (?) - a18c5a79 L2584-2608; research/DEMO_FILES.md
- ONLINE RUNS PLAY BACK: A ROUND'S HOLD, TELEPORTS, LIMIT, SET AND PLAY AREA ARE IN THE DEMO; RENDER PROGRESS ENDS (2026-12-06) - a18c5a79 L2610-2639; research/DEMO_FILES.md
- ONLINE: OTHER PLAYERS MOVE ON THIS GAME'S FRAME CLOCK, THE FRAMES CARRY THE TICK'S CAMERA (2026-12-05) - a18c5a79 L2641-2703; research/ONLINE.md
- CIGARETTE SMOKE (2026-12-06) - a18c5a79 L2705-2714; research/CREATE_A_SKATER.md
- ITEM-STREAMING TAKEN BACK OUT OF CE MAIN (2026-12-06) - a18c5a79 L2716-2726
- DISCORD STATUS: COMMUNITY EDITION NAME AND ICON, "IN THE LAUNCHER" (2026-12-06) - a18c5a79 L2728-2739
- WEATHER: FOOTPRINTS FROM THE GAME'S FEET, SPLASHES OFF THE FEET, AFTER RAIN (2026-12-06) - a18c5a79 L2741-2754
- A FAULTING JOYSTICK DRIVER NO LONGER KILLS THE LAUNCHER (2026-12-05) - a18c5a79 L2756-2770
- PARTY PLAY SESSION SPOTS FOR SKATE 2, TU3'S END-OF-TURN 2 S, BETTER PARTY PLAY SWITCHES (2026-12-05) - a18c5a79 L2772-2781; research/PARTY_PLAY.md
- DJ MUSIC FOLLOWS THE SCORE MULTIPLIER (2026-12-05) - a18c5a79 L2783-2792; research/SOUND_PROGRESS.md
- PARTY PLAY MAP = THE ONLINE CHALLENGE MAP'S VERSUS TAB (2026-12-05) - a18c5a79 L2794-2803; research/PARTY_PLAY.md
- OLD CONFIG.INI'S ONLINE SPEED REWRITTEN AS 2.5 (2026-12-05) - a18c5a79 L2805-2818
- INPUT DELAY IN GAME SETTINGS > MODS > OTHER (2026-12-05) - a18c5a79 L2820-2834
- ONLINE SPEED = THE SKATE 2 PORT'S 2.5% (2026-12-05) - a18c5a79 L2836-2846; research/ONLINE_SPEED.md
- CUSTOM ITEMS BETWEEN PLAYERS ONLINE (2026-12-05) - a18c5a79 L2848-2872; research/ONLINE.md
- WEATHER: SNOW, RAIN AND THUNDERSTORMS (2026-12-04) - a18c5a79 L2874-2916; research/modding/WEATHER.md
- GIVER FEST'S SLAB (2026-12-05) - a18c5a79 L2918-2939; research/WORLD_MATERIALS_DECAL2.md
- PARTY PLAY: RETAIL OPTION ARROWS; SKATE 2'S ONLINE GAMES PLAYABLE IN PARTY PLAY (2026-12-04) - a18c5a79 L2941-2966; research/PARTY_PLAY.md
- SPOT BATTLES: A ONE-TRICK SPOT BANKS THE TRICK AT ITS LANDING (2026-12-04) - a18c5a79 L2968-2988; research/SCORING_1TO1.md
- SCORING: THE HUD SHOWS THE MULTIPLIED COMBO; ONE CLEAN GRADE (2026-12-04) - a18c5a79 L2989-3007; research/SCORE_PARITY_CLIPS.md
- CUSTOM SKIES READ DWAA / DWAB .EXR FILES, AND SAY ON SCREEN WHEN A SKY CAN'T LOAD (2026-12-04) - a18c5a79 L3009-3021; research/modding/SKY_FILES.md
- INFINITE ROUNDS FOR EVERY SPOT BATTLE ONLINE (2026-12-04) - a18c5a79 L3023-3045; research/ONLINE.md
- CUSTOM MAP TITLES: THE LISTS READ THE MAP AS SAVED (2026-12-04) - a18c5a79 L3047-3069; research/CUSTOM_MAPS.md; open: two maps of one stem still share challenge ids (cm_map_...), results file and online map name; Blender's expor
- ONLINE CHALLENGE MAP: RETAIL'S LOOK, NEW SAN VAN AND SAN VAN PARTS, SKATE 1 SPOT BATTLES ONLINE (2026-12-04) - a18c5a79 L3070-3086; research/ONLINE.md
- PARTY PLAY START UI: THE CHALLENGE MAP PICK AND ONE SETTINGS PAGE (2026-12-04) - a18c5a79 L3088-3109; research/PARTY_PLAY.md
- CE PROPS: HEADPHONES, EARBUDS, A WALLET CHAIN, GLOVES AND PIERCINGS FOR BOTH GENDERS (2026-12-04) - a18c5a79 L3111-3139; research/modding/CUSTOM_COSMETICS.md
- GLOW CARDS FROZE THE GAME (2026-12-04) - a18c5a79 L3141-3152; research/PERFORMANCE.md
- BETTER PARTY PLAY: PLAYER NAMES (2026-12-03) - a18c5a79 L3154-3163; research/PARTY_PLAY.md
- TAS PLAYBACK: A PICTURE FOR EVERY TICK (2026-12-04) - a18c5a79 L3165-3179
- OBJECT DROPPER / PARK EDITOR: THE WORLD TICKS, NO PLACE HITCH, SET OBJECT TO MARKER, RESET PROPS (2026-12-04) - a18c5a79 L3181-3209; research/OBJECT_DROPPER.md
- VARI FIX: THE FLIP BEFORE A QUICK DARK CATCH NOW SCORES (2026-12-04) - a18c5a79 L3211-3223; research/SCORE_PARITY_CLIPS.md
- DEMOS VERIFY FROM THEIR REAL START SPOT (2026-12-03) - a18c5a79 L3225-3238; research/DEMO_FILES.md
- TAS TRIM + RE-RUNS THAT DO NOT LOOK STUCK (2026-12-03) - a18c5a79 L3240-3251
- TAS EDITOR BESIDE THE GAME / POPPED OUT (2026-12-03) - a18c5a79 L3253-3267
- TAS SCRUBBING WITHOUT A LOAD (2026-12-03) - a18c5a79 L3269-3278; research/TAS.md
- GRAPHICS CARDS WITH SMALL TEXTURE LIMITS (2026-12-03) - a18c5a79 L3280-3292; research/TEXTURE_LIMITS.md
- TAS PAGE CLOSE + THE MOUSE OVER HOST SCREENS (2026-12-03) - a18c5a79 L3294-3305
- SWAP SKATER KEEPS STACKED RINGS / NECKLACES / TATTOOS (2026-12-03) - a18c5a79 L3307-3321; research/SKATER_SETUPS.md
- COMMUNITY EDITION: SKATE 3 CPP SPAWN FIXES PULLED IN (2026-12-03) - a18c5a79 L3323-3364; research/SPAWN_FIXES.md
- LIGHTING FIXES: SKATE 1 / 2 DYNAMIC LIGHTING + ONE SAN VAN LIST (2026-12-04) - a18c5a79 L3421-3440; research/SKATE1_WORLD.md
- EVERYTHING MERGED + PLAYTEST (2026-12-03) - a18c5a79 L3442-3463
- REALISTIC MOD: SKATER XL-STYLE PHYSICS SLIDERS, MANUAL CATCH, FLICK-SPEED TRICKS (2026-12-03) - a18c5a79 L3465-3542; docs/MODDING.md
- TAS TOOLS MOD: SEALED CORE, TAS RUNS, GRAPH EDITOR, PARTY PLAY (2026-12-03) - a18c5a79 L3544-3577; docs/TAS.md
- WATER SHADER OFF + DEBUG CAMERA WITHOUT THE MOD (2026-12-03) - a18c5a79 L3579-3600; research/WATER.md
- PAINTED LIGHTS PACKED IN SKATE 3.EXE + NO SESSION MARKER IN CHALLENGES (2026-12-02) - a18c5a79 L3602-3617
- PLAYTEST SHIPS DRIFTY'S PAINTED LIGHTS (2026-12-02) - a18c5a79 L3619-3627
- EDIT SKATER: SEVERAL TATTOOS, CUSTOM TATTOOS (?) - a18c5a79 L3629-3644; research/CREATE_A_SKATER.md
- EDIT SKATER: MIKE'S BACKPACK DRAWN AS CLOTH AND FITTED, PROP ALIASES + ITEM CODES (?) - a18c5a79 L3646-3668; research/CREATE_A_SKATER.md
- REPLAY EDITOR REWORK: KEYFRAMES, MOUSE + KEYBOARD, CAMERAS, FX PACKS, EXPORT (2026-11-30) - a18c5a79 L3670-3760; research/REPLAY_STUDIO.md
- DLC LINK: EVERY DLC CAREER CHALLENGE OPEN, PARTY PLAY DLC LISTS CLEANED (2026-12-02) - a18c5a79 L3762-3777; research/WORLDS.md
- PARTY PLAY: 1 S SPAWN HOLD AFTER A ROUND RESET (2026-12-01) - a18c5a79 L3779-3782
- COMMUNITY EDITION: SKATE 2 + SKATE 1 ITEMS IN EDIT SKATER, AND THE Y FILTER (2026-11-30) - a18c5a79 L3784-3908; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: EDIT SKATER LIGHT, NO STORY, MAX BOARD SALES, NO IMPORT SKATER (2026-12-02) - a18c5a79 L3909-3950; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: PICTURES WITHOUT THE GRAPHICS OVERHAUL, FEMALE PREVIEWS, CLOSING NEVER HANGS, NO STUCK SOUNDS AFTER A MAP SWITCH (2026-12-01) - a18c5a79 L3952-3996; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: VSYNC SWITCH IN MODS > OTHER + NO LAUNCHER SETUP WIZARD (2026-12-01) - a18c5a79 L3998-4015
- COMMUNITY EDITION: CHALLENGE STARTS SET THE MARKER + CONFIRMATIONS ACT AT ONCE (2026-12-01) - a18c5a79 L4017-4030; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: SKATE 1 LIGHT RAMP + WRAPPED DECALS (2026-12-01) - a18c5a79 L4032-4045; research/SKATE1_WORLD.md
- CLEAN BONUS IN THE ACTIVE HUD NUMBER (2026-12-01) - a18c5a79 L4046-4058; research/SCORE_PARITY_CLIPS.md
- SCORE PARITY VS RETAIL COMP CLIPS (2026-12-01) - a18c5a79 L4060-4105; research/SCORE_PARITY_CLIPS.md; open: flick-out board ~4-7 deg off after board-flipped dark catches is now mostly inside the clean window but the ca
- GLOW CARDS ADDITIVE (2026-11-30) - a18c5a79 L4107-4115
- SKATE 1 BILLBOARDS: RETAIL DECAL PULL (2026-11-30) - a18c5a79 L4117-4127
- DYNAMIC LIGHTING AT NIGHT NO LONGER WASHED OUT IN SAN VANELONA (2026-11-30) - a18c5a79 L4129-4140
- LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30) - a18c5a79 L4142-4151; research/modding/NEON_SIGNS.md
- COMMUNITY EDITION: BUG FIXES OF 2026-11-30 (2026-11-30) - a18c5a79 L4153-4222; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: MERGE OF DRIFTY'S GPU-LOAD WORK (2026-11-30) - a18c5a79 L4224-4245; research/PERFORMANCE.md
- COMMUNITY EDITION: PERFORMANCE MODE (2026-11-30) - a18c5a79 L4247-4265; research/PERFORMANCE.md; open: University short of 1,500 (alpha-tested trees' overdraw); the sky program holds the world variant at ~112 regi
- COMMUNITY EDITION: THE OCEAN: A SEA SHADER FOR THE HARBOURS (2026-11-30) - a18c5a79 L4267-4284; research/WATER.md; open: the skater is not reflected; night not looked at; the presets' costs not measured in a clean A/B. Committed on
- COMMUNITY EDITION: GPU LOAD: FRAME FEATURE VARIANTS OF THE MAP PIPELINES (2026-11-30) - a18c5a79 L4286-4300; research/PERFORMANCE.md; open: the overhaul's own costs when on (lamps ~0.5 ms, Dynamic Lighting + heavy fog ~0.5 ms, water planar reflection
- LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30) - a18c5a79 L4301-4310; research/modding/NEON_SIGNS.md
- NEON SIGNS KEEP THEIR BRIGHTNESS AT NIGHT (2026-11-30) - a18c5a79 L4312-4340; docs/rendering/ATTRIBULATOR_MATERIALS.md
- UNIVERSITY LAMPS REMOVED + GLOW PAINTER LAMP BULBS (2026-11-30) - a18c5a79 L4342-4362; research/modding/STREET_LAMPS.md
- COMMUNITY EDITION: SKATER XL GRIND SPLINES: TOO LOW, NO COLLISION UNDER (2026-11-29) - a18c5a79 L4364-4387; research/SKATERXL_MAPS.md
- COMMUNITY EDITION: EDIT SKATER: MULTI-SELECT RINGS AND NECKLACES (2026-11-29) - a18c5a79 L4389-4408; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: CUSTOM COSMETICS MESHES: FEMALE CLOTHING, MESH WEAR STYLES, SKIRT WITH SHORTS AND CLOTH, BARE SKIN TIED TO THE (?) - a18c5a79 L4410-4410
- NECK, CE_WOMEN MOD (2026-11-29) - a18c5a79 L4411-4436; docs/MODDING.md; open: one skin triangle up to 2.8 mm through both off-shoulders' chest in the pose (research CUSTOM_COSMETICS.md "Ch
- COMMUNITY EDITION: SKATE 2 MAP: SKATE 2'S COLOUR GRADE + TERRAIN + SUN + FOG / SKY (2026-11-29) - a18c5a79 L4438-4497; research/SKATE2_WORLD.md; open: Skate 2's PostFX auto exposure + eExposure / bloom layers (retail is brighter; the port's concrete has a purpl
- COMMUNITY EDITION: SKATE 1 (2026-11-29) - a18c5a79 L4499-4605; research/SKATE1_WORLD.md
- COMMUNITY EDITION: BUG TESTING ROUND 2 (2026-11-28) - a18c5a79 L4607-4724; research/ONLINE.md
- COMMUNITY EDITION: GENERIC BUG TESTING - TO DO NEXT (2026-11-27) - a18c5a79 L4726-4781; research/AUDIO_CORE_PORT.md; open: no stuck wind reproduced (a fast ride + stepping off, an 80 m drop: SKATE3_SOS_TRACE / --audio-out wav); the w
- LAUNCHER PLAY TIME, NO "THE CITY IS YOURS" (2026-11-29) - a18c5a79 L4783-4798
- COMMUNITY EDITION: EDIT SKATER: UNDERSHIRT PICKER FOR OPEN JACKETS, TAKE A TOP OFF (2026-11-29) - a18c5a79 L4800-4850; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: CHEAT CODE ONION: EVERY HAT 5X BIGGER (2026-11-29) - a18c5a79 L4852-4861
- COMMUNITY EDITION: CUSTOM MAPS DRAWN FAST: NEAREST FIRST, LEVELS OF DETAIL, MAP PICTURE CAMERA (2026-11-29) - a18c5a79 L4863-4883; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: NO BIG-AIR SLOW MOTION (2026-11-29) - a18c5a79 L4885-4893; research/PARTY_PLAY.md
- COMMUNITY EDITION: LAUNCHER: COSMETIC BUILDER FITS THE WINDOW (2026-11-29) - a18c5a79 L4895-4910
- COMMUNITY EDITION: SKATER XL MAPS: ONLY THE LINKED FOLDERS (2026-11-29) - a18c5a79 L4912-4920; docs/CUSTOM_MAPS.md
- COMMUNITY EDITION: MAP PACKS (2026-11-28) - a18c5a79 L4922-4950; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: SKATE 3.EXE ICON (2026-11-28) - a18c5a79 L4952-4959
- COMMUNITY EDITION: BLENDER LIGHTS: AREA SHAPES, POWER, NIGHT ONLY (2026-11-28) - a18c5a79 L4961-4986; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: BLENDER CHALLENGES: SESSION SPOTS + TURN TIMES (2026-11-28) - a18c5a79 L4988-5006; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: LAUNCHER CLEANUP (2026-11-28) - a18c5a79 L5008-5047
- COMMUNITY EDITION: EDIT SKATER / COSMETICS WORK OF 2026-11-28: WEAR STYLES, HEX COLOURS, SLIDERS, EVERY ITEM RECOLOURABLE, MOUSE LOCK (2026-11-28) - a18c5a79 L5049-5096; research/modding/CUSTOM_COSMETICS.md
- COMMUNITY EDITION: DEBUG CAMERA TOGGLE ON D-PAD LEFT + RS (2026-11-28) - a18c5a79 L5098-5104; research/modding/STREET_LAMPS.md
- COMMUNITY EDITION: ONLINE FIXES + CUSTOM CHALLENGES ONLINE (2026-11-27) - a18c5a79 L5106-5175; research/ONLINE.md
- COMMUNITY EDITION: COSMETIC BUILDER (2026-11-26) - a18c5a79 L5177-5235; research/modding/CUSTOM_COSMETICS.md
- COMMUNITY EDITION: SKATE 3 CPP SYNC, PARTY PLAY WITHOUT MULTIPLIER, TWO-EXE GAME FOLDER (2026-11-26) - a18c5a79 L5237-5266; docs/TEST_FOLDER.md
- LIVE AREAS LIST (as of 2026-11-30) - a18c5a79 L3384-3418
Format: title (date) - commit and line range of HANDOFF.md at that commit; research / docs path; "open:" = something left when it was written.
Example: `git show 8c13399c:HANDOFF.md | sed -n '87,98p'` prints the PLAYSTATION BUTTON PICTURES entry.
- PLAYSTATION BUTTON PICTURES BUILT INTO THE GAME (2026-11-28) - 8c13399c L87-98; research/BUTTON_PROMPTS.md
- SKATER XL MAPS, READ IN PLACE (the Skater XL part; terrain, search, lightmaps, AO, load time) (2026-11-25) - 8c13399c L310-422; research/SKATERXL_MAPS.md, docs/CUSTOM_MAPS.md; open: slow LZMA / huge-collision maps, city-map texture memory, grinds not tried by hand (L409-411)
- CUSTOM COSMETICS (2026-11-26) - 8c13399c L468-494; research/modding/CUSTOM_COSMETICS.md, docs/MODDING.md
- MEDIA CONTROLS MOD (2026-11-26) - 8c13399c L496-515; research/modding/MEDIA_CONTROLS.md, docs/MODDING.md
- NEON INDICATORS (2026-11-24) - 8c13399c L517-535; research/modding/NEON_INDICATORS.md
- DEMO FILES VERSION 2, IN PROGRESS (2026-11-24) - 8c13399c L537-594; research/COMMUNITY_EDITION_SESSION.md, research/DEMO_FILES.md; open: F9/F10 rebinding in the launcher, take speed/colour in renders, presentation track, controller cam place/size (L592-594)
- DEMO FILES (2026-11-24) - 8c13399c L596-628; research/DEMO_FILES.md, docs/DEMOS.md
- THE LAUNCHER IS IN THE REPO; ONE COMMAND MAKES THE TESTING FOLDER (2026-11-23) - 8c13399c L630-652; docs/TEST_FOLDER.md
- EDIT SKATERS > SWAP SKATER, SAVED SKATER SETUPS (2026-11-23) - 8c13399c L654-667; research/SKATER_SETUPS.md
- SKATE 2 MAP CHALLENGES ONLINE WORK WITH SKATE 2 RUST PLAYERS (2026-11-23) - 8c13399c L669-682; research/SKATE2_WORLD.md
- ONLINE MERGED IN, ONE BRANCH (2026-11-23) - 8c13399c L684-706; research/ONLINE.md, research/SKATE2_WORLD.md
- BUTTON PROMPTS FOLLOW THE PAD, PLAYSTATION PICTURES FROM THE PS3 COPY (2026-11-23) - 8c13399c L708-728; research/BUTTON_PROMPTS.md
- CUSTOM MAPS FROM .BLEND FILES (2026-11-23) - 8c13399c L730-761; research/CUSTOM_MAPS.md
- UPSTREAM MAIN MERGED, THE MODS ARE BUILT IN (2026-11-23) - 8c13399c L763-801; docs/MODDING.md
- PLAYTEST BUG PASS bugfix-nov20b, round 7 (2026-11-26) - 8c13399c L803-812; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 6 (2026-11-25) - 8c13399c L814-823; research/BUGFIX_NOV20B.md
- CAREER-STORY MERGED INTO MAIN c295dda6 (2026-11-26) - 8c13399c L825-836; research/CAREER_STORY.md
- PLAYTEST 684194 = MAIN 0a5dec67 (2026-11-24) - 8c13399c L838-854
- MAIN PUSHED TO GITHUB (2026-11-23) - 8c13399c L856-860
- BUGFIX-NOV20B ROUNDS 4-5 MERGED INTO MAIN f49a9cb3 (2026-11-23) - 8c13399c L862-869
- PLAYTEST BUG PASS bugfix-nov20b, round 5 (2026-11-23) - 8c13399c L871-888; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 4 (2026-11-23) - 8c13399c L890-897; research/LIVING_WORLD.md
- MAIN PUSHED TO GITHUB (2026-11-22) - 8c13399c L899-905
- NATE POP MERGED INTO MAIN (2026-11-22) - 8c13399c L907-923; research/NATE_POP_TIMING.md
- NATE POP / TOMAHAWK POP: TIMING AND HEIGHT (2026-11-22) - 8c13399c L925-1048; research/NATE_POP_TIMING.md
- NATE POP ROUND 2 (2026-11-22) - 8c13399c L1050-1112; research/NATE_POP_TIMING.md
- BUGFIX-NOV20B ROUND 3 MERGED INTO MAIN b512c310 (2026-11-22) - 8c13399c L1114-1121
- PLAYTEST BUG PASS bugfix-nov20b, round 3 (2026-11-21) - 8c13399c L1123-1143; research/BUGFIX_NOV20B.md
- CAREER-STORY PHOTO RESULT + KILL IT CARD + STAMP TIMER MERGED INTO MAIN c3735724 (2026-11-21) - 8c13399c L1145-1155; research/CAREER_STORY.md
- ONLINE: MAIN MERGED IN AGAIN (2026-11-21) - 8c13399c L1157-1165
- ONLINE: MAIN MERGED IN (2026-11-18) - 8c13399c L1167-1175
- SKATE 2 WORLD + THE ONLINE CHALLENGE MAP'S SKATE 2 TAB (2026-11-17) - 8c13399c L1177-1201; research/SKATE2_WORLD.md
- ONLINE: OTHER PLAYERS' SOUND, SCORE BAR, DROPPER, NO AUTO START (2026-11-17) - 8c13399c L1202-1211; research/ONLINE.md
- ONLINE DEATH RACE, WORK IN PROGRESS (2026-11-17) - 8c13399c L1213-1226; research/ONLINE.md; the Skate 2-graph race only (TU3's own races: top entry 2026-12-21); open: offered only with --online-skate2 ...race; no race finished in any run
- ONLINE: OTHER PLAYERS' OWN SKATERS + EDIT SKATER (2026-11-17) - 8c13399c L1227-1251; research/ONLINE.md
- ONLINE: SPAWN STANCE + LEAVE CHALLENGE (2026-11-16) - 8c13399c L1253-1262; research/ONLINE.md
- ONLINE TEXT CHAT + THE EVENT LOG (2026-11-16) - 8c13399c L1264-1275; research/ONLINE.md
- ONLINE AFTER THE USER'S EVENING PLAY (2026-11-16) - 8c13399c L1277-1291; research/ONLINE.md
- ONLINE ROUNDS: THE GAME'S OWN SCREENS (2026-11-16) - 8c13399c L1293-1327; research/ONLINE.md
- ONLINE STARTS OFFLINE; GOING ONLINE IS TU3'S ONLINE CHALLENGE MAP (2026-11-15) - 8c13399c L1329-1359; research/ONLINE.md
- S.K.A.T.E., SPOT BATTLE AND HALL OF MEAT SHARED WITH THE SKATE 2 RUST PORT: SKATE 2'S OWN SCRIPTS (2026-11-15) - 8c13399c L1361-1402; research/ONLINE.md
- ONLINE PAUSE MENU (2026-11-15) - 8c13399c L1404-1416; research/ONLINE.md
- ONLINE AGAINST THE REAL SKATE 2 RUST GAME (2026-11-15) - 8c13399c L1418-1463; research/ONLINE.md
- ONLINE CHALLENGES (2026-11-15) - 8c13399c L1465-1523; research/ONLINE.md
- ONLINE PLAY, FREE SKATE (2026-11-15) - 8c13399c L1525-1555; research/ONLINE.md
- BUGFIX-NOV20B MERGED INTO MAIN 4679716 (2026-11-21) - 8c13399c L1556-1562; research/BUGFIX_NOV20B.md
- CAREER-STORY SIGN-UP CAMERA + INDICATOR BILLBOARDS + CUTSCENE PEDESTRIANS MERGED INTO MAIN 1214b0f1 (2026-11-21) - 8c13399c L1564-1576; research/CHALLENGE_SIGNUP_CHARACTERS.md
- PLAYTEST BUG PASS bugfix-nov20b, round 2 (2026-11-21) - 8c13399c L1578-1587; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b (2026-11-20) - 8c13399c L1589-1603; research/BUGFIX_NOV20B.md
- CAREER-STORY CUTSCENE CAST + INVISIBLE SIGN-UP FIX MERGED INTO MAIN 20c4d3a / 04c5327 (2026-11-20) - 8c13399c L1605-1614; research/CAREER_STORY.md
- BUGFIX-NOV20 MERGED INTO MAIN 4b70a56 (2026-11-20) - 8c13399c L1616-1624; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 3 (2026-11-20) - 8c13399c L1626-1633; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 2 (2026-11-20) - 8c13399c L1635-1652; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20 (2026-11-20) - 8c13399c L1654-1676; research/BUGFIX_NOV20.md
- CAREER-STORY PHYSICAL REDA MERGED INTO MAIN 9651413 (2026-11-20) - 8c13399c L1678-1686; research/CAREER_STORY.md
- CAREER-STORY MERGED INTO MAIN + PLAYTEST 903107 (2026-11-19) - 8c13399c L1688-1711
- WATER IS NOT SOLID, CAMERA IGNORES WATER (2026-11-20) - 8c13399c L1713-1725; research/WATER.md
- MAIN PUSHED TO GITHUB (2026-11-19) - 8c13399c L1727-1733
- PLAYTEST 268869 = main bdb5bac (2026-11-19) - 8c13399c L1735-1744
- OPTIMIZE (2026-11-19) - 8c13399c L1746-1785; research/PERFORMANCE.md
- PAD READS AT 60 HZ (2026-11-18) - 8c13399c L1787-1815; research/PAD_POLL_RATE.md
- SMALLER PLAYTEST EXE: 489 MB -> 88 MB (2026-11-19) - 8c13399c L1817-1830; research/ISO_PLAYTEST.md
- PLAYTEST 872852, THE FIRST ISO-LAYOUT PLAYTEST, AND INPUT DELAY (2026-11-18) - 8c13399c L1832-1869; research/ISO_PLAYTEST.md
- PARTY-PLAY MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1871-1884; research/PARTY_PLAY.md
- BUG-STUFF MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1886-1893; research/OBJECT_DROPPER.md
- BUG-STUFF (2026-11-17) - 8c13399c L1895-1937; research/CHARACTER_BLEND.md
- XEX READER (2026-11-18) - 8c13399c L1939-1975; research/XEX_READER.md
- ISO PLAYTEST (2026-11-17) - 8c13399c L1977-2001; research/ISO_PLAYTEST.md
- DMO-FRAME-DROPS CLEANED UP (2026-11-17) - 8c13399c L2003-2006
- DMO-FRAME-DROPS MERGED (2026-11-17) - 8c13399c L2008-2018
- DMOs FLASH FOUND AND FIXED (2026-11-17) - 8c13399c L2020-2029; research/DMO_FRAME_DROPS.md
- DMO FRAME DROPS (2026-11-17) - 8c13399c L2031-2061; research/DMO_FRAME_DROPS.md
- DEV SETUP MERGED, MAIN CHECKOUT SET UP (2026-11-17) - 8c13399c L2063-2078
- DEV SETUP FROM YOUR OWN GAME FILES (2026-11-17) - 8c13399c L2080-2100; research/DEV_SETUP.md, docs/TEAM_SETUP.md
- WORLD STREAMING FOLLOWS THE SKATER (2026-11-17) - 8c13399c L2102-2115; research/WORLD_STREAMING_TEXTURES.md
- CAREER STORY (2026-11-14) - 8c13399c L2116-2486; research/CAREER_CHAIN.md, research/CAREER_STORY.md; open: career story items live in research/CAREER_STORY.md (skate 3 cpp keeps its career-story branch)
- PLAYTEST BUILD 269237 (2026-11-14) - 8c13399c L2488-2508
- FALLING WIND FOLLOWS THE BODY (2026-11-14) - 8c13399c L2510-2519; research/AUDIO_CORE_PORT.md
- PARTY PLAY INTRO DUTCH ROLL (2026-11-17) - 8c13399c L2520-2524; research/PARTY_PLAY.md; open: intro audio, Hall of Meat entity hit scorers
- HALL OF MEAT BODY TWEAKS, HEAVY LANDING, DROP HEIGHT FIX (2026-11-17) - 8c13399c L2526-2534; research/PARTY_PLAY.md
- GAME-TIME SLOW MOTION (2026-11-17) - 8c13399c L2536-2550; research/PARTY_PLAY.md
- PARTY PLAY HALL OF MEAT BAIL BONUS AND BROKEN-BONE SLOW-MOTION CAMERA (2026-11-17) - 8c13399c L2552-2562; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. TIMER BETWEEN TURNS, LANDED-THEN-BAILED SETS (2026-11-16) - 8c13399c L2564-2572; research/PARTY_PLAY.md
- PARTY PLAY HUD MOVIES: LETTERS, DPO BAR, HALL OF MEAT BAIL SCORE (2026-11-16) - 8c13399c L2574-2583; research/PARTY_PLAY.md
- PARTY PLAY POPUPS OVER THE CROSSBAR AND THE END OPTIONS (2026-11-16) - 8c13399c L2585-2595; research/PARTY_PLAY.md
- PARTY PLAY CONFIRMATION POPUP NAVIGATION (2026-11-15) - 8c13399c L2597-2603; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. HUD, SPAWN SLOTS, ARENA LINES, LOADING STALLS (2026-11-15) - 8c13399c L2605-2621; research/PARTY_PLAY.md
- PARTY PLAY EXIT / RESTART ROWS, NEXT PLAYER'S STANCE, INTRO FISHEYE + BLOOM (2026-11-15) - 8c13399c L2623-2639; research/PARTY_PLAY.md
- PARTY PLAY WAITING PLAYERS SOLID + KNOCKED OVER, LEADERBOARD LINE (2026-11-15) - 8c13399c L2641-2658; research/PARTY_PLAY.md
- PARTY PLAY THREE ITEMS DONE (2026-11-15) - 8c13399c L2660-2666; research/PARTY_PLAY.md
- PARTY PLAY OPEN ITEMS (2026-11-14) - 8c13399c L2668-2675
- PARTY PLAY WAITING PLAYERS VISIBLE (2026-11-14) - 8c13399c L2677-2679; research/PARTY_PLAY.md
- PARTY PLAY NORMAL PHYSICS / FOOT-DOWN STANCE (2026-11-14) - 8c13399c L2681-2686; research/PARTY_PLAY.md
- PARTY PLAY INTRO / GHOSTS / ARROWS (2026-11-14) - 8c13399c L2688-2701; research/PARTY_PLAY.md
- PARTY PLAY vs RETAIL CAPTURE (2026-11-14) - 8c13399c L2703-2716; research/PARTY_PLAY.md
- PARTY PLAY LEADERBOARD (2026-11-14) - 8c13399c L2718-2725; research/PARTY_PLAY.md
- PARTY PLAY, end of the session (2026-11-14) - 8c13399c L2727-2739; research/PARTY_PLAY.md
- PARTY PLAY, later the same day (2026-11-14) - 8c13399c L2741-2745
- PARTY PLAY (2026-11-14) - 8c13399c L2747-2767; research/PARTY_PLAY.md
- PLAYTEST BUILD 296086 (2026-11-14) - 8c13399c L2769-2818
- SOUND FROM THE RETAIL FILES ALONE (2026-11-13) - 8c13399c L2820-2854
- SOUNDS (2026-11-09) - 8c13399c L2856-2903; research/AUDIO_CORE_PORT.md
- PARK EDITOR UI (2026-11-13) - 8c13399c L2905-3038; research/FE_TEXT_FIELD_RULE.md; open: TU3's authored HTML markup text, Park Setup 'undefined' outside a park (L2978)
- THE CARRIED BOARD FOLLOWS THE HAND IN BIPEDGROUND (2026-11-13) - 8c13399c L3040-3107; research/MOUNT_STANCE.md
- RETAIL DEBUG LEFTOVERS -> F2 DEBUG CAMERA = TU3's MANUAL CAM (2026-11-13) - 8c13399c L3109-3132; research/RETAIL_DEBUG_LEFTOVERS.md
- BODY SPINS / BODY FLIPS ON THE TRICK DISPLAY (2026-11-13) - 8c13399c L3134-3161; research/BODY_TRICKS.md
- PLAYTEST EXE NAME AND ICON (2026-11-13) - 8c13399c L3163-3175
- BEAN PLANT LEDGE POP (2026-11-12) - 8c13399c L3177-3202; research/BEANPLANT_LEDGE_POP.md
- CLOTH / HAIR (2026-11-12) - 8c13399c L3204-3244; research/CLOTH_HAIR.md
- LIVING WORLD / CHEAT BRANCHES REMOVED (2026-11-12) - 8c13399c L3246-3261; research/LIVING_WORLD.md
- CHEAT ENTRY POPUP MERGED (2026-11-12) - 8c13399c L3263-3277
- PLAYTEST LAUNCH.BAT: FOLDERS WITH ")" (2026-11-12) - 8c13399c L3279-3288
- LIVING WORLD MERGED (2026-11-12) - 8c13399c L3290-3311; research/LIVING_WORLD.md
- LIVING WORLD THIRD REQUEST (2026-11-12) - 8c13399c L3313-3331; research/LIVING_WORLD.md
- LIVING WORLD SECOND PASS (2026-11-12) - 8c13399c L3333-3359; research/LIVING_WORLD.md
- LIVING WORLD BUG PASS (2026-11-12) - 8c13399c L3361-3409; research/LIVING_WORLD.md
- PLAYTEST BUILD 612390 (2026-11-12) - 8c13399c L3411-3432; research/LONG_PATHS.md
- LOADING TIMES (2026-11-11) - 8c13399c L3434-3472; research/LOADING_TIMES.md
- CALL SKATER IN THE CHARACTER-CREATOR SET (2026-11-11) - 8c13399c L3474-3514; research/CALL_SKATER.md
- TREE ANIMATION (2026-11-11) - 8c13399c L3516-3537; research/TREE_ANIMATION.md
- STADIUM TICKER SCROLL (2026-11-11) - 8c13399c L3539-3567; research/UV_SCROLL_TICKER.md
- EDIT SKATER PHOTO OFF SCREEN (2026-11-11) - 8c13399c L3569-3604; research/CAS_SKATER_PHOTO.md
- PARK SETUP PICTURES (2026-11-11) - 8c13399c L3606-3636; research/PARK_SETUP_PICTURES.md
- CHALLENGE MAP PANEL + TEXT WRAP (2026-11-11) - 8c13399c L3638-3665; research/CHALLENGE_MAP_PANEL.md
- TRICK ANALYZER (2026-11-11) - 8c13399c L3667-3706; research/TRICK_ANALYZER.md
- LONG FOLDER PATHS (2026-11-11) - 8c13399c L3708-3747; research/LONG_PATHS.md
- TELEPORT / RESPAWN LANDS STANDING (2026-11-11) - 8c13399c L3749-3786; research/TELEPORT_RESPAWN.md
- TRICK GUIDE DEMONSTRATION (2026-11-11) - 8c13399c L3788-3828; research/TRICK_GUIDE.md
- FREE PLAY CHARACTERS (2026-11-11) - 8c13399c L3830-3882; research/FREEPLAY_CHARACTERS.md
- SPEED WOBBLE (2026-11-11) - 8c13399c L3884-3943; research/SPEED_WOBBLE.md
- GRIND FRICTION (2026-11-11) - 8c13399c L3945-3974; research/GRIND_FRICTION.md
- REPLAY EDITOR COLOUR EFFECTS + REPLAY SETTINGS DRAWN (2026-11-11) - 8c13399c L3976-3998; research/REPLAY_EDITOR_SKATE_CREATE.md
- REPLAY EDITOR MENUS = TU3's SKATE.CREATE EDITOR (2026-11-11) - 8c13399c L4000-4033; research/REPLAY_EDITOR_SKATE_CREATE.md
- EDIT SKATER PART TABLE FROM THE .RECIPE (2026-11-11) - 8c13399c L4035-4066; research/CAS_PART_TABLE.md
- FREE PLAY PICKER BACK -> PAUSE MENU (2026-11-11) - 8c13399c L4068-4092; research/FREEPLAY_BACK.md
- KNOWN ISSUE, NOT TO FIX NOW: BEAN PLANT LEDGE POPS (2026-11-11) - 8c13399c L4094-4099
- CAREER CHAIN + OBJECT DROPPER CHECKPOINTS: Duplicate fix, Kill It, Anywhere photos, KILLED IT stamp, Thrasher photos (2026-11-11..14) - 8c13399c L4101-4145; research/CAREER_CHAIN.md, research/RETAIL_STATS.md
- PLAYTEST BUILD 654014 (2026-11-11) - 8c13399c L4147-4159
- SKATER PHOTO ON THE EDIT SKATERS CARDS (2026-11-11) - 8c13399c L4161-4197; research/CAS_SKATER_PHOTO.md
- PLAYTEST BUILD 236133 (2026-11-11) - 8c13399c L4199-4225
- RETAIL STATS + CAREER CHAIN CHECKPOINTS (Codex goal, Claude) (2026-11-11) - 8c13399c L4227-4247; research/RETAIL_STATS.md, research/CAREER_CHAIN.md
- BAIL PHYSICS (2026-11-11) - 8c13399c L4249-4270; research/BAILS.md
- EDIT SKATER FROM THE RETAIL FILES (2026-11-11) - 8c13399c L4272-4297; research/CREATE_A_SKATER.md
- MERGES + CLEANUP (2026-11-11) - 8c13399c L4299-4311
- EXPOSURE SETTING (2026-11-11) - 8c13399c L4313-4332
- SILENT TEST RUNS (2026-11-11) - 8c13399c L4334-4348
- V10 BOUNCE POP (2026-11-11) - 8c13399c L4350-4373; research/V10_BOUNCE_POP.md
- PLAYTEST BUILD 104707 (2026-11-10) - 8c13399c L4375-4396
- BUG SCAN (2026-11-10) - 8c13399c L4398-4415; research/BUG_SCAN.md
- NEXT UP 2026-11-10 (2026-11-09) - 8c13399c L4417-4430; research/SOUND_PROGRESS.md
- PROXY WORLD / PRES CELL RESIDENCY (2026-11-10) - 8c13399c L4432-4461; research/RENDER_CULL_LOD.md
- LIVING-WORLD INSTANCE CULL (2026-11-10) - 8c13399c L4463-4470
- FRUSTUM CULLING: RETAIL DATA AT LOAD (2026-11-10) - 8c13399c L4472-4488
- FRUSTUM CULLING + LOD, DRAW SIDE (2026-11-10) - 8c13399c L4490-4532; research/RENDER_CULL_LOD.md
- WORLD STREAMING + TEXTURE GPU MEMORY (2026-11-10) - 8c13399c L4534-4605; research/WORLD_STREAMING_TEXTURES.md
- OFF-BOARD GESTURES FLAIL (2026-11-08) - 8c13399c L4607-4646; research/MISSION_SYSTEM_AUDIT.md
- MISSION AUDIT + SIGN-UP CHARACTER CHECKPOINTS (Codex, Claude Opus) (2026-11-10) - 8c13399c L4648-4840; research/MISSION_SYSTEM_AUDIT.md, research/CHALLENGE_SIGNUP_CHARACTERS.md; open: follow-mission work stopped at the user's word, open lead at L4706
- MISSION AUDIT CHECKPOINTS (Codex) (2026-11-07..08) - 8c13399c L4842-4990; research/MISSION_SYSTEM_AUDIT.md
- SAVE ICON PLACE (2026-11-09) - 8c13399c L4992-5026; research/SAVE_ICON.md
- CODE REVIEW OF THE RECENT WORK (2026-11-09) - 8c13399c L5028-5110
- REPLAY EDITOR TOP BAR (2026-11-09) - 8c13399c L5112-5136; research/REPLAY_EDITOR.md
- MANUAL PULL-DOWNS (2026-11-09) - 8c13399c L5138-5179; research/PULLDOWNS.md
- DROP INS (2026-11-09) - 8c13399c L5181-5230; research/DROP_INS.md
- MANUAL DISTANCE COUNTS UP LIVE (2026-11-09) - 8c13399c L5232-5266; research/TRICKDISPLAY2_HUD.md
- BACK OPENS THE REPLAY EDITOR (2026-11-09) - 8c13399c L5268-5307; research/REPLAY_EDITOR.md
- CYLINDER / CAPSULE / SPHERE DMO HULLS GET POOL BODIES: THE BIN FALLS OVER (2026-11-09) - 8c13399c L5309-5318; research/CYLINDER_GP.md
- RETAIL OBJECT PUSHING ON THE DMO'S OWN BODY, HANDS ON THE GRIP, NO RE-SYNC HITCH (2026-11-09) - 8c13399c L5320-5336; research/OBJECT_DROPPER.md
- WORLD DMOS: THE OPEN WORLD'S STREAMED DYNAMIC MAP OBJECTS (2026-11-09) - 8c13399c L5338-5379; research/WORLD_DMOS.md
- PARK EDITOR HELD ITEMS: COLLISION AND THE GRAB HITCH (2026-11-09) - 8c13399c L5381-5550; research/park_editor/held_items.md
- NEXT UP 2026-11-09 (2026-11-08) - 8c13399c L5552-5564
- PLAYTEST BUILD 430589 (2026-11-08) - 8c13399c L5566-5577
- CONTROLLERS (2026-11-08) - 8c13399c L5579-5619; research/RPCS3_INPUT_CONFIG.md, research/RPCS3_PAD_HANDLERS.md
- PLAYTEST BUILD 924324 (2026-11-08) - 8c13399c L5621-5631
- PLAYTEST BUILD 843260 (2026-11-08) - 8c13399c L5633-5642
- PLAYTEST BUILD 476048 (2026-11-08) - 8c13399c L5644-5655
- SPEED CAMERA = TU3'S ROAD CAMERA (2026-11-08) - 8c13399c L5657-5682; research/CAMERA.md
- NO COMPLY POP VS SPEED (2026-11-08) - 8c13399c L5684-5766; research/NOCOMPLY_SPEED.md
- WISPP ANIMATION FIXES / MONGO PUSH (2026-11-08) - 8c13399c L5769-5796; research/WISPP_ANIM_FIXES.md
- PLAYTEST BUILD 681880 (2026-11-08) - 8c13399c L5798-5805; research/ONLINE_SPEED.md
- PLAYTEST BUILD 330178 (2026-11-08) - 8c13399c L5807-5814
- PLAYTEST BUILD 700224 (2026-11-08) - 8c13399c L5816-5824
- PLAYTEST-BINDS CHECKPOINT (branch playtest-binds) (2026-11-08) - 8c13399c L5826-5857
- PULLDOWNS CHECKPOINTS (branch pulldowns; board drop, pushing skeleton) (2026-11-06..07) - 8c13399c L5859-5978; research/OBJECT_DROPPER.md
- PLAYTEST BUILD 410405 (2026-11-08) - 8c13399c L5980-5989
- PARK EDITOR PUSHED + PLAYTEST BUILD 218158 (2026-11-07) - 8c13399c L5991-6006
- PARK EDITOR + DMO PHYSICS CHECKPOINTS, rounds 1-14 (Claude park editor session) (2026-11-06..07) - 8c13399c L6008-6463; research/PARK_EDITOR.md, research/OBJECT_DROPPER.md
- REPLAY EDITOR CHECKPOINT (branch replay-editor) (2026-11-06) - 8c13399c L6465-6499; research/REPLAY_EDITOR.md
- PACK-IT-ALL / MERGE-AND-PUSH CHECKPOINT (2026-11-05) - 8c13399c L6501-6522; research/SCORING_1TO1.md, research/SKATE3_PHYS_REPORT.md
- SCORING CHECKPOINT (branch skate3-scoring) (2026-11-05) - 8c13399c L6524-6538; research/SCORING_1TO1.md
- MISSION AUDIT + CONSOLIDATED MISSION / DMO WORK (2026-11-04) - 8c13399c L6540-6549; research/MISSION_SYSTEM_AUDIT.md, research/FTL_LEADER.md
- MUST READ BEFORE ANY WORK box (build from the user's own game; now in AGENTS.md) (2026-11-03) - 8c13399c L6551-6567; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- OBJECT MOVING + OBJECT DROPPER CHECKPOINTS (retail pushing, live props, DMO Blender exports) (2026-11-03..04) - 8c13399c L6569-6649; research/OBJECT_DROPPER.md
- PCU TOUR / FOLLOW-THE-LEADER, FTL HUD, MISSIONS, SCORING CHECKPOINTS (Claude) (2026-11-02..03) - 8c13399c L6651-6822; research/FTL_LEADER.md, research/FTL_SIGNUP_MANIFESTO.md
- CE CHECKPOINTS: testing builds + district lights, Regular Board Catch mod, drop-in updates 26-28 (dynamic shadows) (2026-11-19..20) - 8c13399c L6823-6843; docs/MODDING.md
- INSTALLER STEPS + AUDIO CHECKPOINTS (retail-only audio, dark-catch, foot-board; Claude) (2026-11-02) - 8c13399c L6845-6897; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- SKATE 3 PHYSICS FROM THE SKATE 2 PORT (+ the v1 header block) (2026-11-05) - 8c13399c L6900-6939; research/SKATE3_PHYS_REPORT.md
- Marker TV static (2026-11-09) - 8c13399c L6941-6957; research/SESSION_MARKER.md
- Marker return / respawn: flashes and the bugged-out skater (2026-11-04) - 8c13399c L6959-7015; research/SESSION_MARKER.md
- Uncapped frame rate (2026-11-03) - 8c13399c L7017-7067
- Back-face culling (2026-11-04) - 8c13399c L7069-7154; research/CULLING.md
- DLC world bugs (2026-11-03) - 8c13399c L7156-7201; research/WORLDS.md
- All Skate 3 worlds + DLC, DLC content, Edit Skater DLC (2026-11-03) - 8c13399c L7203-7277; research/CREATE_A_SKATER.md, research/DLC_CONTENT.md
- Six minor bugs (2026-11-02) - 8c13399c L7279-7303
- Branch merge and cleanup (2026-11-01) - 8c13399c L7305-7331
- Widescreen / any-aspect fix (2026-11-01) - 8c13399c L7333-7389
- Smooth 720p upscale (2026-11-01) - 8c13399c L7391-7418
- Save files (2026-11-01) - 8c13399c L7420-7474; research/SAVE_FORMAT.md
- AUDIO / NEW-CAREER / STARTUP / FREE PLAY MERGE CHECKPOINTS (Codex) (2026-10-31..11-01) - 8c13399c L7476-7519; research/SOUND_SYSTEM_CONTINUATION.md
- EDIT SKATER (CREATE-A-SKATER) 1:1 CHECKPOINT (2026-10-31) - 8c13399c L7521-7772; research/CREATE_A_SKATER.md
- OFF-BOARD PHYSICS CHECKPOINT (Claude) (2026-10-28) - 8c13399c L7774-7916; research/TRICK_PARITY.md
- UI / REDA / HUD + LOADING / HUD CHECKPOINTS, session summaries 0 / 0b (Claude, Codex) (2026-10-28) - 8c13399c L7918-7992; research/FREEPLAY_SYSTEMS_CATALOG.md
- v1 SECTION 1: ACTIVE TASK AND USER INSTRUCTIONS (Codex / Claude, incl. upstream 467622b) (2026-10-27..28) - 8c13399c L7994-8569; research/CHALLENGE_TYPES_AND_PROGRESSION.md
- v1 SECTIONS 2-3: REPOSITORY AND WORKING TREE, IMPLEMENTED STATE AND EVIDENCE (2026-10-28) - 8c13399c L8571-8944; research/PHYSICS_RETURN.md
- v1 SECTIONS 4-6: VALIDATION, OPEN PROBLEMS AND FAILED CHECKS, NEXT ACTIONS (2026-10-28) - 8c13399c L8946-9016; research/PAUSE_MENU_SUBMENUS.md
- USER FEEDBACK: FEET IMPROVED, STILL CLIP AND JITTER (foot IK) (2026-10-27) - 8c13399c L9018-9071; research/PAUSE_MENU_SUBMENUS.md
- CAMERA-ONLY PUBLICATION AND MAIN BUILD + long Codex checkpoint log (2026-10-27..28) - 8c13399c L9074-10000; research/LIVING_WORLD.md
- CODEX CHECKPOINTS: board sales / save trace, progression, team name, logo, catch rustle (2026-10-31..11-02) - 8c13399c L10002-10054; research/PARTIAL_DEBUG_SYMBOLS.md
- MISSION AUDIT CHECKPOINTS: spline join, result routing, merged audit + parity scope, end-challenge routing (Codex) (2026-11-07..08) - 8c13399c L10055-10184; research/MISSION_SYSTEM_AUDIT.md
- CUSTOM LOGOS IN THE LOCAL CE CLONE (Codex) (2026-11-17) - 8c13399c L10186; research/modding/CUSTOM_LOGOS_CE.md; open: deck / hat visual testing
- NATE POP LANDING INVESTIGATION + RPCS3 COMPARISONS (Community Edition, Codex) (2026-11-21) - 8c13399c L10188-10459; research/NATE_POP_TIMING.md

SKATE 1 LODS + BACK-FACE CULLING (2026-11-30, Claude side session; user: "pls make the skate 1 map use its lods and use backface culling").
- Uncommitted in this tree (on top of the neon session's uncommitted work). Built build/playtest Release (build-skate1-lods.log, 0 errors).
  NOT installed into Skate 3 CE GPU Limit. research/SKATE1_WORLD.md "Detail levels" has the rule, sources and checks.
- Files: assets/include/skate3/assets/skate1_world.hpp, assets/src/skate1_world.cpp, assets/include/skate3/assets/world_district.hpp,
  assets/src/world_district.cpp, renderer/src/visual_map.cpp (__skate1_cull), viewer/src/debug_viewer.cpp (skate1_lod_residency, Skate1Lod).
- Hidden runs from build/skate1-lod-test (hard-linked Skate_3.iso, copied config.ini, own profile): Z_Zen 12 high / 204 low, X Games
  7 high / 209 low, frames whole, validation 0. Not covered: skate3_district_check not rebuilt; no unit test for read_skate1_stream_lods.
- Installed 2026-11-30: G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (SHA 394A2339...20F8, sce-build.json rewritten); rollback
  skate 3.exe.before-skate1-lods + gamedata\sce-build.json.before-skate1-lods.

COLOUR GRADE TOGGLE + REPLAY EDITOR GRADE (2026-11-30, Claude side session; user: "make the map colour correction thing a toggle in
video settings and make it so it appears in the replay editor"). Uncommitted, built (build-colour-grade.log, 0 errors), NOT run, NOT installed.
- Why the editor had no grade: its frames set FrameParams::ice_postfx, so the park / ICE post chain (park_postfx.frag, uber stage 4)
  replaces the fast uber (bloom.frag stage 5), and only the fast uber sampled the colour LUT.
- Now: park_postfx.frag binding 5 = the colour LUT (written by ensure_park_post_targets / update_colour_lut via write_park_post_lut);
  push w = 1 on the uber stage of an ICE frame with the grade on: the same LUT lookup as bloom.frag (HOST; park worlds without ICE unchanged).
- Toggle: VulkanRenderer::set_colour_grade_enabled masks both; DebugViewer::set_colour_grade; OptionsScreen row_colour_grade (101) after
  FPS Counter in Video Settings (screens 4 / 6) "Colour Grade On/Off"; config.ini colour_grade = on/off (playtest_config), saved on change.
- Test plan: hidden run --demo-record, then --demo-play (opens the editor at the end) with --mission-shot-every, colour_grade on vs off.
- Tested (hidden, build/skate1-lod-test): Skate 1 X Games clip via --demo-buffer-at, --demo-play opens the editor; config colour_grade on vs off: editor frames differ by mean 5 / 8 / 20 (RGB), on = the X Games cube's warm look; validation 0. University shows no difference (its cube cc_financial.rgb is missing in this build: pre-existing). The Video Settings row itself was not driven in a run.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA F0F89CF6...8221, includes the Skate 1 LOD work); rollback skate 3.exe.before-colour-grade + gamedata\sce-build.json.before-colour-grade.

OPTIMIZE PASS (2026-11-30, Claude side session; user: "optimise the shit out of the game"). Uncommitted, built (build-optimize.log), NOT installed.
- Measured (hidden, uncapped, build/skate1-lod-test, SKATE3_GPU_TIMING / GPU_PASSES / FRAME_PROFILE; scratchpad perf.ps1 / perf2.ps1).
  User config caps the GPU at gpu_limit 75 (frame ~= GPU / 0.75): GPU time is what raises fps. 1440p University GO on: GPU 4.0 ms
  (world 2.4, skater+board 1.07, reflection 0.12, post 0.12); GO off 3.4; MSAA 1 saves 0.25.
- 1. renderer/src/visual_map.cpp sort_host_runs_spatially (called in debug_viewer after attach_map_islands): maps without TU3 islands
  get each opaque material run in Morton order, so HOST cull blocks are full. Skate 1: 489,705 -> 237,117 blocks; 900p frame 3.54 -> 1.90 ms.
- 2. add_host_clusters: blocks of one material run share a ClusterGroup (0x40000000 | material): one test per off-screen / non-resident run.
  Skate 1 1440p cull_ms ~1.0 -> 0.71.
- 3. Depth pre-pass (renderer/shaders/map_depth.frag, pipeline mp_depth_prepass, map.vert `invariant gl_Position`): plain opaque world
  depth first; exact with the GREATER_OR_EQUAL world test. University 1440p world 2.40 -> 2.27 ms, GPU 4.03 -> 3.90. SKATE3_DEPTH_PREPASS=0 = off.
- Not done: character / board pass (~1 ms at 1440p, ~0.5 ms fixed), Graphics Overhaul cost (+0.6 ms), translated world uber-shader.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 96AD76A1C5563A00E66560F6CE4550B5BD0E44DC776286360F53682DE2D068F7); rollback skate 3.exe.before-optimize + gamedata\sce-build.json.before-optimize.
- 2026-11-30 later (user: "85 fps with the custom renderer is just not going to cut it", then "just keep the optimisation u got now"):
  profiled with the user's own Graphics Overhaul storage (copied into build/skate1-lod-test). Per-feature A/B at 2560x1377: street
  lamps cost 3.3 ms of 7.2 ms GPU (every other feature <= 0.3 ms). Lamp grid 16 x 16 -> 32 x 32 cells and a circle (not square) stamp
  per lamp (vk_renderer.cpp build_lamp_grid, map.frag host_lamp_mask, ShadowUniform stride 64 KB): GPU 7.2 -> 6.25 ms, 85 -> 101 fps
  at gpu_limit 75 (141 fps at gpu_limit 100). Exact: the shader's own range test decides each lamp's light. Tried and reverted: a
  subgroup-uniform lamp loop (subgroupOr of the masks): no gain. Not done: the remaining ~2.3 ms of lamp shading.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe = 3f602641 (SHA 55CD042C...50AE, sce-build.json rewritten); rollback skate 3.exe.before-lamp-grid + gamedata\sce-build.json.before-lamp-grid.
- GPU LIMIT TOGGLE (2026-11-30, user: "make the gpu limit thing a toggle in dev settings"): config.ini [dev] gpu_limit_on = on/off (playtest_config.hpp; main.cpp: off = no limit whatever gpu_limit says). Launcher Settings > Developer shows it; game_settings_panel.py DEV_KEYS_ADDED adds the line under [dev] to an older config.ini. Game built; launcher.exe NOT rebuilt (no PyQt5 in the system Python, skate-3-community-launcher\.venv points at another PC's Python).
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 83A439B1...0680) + launcher.exe (8B831312...3CB1, built with mod-research\launcher-build-venv) = eaa97ba0; rollback *.before-gpu-toggle (exe, launcher, sce-build.json).
