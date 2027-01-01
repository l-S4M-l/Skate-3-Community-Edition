# Skate 1 physics on Community Edition

**Built, tested and run in the game** (branch `s12-skate1`, 5f2fc43e, 2026-12-24): rows 1 to 100 but for those section 5 names as not built. Rows 101 to 106
are built and tested alone, not yet run in the game. What was
measured is in section 7. Skate 1's own camera (rows 107 to 126) is section 9: built, proven beside its machine code and run in the game (2026-12-25).

What Skate 1's skating code does differently from Skate 3's (TU3), and how each difference is built behind `PhysicsSet::skate1`. The numbers are in
`PHYSICS_THREE_GAMES_DATA.md`; Skate 2 is in `SKATE2_PHYSICS.md`. This note is about the logic no number can do.

Addresses: **S1** = Skate 1 retail `default.xex` (base 82000000), **S3** = Skate 3 title update 3, **S2** = Skate 2 retail. RECOVERED = both
functions read side by side in the machine code; every row is that unless it says otherwise, and a second reader tried to refute each. INFERRED = one side read, the other concluded. OPEN = not proven, so not built.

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
| `tools/deck_viewer/skate1_air.hpp` | turning in the air, the restart of a fall's path |
| `tools/deck_viewer/skate1_grind.hpp` | finding and picking a rail |
| `tools/deck_viewer/skate1_ground.hpp` | the feet's force on the board |
| `tools/deck_viewer/skate1_pumping.hpp` | pumping |
| `tools/deck_viewer/skate1_wipeout.hpp`, `include/skate3/skate1_drives.hpp` | the fall and getting back; how a limb gives way |
| `animation/input/include/skate3/anim/input/skate1_turning.hpp`, `tools/deck_viewer/skate1_turning.hpp` | smoothing of the steering for the body, and its numbers |
| `animation/input/include/skate3/anim/input/skate1_gestures.hpp` | its flick files, and what a flick turns into |
| `animation/graph/src/xml_graph.cpp` | reads the XML form of the state graphs, the only one Skate 1 ships, and closes the ways off the board |
| `animation/graph/src/older_graph.cpp` | puts Skate 1's states on the board into Skate 3's graph: they do what Skate 1's files say, plus the stick in a grind and in a spin (`SKATE2_PHYSICS.md` section 1) |

## 1. Differences

"S2" says whether Skate 2 is like Skate 1 (yes, with the row) or like Skate 3 (no).

### The solver

| # | Skate 1 | Skate 3 | Effect on the skating | S2 |
|---|---|---|---|---|
| 1 | **25 solver passes** a tick, from its data (`physics/default.RWMaxIterations`). 82626B60 stores it, the solver 82B3A438 counts by it | 50 alone, 25 online, from the program; the data field is never used. 82763E00, 82AE27D0 | Joints, drives and contacts are held half as firmly: trucks, landings and the body give more | no |
| 57 | The deck is a box, two side rails and the triangles of nose and tail. 82661EA8 | Two balls more under it. 82C09290, 82C0A3E0 | The edge of a rail touches the deck itself | row 20 |
| 69 | Every contact point goes to the solver. 826340B0, 8262C7D8; 82632F80 hands all of them to the solver, in the order they were found | A flat patch is thinned to four. 82779EB0 | The deck shares its weight over more points | row 30 |
| 96 | **The deck's contacts go to the solver part by part**: each part with every triangle. 82633258, 826340B0 | Each triangle with every part. 8277C5D8 | Only where the deck lies on more than one triangle; a wheel is one part, so riding is the same | no |
| 97 | Contacts between two bodies come before those with the ground. 8262C7D8: 8262BAE0, then 82632F80 | After them (INFERRED, `deck_lab.cpp`) | Only in a fall: riding, the board and the skater's parts do not touch. The order of the pairs among themselves is not read | no |
| 98 | **A drive corrects half of what is left in a pass**: its answer to every push is multiplied by 0.5, for trucks, hook and limbs alike. 82B39900, 82B3A350, 82B3A360 | All of it. 82AE1AE8 | With the 25 passes of row 1 trucks and body settle more softly; the board turns by itself less than without it | no (its rewritten source; its machine code not read) |
| 99 | **Friction works across and along the arm** from the body's middle to the contact, from 1 cm of arm on; under a wheel, where the arm is upright, along the world's X and Z. 826340B0 (82634480..82634654), 8262B5C4, 82B3F618, 8263D720 | Across and along the way the contact slides. 8277C5D8's writer (`generate_world_contact_candidate`) | Friction is a box, not a circle: a slide holds a little differently by its direction | no (its rewritten source; its machine code not read) |
| 100 | **A force turns the board a sixth as hard**: the turning is taken from force / the deck's mass (6 kg), not from the force. Every queued force 826593B0 (82659490, 826594B4, 82659584) and every force of a grind or a hang-up 8265C9A8 | From the force itself. 82C03718 (82C0387C), 82C03F98 | Foot forces, pushes, grinds and a bump at a wall tip and turn the board far less for the same force. It is why Skate 1's bump acts 26 cm under the deck (`ForceYOffset` -0.26) and the later games' 5 cm: 0.26 / 6 = 0.043 | no: like Skate 3 (its rewritten source says so in words) |
| 101 | **The ground is looked for further ahead.** A part's search box goes 3 cm further down (82632D08, data 82191158) and a triangle in it counts up to 8 cm further than the part gets this tick, for the wheels, for the skater, and for trucks and deck too unless he rides (100) or has fallen (300). 82633980..826339D4, 82633B90, 82666950 | Box grown by a twentieth, 5 cm for all. 82777E70, 82DC45D8 | A wheel that hovers a finger's breadth over the ground and is pressed down by its truck stops at the ground in the same tick instead of the next one. Only a contact that pushed counts as touching, in both games (82B38D08, 82629C30) | no |
| 104 | **Online, skaters pass through each other**: no board or body touches another one, nor a fallen skater his own board; his own arms, legs and head still hit each other. Group table 82627E50, network part 82628D48; own parts 82681750, 82681C60, without a network test. Alone: the same pairs as in Skate 3 | A riding skater hits nobody who rides or lies, but fallen skaters and boards hit each other, and a skater his own board; his own parts do not touch. 827679B4, 82BE848C, 82BE88F4 | Only in a fall in an online game | no |
| 105 | **At most 80 contacts with the ground for the board and 80 for the body, alone in a game too**; what comes after them is lost for that tick. 82634420, 82634700, one body per job 82633868 | No limit alone; online 80 for both together. 827641A0, 827642D8 | Only on a mesh of small triangles, mostly when he lies on it: the last parts sink a little deeper before they are held | no |
| 106 | **Two parts of his body that touch push each other once a tick.** The list of pairs is a walk over what overlaps, and every part is marked when it is done: each pair once, the lower part first. 82B46BF8 (82B46D3C..82B46D58, 82B46D70..82B46DF4), handled in 8262BAE0 | Twice, a against b and b against a: only a part against itself is left out. 8277A508 (8277A5E0) | Only in a fall: limbs that meet are held once, not twice, in each solver pass | no |
| 70 | No contact at a closed corner of the ground. 82B1EA40 | A tilted one at some. 82AD2E00 | Small | row 31 |
| 71 | The ground's kind comes from the wheels that touch, one vote each. 82661330 | A wheel close to the ground has a vote too. 82C08818 | Very small | row 29 |
| 80 | **The body has no weight while he is on the board**: every tick takes gravity off all 24 parts. 82675DC4..E08, 826802B0, 82B37E60 | Of each part 1 / (120 * its mass in kg) of it is taken off, so nearly all stays. 82BDCB58, 82BE7788 | The body follows its clip without sagging and does not press on the board through its joints; the board's own share of him is in the forces of rows 5 and 6 | no |

