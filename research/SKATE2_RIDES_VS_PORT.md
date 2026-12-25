# Skate 2 set against Wispp's port: reverts, switch, wall rides, footplants, stairs, falls

Session s12-data, branch `s12-data`, 2026-12-25. Pushes, turning on the spot and everything measured before are in `PHYSICS_THREE_GAMES_MEASURED.md`
(s12-refs); how strong a PORT number is stands there too: the port is a rebuild from the game's debug build, not the real Skate 2.

- Ours: `skate3_deck_viewer.exe` of `skate1-2-physics` (sha256 begins 00b93d51), Physics on Skate 2, Easy. Port: 0.3.9 (dbc36a2), trace build `skate2_core-0b3f90a20f84d211`.
- The same pad script in both, University map, goofy, trucks 0.3, wheels 0.7, 180 ticks standing first, 60 ticks a second. The first rides ran three times in the port and gave
  the same numbers each time; the series (footplant, stairs, missed landing) ran once.
- Left out: everything off the board (s12-skate2 is on it).

**Result: one fault in ours** (what the pump reads on the tick he lands, below; fixed by s12-skate2 in 3bc35de4, not merged yet). Everything else is the same state for state, or parts
only by the port's own speed out of the pushes.

## What every ride starts with

| Difference | Size | Whose |
|---|---|---|
| Speed out of the pushes | ours 3.17 / 5.26 / 7.35 m/s after 1 / 2 / 3 pushes, port 3.05 / 5.18 / 7.32 | The port's: it keeps the rest of a clip that Skate 2 throws away (`SKATE2_PHYSICS.md`, row 48 and "Speed after push") |
| Heading after the drop at the start | 0.7 to 1.5 degrees | OPEN. It is there at tick 0, before anything is pressed; how a run is set down, not a riding rule (s12-refs has the same start as open: 2 ticks) |

So he reaches an obstacle 2 to 3 ticks earlier in ours, and a series over several distances says more than one ride at one spot.

## The rides

Ours / port. "Ticks" is the length of a state; a state is the game's own (100 ground, 102 revert, 103 crouch and pop, 201 air, 300 fall, 601 footplant, 602 boneless).

| Ride | The same | Largest difference |
|---|---|---|
| Revert, frontside, then back out of fakie | Every state on every tick (22 and 22 ticks); turned -167.5 / -167.6 and +161.4 / +161.6 degrees; speed 7.33 to 4.84 / 7.29 to 4.76, then 4.74 to 2.70 / 4.66 to 2.67 m/s | 0.08 m/s after the revert, half of it there before |
| Revert, backside, then back | Every state on every tick; +167.2 / +167.2 and -161.3 / -161.5 degrees; 7.33 to 4.86 / 7.29 to 4.82, then 4.73 to 2.66 / 4.68 to 2.64 m/s | 0.05 m/s |
| Fakie: a 180 ollie, then an ollie riding backwards | Every state on every tick, 43 ticks in the air each; turned 175.7 / 175.7 degrees; rise 0.900 / 0.901 and 0.924 / 0.931 m | under 0.1 m/s |
| Switch: the same, 315 ticks later | as above; rise 0.930 / 0.931 m | under 0.1 m/s |
| Boneless | Every state on every tick (6 crouch, 14 foot down, 39 air); rise 0.389 / 0.389 and 0.314 / 0.312 m | way in the air 2.90 / 2.86 m |
| Wall ride, wall at 45 degrees | On the wall 12 / 12 ticks, off it 16 / 16, up 1.075 / 1.075 m | He gets to the wall 2 ticks earlier. With the pop 0.05 m further back all lengths are equal (20, 12, 16) |
| Stairs, slowly (1.8 m/s, 6 steps) | With the speed made equal: the drops start and end on the same ticks (0, 7, 11, 19, 23, 28 after the edge), height within 1 cm, all the way down 56 / 56 ticks | At the fourth step one wheel of ours still touches where the port's just leaves (5 ticks) |
| Stairs, fast (over them) | 1 and 22 ticks in the air, 2.82 / 2.81 m | 3 ticks earlier, from the push |
| Ollie onto the stairs | Popped at 4 / 5 spots over 0.7 m: 43 to 44 ticks to the top edge, or 55 to 56 over all the steps, never onto the steps between. From the first spot both drift aside (0.40 / 0.47 m, 8 / 9.5 degrees), from the others neither | 1 tick. How he rolls down the steps after landing was not compared tick by tick |
| Drop of 14 m | 1, 49, 1 and 47 ticks in the air; both fall on landing (11.1 / 11.0 m/s down) and come to rest 0.16 m apart | 2 ticks earlier, from the push |

## Footplant on a ledge (0.71 m)

One ride said "port yes, ours no": ours had popped 0.36 m nearer. Ridden from many distances (from the deck to the ledge as he leaves the ground):

