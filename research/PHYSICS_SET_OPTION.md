# The physics option: Skate 3, Skate 2 or Skate 1

2026-12-23, branch `s12-option`. How the player's choice (`include/skate3/physics_set.hpp`) reaches the simulation and every record of a
run, with the rule chosen for each part and why. The physics themselves are in `SKATE2_PHYSICS.md` and `SKATE1_PHYSICS.md`; the index is
`PHYSICS_THREE_GAMES.md`. Everything on this page is DESIGN of this port: none of the three games has such an option.

**State: all three can be picked** (since 2026-12-24, on `skate1-2-physics`). `physics_choice::in_this_build` (`tools/deck_viewer/physics_choice.hpp`)
is the one switch that takes a game out again. Built and tested on `s12-skate2` (2026-12-24): `main.cpp` decides the load's set right after the settings, takes the
set's own skater, board and camera profile (`physics_data::ensure`; a file named on the command line stays), and hands the set to the player's
`GraphSkater` and the follow leader. A copy that is damaged or fails is said in the Physics row and in a refused demo's reason, the load skates on
Skate 3's, and that set is not tried again until the game is closed (else the map would load for ever).

## The choice
- **Game Settings > Difficulty Settings > Physics**, a new row after the screen's own (Play Mode is there), so nothing is regrouped or
  reordered. Left / right steps through the sets this PC can run; the line under the row says what is missing: not in this version yet, or
  "Skate 2 physics need your Skate 2 game files (the launcher's settings)". `HostSettingsRegistry::difficulty_rows`, `HostSettingRow::description`.
- A set can run when it is in the build and the player's own copy is found (`assets::hud_game_available`, the same `find_skate2_data` /
  `find_skate1_data` the HUD styles use). Skate 3 always can. A saved choice that cannot run any more plays Skate 3's and stays saved.
- `config.ini` `physics_set = skate3 | skate2 | skate1`, written when the player first picks. Not in the default file, so the launcher does
  not list a setting that does nothing yet; once it is there the launcher shows it as a list. An unknown word is left out (Skate 3).
- `--physics-set skate3|skate2|skate1`: the test switch, over config.ini. skate2 and skate1 also count both sets as in the build for that
  process; the game files are needed all the same. Another word is refused.

## When it takes effect
Once the pause menu is closed, on the spot, with no reload (2026-12-26; user: "make it so you dont have to reload the map to switch phys
mode"). It waits for a career challenge to end and for the replay, park and object editors to close.

A set belongs to one skater's whole run, never to a tick: another game's physics are other graphs, data and state, not other values in the
same fields. So the skater is made again and everything else stays, as in the Rust port (it keeps the world, the map and the actor and makes
or drops only the second simulation). In `run_viewer` the map, the menus, the sound and the living world are made once; from `DeckLab lab`
to the function's return is a loop round the skater. At a switch the frame loop ends, the run ends as any does (open clip, PB, statistics
saved on the set they were skated on), `take_physics_set` reads the new set, and the next pass starts him at his spot and heading by TU3's
own teleport, on foot if he was on foot (never on Skate 1, which has no walking). What stays and holds state of the run is put back to how a
load leaves it: the props' pool, the street objects' census, the history, the tick counts, the replay buffer.

So a run after a switch = a run after a load of that map at that spot: its demo has one set, starts at the switch and plays back bit for bit
from a fresh load (`start_teleport foot` in its header when he began on foot, `--spawn-on-foot` in a run). With the living world on, a demo of
a run after a switch is marked as not repeatable: the people were already out. An online game's change over an open park or object editor
still loads the map again, which closes the editor.

What holds a callback of the skater's must be set again by each pass, never "once per map" (the park tutorials' natives were).
Test switch: `--physics-switch-at TICK:SET`, repeatable; the ticks are those of the skater then riding, a script starts again with him, and
`--demo-record FILE` writes FILE, FILE-2, FILE-3 ...

`physics_choice::for_load`, in this order: a played demo's or TAS run's own set; Party Play: Skate 3; in an online game: the session's; else
the player's choice.