### Which state comes next

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 2 | A free fall may last **400** ticks (6.7 s) before the skater is put back. 8269D020 | 300. 82D8ADE8 | Very high drops | row 24 |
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
| 67 | Nothing turns the board on its own. 8268C344 to 8268C404; the number is nowhere in the executable | A small constant turning force (-0.605 about the board's up) on every tick of riding. 82D389DC | **Not small**: without it the board turns to the right by itself, about 1 degree a second. OPEN whether the real Skate 1 does, section 7 | no |
| 68 | The board does not bend and tilt by itself at a landing. 8268B970; its data has no such class | A short wobble at a landing, seen on the board and in the trucks. 82D3778C, 82BF2F18 | Looks only | no |
| 102 | **The ground's slope under the board is that of the wheels that touch**. 82660A20 (826610BC..8266112C) | Of every wheel up to 7 cm over the ground, once one touches. 82C08240..82C0829C, 82C08634 | On curbs, edges and into a bank he leans to the wheel that stands on it, not to the middle of all four | no ("829829C0 as Skate 3's", its notes) |
| 103 | A wheel on the ground rolls freely, in a fall too (826610C4..82661150); a limb lying on the board counts as the board touching something (no test for his own body in 82660A20); the kind of ground of a part is that of its flattest contact (82660D44..82660DE4) | In a fall such a wheel is braked (2.4 a second); his own body does not count (82C07F30..7F4C); the kind is that of the last contact | Only in a fall; the board rolls away further | no |
| 81 | The pushing or braking foot looks for the ground with its own line. 8267C1B8, called at 8267BB10 | It takes the line under the toe that everything else uses | The foot finds the ground beside the board | row 45 |
| 82 | A foot that ended up under the deck is lifted onto it from any depth. 82670E60 | From less than 0.3 m. 82BF0D70, 82BF0F38 | After a bad catch | row 32 |
| 83 | **A foot or hand is put where the board has it, also when the leg or arm does not get there**, before and after the physics. 8267C328 and 82671128; 82670984, 82670CA4, 82670D9C (the solver's answer is not looked at) | It is asked for at most 0.8 and 1.0 m from hip and shoulder and moved by what is missing; after the physics it stays where it is. 82BF0198, 82BF0FA8, 82BF0A08, 82BF0BA8, 82BF0D38 | Feet stay on the deck when the legs are stretched | no |
| 92 | The bones of a leg or arm take the shortest turn from their old line to the new one; a turn of 0.001 or less moves the bone not at all. 82671838 | They turn about the knee's own axis, 82BF1F20, and are made square again | The knee points a little elsewhere when a foot moves sideways | no |
| 93 | A foot lifted out of the deck takes the leg the whole way with it, also sideways, 82670D94; and a foot with its own place on the ground gets no correction after the physics, 826704F8 | Only along the board's up, 82BF0B98; a pass of its own, 82BEDC10 | Small | no |
| 129 | **The up he leans to is this tick's**: the board works it out right after the engine's step (826580D0: 82658328, called at 82658224) and hands it on in the same tick (826589F0, called at 826308CC: 826590B0, 826590B4) | The same order (82C0234C, 82C032F0). Community Edition's Skate 3 is one tick late there (`SKATE2_PHYSICS.md`, section 4) | Where the ground bends he starts to lean a tick sooner | row 58 |

### Leaving the ground and the air

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 130 | **The board turns to the clip's pose in one tick**, on a flick and in the air: every tick the clip moves the board, its turning is driven with spring 3600 and damping 62.4 (3600 / 60 / 60 = the whole gap, 62.4 / 60 = all of its own turning), by at most `SkateboardHookStrength`, 10. 8265E1D0, called at 8265CF4C and 8269024C; made into a push at 82B39BA4 | Spring 20000, damping 283, the same 10: about half the gap a tick. 82C0D5C0 | Flips follow the clip without a lag, and the wheels are off the ground before they can dig in: a pop out of a revert flies | no, as Skate 3 |
| 11 | **Turning in the air**: the clip's `BodySpin` through a curve against time, and a tenth of the way there each tick. 82688BE8, 8268A7F8, 8269F748 | A controller that answers the flick of the stick, with curves, fading and limits of its own. 82D8BF58, 82D8DBD8 | Spins start and stop softly and follow the clip; no flick spins | no |
| 12 | **Flips of the body** go on as long as the grab is held; no stop at one full turn. 8269F800, 8268A720 | Easy paces them to end at one turn. 82D8EC70, 82D355A4 | Front and back flips can be under- and over-rotated | in effect, through the data |
| 13 | The skater's up goes to the landing normal on the straight line between the two. 8269DF58 | By a part of the angle. 82D8DBD8 | Turning towards a steep landing starts slower | row 13 |
| 14 | A fall is always led by the board. 826887xx, 826889D0 | After a grind and some other states by the body's own arc, also when no path finds ground. 82D34388, 82D346C0 | Coming off a grind the board leads the body | row 12 has the second half |
| 15 | When a planned jump turns into a fall, the next path is one line from the body's speed, 0.163 m/s less upwards and 4 % shorter. 82688868 | The usual fan | The new landing is guessed a little short | no |
| 16 | In the planned air the **board** follows the path and the skater is hung on it. 8268ABC8, 82695960 | The skater follows it and the board is hung under him. 82D36460, 82BDE600 | Small: the board keeps its line when the clip moves the body | no |
| 17 | The heading help gives up beyond a fixed angle (`MaxHeadingAdjustAngle`). 8268A7F8 | Beyond one that depends on how upright he is. 82D360B0 | Data | row by data |
| 18 | A pop out of a manual is as high as any other. 8265B928 | Lower on Easy. 82D93618 | Data | yes |
| 19 | Feet and legs keep touching things in a jump towards a rail. 8268A488 | They are switched off until close to it. 82D35C58 | Legs can catch on a rail | no |
| 84 | What the clips are told about the ground: in free air never that he is on it, in the predicted air from the first touch. 82645F28, 826462A4..C4 | In free air after 3 ticks with a touch, in the predicted air from the 6th. 82DE5BA0 | A board that brushes something in the air does not start a landing clip | row 25 |
| 85 | A path is followed with one allowed error to its end, and the ground it meets is averaged over `GroundSampleRadius`, at most 200 faces. 82694F98, 82694FA4, 82695740, 826212F8 | An error that grows from one value to another; over the path's own radius, 64 faces. 82D68654, 82770E00, 82772028 | Which landing he prepares for; small | no |
| 20 | In a free fall the drawn body is not shifted by how far the board is from where the clip wants it. 826889D0 never sets the mark that 82678DB8 needs | It is, every tick. 82D34A54 | The picture only | no |
| 127 | **The frame that turns the body's distance from the board into the world** (skeleton +13088, read by 82671CA8 at 826720BC before the state runs) **goes on turning in the air**. 826770D0 writes it without a condition from the reckoning's transform of this tick (+17180, +96), and the update of every state that moves him calls that: free air 826889D0 (at 82688B68), planned air 8268A488 (8268A5A4), the fall 8268E220 (through 82676FA8), the ground, slides, reverts and grinds. It follows from row 16: nothing is led by the body's own arc | In the planned air it stays as the take-off left it: 82D35C58 takes 82BDE600, which never writes +11856 (82BE0318 does) | A landing tick pumps with how he stood in the last tick of the air, not at the take-off | Skate 2 keeps the take-off's, as Skate 3 (its row 49) |

### Finding a grind

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 21 | The **first** edge the deck, trucks or tips hit counts. 82641400, 82641650, 826419F8 | The nearest. 82C1FB98, 82C1FDC0, 82C20130 | On double rails and stairs it can take the other edge | no |
| 22 | The deck must be within 5.8 cm (slides) and 5 cm (nose, tail) of the edge. 8269AF70, 8269B978 | 6 cm both | Slides need a cleaner landing | no |
| 23 | What an edge is, is felt 7 cm up and down, with no line across above it. 82641DD0 | 4 cm, and a line that forbids | As Skate 2 | row 8 |
| 24 | An edge open to both sides close by is a thin rail and can be ground. 826422D8 | Impossible, refused. 82C20ED8 | Thin walls and pipes can be ground | no |
| 25 | Help towards a rail: 2 m every way, no refusal of low or steep rails, one try at the one best edge, parallel edges up to 0.6 m apart count as one, ends reach out by a tenth of the length, the lock distance is that to the middle plus that to the tip. 82640E90, 82696910, 82696B28, 82696E80 | 0.5 m down and 4 m up, refusals, next best edge, 0.1 m, 0.1 m, one distance. 82C1F310, 82D6A168, 82D6A398, 82D6A840 | Which rail a jump is drawn to | rows 9 and 10 have part |
| 86 | Near standstill the direction of a grind is the edge's own. 82699AD0 | The one before is kept. 82D87460 | A grind that nearly stops | no |
| 26 | At most 20 edges near the board. 82640680 | 40 | Only in very busy spots | no |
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
| 87 | The unnamed grind (stuck on something) does not push the board off what it hits. 82691CC0 | It does. 82D42F50 at 82D4306C | Very small | no |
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
| 88 | **The body is held by the board's place while it goes limp**: its root is computed as when riding, and the drive to it is the same soft one as the limbs' and fades with the time left. 82676FA8, 826770D0, 826849A0 | By the hips, with a spring. 82BDFA88 | At the start of a bail he stays by the board | no: by the centre of mass |
| 89 | The pose of a fall follows the body's lean and twist by 0.075 a tick each (`blendLean`, `blendTwist` in its graph), without limits; both are measured against the ground direction of the last riding tick, on every tick. 827FAF50, 82677A98 | Limits, gestures and another direction. 82D3EEE8, 82D3C2B0 | Poses only | row 46: straight up |
| 46 | The limbs follow the bail clip with a strength that falls with the cube of the time left, from one number to another per limb. 82684468 | Four numbers per limb, mixed by contact and steering. 82BEB0C8 | The body goes limp sooner | no |
| 47 | **How a limp joint gives way** (bails, and riding into things): in each tick it closes `strength` of the gap and stops the rest of the joint's own movement. Drive builder 82B39BA4, 82685AD8 | A spring of 25000 or 100000 with a damping of 200, spread over many ticks. 82AE1E64, 82BECCE0 | The body bends less loosely when it touches things | no |
| 48 | A landing that is too fast stops only the body, the board rolls on. 8268E0C4 | Both. 82D3B79C | The board runs away from a slam | row 26 |
| 90 | Hitting a light loose object counts in full, and in a fall a part's own speed is taken as on the board. 8266B370 | Half; the mean of part and body. 82BD5384, 82BD52D4 | Slightly more bails on cones and cans | no |
| 128 | **The first tick of a fall still has his riding weights**, and the first tick after it the fall's: a fall and getting up change the weight in each part's own record alone (82D9C0F0, 82DA5338); the solver reads the body's copy, and the engine's step fills that from the record at its end (82B37E60: 82B381F0, 82B381F4) | Both write the copy at once (82BE6D60: 82BE6FA4 to 82BE6FB8; 82BE7280: 82BE7438 to 82BE744C) | One tick: the knock he falls by throws him less | no: the whole fall (row 56 of `SKATE2_PHYSICS.md`) |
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
| 95 | **How fast a push is** comes from how far the clip's root moves in a tick. 82673780 | The same code (82BDA0D0), but the packing of its clips bends the root's way | Skate 1 does not pack the root: its push speeds up by the same amount every frame. The end speed is nearly the same. `ANIMATION_DECODER.md`, "Skate 1's clips" | row 48 |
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
| 61b | **A revert ends only by its own angle or time** (State+32), whatever the clips do. 8262F6F8, read at 8269D390 | Also as soon as the revert's clip is gone. 82DB5328 | A pop out of a revert starts while he still reverts, which uses up its jump: the revert pop glitch | yes (82BBC9A8) |

### Tricks

| # | Skate 1 | Skate 3 | Effect | S2 |
|---|---|---|---|---|
| 64 | The pop is as high as the crouch and the flick make it. 827FC498 | Never lower than a part of the flick's speed. 82BAEE90 | Data (`JumpHeightOverrideEnabled`). A flick without a crouch barely leaves the ground | yes, by data |
| 65 | A kickflip or heelflip counts as "doing a trick" in its first part only (`Kickflip.In`, `Heelflip.In`, `N_Kickflip.In`, `N_Heelflip.In`, `TrickInto` of the two pro kickflips); every other trick for as long as it lasts, as in all three games. Its graph | They count to their end too. Its graph | Spins and the fakie test go by it | yes |
| 66 | How low the body sits in a landing is set once, a little lower for a hard one. 827FE6F8 (no update), 827FF378 | The height of the touch-down is held every tick, over that. 82BB0338 | A hard landing is up to 0.15 deeper | yes |
| 73 | **Out of a nose or tail slide an ordinary 360 flick turns the board half as far**: 24 of the 270 rows of the flick table 8302AB58. The flicks drawn for the slide itself are whole | A whole 360. 82B98F70 | A 360 flip out needs the slide's own flick | no |
| 74 | **In the two slide stances the flick is drawn the other way round**: Skate 1's `skater90.pat` holds the shapes of Skate 3's `skaterN90.pat` (52 of 62 within 0.3) and the other way about, while both graphs pick the stance alike. Shuvits are tighter (0.2, 0.25); five of the N90 flicks carry names nothing asks for, so they do nothing | The other way round, 78 shapes, shuvits 0.35 | Out of a nose or tail slide the thumb goes the other way. Its files are read, so it is as it was | no |
| 75 | Late flips have 12 shapes. `skater_air.pat` | 21, nine of them looser copies | Late flips want a cleaner flick | no |
| 76 | B or RB held changes nothing about a flick, and every recognised flick counts, a front or back flip too before the grab that starts it. 827D9900, 8241AF2C | Dark catch, filters. 82BA1C30, 8259B214..8259B758 | A flick is a flick | rows 36, 37 |
| 79 | A **late flip** wants its own flick, one of the six in `skater_air.pat`. Its action graph, `LateFlips` | An ordinary kickflip, heelflip, ollie or nollie flick in the air does it too. Its graph | A normal second flick in the air turns no board (its graph still notes that a trick was asked for) | yes, its graph |
| 91 | Rolling down stairs starts no trick, except out of a manual. 82646E48, called at 82645D3C | Never blocked | No flips in the middle of a stair set | row 43 |

### Different in the code, the same through the numbers

Read as differences, but the value in Skate 1's data turns them off, so there is nothing to build: the board pulled back under the skater in a free fall
(82689050, `UseComCorrectionOnPhysAirState` is false), nose and tail that do not collide right after a pop (8265CCD0, `FramesToDisableEndCollision` is 0),
the pop's slope response behind a switch (8265B928, `VerticalEnable` is true), soft springs for the trucks (82665240, `UseHardDrives` is true), the wall
test before landing (824166A0, `WallRideMaxWallY` is Skate 3's 0.5), a truck damping that follows the speed
(82665240: the way to it is never taken, 82666688 sets the other one every tick), how many paths a launch tries (8267C798, `NumTrajectories` is
Skate 3's 7), a drop limit for a path (82694F88 has none; the provider sets Skate 3's out of reach), a board hit in a grind (row 40).

Different in the code and left out, because the effect is far below what a run shows: the last test of the contact push compares with the bounce and
not with 0 (82B38CE0 / 82AE15D4), Skate 3 stretches the distance penalty of the middle path only (82D69F20), the hands off the board count surface
12 too in Skate 3 (82BD4EE4), two more hook bodies in Skate 3's fall (82BE18B8).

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
- **Solver**: one body's step 82B37E60 / 82AE6590, joints 82B3B1E8 / 82AE3BC8, and the drives 82B39818 / 82AE1AE8 but for row 98. Skate 1 counts in ticks,
  Skate 3 in seconds; the result is the same. Joints and drives are solved in the order they were made (82B3DAA0, 82B3AF78, 82B39348): six joints, truck front,
  truck rear, hook, as ours. The board never falls asleep: 82660A20 wakes all its parts every tick (82B355E8), like 82C07D6C.
- **Contacts and drag, read again in the machine code**: two materials make one by the larger grip and the smaller bounce 826341AC..82634210, 8262B8A0..8262B924;
  only a contact that pushed is reported 82B38D08, 82629C30; two parts pushing against each other 82660BE0..82660F08, limit 826A0A10..A28 without a factor, as Skate 3's
  82D8F918 for a clip on the ground (its 2 and 0.5 belong to a state Skate 1 lacks); the deck's spin at touch-down 8268BA40..BA84 / 82D37634..7658 (the factor is the tick,
  82B3C7BC..7D8); the deck's drag changes only in a grind (0.06 a tick = Skate 3's 3.6 a second, 8268E8E4 / 82D3F3C8) and in a fall, and both put it back when they end
  (8268E9B8, 8268E204), so nothing of it is left at a landing; nose and tail always collide: 8265CCD0 is asked for only if `FramesToDisableEndCollision` is above 0
  (82688CC4, 8268ADC8), so the grind's start (8268E890) switches on what is on.
- **Every push has the rule of row 100**: the only two places that take a force with an arm are 826593B0 (its records come from 826882A8, 82688C88, 8268C288, 8268C988, 8268D5E8,
  826902B0, 826926D8 through 8265C930) and 8265C9A8 (8268CD5C, 8268E4B4, the grinds 8268EF54..8268F77C, 82690BF0, 82691214, 82691DC4). Wheels and trucks get no push by hand;
  contacts, joints and drives use the true inertia (82B41918).
- **What speed a push goes for**: 827F6CE0, called by 827F6C50, with both feet's tables and the choice between them.
- **The heading in a powerslide**: which way 82416A68 / 82595930, how hard it turns 8265ADD0 (called at 8268C6A8) / 82D92CF8.
- **Landing data and flags, read again in the machine code**: 827FE328 / 82BAFFF0, 827FE6F8 with 827FF378; the flags "waits for the pop" 827F20D0, "lands" 827F2260 and "does a trick"
  827F23F0 are set where the part begins and cleared where it ends (827F2120, 827F22B0, 827F2440); time to land 82818DA8, kind of landing 828191A0, tilt 82816C40.
- **The help in the air before a grind**: 826A19B0 with its frames 826A1F10, points 826A1B60, angles 826A22E8, 826A2BE8, roll 826A2100, contact point 826A25A0, choice 826A27E8,
  826A28D8, offset 826A2A28. Skate 3 has two more reasons to switch it off (a foot plant, 2468 bit 3); nothing in Community Edition sets them for this set.
- **Collision groups**: the board has 4 from its creation on (82661A64), also in a fall and in a grind, so Skate 3's "4" at a grind's start changes nothing. The body has 6 when riding
  (826801A4) and 7 in a fall (8267FE70), where ours has 5 and 6: alone in a game the pairs that collide are the same ones (82627E50, island mode 3). One class makes the player,
  the computer's skaters and the ghost (82413500, called by 82419180, 824192A8, 824A7170). The parts of one body that collide: 82681750, 82681C60 / 82BE82C0, 82BE8728.
- **An online game**: Skate 1's physics asks for it in three places only. Two islands instead of one, and which body goes to which (82622298, 82625D58); the group table (row 104);
  and alone in a game one body's parts are laid out once more after the step (`Step_Solver3` 82626C90), which the next tick does again before it looks for contacts (82633270).
  The passes are 25 anyway (row 1), the contacts 80 anyway (row 105). Contacts that came over the network are added in both games (8262B498 / 827690A8). A job also takes 500
  triangles at most (82633488, 826335C4); no map is known to reach that, so it is not built. No triangle and part give more than the 7 points it allows (82634408).

## 3. What Skate 1 does not have, and what the same input does there

Proof: none of these words is in the program or in its trick flow (`data/state/*.xml`): footplant, handplant, no-comply, boneless, fastplant, hippy jump,
skitch, darkslide, one-foot, superman, grab world, drop-in, underflip, finger flip, run-out. The physics states are 100 to 104 on the ground, 200
and 201 in the air, 300 for a fall, 400 to 404 for grinds and three idle ones. The button list 82419F18 never reads **Y** or the **right bumper**, so they
do nothing for the skater, and the camera reads no button and no stick (section 9). The menus were not looked at.

**Checked in the code as built (2026-12-25): nobody leaves his board on the Skate 1 set.**

- By a button: the joined graphs have no way from a board state (riding, tricks, falls, the way back after one) to a state on foot; `set_graphs_tests`
  `ways_off_the_board` counts 0, and more than 0 for Skate 2. The states on foot are still in the graphs, nothing leads there.
- By a clip: of the 2544 clip uses in those states five carry an off-board attribute (the grabs' `ToOffBoard`), and those want the get-off request nobody makes.
- By a fall: `wipeout::requests_runout` is false on this set (826A17C8), so no run-out starts.
- By arriving: a map location, a mark set on foot in another set, a mission that starts on foot or a plugin asked for an arrival on foot, and he got it. **Closed**: every such request
  passes one place in `main.cpp` (the respawn reply), which now puts him on the board. A mission whose goal is to walk cannot be finished on this set.

| Not there | The same input in Skate 1 |
|---|---|
| Getting off the board (Y), walking, throwing it, dropping in, running a bail out | Nothing. `MotionGraph_OffBoard.xml` is a leftover of two states; the program does not even contain its name |
| Footplant (triggers near an edge), handplant (a grab on a lip) | The triggers crouch on the ground and grab in the air; he drops back into the ramp |
| No-comply, boneless, fastplant | A push, an ollie, a grab: whatever the buttons are on their own |
| Hippy jump | Nothing (Y) |
| Darkslide, dark catch, underflip | The flick alone counts; upside down on a rail is most likely no grind (the board slide wants the deck's top up; the other tests were read for Skate 3 only) |
| Finger flips, one-foot, superman, push tricks | The grab with its tweak; **B in a grab is the christ air** (front and back side), B with both grabs is the coffin, on the ground too |
| Skitching, grabbing the world, pushing objects | Nothing (right bumper) |
| Pushing by itself, a push kept for later | Nothing (row 55) |
| Perfect flips, easy spins, the pop from a flick without a crouch | Off: numbers of the three play modes, and Skate 1 has only its own |

Skate 1 does have, and Skate 3 lost or changed: own kickflips for two of its pros, tail and nose tricks two to four times over by holding the flick, christ airs
from both sides. Four of its 270 clip names are not in Skate 3's bank; three have a near twin there (`prepare_skate1`), the fourth is the fall's (section 4).

## 4. Open, and what will only be close

**Only close**
- **Clips**: Skate 1's graph plays Skate 3's clips of the same names. 266 of its 270 names exist there; of 1325 shared animations 155 have another length. The
  poses are Skate 3's, so the exact path of hands and feet, and how long such a clip lasts, are too.
- **The state of a fall in the graph** stays Skate 3's; what the body does in it is Skate 1's (rows 43 to 47, 88, 89). Skate 1 has one pose for it, 14 clips
  `W_PREPCON_*` that Skate 3's bank lacks; its bracing pose is shown instead, all the way. The row's shares are read from Skate 1's `wipeout.xml`.
  How the limp body settles afterwards is Skate 1's (`SKATE2_PHYSICS.md` section 1).
- **The other skaters** (`physical_leader.hpp`) have Skate 1's ground, air spin and fall, but in the planned air they still hang the board under the body (row 16).

**Open, and it changes the skating**
- **The board turns by itself** (row 67). Skate 1's own solver does the same on the same ticks (section 7). OPEN only: no run of the real game to compare a whole ride with.

**Open** (none of them is known to change the skating)
- 8268C2B4 measures the board's distance from its clip before the tick, Skate 3 after it: probably only the picture.
- How far ahead two bodies look for each other (only in a fall). Two capsules (82B43638, asked for by 8262BD18): the largest of `physics/default.SimulationPadding`, both ways of the tick
  added up, and both turns of the tick (each 1 at most) times half their size, every way as the sum of its three directions and within the body's own limits (82B434D8). Any other two
  shapes, board against limb too, are moved along the tick until they meet (82B40090). Ours is Skate 3's fixed 10 cm: the same for parts that move slower than 6 m/s against each other.
- Skate 3 hands out a damped acceleration of the body (82DE576C..57A4) that Skate 1 does not have; who reads it is not traced.
- Which of begin, update and end each graph action has is the same in all three games but for one, `SetLandingData` (row 66): Skate 1 by its named listing beside the names in Skate 3's
  program, Skate 2 beside Skate 3 by machine.

**The S2 column**, read on 2026-12-29 where it was open. Skate 2 has Skate 3's rule (Skate 2's function / Skate 3's): 26 (82AE8690 / 82C1EAD8, four times 40), 80 (829920A0 / 82BDCA38,
8299B780 / 82BE7788), 83 (829A40E8 / 82BF0198, 829A50A8 / 82BF0FA8, 829A4DB0 / 82BF0D70), 85 (82B8CC00 / 82D682E8, 8264EF70 / 82770E00, 8264F7D0 / 82772028), 87 (82B668C8 / 82D42F50),
90 (8298AF98 / 82BD4A30), 92 (829A6018 / 82BF1F20), 93 (829A4770 / 82BF0680, 829A1AB8 / 82BEDC10), 96 (82655058 / 8277C5D8, 82655438 / 8277CAA0), 97 (82642690 / 827632A8,
826435B8 / 82764FE8), 101 (826514C8 / 82777E70 with 1.05, 82BC5C40 / 82DC4588 with 0.05), 106 (826531B0 / 8277A5E0, twice too). Its own rule: 104 and 105 (rows 50 and 51 of
SKATE2_PHYSICS.md). As Skate 1: 65 (its own graph) and 66 (82AB20D8 without an update, 82AB2388).

**No difference after all**: that the push of somebody who knocks him over comes after the speed limit in Skate 1 (row 94 until 2026-12-29). All three games write the speeds first and then
push, and Skate 3's push goes into the same list of forces for the next step (8268E110, E114..E180 with 82680658; S2 82B624C8..6256C with 8299B780; S3 82D3B7C4, 82D3B7CC with 82BE7788).

## 5. Where it is built

`!= skate3` = the branch Skate 2 has is Skate 1's too (the address in section 1 is Skate 1's proof). Every other place asks for `PhysicsSet::skate1`
or carries a value that is Skate 3's unless a `load` sets it. `own()` = the player's own Skate 1 records.

| Rows | File and function | What |
|---|---|---|
| 1 | `tools/retail_cache/retail_cache.cpp` `write_board_profile` | Skate 1's profile gets the passes of its data; `DeckLab::solver_passes()` is 25 alone and online |
| 96 to 99 | `DeckProfile::skate1_solver`, set in `main.cpp`; the places marked in `DeckLab::tick`; `generate_world_contact_candidate` `friction_by_arm` | Tests: `board_records_tests` `contact_order_checks`, `world_contacts_tests`; the props' own contacts (`dmo_physics.hpp`) keep Skate 3's friction directions |
| 100 | `DeckLab::turn_scale()`, used by `apply_deck_forces` and `add_deck_world_force` | Test: `board_records_tests` `contact_order_checks` |
| 101 | `swept_volume_box`, `DeckLab::ground_reach`; `DeckLab::set_settled` from `main.cpp` and `physical_leader.hpp` before every tick | Test: `board_records_tests` `contact_order_checks`. Between two bodies the reach is still Skate 3's (section 4) |
| 104 | `skate1_collision_groups_allow` (`src/skater_assembly.cpp`), used in `DeckLab::tick`; own parts there too | Test: `skater_solve_tests`: the table, and a fallen skater on his board, alone and online |
| 105 | `DeckLab::tick`, `limited` | Test: `skater_solve_tests`, a skater flat on a floor of small triangles |
| 106 | `DeckLab::tick`, the loop over the body's own pairs | Test: `skater_solve_tests`. The order among the pairs is ours (by number), not that of Skate 1's walk |
| 127 | `GraphSkater::record_com_to_deck` with the root of the tick before, which `update_roots` works out in the air too | Nothing to change; the frame that Skate 2 keeps (`Skate2BodyFrame`) is for its set only |
| 57, 69, 70, 71 | `main.cpp`, `skate2_deck(...)` around the set's profile; `skate2_vote` | `!= skate3` |
| 80 | `SkaterAssembly::take_off_gravity`, called where the skater is placed (`main.cpp`, `physical_leader.hpp`) | |
| 2, 3 | `main.cpp` `selector.skate2`, `physical_leader.hpp` `selector_.skate2` | `!= skate3` |
| 5 | `main.cpp` `own_feet`, `ground_riding.hpp` `GroundForceFrame::own`, `slide_revert.hpp` | `skate1::foot_forces`; the body's part only when riding (8268C628; not 8268D6A0, 826883E4) |
| 6 | `graph_skater.cpp` `Impl::pump` | `skate1::Pumping`; the board's target is placed first, as in Skate 2 |
| 7, 67 | `ground_riding.hpp` `halve_on_one_pair`, `body_torque` | |
| 129 | `graph_skater.cpp` `update_dynamic_normal` | `!= skate3` |
| 130 | `DeckLab::tick`, the marked lines at the hook's drive (`skate1_drives.hpp` `soft_drive`) | test `board_ollie_tests` `BOARD_TO_CLIP` |
| 102, 103 | `skeleton_feedback.hpp` `BoardGround::skate1`, set by `RidingOutputs::load` and `wipeout_owner::Owner` | Test: `wallride_tests` `board_ground_skate1` |
| 8 | `wallride.hpp` | `!= skate3`; no test of how he stands |
| 9, 10, 62 | `ground_riding.hpp` `Settings::load` | `!= skate3` |
| 63 | `ground_riding.hpp` `PinningInput::may_start_before` | 90 |
| 68 | `main.cpp`, where riding begins | no `deck_wobble` |
| 81, 82 | `foot_ik.hpp` `skate2_line`, `SettingsPost::depth` | `!= skate3` |
| 83, 92, 93 | `foot_ik.hpp` `Settings::skate1`: `shortest_mapping`, `solve_drives`, `solve_physical`, `feet` | |
| 11 | `skate1_air.hpp` `use_spin_rule`, `follow_spin` in `graph_skater.cpp` | through `known_air.hpp` `own_spin` |
| 12, 18, 37, 40, 59, 64 | none | the provider's numbers do it |
| 13, 35 | `air_reckoning.hpp`, `grind_air_adjust.hpp` | `!= skate3` |
| 14, 15, 85 | `air_trajectory.cpp` | `PhysicsAirFrame::skate1`, `relaunch_velocity`, `landing_normal_radius` |
| 16, 19, 20 | `main.cpp`, the known air's block; `correction_pending` | the way from body to board: `skate1::com_to_deck`, `GraphSkater::record_com_to_deck` |
| 84, 91, 42 | `graph_skater.cpp` `filtered.skate2`, `tricks_blocked_on_stairs`, `skate2_straight` | `!= skate3` |
| 21 to 25, 86 | `grind_core.cpp`, `grind_game.cpp` | the functions of `skate1_grind.hpp` |
| 28, 30, 31, 87 | `grind_state.cpp` `RuntimeSettings::skate1` | |
| 29, 41 | `grind_state.cpp` `tipslide_tips_over`, `grind_core.cpp` landing normal | `!= skate3` |
| 32, 33 | `intentions.cpp` `produce_grind`, `Control::translation_by_truck` | `!= skate3` |
| 34 | `graph_skater.cpp`, the grab's least height | left at 0 |
| 36, 39 | `wipeout.hpp` `landing_angle_from`; `main.cpp`, the danger zone from the pose | `!= skate3` |
| 38, 72, 44 | `wipeout.hpp` `Settings::skate1`, `RequestInput::skate1` | |
| 43, 45, 46, 48, 88 | `wipeout_owner.hpp` `advance_skate1`, `set_angular_root`; entering as Skate 2 | |
| 47 | `src/skater_drives.cpp` | `soft_channel` when `skate1_tick` is set |
| 89 | `animation/host/src/motion/wipeout.cpp`, `older_hips_up`, `prepare_skate1` | |
| 90 | `skeleton_feedback.hpp` `FeedbackSettings::skate1` | |
| 128 | `wipeout_owner.hpp` `read_skeleton`, `write_skeleton`; `DeckLab::tick`, the marked line after the solver | tests `skate2_board_in_hand`, `weight_after_a_step` |
| 49 to 53, 77 | `graph_skater.cpp` `conditioned_turn`; `animation/host/src/motion/riding.cpp`, `turning.hpp` `own_turn` | |
| 54, 61 | `riding_fakie.hpp`, `graph_skater.cpp` `slide_out_of_revert` | `!= skate3` |
| 55, 78 | `intentions.cpp` `produce_riding`, `no_input` | |
| 56, 66 | `crouching.cpp` `small_input_counts`, `motion/execute.cpp` | the one height is data; 66 `!= skate3` |
| 61b | `main.cpp` `flags_2472` | `!= skate3` |
| 58 | `slide_revert.hpp` `whole_side_friction` | `!= skate3` |
| 60 | `main.cpp`, the slide | `ground_riding::anti_flip` after the manual's turn |
| 73, 76 | `gesture_mapping.cpp` `select_trick`, `gesture.cpp` `gesture_permitted`, `intentions.cpp` | |
| 74, 75 | `graph_skater.cpp`, `skate1::load_gestures` | `data/state/*.pat` of Skate 1's `miscload.big` |
| 65, 79 and the graphs | `set_graphs.hpp`, `xml_graph.cpp`, `StockGraphs::load` | `data/state/*.xml`, `prepare_skate1`, `with_older_on_board` |

**Not built**: row 4 (Skate 1 has no way there), 17 (data), 26 (Skate 3's 40 edges stay: which 20 Skate 1 keeps
follows the order of its own map data, which Community Edition's grind data does not have) and
27 (nothing to grab). For the first 21 ticks of some falls Skate 1 also pushes the deck (8268E478, asked for by 8268E1D0); Skate 3 has the
same push and CE has nothing that asks for it in either game. Left on stock because Skate 1 has no such thing: plants, the stick in a bail pose, the get-off button.

Braking after 10 s without input is in Skate 1's action graph too (`NoInputBrake`: over 10.0 s, starts above 5.0, ends below 0.5) and it counts the time as
Skate 2 does (8262F2C0). All three games do it: `GraphSkater::set_idle_brake`, for every set.

## 6. Noticed in Community Edition, not changed

- Skate 3's "avoid grinds" mark sets the score to 0 **and** adds the penalty (82D69400..945C); CE returns 0 without the penalty.
- In a planned jump Skate 3 marks the body for the picture's correction only in the first 0.06 s; CE leaves it on.
- Skate 3 ends one hand's channel when a flick ends; CE both.
- Skate 3 takes a small part of gravity off the body on the board (row 80); CE none.
- CE's Skate 3 camera takes its angles before the shake turns the picture, so only the shake's shift is seen and not its turn. Skate 1's picture is turned by the shake (row 125).
  Whether Skate 3's is too was not looked up.

## 7. Proven and measured (2026-12-24)

### Beside Skate 1's own machine code

An interpreter runs the retail functions on random inputs next to the C++ (`research/private/s12s1/emu`, not in the repo).

| What | Values | Result |
|---|---|---|
| Foot forces (row 5) | 1,200,000 | equal to the bit |
| Pumping (row 6) | 144,000 | equal to the bit |
| Steering (rows 49 to 53) | 288,000 | equal to the bit |
| Turning in the air (row 11) | 180,000 | equal to the bit |
| Finding a rail (rows 21 to 25) | 608,578 | 364 differ, by 7e-7 at most |
| The board on its planned path (row 16) | 360,000 | 10,810 differ in the last bits, 0.0004 m/s at most; the sum is code shared with Skate 3 |
| Bone lines and the foot on the deck (rows 83, 92) | 279,582 | 13 further off than 2e-5, 9e-5 at most, close to right angles |
| Soft drive of a falling limb (row 47) | 800 rows of the solver | every word of the drive scaled as in the hard drive, both games' units and row 98's half |
| Contact record (row 99), 8262B498 | 1,160,000 | equal to the bit |
| Turning by a force (row 100), 826593B0 and 8265C9A8 | 20,000 decks, 1 to 4 forces | 8e-6 of the value at most (Skate 1 counts in ticks, we in seconds); up to 9 times too much without the row |
| The board's whole report on what it touches (rows 71, 102, 103), 82660A20 with 82661330 | 2,280,259 | equal to the bit; 361,517 differ with Skate 3's rule |
| The search box (row 101), 82632D08 | 20,000 shapes in motion | 5e-7 m at most; Skate 3's box is up to 7 cm off |
| What speed a push goes for, 827F6CE0 | 180,000 | equal to the bit |
| Turning in a powerslide, 8265ADD0 | 240,000 | the same rule; one ten-thousandth of the value at most (Skate 1 inverts the matrix the long way) |
| The help in the air before a grind, 826A19B0 | 85,357 ticks, 67,681 with help | the same choice every time, 0.0002 at most |
| Collision groups and own parts (row 104), 82627E50, 82681750, 82681C60, 826645E0 | every pair, all four island modes | alone: the same skater pairs; online: row 104; own parts and board parts: 0 differ |
| One whole tick of the board (contact, joint and drive rows, 25 passes, body step) on 180 recorded ticks | deck's place, speed, turn | 1.5e-5 at most, with rows 98 and 99; 0.04 without |

`skate1_tests` holds the first four (but the foot forces) as one number each over many inputs.

### Tests

283 of 283 with the disc image as `SKATE1_DATA`, on 5f2fc43e (`online_places_retail` too, main fixed it). **An early 277 of 278 was worthless for Skate 1**:
`SKATE1_DATA` pointed at the folder `skate 1 data`, which holds one archive and no database, and the tests skip Skate 1 then. With the disc its graphs did not
load at all (two ways from the feet to the board had lost their target, `prepare_skate1`). `set_graphs` now says when it skips. In a game run the
line to look for is `PHYSICS_SET skate1`; with an unusable copy the game skates on Skate 3's and says so there.

### In the game

`measure.py` of `s12-refs`, 24 pad runs, hidden, Easy. No run of the real Skate 1 exists to compare with, only its formulas and numbers.

| | Skate 1 set | Skate 2 set | Skate 3 |
|---|---|---|---|
| Standing ollie, 2 ticks of crouch: rise m | 0.41 | 0.42 | 0.80 |
| Standing ollie, 60 ticks: rise m | 1.16 | 1.16 | 1.16 |
| Kickflip: rise m, up m/s, flip deg/s | 1.15, 3.9, 893 | 1.15, 3.8, 896 | 1.15, 3.8, 895 |
| Pop shuvit: turned deg | 186 | 186 | 153 |
| Full left in an ollie: turned deg, fastest deg/s | 285, 502 | 275, 477 | 271, 480 |
| First held push: speed at its end m/s | 4.43 | 3.67 | |
| Carve, full stick: radius m (speed m/s) | 4.25 (5.8) | 3.98 (7.2) | 4.06 (7.2) |
| Carve, half stick: radius m (speed m/s) | 22.1 (5.9) | 17.2 (7.3) | 17.1 (7.3) |
| Manual: held s, angle deg | 14.6, 14.9 | 14.6, 14.9 | 14.5, 14.9 |
| Hands off from 8.5 m/s: s, m (he brakes after 10 s) | 10.8, 68 | 10.8, 68 | |
| Grind on a kerb: m/s lost per s (from m/s) | 2.80 (5.6) | 3.15 (6.8) | 3.18 (6.8) |
| Pipe, rolled: in and out m/s | 4.05, 5.98 | 5.17, 7.64 | |
| Pipe, pumped: in and out m/s | 4.05, 5.97 | 5.17, 7.66 | |

- **The pumped pipe: the pump works, the script hides it.** On the way up he stands up as the curve begins and gets 0.38 m/s from it: 0.84 m high instead of 0.73 m. On the way back he
  stands up by himself in both runs, and that gives 2.52 m/s after the pumped way up and 3.04 m/s after the rolled one, so both end at the same speed. (Then he keeps his speed for exactly
  3 s after the last touch of the stick, `physics_friction.NoInputTime`, so later on the flat the pumped run is the faster one.) The script lets go of the stick 16 ticks before the
  foot; by Skate 1's rule (rise per tick times speed / radius of the curve) 8 ticks before it gives half as much again. On the Skate 2 set it lets go 20 ticks after the foot, too late
  to count. Better: let go 8 ticks before the foot (ticks 113, 77 on the two sets) and compare the height, not the speed at the end. Not run yet.
- **None of the 24 runs falls** (5f2fc43e). The kerbs 0.5 and 1.7 m aside are touched but not locked onto.
- The first held push is 4.38 m/s by Skate 1's own clip (`ANIMATION_DECODER.md`); it speeds up evenly, as the clip does.
- The same input gives the Skate 1 set less speed in the carve, grind and pipe runs (slower first pushes), so those rows do not compare the games at one speed.
- 502 deg/s in an ollie is what Skate 1's own curve gives (501).
- **A long air** (2027-01-01, University, an ollie off a roof at 364.7, 132, -688.5; 2.77 s, stick held): 894 degrees, with a right grab 889, with a left one 892; counted 878 to 880, a 900. Skate 1's formula
  with the disc's numbers: 880. The stick's curve falls with the time in the air, so a 1260 (counted from 1180) takes 4.0 s after an ollie and 4.7 s without one. Skate 3's set: 844 degrees in the same air.
- **Ledges** (2027-01-01, University, 0.17 and 0.71 m high, met at 15, 30 and 45 degrees, seven pop timings each): locks on 29 of 42 tries, 31 with row 130's drive; Skate 3's set on 21 of 35.
  With the set picked in the middle of the ride (30 degrees): 12 of 14.
- **A pop out of a revert, the "kush pop"** (2027-01-01; flicked 7 to 20 ticks after the revert's stick, one ride per trick): a hardflip flies 3.20 m at 10 ticks, 2.35 at 11, 1.97 at 12,
  against 0.50 m for an ordinary one; before 10 he falls. A kickflip falls at 7 to 14 and is ordinary after that; an ollie does not fly.
  The kickflip's clip pushes the tail into the ground at 0.68 m/s, over this game's limit of 0.1 (Skate 2's is 0.6). The Skate 2 set, same sticks: hardflip 2.63, 2.23 and 1.85 m at 10, 11 and 12, a fall before; kickflip 0.43 m at most.
  Until that day he fell on hardflips too: the board turned to the clip too slowly (row 130) and its wheels went into the ground in the clip's danger zone (826A1340, limit 0.1, as in the game).
  Not compared with a run of the real Skate 1: heights and timings there are not known.
- Five presses 70 ticks apart: 2.0, 3.7, 5.2, 7.3, 8.5 m/s, each one a push. On Skate 3's clips the fourth was lost (row 55: a press during a push does not count).
  Ridden again on 2026-12-29 (8c2b2762): 2.0, 3.7, 5.4, 7.4, and the fifth is lost by one tick. The third push scatters by itself (5.21 to 5.40 m/s with other pauses, `PHYSICS_THREE_GAMES_MEASURED.md`); the faster he
  is the longer the push lasts, and the fourth now ends on the very tick of the fifth press. No fault, but do not read 8.5 m/s into this script.

### The board turns by itself, and so it does on Skate 1's own code

With no stick at all it turns right 0.24 deg/s standing (Skate 2's set 0.00). While pushing it now goes straight, 0.03 deg/s; before rows 96 to 100 it was
0.88 there and 0.34 standing. What follows was measured before those rows.
Single Skate 1 parts switched off, same script:

| Off | standing deg/s | pushing deg/s |
|---|---|---|
| nothing | 0.34 | 0.88 |
| row 67 (Skate 3's constant force put back) | -0.09 | 0.11 |
| row 1 (50 passes) | 0.13 | 0.45 |
| foot forces; limb drives; no weight; foot placement | 0.34 | 0.83 to 0.88 |

- So the solver leaves a small turn over, more with fewer passes, and Skate 3's constant force takes it away. Skate 2's code calls that force `kApplyFakeTorque`.
- RECOVERED: Skate 1 has no such force (read again, 8268C344..8268C404), and its solver pass is the same with 25 rounds. INFERRED: the real Skate 1 drifts too, and
  the force was added in Skate 2 against it.
- Read since (RECOVERED), all as in our build, so nothing found speaks against the drift: one step of 1/60 s a tick (`PhysicsUpdateFrequency` is 1, 82626B60 loops by it);
  the wheels are bodies 0 to 3 (82663D00) with the same sides and joints in the same order (82665380); their contacts are found in that order (82633868, 826340B0) and
  reach the solver in it (82632F80).
- PROVEN by running (2026-12-24): recorded ticks of our board (contacts, bodies, queued forces) were put through Skate 1's machine code in the interpreter: contact rows
  82B387F0, joint rows 82B3B1E8, drive rows 82B39818, 25 passes of 82B3A438, body step 82B37E60. Our own rebuild of the same ticks equals the record bit for bit.

| deg/s the deck turns | the build measured above | Skate 1's own code | ours with rows 98 and 99 |
|---|---|---|---|
| standing, mean of 120 ticks | 0.185 | 0.116 | 0.116 |
| rolling, mean of 60 ticks | 0.488 | 0.408 | 0.408 |
| standing, 120 ticks on its own | 0.40 | 0.27 | 0.28 |
| rolling, 60 ticks on its own | 0.87 | 0.69 | 0.69 |

- So Skate 1's own code turns the same way. A fifth to a third of the turn we measured was ours: the first row that differed was the front truck's drive (row 98).
  "On its own" keeps the recorded contact points of each tick; it is not a ride in the real game.

### Two mistakes of ours in every jump (found and corrected 2026-12-24)

Skate 1 hangs the board on the path at the clip's distance from body to board (row 16). That distance was one clip pose old and turned with the physical board. Skate 1 turns
this tick's pose with the skeleton root of the tick before (826853D8, called at 8262FC7C). Only the Skate 1 set used the value for the board. What it did, from the flips run:

- **Kickflip, 5.7 m/s upwards** (3.8 on the other sets): tick 370, one tick. The clip turned the board 21 deg in tick 369 instead of 13, and the board jumped 12 cm aside
  (7.2 m/s, then 12.0 back). Over the kickflip and the heelflip the error follows the board's roll of the tick before (correlation 0.95 and 0.92).
- **Pop shuvit, 10 deg short**: the board turns as far under him as on the other sets; he turns 14 deg himself. On the first tick in the air (745) the board was pulled
  back at 2.7 m/s instead of on at 5.2, touched the ground 3 ticks longer, and the touch sent him for one tick (748) into the free fall, which took the board's sideways
  speed of that tick, 1.48 m/s, for the whole jump. The air spin then turned him into it.
- After it (c3cfda80): kickflip 3.9 m/s up, pop shuvit 186 deg, no fall after the 360 flip.

### The falls: a bump at a wall threw the board over (found and corrected 2026-12-24)

Four of the first 24 runs, two after the jumps were corrected (kerb 0.5 and 1.7 m aside) and three of four falls in a 41 s ride ended the same way: a part of him
touches a wall or kerb, the bump (tag 15, `CalcCollisionForce` 8265A128) pushes the board with 700 to 1700 N for a tick or two, the board rolls 20 to 60 degrees
a tick, and 1 to 3 ticks after the last bump he falls with reason 3 (the deck more than 1.1 rad from where it should be, 826A1240).

- Skate 1 pushes 26 cm under the deck (`physics_collision.ForceYOffset`), the later games 5 cm. Its formula for the push is Skate 3's.
- What was wrong: the board took the full force on that lever. Skate 1 takes force / mass (row 100), a sixth of it.
- After it: the same bumps come at the same ticks (403; 576 and 577), and he stays on. No fall in 24 runs.
- The 41 s ride (`research/demo/clip_long.txt`) has two falls left of four, 316 ticks on the ground instead of 1151; on the Skate 2 set, which rides another line, none:
  - tick 402: he flies into something, 6.8 m/s before and 3.8 after (reasons 0 and 2, the blow to a body part);
  - tick 1565: he pushes at 3.3 m/s into a fence. The bar stops the pushing foot, first from this side, then from the other, and a part of the body ends 0.610 m from its pose
    where 0.6 is allowed (reason 18). Read for it and the same as Skate 3's: which parts count and how the distance is taken (826786F0, 82685360), which contacts count (82629C30,
    8266B370) and the direction of the bump (8266BDF0). The limit is Skate 1's own. Whether he falls there in the real game too: OPEN, no run of it exists.

## 8. Scoring (2026-12-25)

On the Skate 1 set the score is Skate 1's: its numbers at run time from the player's own disc image, its rules as branches in `src/scoring.cpp` (`s1`), its names in
`tools/deck_viewer/trick_display_manager.hpp`. How the score looks on the screen stays the player's own choice. Skate 1 addresses are its retail `default.xex` (base 82000000).

**Which of its two scorers the game shows: the second (`score2`).** CONFIRMED: the HUD module 82652470 reads the output of the holder built at 8279DEF8 (PhysOut +64: points,
multiplier, line, names). The older scorer and its data class `scoring_general` are left out. The source rewrite helped to find the functions; every rule below is from the machine code.

### Rules that differ

| # | Skate 1 | Skate 3 | Effect on the score |
|---|---|---|---|
| P1 | No clean landings, and a sketchy one is **only named, it costs nothing**. 827A3508 (order: switched, fakie, to grind, to manual) | Clean x1.1, sketchy x0.9 | A good landing earns nothing extra |
| P2 | Sketchy goes by the sideways speed alone. 8279E750 | A number of the landing clip must be over 0.5 as well | The word can come more often |
| P3 | **139 scorables**: `gScorableInfo` 820CF940, entry for entry the start of Skate 3's | 332. 820862A8 | No hand plants, one foot and fingerflip grabs, crail and seat belt grabs, grabs in a grind, rock'n'rolls, drop-ins, bonelesses, fastplants, footplants, no complys, hippy jumps, superman, darkslides, underflips, dark catches |
| P4 | No points for gaps, for what he jumps over, or for a flip over something (hippy flip). 8279F840, 8279F678 | All three | Lower big airs |
| P5 | A body flip counts only while he is **upside down** in a grab. 8279F968 | In a grab at any angle | |
| P6 | Spin, height, distance and body flip are paid in full when the air's trick is a repeat. 8279F1E0, 8279F968 | They get the repeat's cut too | Repeats cost less |
| P7 | The spin is measured from the deck as it lies. 8279F968 | From a frame of the skater's up and the deck's length | Small |
| P8 | A manual gives points only above `ManualMinSpeed` (2 m/s), and reverts out of it are not counted. 827A1570 | No speed test; ends after more than 6 reverts | Nothing for balancing in place |
| P9 | A revert gives `RevertPoints` (10) flat. 827A1938 | The trick's own score, cut when repeated | |
| P10 | A grab on the ground stays the named trick while the grab bit is set. 827A25E0 | Never | |
| P11 | An ended grind counts as done once, by its length. 827A0998, 827A0AC8 | Twice: the trick and its length | The same grind again keeps more |
| P12 | Grinds, slides and manuals are measured by the whole way, every step. 827A52D0 | By the part along the board's travel, very small steps left out | A little more length |
| P13 | Off the board nothing scores, the line runs out at full speed, and it does not count as having been on the ground. 827A3C18, 827A3D58 | Own tricks, own countdown | |
| P14 | Fetching the board does not end the line, and there is no run-out. 827A3A38 | Both end it | |
| P15 | **With no line running a repeat costs nothing.** 827A3A38 empties the list of done tricks every such tick | Only when no sequence runs either | |
| P16 | A trick that ended just before the sequence began is counted in it. 8279D680, emptied at the end 8279D3D0 | Not counted | |
| P17 | A deck on its side holds the sequence only where the running challenge says so. 827A1EE0. CE has no such challenge: never (INFERRED) | By the deck. Also 8 frames of patience on the ground | |
| P18 | A trick called off is not announced. 8279F678, 827A08A8, 827A0F48 | Announced | |
| P19 | The spin angle comes from the game's own arccosine. 827A2DF0, 82BC5728, 8224B810 | The same code, but CE's Skate 3 path uses atan2 (below) | 0.02 degrees in 112 |
| P20 | **The multiplier counts in Own the Spot**, its Spot Battle. 8233D1D0: off in Photo, Best Trick and Mega Ramp only, in Street Skating by the run | Off in Spot Battle (`research/ONLINE.md`) | x1.5, x2 and x3 in an online Spot Battle for who rides the Skate 1 set; 1-Up and Domination, which Skate 1 does not have, stay without |

### What the tricks are called

Feed 82652470, names 824728F8 (`RefreshTrickDisplay`), nollie test 82472860, update 824725B0 (as Skate 3's). Read, not run.

- The name is the trick that began, else the one it became. A trick called off is not named.
- A spin stands behind the trick ("BS GRAB 180"); in Skate 3 the first spin of a sequence opens an entry of its own. Without a trick it has one here too.
- FS or BS of such a spin goes by its side and by switch, not by whether he rides goofy.
- A Cab goes by how he rides now, not at the start of the trick, and only behind a trick's name: "BS GRAB FS CAB 360"; one half turn is a HALF-CAB without a number.
- Spins stand behind air, flip and grab tricks (not the coffin). No Miracle Whip. BACKFLIP, FRONTFLIP, HALF-CAB and CAB are words in its code, in capitals.
- The words: `data/big/english.big` (its Global, FrontEnd and InGame files) against Skate 3's language file. All 127 tricks with a text have Skate 3's key and Skate 3's words, in
  capitals ("KICKFLIP"). One differs: a spin without a trick is "FS SPIN 360", in Skate 3 "FS 360". CE takes Skate 3's text, adds the word and writes the name in capitals.

### Numbers that differ (from the user's own copies, read at run time)

Class `scoring2_states`. Everything else Skate 1 has of it, and all it has of `scoring2_general`, is equal in the three games.

| Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|
| `AirFromGrind`, `AirFromManual`, `AirToGrind` (factor) | 1.5 | 1.1 | 1.1 |
| `AirLaunchMinGroundSpeedForNonStationary` (m/s) | 2 | 4 | 4 |
| `AirToSketchyLandingPointScale` | 0.5, never used (P1) | 1 | 0.9 |
| `AirToCleanLandingPointScale` | none | none | 1.1 |
| `AirPlayerSpin`, points at 180, 360 ... 1260 | 50 100 200 400 800 1600 3200 | 180 360 540 720 900 1080 1260 | as Skate 2 |
| `AirHeightToPeak`, m: points | 1: 0, 3: 50, 4: 100, 5.93: 200, 12: 500 | 2.99: 0, 3: 50, 4: 100, 6: 200, 12: 500 | as Skate 2 |
| `AirTotalHeightGain`, m: points | down 4: 200, 10.4: 500; up 0.76: 100, 4.8: 346, 7: 500 | down 5: 150, 12: 500; up 0.76: 50, 5.8: 246, 12: 500 | as Skate 2 |
| `GrindLengthScore`, m: points | 14.8: 136, 32.6: 171, 50: 191, then flat | as Skate 1 | 14.8: 136, 30.9: 181, 52: 190, 500: 220 |

Tricks (`scoring_trick`; id, type, difficulty and fakie variant are equal wherever two games have the record):

- Smallest time: grinds and slides 0.1 s, coffin 0.01, in Skate 1 and 2; 0.2 and 0.5 in Skate 3.
- 40 base scores are Skate 1's own; Skate 2's are Skate 3's (in brackets). Kickflip, heelflip, pop shuvits 50 (100); double flips, 360 pop shuvits 100 (150); triple flips, varial flips 150 (200);
  quadruple flips 200 (250); hardflip, inward heelflip 200 (225); late flips 125 (150). Skate 1 gives 25 more for the nollie of each of these but the late ones, Skate 3 only for hardflip and inward heelflip. Nollie 360 hardflip and inward heelflip 325 (300);
  reverts 50 (10), but see P9.

### The same (read function by function)

Repeat penalty 8279E150, attempts 8279E210, 8279E2B8, 8279E358, end of a trick 8279E3E0, 8279E4A0, 8279E590, pending points 8279E7D0, 8279E818, start of a trick 827A2690, 827A26F8,
827A2A18, timers 8279DAF8, stoke 8279DBE0, multiplier 8279DD90, sequence 8279D360, air tricks 8279FFD8, 827A00C8, 827A0180, ground 827A10D0 with powerslide 827A1258 and grabs 827A1AD0,
curves 823A0DF8, name lookup 827A4B48.

### Proven

**Beside Skate 1's own machine code**: its score module (827A2F80, stepped at 827A3630) runs in an interpreter from the retail image and `src/scoring.cpp` beside it, both fed the same random rides
(ground, air, grinds, manuals, reverts, spins, flips, grabs, falls, off board, teleports, resets). After each tick the output is compared: points, pending points, multiplier, timers, line, names,
counts, spins, distances. **1,000 rides, 1.5 million ticks, 27,270,170 numbers: all the same to the last bit.** It found P16 and P19, which reading had missed.
The interpreter needs the game's code and is not in the repo.

- Not covered by it: how CE fills the inputs in play (`score_feed.hpp`, shared with the Skate 3 path but for `deck_speed` and the landing words), and the names.
- Tests: `scoring_tests.cpp` (a test per rule on all three sets), `scoring_retail_tests.cpp` (the table), `trick_display_manager_tests.cpp` (names), `physics_data_tests.cpp` (every value beside the game's own).
- Not yet seen in the running game: no build has it yet.

### Records and online

Points of an older set never reach the save: `records_kept` is true on Skate 3's set only, for the statistics and for career high scores (`CAREER_SCORE ... not kept`), and the PB book keeps each
set's runs under a key of their own (`PHYSICS_SET_OPTION.md`, "Records"). Online everybody is on the host's set, so everybody scores by it. Party Play stays on Skate 3's.

### Noticed in Skate 3's own path, not changed

- The spin angle: TU3 runs the arccosine of P19, CE atan2. A spin can reach its 180 step a tick earlier or later.
- CE gives the score no movable objects (bins, benches), on any set, so jumping over one is worth nothing. In Skate 2 and TU3 it is worth something, unless he was over it in the 8 ticks before the jump.
- TU3's 827743A0 also closes the spin entry of the names when a sequence ends; CE's does not.

## 9. Camera

Skate 1's whole riding camera is its own system in `tools/deck_viewer/skate1_camera.*`. It has the picture on the Skate 1 set while the Camera Angle is Low (the default). The shot
graph, the 109 shots, the shake and every setting are read from the player's own disc image when the map loads: `data/script/camera/Default_cameragraph.xml` and
`Default_definitions.lua` (`miscload.big`), `data/camera/1.shk` (`miscgame.big`), the `camera*` records of the database. Without them the set is refused with one sentence in the
Physics row, as with any other missing part.

**Skate 3's camera stays** for the choices Skate 1 does not have: High (Skate 1 has one camera graph; the other four on its disc are the replay cameras) and the Realistic Mod's camera height,
distance, far camera, no-speed-effects and shake values. High keeps Skate 3's own numbers too. A change between the two is a cut. Replays, menus, cutscenes and Edit Skater are untouched. The
two shake switches of `config.ini` and the command line count for both cameras.

### Differences

Skate 1's side: read in the retail machine code and run beside it (below). Skate 3's side: the addresses are those of the title update that Community Edition's camera was made from
(`CAMERA.md`); the numbers of rows 107, 108, 110 and 116 and the copy in row 124 were looked up there again.

| # | Skate 1 | Skate 3 | What one sees |
|---|---|---|---|
| 107 | The lag behind a push or a pump fades with the **camera's distance**: all of it up to 2.5 m, none from 3 m, and less the more he moves away from the view. 823B9CF0, 823BA368, 823BA498 | It fades with his **speed**: 4 to 8 m/s. 82E041B8 | A push pulls away from the camera at any speed |
| 108 | Distance: 7 m/s, 14 m/s2, and at once when it must get shorter. 823B7130 | 7 m/s, 10 m/s2, 100 below 1.05 m. 82E01948 | Comes back out faster after a wall |
| 109 | Heading, elevation, distance, place and framing keep their speed when they pass the target | Only the heading does (82E03C18); the others stop dead there (82E08B18) | Small swings past the target |
| 110 | The camera is a ball of 18.5 cm. 823B6F40 | 13 cm. 82E01948 | Stays further from walls |
| 111 | One line from the skater to the camera; at a wall the camera goes where the ball stops. 823B74C8, 823B77B8 | Six lines from three points of the body, and it is pulled in only if all three are blocked. 82E01D30, 82E01EA8 | A pole between the two pulls Skate 1's camera in, not Skate 3's |
| 112 | The camera is kept **out of his body and board**: first back along his trail, then round him in steps of 10 degrees, up to 36. 823B7258, 823B7AC8 | No such test (82E01BA0, 82E01EA8) | No look through the skater when he backs into a wall |
| 113 | Two paths looked ahead: the camera's and his. 823BB0C8, 823B7E78 | Three, the hips have their own. 82E04C20 | |
| 114 | In a crouch the point the camera follows goes down with him, and its angle up by 0.15 rad. 823BB890, 823BC5A8 | Not there | The crouch shows in the camera |
| 115 | Height: 0.3 of the way to the ground's a tick, 0.05 in a grind. 823B9B90 | At once, 0.01 a tick with one air flag. 82E03F20 | Steps and kerbs are smoothed. (Both go from the start's height to the landing's in a jump) |
| 116 | No look ahead for drops, no stick, no lifting at a wall | A drop ahead (82DF84F8), the stick (82E084A0), up to 50 degrees higher when a wall is behind (82DFEE80) | |
| 117 | More than 3.2 m behind the board: a cut. 823B94E8 | Not in CE's port of 82E03300 | |
| 118 | Shots are chosen as a state of the graph begins, and the graph runs every second tick. 823B2630 | Runs every tick in CE; Skate 3's own rate was not looked up | |
| 119 | One state of the graph names two shots, the grind's back side and front side: the one that is nearer, on the same side, and has no wall in the way or within a second's ride wins. 823B4808, 823BBD18, 823C14A0 | Left and right of a ledge are two states. 82DF8E80 | Grinds: the side with room |
| 120 | "North" is the way the board goes, by a ring that is pulled along (its size falls with the speed); for 0.3 s after a jump it is held; standing, it turns behind him after a while. 823AC778, 823ACF38, 823C27B8, 823B3560 | Other headings, one of them an orbit. 82DF3770, 82DF4100 | |
| 121 | In a grind the camera follows the rail's point; a jump of it (another edge, another grind) fades by 0.95 a tick. 823AC350, 82650E50, 826551A0 | It follows a point 0.5 m over the board that moves with his speed. 82DF69C0 | |
| 122 | The side of a ledge is decided as the grind begins, by the rail's direction, above 0.3 m/s, and kept until the next one. 823B5970 | The same moment, by the board's own way, above 0.001 m/s. 82DF8E80 | |
| 123 | Seven points to look at (head, hips, grind, centre of mass, board, path, anchor). 823B0730 | Ten. 82DF78A8 | |
| 124 | Two shots mixed: follow in the air, mirror, snap and keep-the-last count when either has them. 823C0250 | The second shot's count. 82E06E38 (82E07120..54) | |
| 125 | One shake file; the shake is off in a fall and at a wall, on and off within 0.2 s. 823BCCA8, 823BCA30 | Two files. 82E05DC0, 82E05800, 82E055D8 | |
| 126 | The disc's shots, graph and numbers | Skate 3's | Other distances, sides and lenses |

The same in both: the path predictor (82624A48 / 82E023D0), the shake's curve and landing formula (82E055D8), the lens (823AB168) and how it is drawn (below), the turn from one shot to the next, the mirrored stance, the graph's engine.

`Low_Air`, which the disc's graph names, is not in the disc's shots; Skate 1 skips it and so do we. 94 of the 109 shots can be reached from the graph.

### Proven

An interpreter runs the whole camera step (823B2630 with everything below it) on random rides next to the C++: riding, turning, jumping, grinding, falling, teleports, walls, the skater's own body.
Limit 2e-3 m on every word of the state.

| What | Steps | Result |
|---|---|---|
| Seeds 1 to 16 | 24,000 | 0 differ |
| Seeds 100 to 115 | 24,000 | 22 differ, all in one ride where the ball lies exactly on the floor (0.185 against 0.1849999): rounding |
| The path predictor | 4,000 paths | equal |
| The logged standing start (board and hips of 185 ticks, at its real place), running free | 216 | 0 differ; the eye is the game log's to 2 mm |

Tests: `skate1_camera` (made-up files: reading, following, choosing, walls and body, six stored pictures of a proven ride, and that a demo's clean start gives the same ride to the bit),
`set_graphs`. With the real disc image the camera loads its files and numbers and follows a rolling board (`BL_Chase`, 1.7 m).

A demo plays back the same: the stick of a fall is turned by the camera, and that direction is recorded as the simulation reads it; the camera starts clean with the demo.

### Seen in the game (2026-12-25)

Hidden rides; every tick's trace (`--camera-trace 1`) read and pictures looked at. No NaN, and after the corrections below no step of the camera over 0.5 m but for real cuts.

| Ride | Shots in the order they came |
|---|---|
| Push, ollies | `BL_Chase` (1.70 m), `OllieAnticipation` in the crouch, `LowOllie` in the air, `BL_Chase` |
| Carve | `BL_Chase`, `BL_Turning` (out to 2.34 m) |
| Ledge | `BL_GrindLeft` (1.85 m), its exit shot, on the street's side |
| Quarter pipe | round with him, on the other side in switch |
| Manual | `BL_Manual`, in to 1.35 m; below 5 m/s only his legs are in the picture |
| Powerslide, kickturn | `BL_Chase` all along |
| A crouch let go | `OllieAnticipation` for as long as he crouches, then `BL_Chase` |
| Fall | `WipeOut` (2.12 m), one cut behind him at the return |
| Skate 1's own map | the same shots |
| Camera Angle High | Skate 3's `bl_high_chase` and `low_ollie`, 2.94 to 3.07 m |
| Y and the right bumper: standing, rolling, in the air | no state of the feet, no shot changes |
| A map location asked for on foot | one cut, he arrives on his board (state 100) and rides on |
| With Mirrored World (48f82127) | the same shots on the same ticks as the ride without it, the other way round; a turn goes to the side of the stick |

Mirrored World changes nothing but the picture here: the ride with it and a normal one set up by hand (`--natural-stance` the other way, X for A) have the same board bodies to the bit for 563 ticks, up to
the first's ollie. So a goofy skater gets a regular one's pushes in it: 7.5 m/s after three mongo pushes instead of 5.2 (why the stances differ: `PHYSICS_THREE_GAMES_MEASURED.md`, "Which foot pushes"),
and that stance's drift, 0.8 m to the side in 12 m.

Two pictures look wrong and are the disc's own shots, no input of ours:

- **An ollie leaves the picture at the top.** A jump of 1.13 m, flat road: head and chest are out for some 0.5 s. The graph takes `LowOllie` for every jump predicted under 1.5 m that lands less than 2 m lower, and
  that shot has `FollowSubjectInAir` off and a `TiltSmoothing` of 1, so the camera keeps its height over the road and its tilt. Higher jumps get `BL_Air`, which follows him.
- **A slow manual shows his legs.** `CloseManual` (up to 5 m/s, mixed with `FarManual` up to 9) hangs 1.35 m from the board, low, and only the board counts for where it looks.

### The lens (corrected twice, 2026-12-25)

The lens of a shot does not reach the picture. 823AB168 works out 66.67 degrees for the 12 mm of the riding shot and stores it at the camera man's +19244 (823B2D88); no instruction reads +19244. The picture
takes the angle from the camera frame (+160, getter 826ECA58), and the frame keeps the 60 degrees its constructor puts there (823A4BA8): the camera man writes it nowhere, copies (823AB7C0) and blends
(823A4BF8) carry it on. The record that could replace it (`rendering`, +54) is off. The projection 8274F1B0 (called at 8274B7E8) takes `radians * 2 / pi` as half the picture's height at a distance
of 1: 60 / 90 = 0.667 for every shot. The first correction (37d6f1d3) used that formula with the 66.67 degrees, 0.741: wrong. The line before it, the tangent of 66.67 / 2, gave 0.658.

Skate 3 is built the same way: angle stored at +844 (82DFF954) and never read, frame angle +192 set to 60 by 828E156C, projection 82802B98 (called at 827FFDD8). Measured in the user's own recordings of
the PS3 game in an emulator, from floor tiles and building corners: 0.663 (four frames together, 35 lines; 0.655 to 0.678 with parts left out). 0.667 and CE's 0.658 both fit it, 0.741 does not. CE's
Skate 3 camera draws the tangent of 66.67 / 2 and so shows 1.4 % less than the machine code says. It is NOT changed here. For Skate 1 there is no recording to measure: machine code only.

Standing still he is seen through `Flat_ChaseSlowStraight`: arm 1.70 m, only the board counts (or the ground under it, the lower one), 20 degrees under the middle. The top of his head is about 1.72 m
over the board, worked out from two pictures of the same tick. It lies 32 to 89 of 900 lines outside the picture with this lens, 39 to 96 with the first one. So the cut head is Skate 1's own
framing, as far as Skate 1's own body stands as tall as ours: that was not compared.

Checked in the running game (48f82127): the wheels' places of the trace, projected with 0.667, lie on the wheels of the picture, with and without Mirrored World; with 0.741 they lie 24 to 32 lines beside them.

The last point on the ground (PhysOut ground +112) is kept while he is in the air (8262FB74, 8262FC48). We gave the wheels' place of every tick, so a jump's landing seemed deeper by the jump's height.

### Two flags of the animation (corrected 2026-12-25)

The camera's conditions read the animation's output, not the names of its states. The attributes `KickTurn` and `Anticipating` set the bits 0x10000000 and 0x08000000 (82674880, 82674920),
which the player's update copies to the intents +3 and +4 (826250F4).

- `IsInManual` (823AEE48): a balance **and no kickturn**. We had only the balance, so a kickturn on the spot got the manual's shot (seen after a powerslide). Skate 3's own camera has the same exception and
  CE does not give it that bit (`main.cpp`, "PROVISIONAL 0"): not changed, Skate 3 stays as it is.
- `IsPreparingToJump` (823B01C8): only the state `Anticipation` creates its attribute. We had counted `AnticOut` too, the way back up from a crouch without a jump.

### Ours, not the game's (`Camera::tick`)

Found in the first runs (2026-12-25, 65c0237c), corrected and in the test `skate1_camera` (`cuts`):

- **The start.** Our game drops him from a little height, so the first shot was an air shot; those take distance and lens from the shot before them, and there was none. On Skate 1's map
  the picture stood at the world's origin with 108 degrees for 50 ticks. Skate 1 draws nothing before the camera's 31st update (823B28F4: ready when the count is over 30; the picture
  is let through only then). Those 31 are now run at once, on a standing skater. The graph chooses only on every second update, so the first has no shot and would use up the teleport:
  the second then saw him come from the world's origin, hundreds of metres in a tick, and the picture began in the fast riding shot, 0.4 m too high and 12 degrees to the side, for some
  3 seconds. Both now carry the teleport. In which update Skate 1's own teleport falls is OPEN.
- **The return after a fall.** For the one tick between the end of the fall and his move, the camera's "north" jumps from the hips to the board and swung the picture by 140 degrees; the
  tick of the move still showed the old direction. Skate 1's code does the same with the same input. We draw between two ticks, which made a sweep of 4.6 m of it. Now the picture stands
  while the state is Teleporting, and the camera's next update is run in the tick of the move. What Skate 1's screen shows in those two ticks is OPEN.

### Left out, because Community Edition has nothing that takes or gives it

Keeping clear of pedestrians and cars (823B8260, 823B8590); the camera volumes of Skate 1's maps; the shots for a chase by a computer skater; slow motion; the shot's blur, its fading of the skater
and its list of subjects.

### Open

- INFERRED: which parts of the body the camera feels for (row 112): we take every part that collides and is a ball or a rod.
- At the return after a fall one picture (1/60 s) shows him at the new place with the camera still at the old one: `main.cpp` moves him after the camera has run, on every set. Not changed.
- No recording of the real Skate 1 exists to lay beside a ride.
