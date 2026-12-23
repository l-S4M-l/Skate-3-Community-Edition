# Skate 1 physics on Community Edition

What Skate 1's skating code does differently from Skate 3's (TU3), and how each difference is built behind `PhysicsSet::skate1`. The numbers are in
`PHYSICS_THREE_GAMES_DATA.md`; Skate 2 is in `SKATE2_PHYSICS.md`. This note is about the logic no number can do.

Addresses: **S1** = Skate 1 retail `default.xex` (base 82000000), **S3** = Skate 3 title update 3, **S2** = Skate 2 retail. RECOVERED = both
functions read side by side in the machine code; every row is that unless it says otherwise. INFERRED = one side read, the other concluded. OPEN = not proven, so not built.

## The source and how far to trust it

"Skate 1's source" is the output of a decompiler run over a developer build with names; it is not the game's own source text. Checked against the
retail executable:

- Four whole functions by hand, statement by statement: `CalcSuggestedState` 8269D020, steering tilt 8265A570, `Pumping::Update` 826A00F8,
  `Pumping::Calculate` 826A0390. All equal, and so are the offsets of every field and every tuning value they use.
- What reads oddly in it (`*(double*)&v3`, a table lookup before a select) is the decompiler's picture of plain min, max and sign; vector code often
  has a register wrong.

So it is a good map: names, order, structure. No number and no vector formula was taken from it alone; those come from the retail listing.

## Approach

As with Skate 2: Skate 3's code on Skate 1's numbers, with a branch where the code differs. Where Skate 1 and 2 agree, the branch Skate 2 has is
used ("row N" = row N of `SKATE2_PHYSICS.md`). What is Skate 1's alone is in new files, values passed in:

| File | What |
|---|---|
| `tools/deck_viewer/skate1_air.hpp` | turning in the air, the board on its path, the restart of a fall's path |
| `tools/deck_viewer/skate1_grind.hpp` | finding and picking a rail |
| `tools/deck_viewer/skate1_ground.hpp` | the feet's force on the board |
| `tools/deck_viewer/skate1_pumping.hpp` | pumping |
| `tools/deck_viewer/skate1_wipeout.hpp` | the fall, getting back, how stiff the limbs are |
| `animation/input/include/skate3/anim/input/skate1_turning.hpp`, `tools/deck_viewer/skate1_turning.hpp` | smoothing of the steering for the body, and its numbers |
| `animation/input/include/skate3/anim/input/skate1_gestures.hpp` | its flick files, and what a flick turns into |
| `animation/graph/src/xml_graph.cpp` | reads the XML form of the state graphs, the only one Skate 1 ships, and closes the ways off the board |

## 1. Differences

"S2" says whether Skate 2 is like Skate 1 (yes, with the row) or like Skate 3 (no).

### The solver

| # | Skate 1 | Skate 3 | Effect on the skating | S2 |
|---|---|---|---|---|
| 1 | **25 solver passes** a tick, from its data (`physics/default.RWMaxIterations`). 82626B60 stores it, the solver 82B3A438 counts by it | 50 alone, 25 online, from the program; the data field is never used. 82763E00, 82AE27D0 | Joints, drives and contacts are held half as firmly: trucks, landings and the body give more | no |
| 57 | The deck is a box, two side rails and the triangles of nose and tail. 82661EA8 | Two balls more under it. 82C09290, 82C0A3E0 | The edge of a rail touches the deck itself | row 20 |
| 69 | Every contact point goes to the solver, at most 7 per triangle and part and 80 in all. 826340B0 | A flat patch is thinned to four. 82779EB0 | The deck shares its weight over more points | row 30 |
| 70 | No contact at a closed corner of the ground. 82B1EA40 | A tilted one at some. 82AD2E00 | Small | row 31 |
| 71 | The ground's kind comes from the wheels that touch, one vote each. 82661330 | A wheel close to the ground has a vote too. 82C08818 | Very small | row 29 |

### Which state comes next

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 2 | A fall may last **400** ticks (6.7 s) before the skater is put back. 8269D020 | 300. 82D8ADE8 | Very high drops | row 24 |
| 3 | A landing out of the predicted air always starts as **riding** | As the clip's own state in the danger zone | Landing a flip late: a tick of real physics first | row 22 |
| 4 | Nothing about getting off the board, skitching, plants or a second air state; no exit of the unnamed grind after 30 ticks | All of them | See section 3 | no |