| Distance | Both |
|---|---|
| 4.0 m and more | the foot goes out short of the ledge, then a fall |
| 3.7 to 2.5 m | footplant 32 to 35 ticks after the pop, 15 or 16 ticks long, then into the air again |
| 2.3 m and less | no footplant, a fall 40 ticks after the pop |

The near limit lies between 2.38 and 2.48 m in ours and between 2.28 and 2.38 m in the port. Ours rides 0.11 m/s faster and flies 33 ticks, which moves it by
0.06 m; the rest is less than one tick of riding (0.085 m). From 2.5 m both end up grinding the ledge after the footplant.

## Three falls

| Fall | Ours / port |
|---|---|
| Missed landing: a low kickflip into the ledge | The same outcome at every distance, below |
| Wall at speed, head on | At 7.36 / 7.38 m/s he steps off one tick after the hit and falls 3 ticks later, in both. At 6.8 m/s neither falls: both stop at the wall |
| Drop of 14 m | Both fall on the tick they land, see the rides |

The missed landing, by the distance from the deck to the ledge as he leaves the ground (27 rides, 0.4 to 2.2 m):

| Distance | Both |
|---|---|
| 2.2 to 1.0 m | knocked off the board in the air 9 to 21 ticks after the pop, then a fall |
| 0.98 / 0.95 m | a fall after 6 ticks |
| 0.91 / 0.92 m | **no fall**: the board bounces off the ledge (200 at tick 6, 201 at 8) and he lands it at tick 24 |
| 0.85 m and less | a fall after 1 to 5 ticks, sooner the nearer he is (at 0.42 m the port is off the board for 2 ticks first, ours falls at once) |

How long he is off the board before the fall differs (ours 1 to 8 ticks, port 1 to 9); that part is off the board, left out here. Skate 2 counts the run-out in the
air as state 502, Skate 3 as 501.

## The fault: the first tick after a landing on a tilted surface

Ride: an ollie straight into a wall. Both get to the wall on tick 462, 2 cm apart in height. Sliding down, ours gains 0.12 m/s a tick, the port 0.20; ours leaves the wall 4 ticks later.

- **First value that differs:** tick 462, the body's height over the board, which the pump reads: port 0.130 m, then 0.522; ours 0.523, then 0.522. The port takes that jump for
  standing up and pumps, and a pump sets the speed the board aims for again on every tick. Ours has no pump, so the board aims for Skate 2's 7 m/s2 and is held back.
- **Skate 2's code agrees with the port** (RECOVERED). The way from the board to the body is turned with `Skeleton+0x2D40` (8298EDD4). Only 82994830 writes it in play: in the states 100 to 105, 200
  (not on the body's path, 82B5BB1C), the grinds, 701 and at a reset. Known air (201: 82B5D238, 829938C0, 82993A40) does not, so the landing tick still reads the frame of the take-off.
- **Ours** reads `animation_to_world`, which follows him through the air (`record_com_to_deck` and the second run of the ground reckoning in `graph_skater.cpp`).
- It shows only where he lands on a surface tilted differently from the one he left: walls, banks, ramps. On level ground the two frames are the same but for the turn.
- **Fixed** in 3bc35de4 (branch `s12-skate2`, `Skate2BodyFrame`): the frame of the last tick whose state writes it is kept, for both reads. Its states are the ones above; 702 (the teleport) is
  in the list too and changes nothing, the viewer resets the frame there. Skate 1's and Skate 3's sets do not use it. Below: s12-skate2's two rides of the same pad script, before and after, on its branch, beside my port ride.

| Straight up the wall | Before | Fixed | Port |
|---|---|---|---|
| Height over the board on the landing tick and the next | 0.554, 0.554 m | 0.128, 0.554 m | 0.130, 0.522 m |
| Pump, first tick after landing | not running | running (0.015) | running (0.016) |
| Speed gained down the wall, a tick | 0.20 falling to 0.12 m/s | 0.20 to 0.21 m/s | 0.19 to 0.21 m/s |
| Ticks on the wall | 16 | 14 | 13 |

  Drop, fakie, stairs, footplant and wall at speed: the traces before and after are the same byte for byte.
- What is left, OPEN: ours loses some speed on the first tick of the wall (0.52 to 0.31 m/s down, port 0.54 to 0.65), about the one tick in the last row. Ours meets the wall 0.45 m further along and
  touches it differently while still in the air, so the start's heading is the likely reason (INFERRED, not proven).
- OPEN: banks and quarter pipes with the fix. For the quarter pipe s12-refs has a series from four starts (`PHYSICS_THREE_GAMES_MEASURED.md`); it should run again on the next build, one ride scatters too much there.
- Skate 1 is not concerned: it rewrites its frame (+13088) on every tick in the air (`SKATE1_PHYSICS.md`, row 127, by s12-skate1).

## Not covered

One map, one skater, no steering with the stick, nothing seen by eye. The port is not the real Skate 2: where both agree, that is no proof by itself.
