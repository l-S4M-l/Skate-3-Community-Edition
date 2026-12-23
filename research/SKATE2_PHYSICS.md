# Skate 2 physics on Community Edition

What Skate 2's skating code does differently from Skate 3's (TU3), and how each difference is built behind `PhysicsSet::skate2`. The numbers are in
[PHYSICS_THREE_GAMES_DATA.md](PHYSICS_THREE_GAMES_DATA.md); this note is about the logic no number can do.

Addresses: **S2** = Skate 2 retail `default.xex` (10 December 2008, base 82000000), **S3** = Skate 3 title update 3. RECOVERED = both functions read
side by side. INFERRED = one side read, the other concluded. OPEN = not proven, so not built. The Skate 2 Rust port by Wispp was used to find
places to look at; nothing here rests on it alone.

## Approach

Skate 2 and Skate 3 are the same engine two years apart: most skating functions are the same code instruction for instruction. So Skate 2's physics
here is **Skate 3's code on Skate 2's numbers, with a small branch where the two games' code differs**. A `GraphSkater` gets its set once, when it is
loaded (`Paths::physics_set`), and never changes it. Every branch tests for the older set first, so a Skate 3 skater runs the code it always ran.
Numbers from data files are read from the player's own Skate 2 copy. Numbers that are part of Skate 2's program (not in any data file) are named in
the code with their address.

## 1. Graphs and clips

Both games drive the skater's animation with two state graphs (`ActionGraph_OnBoard`, `MotionGraph_OnBoard`): which trick follows which, when a
trick may be left, how fast a clip plays. Question: can Community Edition run Skate 2's own graphs and clips from the player's copy?

| Part | Answer | Why |
|---|---|---|
| Clips (`OnBoard.abin`) | **No, keep Skate 3's** | The same animation. Same 36 bones, and the clips the games share are the same moves within packing noise. Skate 3 only stores the root 0.089 higher and takes it out of the hips and board again. Skate 2's bank lacks the three posture poses the runtime needs |
| Whole Skate 2 graphs | **No** | Getting off the board, walking and getting back on is another system in Skate 2: 184 states and its own physics states (502 to 505), none of it in Skate 3 or here |
| Skate 2's **on-board** part | **Yes** | It uses the same operations. The one it has alone, `ChooseRandomSketchyLanding` (S2 82AB2250: a random number modulo 5), is Skate 3's `ChooseRandomLanding numlandings=5` (S3 82BB0398). Every clip it names is in Skate 3's bank |

So the two files are joined when the skater is loaded (`animation/graph/src/older_graph.cpp`): Skate 3's graph, with everything below `OnBoard` taken
from the player's Skate 2 file. Skate 3's own parts stay for getting off and on the board and for bails. What the join does:

- A transition that leaves the board (Skate 2 `OffBoard...`, Skate 3 `Dismount...`) is Skate 3's, at the place where Skate 2 had its own.
- What the scoring and Skate 3's physics need from a state (`ScoringTrick`, `IsDoingTrick`, `FootPlanting`, ...) is added to Skate 2's state.
- Skate 3's own features are not: underflips, darkslides and dark catches, four extra late flips, the shove, the one-foot and body tweak intents,
  the higher pop out of a manual, the push-off after a bail.
- `DroppingIn` stays, because Skate 3's way of getting on the board leads there.

What this changes on the board (Skate 2 / Skate 3), from the two files:

| | Skate 2 | Skate 3 |
|---|---|---|
| Out of a grind into the air | blends 1.5 s | 0.3 s (1.0 s out of nose and tail slides and blunts) |
| Kickturn | plays at 1.3, from fakie 1.25; ends with its clip | 1.15 / 1.1; may end 0.35 s before the clip does |
| Boneless, fastplant, no-comply | clips follow each other, no blend | 0.1 s blends |
| Two-hand grab let go | plays at 3.0 | 2.0 with a 0.05 s blend |
| Grab held into a grind | goes on | ends |
| Grabs with no hands or feet (Superman, Christ air) | flow into each other | not there |
| Landing | the landing clip plays out | a crouching skater rides on after 0.2 s (0.3 spin, 0.4 sketchy) |
| Triple flips | go on from the second turn into their own last turn | catch points in between |
| Manual | ends on the skater's input or by losing balance | the physics can also end it |
| Grind grabs | start at once | only when crouched enough, with blends |

The ActionGraph is nearly the same (196 of 223 states equal). Seven gesture files (`.pat`) are the same in both games.

OPEN: Skate 2's own wipeout and off-board states.

## 2. Differences in the code

Both functions read for every row. Numbers that come from the data files are in `research/PHYSICS_THREE_GAMES_DATA.md`, not here.