### On the ground

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 5 | **Feet on the board**: they push straight along the skater's up of this tick. What the body adds is how fast it rises off the board in the clip, and only for a foot whose wheels are off the ground. 8265B390, 8265B578, 8265B630 | Along the last tick's up with the part along the board's travel taken out; what the body adds is the pump's absorption, for both feet. 82D931E8 | A foot puts a lifted pair of wheels back down; pumping does not press the board | no (Skate 3's, but this tick's up) |
| 6 | **Pumping**: a function of its own on the crouch against the angle of ground and deck, with one limit up and down, only below `PumpMaxVelocityForPumping`; it runs after the skater's up is known. 826A00F8, 826A0390 | 82D8F228, 82D8F470: against time and speed, a part for unintended pumps, scaled by the difficulty; runs before | How much speed a transition gives | no |
| 7 | Manual with the wheels off the ground: the correction is scaled by `TorqueBleedOffWithNoContact` alone. 8265D568 | Halved again when only one pair is off. 82C047F0 | A bouncing manual is held harder | no |
| 8 | Wall ride as Skate 2's, and without the test whether the skater stands upright to the wall. 8265C0D0 | 82D93DF0 | Walls hold from more directions | row 5 but for that test |
| 9 | After a powerslide the board is straightened at full strength. 8265ABB8 | At 0.16 | It snaps back into line | row 3 |
| 10 | The feet let go on a wall by the wall time with this tick in it | The tick before | One tick | row 6 |
| 62 | The speed to keep when riding starts is the plain speed along the board. 8268B970, 8265D410 | The smaller of that and the same without the fall. 82D37680 | Small | row 4 |
| 63 | Being held in place after a teleport may start in any of the first 90 ticks. 8268D090 | Only in the first 30. 82D39A18 | Tiny | no |
| 67 | Nothing turns the board on its own. 8268C344 to 8268C404; the number is nowhere in the executable | A small constant turning force (-0.605 about the board's up) on every tick of riding. 82D389DC | Rolling straight stays straighter, very small | no |
| 68 | The board does not bend and tilt by itself at take-off and landing. 8268B970; its data has no such class | A short wobble, seen on the board and in the trucks. 82D3778C, 82BF2F18 | Looks only | no |

### Leaving the ground and the air

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 11 | **Turning in the air**: the clip's `BodySpin` through a curve against time, and a tenth of the way there each tick. 82688BE8, 8268A7F8, 8269F748 | A controller that answers the flick of the stick, with curves, fading and limits of its own. 82D8BF58, 82D8DBD8 | Spins start and stop softly and follow the clip; no flick spins | no |
| 12 | **Flips of the body** go on as long as the grab is held; no stop at one full turn. 8269F800, 8268A720 | Easy paces them to end at one turn. 82D8EC70, 82D355A4 | Front and back flips can be under- and over-rotated | in effect, through the data |
| 13 | The skater's up goes to the landing normal on the straight line between the two. 8269DF58 | By a part of the angle. 82D8DBD8 | Turning towards a steep landing starts slower | row 13 |
| 14 | A fall is always led by the board. 826887xx, 826889D0 | After a grind and some other states by the body's own arc, also when no path finds ground. 82D34388, 82D346C0 | Coming off a grind the board leads the body | row 12 has the second half |
| 15 | When a planned jump turns into a fall, the next path is one line from the body's speed, 0.163 m/s less upwards and 4 % shorter. 82688868 | The usual fan | The new landing is guessed a little short | no |
| 16 | In the planned air the **board** follows the path and the skater is hung on it. 8268ABC8, 82695960 | The skater follows it and the board is hung under him. 82D36460, 82BDE600 | Small: the board keeps its line when the clip moves the body | no |
| 17 | The heading help gives up beyond a fixed angle (`MaxHeadingAdjustAngle`). 8268A7F8 | Beyond one that depends on how upright he is. 82D360B0 | Data | row by data |
| 18 | A pop out of a manual is as high as any other. 8265B928 | Lower on Easy. 82D93618 | Data | yes |
| 19 | Feet and legs keep touching things in a jump towards a rail. 8268A488 | They are switched off until close to it. 82D35C58 | Legs can catch on a rail | no |
| 20 | In a free fall the drawn body is not shifted by how far the board is from where the clip wants it. 826889D0 never sets the mark that 82678DB8 needs | It is, every tick. 82D34A54 | The picture only | no |

### Finding a grind

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 21 | The **first** edge the deck, trucks or tips hit counts. 82641400, 82641650, 826419F8 | The nearest. 82C1FB98, 82C1FDC0, 82C20130 | On double rails and stairs it can take the other edge | no |
| 22 | The deck must be within 5.8 cm (slides) and 5 cm (nose, tail) of the edge. 8269AF70, 8269B978 | 6 cm both | Slides need a cleaner landing | no |
| 23 | What an edge is, is felt 7 cm up and down, with no line across above it. 82641DD0 | 4 cm, and a line that forbids | As Skate 2 | row 8 |
| 24 | An edge open to both sides close by is a thin rail and can be ground. 826422D8 | Impossible, refused. 82C20ED8 | Thin walls and pipes can be ground | no |
| 25 | Help towards a rail: 2 m every way, no refusal of low or steep rails, one try at the one best edge, parallel edges up to 0.6 m apart count as one, ends reach out by a tenth of the length, the lock distance is that to the middle plus that to the tip. 82640E90, 82696910, 82696B28, 82696E80 | 0.5 m down and 4 m up, refusals, next best edge, 0.1 m, 0.1 m, one distance. 82C1F310, 82D6A168, 82D6A398, 82D6A840 | Which rail a jump is drawn to | rows 9 and 10 have part |
| 26 | At most 20 edges near the board. 82640680 | 40 | Only in very busy spots | OPEN |
| 27 | Grabbing something in the world does not forbid a grind. 8269CC78 | It does. 82D8AC50 | Skate 1 cannot grab the world on the board: none | no |

### In a grind

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 28 | **Board slide**: the right stick moves the board across the rail, and nothing else does. 82690AF8, 8268F250 | On a rail the board is also held: pulled back beyond 16 cm and its sideways speed eaten. 82D419A0 | Balance is the player's, one can slide off | no |
| 29 | **Nose and tail slides** end with a push below 0.75 m/s like other slides; no tipping, no early end. 82691040, 82690578 | Tip over the edge, push below 1.5 m/s, end when stalled. 82D420A0, 82D40DA0 | Ends flat instead of tipping in | row 7 |
| 30 | A **50-50 or 5-0 on a ledge** ends with the full push and lift, as on a rail. 82690DA0, 826915F0 | A tenth of the push and no lift. 82D41DF0, 82D428C0 | One hops clear of the ledge | no |
| 31 | Nose and tail slides are balanced with the **right** stick. 82691090 | The left. 82D42390 | The other thumb | no |
| 32 | Moving on the rail is the right stick alone. 82690AF8 | Both sticks added. `intentions.cpp` | The left stick only balances | row 35 |
| 33 | 5-0: the right stick's turn is mirrored by the truck and the stance. 8269C1E0 | Not | From half the positions the board turns the other way | row 34 |
| 34 | 5-0: grabbing does not hold the nose up. 8269C1E0 | `PhysGrindGrabMinHeight`. 82D89F58 | Small | no |
| 35 | The board is turned to a rail before it lands by yaw and roll only, the yaw about the skater's up. 826A2BE8, 82675E20 | Also pitched, the yaw about the rail's normal. 82D72810, 82BDCFB0 | Slides land less lined up | row 14 |

### Landing

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 36 | **Sideways landings** are only looked at above 9 m/s (`MinSpeedBeforeCaringAboutLandingWipeout`); from there the limit falls from a right angle. 826A1500 | A curve over the whole speed, times 1.5 on Easy. 82D90EE4 | Below 9 m/s neither falls. Above it Skate 1 is 2 to 4 degrees stricter than Skate 3 on Normal and far stricter than on Easy | row 1 |
| 37 | Too hard a hit on the ground and coming down upside down always end in a fall. 826A0B24, 8268AF00 | Not on Easy. 82D36650, 82D90544 | Data | yes, by data |
| 38 | In the danger zone (a flip not caught yet) the ground may push the body as far as ever. 826A0A38 | Only 0.3 of it, for displacement and body contact. 82D8FAE4 | Late catches survive more | no |
| 39 | Only the clip says when the danger zone is. 826756D8 | Also a pose that lies on its side. 82BD8CB0 | As Skate 2 | row 21 |
| 40 | The board hitting something hard in a grind is no reason to fall. 826A1340 is only asked on the ground and in the air | It is. 82D90964 | Rails with something in the way | no |
| 41 | Landing in a grind is measured against the ground's average direction at the board. 826A16F4 | Against the rail's. 82D90F30 | As Skate 2 | row 10 |
| 42 | A landing up to 0.2 rad off counts as straight. 82646D84 | Several narrower kinds. 82DE65A0 | As Skate 2; which clip plays does not change in Skate 1's graph | row 19 |

### Falling

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 43 | **Nothing steers a fall.** 8268E220 fades two drives and that is all | Air control, bail poses, rolling, drift, a push off the ground. 82D3B9C8 | A bail is a bail | row 26: Skate 2 still turns in the air |
| 44 | **No run-out**: every fall is a limp body. 826A17C8 | Some start as a run. 82DB9188 | No saving a bail on foot | no |
| 45 | **Getting back**: the button works in the tick the body lies still (hips and neck both slow, `WipeoutOverSpeed`, after `WipeoutOverMinTime`) or after 1.6 s, at once; without the button after `TeleportMaxTime`. 8268E368, 8268E4D8 | Two ticks later, by a settling timer, and by itself 2.5 s after that. 82D3E980, 82D3EAE0 | The player decides when to go on, 6 s at most | row 27 is close, the rest rule is Skate 1's |
| 46 | The limbs follow the bail clip with a strength that falls with the cube of the time left, from one number to another per limb. 82684468 | Four numbers per limb, mixed by contact and steering. 82BEB0C8 | The body goes limp sooner | no |
| 47 | **How a limp joint gives way** (bails, and riding into things): in each tick it closes `strength` of the gap and stops the rest of the joint's own movement. Drive builder 82B39BA4, 82685AD8 | A spring of 25000 or 100000 with a damping of 200, spread over many ticks. 82AE1E64, 82BECCE0 | The body bends less loosely when it touches things | no |
| 48 | A landing that is too fast stops only the body, the board rolls on. 8268E0C4 | Both. 82D3B79C | The board runs away from a slam | row 26 |
| 72 | Any of 23 reasons is a fall; nobody steps off instead. 826A17C8, all on in the table 8217B24C | A board that is knocked hard, a slide that stalls: he runs it out on his feet. 82DB9188 | Stalling on a rail or hitting a kerb hard costs a bail | row 28 has part |

### Riding: what the body and the graph make of the stick

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 49 | **The stick is not reshaped** for the carve: the smoothed lean is the angle. 828094B0, 82809518 | Two maps for quick and slow turns, mixed. 82BB4248 | Carves look and feel different at half stick | no |
| 50 | **The lean** is a quick and a slow filter mixed by how fast the stick moves; the same for its direction. 826501E0 | One filter each. 82DEFF38 | Flicks answer at once, slow turns glide | no |
| 51 | How fast "fast" is: the steps come from a curve of the lean's change, at any speed, without a gate. 826505C4 | A fixed step, less with speed. 82DF0250 | Quick turns stay quick at speed | no |
| 52 | Holding a turn is measured in the air and in tricks too. 826506A8 | Not then. 82DF0328 | Small | no |
| 53 | After a switch between forwards and fakie the lean creeps to the new side for 40 ticks. 82809568 | It does not | The body rolls over instead of snapping | no |
| 54 | Forwards or fakie is only decided on the ground and in two kinds of grinds; rolling slower than 0.5 m/s it takes 0.2 s, after a teleport 1 s. 82804FC8 | Also in one more state. 82BB2330 | Small | yes (82AB45A0) |
| 55 | **Pushing** answers to a new press, once; no push by itself, none kept for later, and nothing holds the push or the brake back. 82419F18 | A press counts for 0.3 s, an option pushes for the player, two buttons at once cancel, some states block both. 825999F0 | Holding the button does not repeat an early press | no; only the push by itself is Skate 3's alone |
| 56 | The crouch for a pump of its own has one height at all speeds, and very small crouches count. 82813838, 82813A7C | Height by speed, nothing below 0.005. 82BB7DA0 | Small | no |
| 77 | Which side the skater stands turns the lean round after the filters. 828093A0 | Before them. 82DEFF68 | When it changes the lean jumps in the filters of Skate 3 and is handed over by row 53 here | no |
| 78 | Holding Y or the right bumper counts as no input. 8241A970 | As input. 8259A6C0 | The board slows a touch earlier. Tiny | row 40, for Y |

### Powerslides

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 58 | **The sliding force** is the wheels' whole sideways friction. 8265A780 | Without its part along the slide, plus a turning force by angle and speed. 82D925E0 | A slide brakes harder and does not steer by itself | row 2 |
| 59 | The stick is the angle: full stick is half a turn. 8268D7C8 | Reshaped with speed and time. 82D3AB40 | Data (the older curve is 0) | yes, by data |
| 60 | **The deck is kept from tipping over in a slide too**, with the riding's own torque. 8268D7AC, added at 8268DB3C | Only while riding. 82D3A900 never calls 82D94190 | A slide over a bump stays on its wheels more often | no |
| 61 | A slide may start in a revert. 82818798 | Not. 82BA6FE0 | Probably none: the graph has no way there | yes (82AA8C20) |

### Tricks

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 64 | The pop is as high as the crouch and the flick make it. 827FC498 | Never lower than a part of the flick's speed. 82BAEE90 | Data (`JumpHeightOverrideEnabled`). A flick without a crouch barely leaves the ground | yes, by data |
| 65 | A flip counts as "doing a trick" in its first part only. Its graph | For the whole flip. Its graph | Spins and the fakie test go by it | OPEN |
| 66 | How low the body sits in a landing is set once, a little lower for a hard one. 827FE6F8 (no update), 827FF378 | The height of the touch-down is held every tick, over that. 82BB0338 | A hard landing is a bit deeper | OPEN |
| 73 | **Out of a nose or tail slide an ordinary 360 flick turns the board half as far**: 24 of the 270 rows of the flick table 8302AB58. The flicks drawn for the slide itself are whole | A whole 360. 82B98F70 | A 360 flip out needs the slide's own flick | no |
| 74 | **In the two slide stances the flick is drawn the other way round**: Skate 1's `skater90.pat` holds the shapes of Skate 3's `skaterN90.pat` (52 of 62 within 0.3) and the other way about, while both graphs pick the stance alike. Shuvits are tighter (0.2, 0.25); five of the N90 flicks carry names nothing asks for, so they do nothing | The other way round, 78 shapes, shuvits 0.35 | Out of a nose or tail slide the thumb goes the other way. Its files are read, so it is as it was | no |
| 75 | Late flips have 12 shapes. `skater_air.pat` | 21, nine of them looser copies | Late flips want a cleaner flick | no |
| 76 | B or RB held changes nothing about a flick, and every recognised flick counts, a front or back flip too before the grab that starts it. 827D9900, 8241AF2C | Dark catch, filters. 82BA1C30, 8259B214..8259B758 | A flick is a flick | rows 36, 37 |
| 79 | A **late flip** wants its own flick, the six shapes of `skater_air.pat`. Its action graph, `LateFlips` | An ordinary kickflip, heelflip, ollie or nollie flick in the air does it too. Its graph | A normal second flick in the air does nothing | yes, its graph |

### Different in the code, the same through the numbers

Read as differences, but the value in Skate 1's data turns them off, so there is nothing to build: the board pulled back under the skater in a free fall
(82689050, `UseComCorrectionOnPhysAirState` is false), nose and tail that do not collide right after a pop (8265CCD0, `FramesToDisableEndCollision` is 0),
the pop's slope response behind a switch (8265B928, `VerticalEnable` is true), soft springs for the trucks (82665240, `UseHardDrives` is true), the wall
test before landing (824166A0, `WallRideMaxWallY` is Skate 3's 0.5), a truck damping that follows the speed
(82665240: the way to it is never taken, 82666688 sets the other one every tick).

## 2. Proven the same

Skate 1 / Skate 3 addresses. Same steps in the same order; what still differs is the numbers, which the player's own copy brings. Both sides read in
the machine code unless marked "CE": there Skate 3's side is Community Edition's port of it.

- **One tick**: input, state choice, state, board, solver, results: the same order, apart from pumping (row 6).
- **Riding**: steering 8265A570 / 82D92440, side friction 8265A930 / 82D92970, turning 8265ADD0 / 82D92CF8, anti-flip 8265C5B0 / 82D94190 and its
  nudge 8268C988 / 82D39338, trucks and their springs 8265DAD8, 82665240 / 82C040F0, 82C0C1F8 (the data picks the hard spring, 11, 10 and 0),
  hang-ups 8268CB80 / 82D39510 apart from thin rails, halfpipe catches 8268CE80 / 82D39868, predicted board 8268C150 / 82D38630, leaving 8268BD20 /
  82D37B20.
- **Up and heading on the ground**: 8269E810 / 82D8C8F0, ground normal 8269E6A0 / 82D8E0F8, filters 826A4590 / 82D7A018, transform 8269F2B0 /
  82D8D688, lean 8269F5D8 / 82D8D930, tilt 8269E278 / 82D8C4F8, in grinds 8269E558 / 82D8E3E0.
- **Pushing**: first push, strength, cycle, second push and breaking out of one 827F7140, 827F73C8, 827F7270, 827F8180, 827F78C0, 82815928 /
  82BAD5B8, 82BAD6E8, 82BADCD0, 82BADA90, 82BA6258; what the left stick and triggers become 82419F18 / 825999F0 (CE); turning by the slide
  828093A0 / 82BB3830 apart from row 51; kickturns 827F9558 / 82BAE430.
- **Pop**: limit on sideways speed, height, the ground's curve, stick 8265B928 / 82D93618, clamp 8265B810 / 82D93518; pops out of grinds 826A3F90 /
  82D739D8.
- **Air**: entering, landing target and time 82689838, 82689CA8 / 82D352D0, 82D35508, speed after a pop 82688DA8 / 82D34BC0, speed at touch-down
  8268A1D0 / 82D35998, body flips 8269F800, 8269FA78 / 82D8EC70, 82D8EAB0 (without Skate 3's perfect flips), spin clips 827EF908 / 82BAB640 (CE),
  legs 827FD7E8 / 82BAF538 (CE), getting ready to land 82416838 / 82595670.
- **Finding a grind**: entry angle and slope 8269AC70, 8269AAD0, 826983F0 / 82D886B8, 82D88518, 82D861D8; board slide, 50-50, tip slide and 5-0 tests
  8269AFC0, 8269B440, 8269B720, 8269BB88 / 82D889A8, 82D89150, 82D89428, 82D89898 apart from the depth; engagement 82699158, 82699228 / 82D86DE8,
  82D86F00; coping 8269CE08 / 82D8ACF0; up direction on landing 82642D00 / 82C21930; ledge, stair and curb; the guard against flickering between grinds
  8269CBE0 / 82D8A828.
- **In a grind**: friction and its strengths 8268F2D0 / 82D3FD88, alignment 8268EF68 / 82D3FA18, pin, coping, lean and truck forces 8268F5B0, 8268F4E8,
  8268F650, 8268F710 / 82D40080, 82D3FFC0, 82D40130, 82D401F8, board angle and noise 8268F790, 8268FB60 / 82D40290, 82D40580, balance 826985B8, 82698AC8,
  82698FD0 / 82D86318, 82D86808, 82D86C88, the rest of the stick rules 8269C1E0 / 82D89F58, wheel drag 8268EBC8 / 82D3F710.
- **Powerslide and revert**: states 8268D3B8, 82692500, 826926D8, 82692898 / 82D3A700, 82D43518, 82D436E8, 82D43800; the clips' side 828059C8, 828060A8 /
  82BB28E8 (CE).
- **Bails**: ground 826A0A38 / 82D8F9E0, clip on the ground 826A09B0 / 82D8F918, air 826A0CF0 / 82D90358, balance 826A1078 / 82D907B0, board flipped over
  826A1240 / 82D909B0, sensitive 826A0FC8 / 82D906C8, vehicle 826A14C8 / 82D90C98, leaning 826A1720 / 82D90FE8, body regions 82671B48 / 82BD88A0, how
  good a landing was 82646968 / 82DE61D0; apart from rows 36 to 42.
- **Falling**: starting one 8268DF60 / 82D3B5E8, apart from rows 43 to 48.
- **Flicks**: the recogniser 824BFE10, 824C00A0, 824C02F8 / 82697168, 826974A8, 826972B8, a flick's strength 824BFF58, its input and dead zones 824BEE10,
  824BF0F0, 82BC3AC0, `skater.pat` and `skaterls.pat`, the other 246 rows of the table, holding a flick 827D9B68, 827D9C18 / 82BA20B0, 82BA2170.
- **Clips**: tweaks of grabs, turning the board and height in tricks, landing data, late trick window, random sketchy landing 827F0CB0, 827FCEF0,
  827FE328, 82814BE0, 827FE9F8 / 82BAF100, 82BAFFF0, 82BB8DC8, 82BB0398.
- **Solver**: one body's step 82B37E60 / 82AE6590 and the hard drives 82B39818 / 82AE1AE8. Skate 1 counts in ticks, Skate 3 in seconds; the result
  is the same.

## 3. What Skate 1 does not have, and what the same input does there

Proof: none of these words is in the program or in its trick flow (`data/state/*.xml`): footplant, handplant, no-comply, boneless, fastplant, hippy jump,
skitch, darkslide, one-foot, superman, grab world, drop-in, underflip, finger flip, run-out. The physics states are 100 to 104 on the ground, 200
and 201 in the air, 300 for a fall, 400 to 404 for grinds and three idle ones. The button list 82419F18 never reads **Y** or the **right bumper**: on the board they do nothing at all.

| Not there | The same input in Skate 1 |
|---|---|
| Getting off the board (Y), walking, throwing it, dropping in, running a bail out | Nothing. `MotionGraph_OffBoard.xml` is a leftover of two states; the program does not even contain its name |
| Footplant (triggers near an edge), handplant (a grab on a lip) | The triggers crouch on the ground and grab in the air; he drops back into the ramp |
| No-comply, boneless, fastplant | A push, an ollie, a grab: whatever the buttons are on their own |
| Hippy jump | Nothing (Y) |
| Darkslide, dark catch, underflip | The flick alone counts; upside down on a rail is no grind |
| Finger flips, one-foot, superman, push tricks | The grab with its tweak; **B in a grab is the christ air** (front and back side), B with both grabs is the coffin, on the ground too |
| Skitching, grabbing the world, pushing objects | Nothing (right bumper) |
| Pushing by itself, a push kept for later | Nothing (row 55) |
| Perfect flips, easy spins, the pop from a flick without a crouch | Off: numbers of the three play modes, and Skate 1 has only its own |

Skate 1 does have, and Skate 3 lost or changed: own kickflips for two of its pros, tail and nose tricks two to four times over by holding the flick, christ airs
from both sides. Four of its 270 clip names are not in Skate 3's bank; three have a near twin there (`prepare_skate1`).

## 4. Open, and what will only be close

**Only close**
- **Clips**: Skate 1's graph plays Skate 3's clips of the same names. 266 of its 270 names exist there; of 1325 shared animations 155 have another length. The
  poses are Skate 3's, so the exact path of hands and feet, and how long such a clip lasts, are too.
- **The state of a fall in the graph** stays Skate 3's; what the body does in it is Skate 1's (rows 43 to 47).

**Open** (none of them is known to change the skating)
- The scale 8268BA5C puts on the deck's spin when he touches the ground: the part's inertia, or only the older engine's units.
- 8268C2B4 measures the board's distance from its clip before the tick, Skate 3 after it: probably only the picture.
- Whether anything leaves the deck's drag changed before he lands (Skate 3 sets it on touch-down, 82D37560).
- Collision group 4 of the board in a grind, which Skate 1 does not set.
- The S2 column where it says OPEN.

## 5. Hooks: where it goes in

Written against branch `s12-skate2` (ec3ac770). `!= skate3` means: the branch Skate 2 has is right for Skate 1 too, so the test there only has to
change from `== PhysicsSet::skate2`. `own` = the player's own Skate 1 records, `GraphSkater::own_collections()`.

| Rows | File and function | What |
|---|---|---|
| 1 | `tools/deck_viewer/main.cpp`, where the set's board profile is read | `profile.iterations = own.integer("physics","default","RWMaxIterations")` for Skate 1; `DeckLab::solver_passes()` then has to return it online too |
| 57, 69, 70 | the same place | `skate2_deck(profile)` with `!= skate3` |
| 71 | `main.cpp` `skate2_vote` | `!= skate3` |
| 2, 3 | `main.cpp` `selector.skate2`, `physical_leader.hpp` `selector_.skate2` | `!= skate3` |
| 39 | `main.cpp`, the danger zone from the pose | `== skate3` |
| 5 | `ground_riding.hpp` `ground_forces` in `update_after_steering`; `slide_revert.hpp` `slide_board` | `skate1::foot_forces`. Needs this tick's up direction, which wheels touch, and the change of the clip's centre of mass over the deck since the last tick (`graph_skater.cpp`, `last_com_to_deck`) |
| 6 | `graph_skater.cpp` `reset_pumping`, `update_pumping`, the NPC and revert paths | `skate1::Pumping`, after the skater's up is known and before the board's forces; the velocity along the board goes in |
| 7 | `ground_riding.hpp` `manual::calculate` | `wheel_scale` is 1 |
| 8 | `wallride.hpp` `Skate2WallRide::load` | `!= skate3`, with the least up-dot below -1 for Skate 1 |
| 9, 10, 62 | `ground_riding.hpp`, the block of settings for the set | `!= skate3` |
| 63 | `ground_riding.hpp` `consider_pinning` | always eligible |
| 67 | `main.cpp` `GroundServices::update_body_accumulator` | nothing for Skate 1 |
| 68 | `main.cpp`, the triggers of `deck_wobble` | none for Skate 1 |
| 11 | `graph_skater.cpp`, both air reckonings; `physical_leader.hpp`, `known_air.hpp` | `target_spin = skate1::follow_spin(...)`, `direct_spin = true`; the spin is 0 after every air state, not only after leaving the air |
| 12, 18, 37, 59, 64 | none | the provider's numbers do it |
| 13 | `air_reckoning.hpp` | `!= skate3` |
| 14 | `air_trajectory.cpp` `use_centre_of_mass_velocity_` | never set |
| 15 | `physical_leader.hpp`, a known air that turns into a fall | one launch with `skate1::relaunch_velocity` |
| 16 | `main.cpp`, the known air's block with `roots.update_known_air` | instead of that block: the board's velocity = (`skate1::followed_board(...)` - deck) / dt, then the free air's `hook_from_animation(out, true)` |
| 20 | `main.cpp`, where `correction_pending` is set | not in the free air |
| 4, 17, 26, 27, 61 | none | nothing to do: the provider's number, or no way to get there |
| 19 | `known_air.hpp`, the feet's collisions before a grind | stay on |
| 21 to 25 | `grind_core.cpp` investigator, `grind_game.cpp` `TrajectoryGrindSettings::evaluate` | the functions of `skate1_grind.hpp`; `box_*` and `skate2_lines` as Skate 2 |
| 28, 30, 31 | `grind_state.cpp` Op::Translate, `involuntary_advance`, Op::TipStability | `geometry_kind` 2 for the slide control; no weaker push for the two truck grinds on ledges; the right stick |
| 29, 35, 41, 42 | `grind_state.cpp` `tipslide_tips_over`, `grind_air_adjust.hpp`, `grind_core` landing normal, `graph_skater.cpp` `skate2_straight` | `!= skate3` |
| 32, 33 | `animation/input/src/intentions.cpp` `produce_grind`; `grind_core.cpp` `Control::update` kind 3 | right stick alone; mirrored. Both `!= skate3` |
| 34 | `grind_core` settings | `grab_min_height` 0 |
| 36, 38, 40 | `wipeout.hpp` | the bad landing's curve; no 0.3 in the danger zone; no board hit in grinds |
| 43 to 46, 48 | `wipeout_owner.hpp`, beside `advance_skate2` | `skate1::fall_strengths`, `lies_still`, `FallRecovery`; no control, no drag, no run-out; enter as Skate 2 |
| 72 | `wipeout.hpp` `requests_runout` | false for Skate 1 |
| 47 | `src/skater_drives.cpp` `enable_skater_bone_drive`, modes 3 and 4 | `skate1::soft_channel` |
| 49 to 53 | `graph_skater.cpp`, the call of `turn_conditioner::update`; `animation/host/src/motion/riding.cpp` `execute_set_turning` | `condition_turn` with `load_turn_settings(own)`; `TurnHandOver` in place of the two maps |
| 77 | the same call | `skate1::condition_turn` takes the stick and the lean without the side (`animation_156`); `TurnHandOver` puts it on |
| 78 | `intentions.cpp` `no_input` | without bits 28 and 22 |
| 54 to 56 | `animation/host/src/core/riding_fakie.cpp`, `animation/input/src/intentions.cpp` `produce_riding`, `core/crouching.cpp` | the tests of the rows |
| 58, 59 | `slide_revert.hpp` `whole_side_friction` | `!= skate3` |
| 60 | `slide_revert.hpp` `slide_board` | `ground_riding::anti_flip` as a third turn of the deck, after the manual's |
| 66 | `animation/host/src/motion/landing.cpp`, `SetLandingData` | no update for Skate 1 |
| 73 | `animation/input/src/gesture_mapping.cpp` `select_trick` | the tricks of the row `skate1::trick_row(group, selected->gesture)` |
| 74, 75 | `graph_skater.cpp`, where `GestureInput::load` is called | `skate1::load_gestures` on `data/state/*.pat` in Skate 1's `miscload.big` |
| 76 | `gesture.cpp` `gesture_permitted`, `intentions.cpp` `produce_trick` | always permitted; no `DarkCatch`, no `Underflip` |
| 65, 79 and the graphs | `set_graphs.hpp` `load_set_graphs` | `graph_from_xml` on `data/state/*.xml` in Skate 1's `miscload.big`, `prepare_skate1`, `with_older_on_board` |