## Other settings
| Setting | Rule | Why |
| --- | --- | --- |
| Easy / Normal / Hardcore | Stays as the player set it, and skates the same in all three on Skate 2 and Skate 1; the line under the Physics row says so | Neither older game has a class `physics_mode`, only one set of numbers (`PHYSICS_THREE_GAMES_DATA.md` section 2, branch `s12-data`) |
| Trucks and wheels | Skate 2 and Skate 1 have their own, in Edit Skater > Other Physics; Quick Change's rows are those of the physics being ridden | Both older games start with looser trucks (0.3) than Skate 3 (0.7): `CREATE_A_SKATER.md`, "Other Physics" |
| Realistic Mod | Stock on Skate 2 and Skate 1; its switch stays as the player left it | It scales values read from Skate 3's stock tuning |
| 1.0 bounce pop, speed wobble switches | As set | Recorded in the header already |
| Plugins (First Person Bhop) | Not touched | They act from outside on whatever the skater does |
| TAS tools | The set is pinned in the project's start header | `new_run` copies the run's header |

## Demos, TAS runs, replays
- Header line `set physics_set skate2|skate1`. **No line = Skate 3**: every older demo stays as it is, and a Skate 3 run writes no line, so
  its bytes do not change.
- A run with the line is written as format 3 (`S3DEMO 3`, otherwise the same as the format it would have had). Why: an older build ignores a line it does not know
  and would play the run on the wrong physics; it refuses another format with a plain message.
- Known limit: a TAS project is the TAS core's own file, with the line in its start but no format of ours, so an older build opening it plays
  it on Skate 3's.
- A demo or TAS project whose set this PC cannot run, or does not know, is not skated: starting it, Validate, Render Video and a re-run say why
  (`physics_choice::file_problem`). Watching the recorded frames in the editor always works: no physics run.
- There is no "changes" line as the Realistic Mod has: the set cannot change inside a run.
- Render Video and ghosts show the recorded run; a re-run loads on the file's set.

## Records
How it was: nothing keeps Realistic Mod or difficulty runs apart. Career statistics, challenge high scores and the PB book take them all;
only a played demo freezes the save. That is left as it is (a follow-up, not this change), so the set's separation is new:
- **PB book** (local rounds and online): a set's runs are a session of their own (`|skate2 physics` on the key, "(Skate 2 physics)" on the
  title). They never rank with, replace or race the ghost of a Skate 3 PB. Skate 3 keys are unchanged.