| # | Skate 2 | Skate 3 | Effect on the skating | Built |
|---|---|---|---|---|
| 1 | Landing: the angle between board and travel is only looked at **above 9 m/s** along the ground (`MinSpeedBeforeCaringAboutLandingWipeout`). 82BA8518 | Looked at at any speed. 82D90D08 | Slow landings turned sideways are ridden out | `landing_angle_from` in `tools/deck_viewer/wipeout.hpp` |
| 2 | Powerslide: the wheels push with their **whole sideways friction**. 8297C270 | Only the part of it that brakes, plus a turn from two curves. 82D925E0 | A slide also turns the skater, more the further the board is turned; Skate 3 only slows down and turns by its curves | `whole_side_friction` in `slide_revert.hpp` |
| 3 | After a powerslide the board is straightened at **full** strength. 82B5ED30, 82B5FC68 | At 0.16 of it, for as long as the skater stays on the ground. 82D378C8 | The board snaps back into line after a slide instead of drifting on | `straighten_after_slide` in `ground_riding.hpp` |
| 4 | Speed to keep at the start of riding: the plain speed along the board. 82B5ED30 | The smaller of that and the same without the fall. 82D37680 | Small: only a landing with the board tilted | `entry_speed_along_ground`, same file |
| 5 | Wall ride: the line down the wall is cast in the same tick; the wall holds the board **also with no floor within 4 m**; the automatic jump off it only comes near the floor or after `WallRideMaxTime`; any fall speed is scaled for that jump. 8297E208 | Line from the tick before; no floor, no hold; also jumps when slower than 3 m/s after 0.1 s or within 1 s of the last wall; only falls up to 6 m/s are scaled. 82D93DF0, 82C01F10 | High walls can be ridden; a slow wall ride is not thrown off | `skate2_wall_ride_response` in `wallride.hpp` |
| 6 | The two foot forces stop on a wall by the wall time with this tick in it. 82B5FE14, 82B60494 | By the wall time of the tick before. 82D38800 | One tick | `wall_time_before_tick` in `ground_riding.hpp` |

## 3. Proven the same

Same steps in the same order; what differs is the numbers, which the data brings.

- **Bails**: ground 82BA6838 / 82D8F9E0, ground animation 82BA66D8 / 82D8F918, plants 82BA6EC0 / 82D8FDC0, body in the air 82BA70A8 / 82D8FEE8,
  air 82BA7798 / 82D90358, sensitive 82BA7CC8 / 82D906C8, balance 82BA7DB0 / 82D907B0, grind 82BA7F68 / 82D90898, board flipped over
  82BA8180 / 82D909B0, board acceleration 82BA8298 / 82D90AB8, vehicle 82BA8438 / 82D90C98, leaning 82BA8918 / 82D90FE8. The bad landing's
  tests of the speed into the ground, stairs and the side of a rail too.
- **Powerslide**: angle asked for, turning force, foot forces 8297D188 and 8297D370, order of the forces 82B61938 / 82D3A900. Skate 3's remap of
  the stick is off through its curve (0).
- **Riding** (the ground tick 82B5FC68 / 82D38800 and its order, enter 82B5ED30 / 82D37538 and leave 82B5F3E8 / 82D37B20 apart from rows 3 and 4):
  steering 8297BEB0 / 82D92440, trucks 8297ED80 + 82988BD8 / 82C040F0, speed wobble 82989080 / 82C0DBE8, push 8297B7A8 / 82D948B8, brake
  8297B360 / 82D94AE0, drag 8297B590 / 82D94A20, side friction 8297C478 / 82D92970, straightening 8297C6B0 / 82D92B60, turning 8297C8F8 /
  82D92CF8, pumping 82BA5D68 + 82BA6150 / 82D8F228 + 82D8F470 and its force 8297D480 / 82D933D0, speed model 8297FCA8 / 82C04F68, anti-flip
  8297E880 / 82D94190 and its nudge 82B60698 / 82D39338, manual 8297F500 / 82C047F0, bumping into things 8297B998 / 82D944E8, hang-ups 82B60870 /
  82D39510, halfpipe catches 82B60B88 / 82D39868, pinning 82B60D70 / 82D39A18, predicted board 82B5FAB8 / 82D38630. Steps only Skate 3 has here
  (the manual's brake tilt and end, pushing a slower goal in a manual, the factors of the difficulty) are off through the data.
- **Close, not the same**: the foot force pushes along this tick's up direction in Skate 2 (8297CEE0) and along the last tick's in Skate 3
  (82D931E8). Not built: one tick. The deck angle that pumping reads comes from the board target the pose gives, Processed +32 in Skate 2
  (82B5F67C) and Skeleton +15984 in Skate 3 (82D37D84); OPEN whether the two are of the same tick, so left as in Skate 3.
- **Clips**: start, end and hand-over of a clip 82AB7340, 82AB78F8, 82ABCC60 / 82BB4B38, 82BB5188, 82BBB910. Skate 3 only adds its posture and
  two blend options.