- **Save**: on another set the career statistics, bail contacts, moved objects and challenge high scores (custom maps' too) are not
  written. Bail damage is still worked out: Hall of Meat scores with it. The save has one slot for each and it is the Skate 3 score.
- **Career progress counts** on any set (Owned It / Killed It): it says the challenge was done, with no score in it.
- **The score itself** is the set's own game's (rules, points, names: "Scoring" in `SKATE1_PHYSICS.md` and `SKATE2_PHYSICS.md`). The rules above
  do not look at the points, so they hold with it. Online everybody has the host's set, so everybody scores by it; Party Play stays on Skate 3's.
- The online server keeps no scores (`stats.rs` counts players and games), so nothing there needs keeping apart.

## Other skaters
Only two skaters are simulated: the player, and the physical follow leader (`physical_leader.hpp`). The leader is built with the player's
paths, so he gets the player's set with the same field, on Skate 1 / 2 maps too. Every other pedestrian skater, online player and ghost is
posed from recorded or animation data and has no physics to change: no cost.

## Party Play
Always Skate 3 (the user's rule for Custom Physics). The row says "Party Play uses Skate 3 physics" and cannot be stepped there; the
player's own choice comes back after it.

## Online
Each game simulates its own skater and sends poses, so physics that differ do not break a session, they make it unfair. The rule is
Custom Physics' host option, but strict: **everyone in a session is on the host's pick**.
- **Host Actions > Physics: Skate 3**, after Custom Physics: a popup with the sets the host can run. Shown to the host in the lobby, on a server with
  the option, when there is another set to pick. A tournament is always on Skate 3's (the server puts the set back as one is made). A new session is on Skate 3's whatever the host plays offline.
- Challenge option `PHYSICS_SET` = 5 (0 to 2). Told to every joiner, 0 too, so a client knows the server has it. Lobby skate only.
- A client says at connect which sets it can run (feature bits 4 = Skate 2, 8 = Skate 1, beside custom items). The server
  refuses a pick that a member cannot run and tells the host the set again ("Not every player here can use Skate 2 physics."); a
  session on another set is not listed or offered to, and its code refuses, a player who cannot run it.
- After a change every game switches at once, menu open or not. A round that loads before
  a game is on the session's set is sat out. After the session the player's own choice is back.

| Who | What happens |
| --- | --- |
| A player without the game files, or an older CE build | Counts as not able: the host cannot leave Skate 3 while they are there; never offered such a session |
| A Skate 2 port player | Able for Skate 2 only. On set 0 they skate as they always have. The port can also run Skate 3 physics and does not say which it runs: known limit |
| An older server | Never says the option: no row, every session on Skate 3 (a player whose own choice differs switches about 2 s after joining) |
| A newer server with a set this build does not know | The game leaves the session and says so |
| A player whose own files turn out unusable at the switch (his cache cannot be written, ...) | The same: he leaves, he does not stay on Skate 3's |

Server side: branch `physics-set` of the Rust port's repository, two commits on `tournament` (7648a21) and the released 0.3.9 (d1e681a)
merged in (944aa8c), worktree `.CLAUDE WORKSPACES\skate2-physics-set`. Local only, not pushed: the user decides what goes to Wispp. Until a server has it, online stays on
Skate 3.

The host's pop-up opens on the set in play. Until 2026-12-25 the lit row was the first one all the same (the movie's picker always starts there), so on Skate 2 one step down took
Skate 2 again and A on the lit "Skate 3" did nothing; corrected in `ChoicePopup::on_open`, for Infinite Rounds, Round Lock and the game list's pop-up too (test in `mods_builtin`).

Test aid: `SKATE3_ONLINE_TEST_PHYSICS_SET=<seconds>:<skate3|skate2|skate1>`, the host's pick that long into a game.

## Checked in the running game (2026-12-25, when a switch still loaded the map again)
Hidden games with a profile of their own, test names, only a local server (944aa8c, and the plain 0.3.9). The first five on an exe of b5eac86a, the rest on 79d2609f's.

| Point | Seen |
| --- | --- |
| The row, the reload, a restart, missing files | `PHYSICS_SET skate3 -> skate2: loading this map again`; without the files `PHYSICS_SET skate3 (the player's choice is skate1)` |
| A tournament | Both players back on Skate 3: `PHYSICS_SET skate1 -> skate3: loading this map again` |
| Plain 0.3.9 server | No Physics line in Host Actions, everybody on Skate 3 |
| Party Play with Skate 1 picked | Skate 3's physics in it, Skate 1 after Exit Party Play |
| The save's statistics on Skate 1 | Unchanged after a minute of skating |
| The host picks Skate 2, then Skate 1, then Skate 3 | Every player loads on each; one who joins on Skate 2 or on Skate 1 gets it |
| A player without Skate 1's files joins | Not let in, reads "That lobby plays another version of the game, or content your game doesn't have." |
| The host picks Skate 1 with such a player in the session | The set stays, the host reads "Not every player here can use Skate 1 physics." |
| A PB on Skate 1 | A book of its own: "Library 1-Up Round 1 (Skate 1 physics)", its demo named the same |
| Save Demo | `set physics_set skate1` at byte 1566 of the file (Skate 2: the same; Skate 3: format 2, no line); both re-run bit for bit (`DEMO VERIFIED`, 3,435 and 3,123 ticks) with Skate 3 as the player's own choice |

## Tests
| Test | What it covers |
| --- | --- |
| `physics_choice` | Which set a load runs on, the row's steps and lines, demo refusals (missing game, not built, unknown name), PB sessions apart |
| demo file tests | The line's round trip, format 3 against 2, a Skate 3 run without the line, an unknown format |
| `playtest_config_exposure` | The key's write-back, an unknown word |
| crossbar tests, mods check | Host Actions' lines in order; the Physics row and its line in the retail movie |
| online net tests | The connect's feature bits |
| `cargo test -p skate2-net physics_set` (server) | Told to every member and joiner, lobby only; a member who cannot run it; older CE, Skate 2 and able players |
| launcher `test_game_settings.py` | The line the game writes shows as three named choices |
