# Skate 1, 2 and 3 physics: the measuring stick

Session s12-refs, branch `s12-refs`, 2026-12-23 to 2026-12-25. Tools: `tools/physics_refs/`. Field values: `PHYSICS_THREE_GAMES_DATA.md` (s12-data).

Strength of a number, strongest first:
- **GAME**: the real game's code running. **We have none.** The user chose the sources over an emulator (2026-12-23: "just look at the source
  code from wispp skate 2 and tukkas skate 1").
- **PORT**: Wispp's Skate 2 port (Rust, 0.3.9, commit dbc36a2) running the inputs. It is a reconstruction from the game's debug build, and its
  own notes say its traces are "not captured console parity traces". A PORT number is not proof of the real Skate 2.
- **WORKED OUT**: the game's own formula, read in the source, filled with the game's own values, read from the player's copy.
- **OPEN**: not known. Nobody may fill it in by feel.

## 1. The stock gate

`python tools/physics_refs/stock_gate.py EXE` runs scripted lines in EXE and compares every tick with the unchanged code (`0e7c24f8`): the seven
board bodies before and after the step (all 44 words), queued forces, truck targets, physics state, board contacts, the skater's 24 parts and
the game's checksum over every body. One different bit fails it, and it names the line, the first tick and the first value.
Exit 0 pass, 1 different, 2 could not run, 3 the user is playing. `--list` names the lines, `--only a,b` picks some.

Proof on the unchanged code (2026-12-23, `stock_gate.py --prove`): the same build run twice gives the same bits on all 21 lines (18 scripts and 3 real
demos), and one stick value changed from full to 0.9 in one line is found, at the first tick it can act on. A line's ticks after the end of its script are
not compared: they belong to the few frames shown in real time.

**Who rides** (2026-12-29): a hidden run takes the skater that the last Edit Skater test left in the shared `private/cas/record.txt`, found upward from the exe's folder: another style, stance, truck tightness. Then its log
says `CAS_RECORD player equipment: ... style N`. Pushes, carves and everything after them come out differently. `ce_run.install()` gives every copy of the exe an empty `private/cas` of its own, so all rides of these
tools have the default skater (goofy unless the run names a stance, trucks 0.7). The numbers in this file are from such rides.

## 2. Worked out from the sources (WORKED OUT)

`python tools/physics_refs/worked_out.py SKATE1.iso SKATE2/data/db/db.big`. It reads both from the player's copy; nothing is stored.
Skate 2's formulas were read in Wispp's port, Skate 1's in its source, each by two readers; the ones in this table I read again myself in the
Skate 1 source.

| Worked out | Skate 1 | Skate 2 |
| --- | --- | --- |
| gravity m/s2 | -9.8 | -9.8 |
| pop at 0 m/s, weakest: body centre at the top m | 1.33 | 1.33 |
| pop at 0 m/s, strongest: body centre at the top m | 1.71 | 1.71 |
| pop at 3 m/s, weakest: body centre at the top m | 1.33 | 1.33 |
| pop at 3 m/s, strongest: body centre at the top m | 1.71 | 1.71 |
| pop at 6 m/s, weakest: body centre at the top m | 1.33 | 1.33 |
| pop at 6 m/s, strongest: body centre at the top m | 1.71 | 1.71 |
| pop at 9 m/s, weakest: body centre at the top m | 1.33 | 1.33 |
| pop at 9 m/s, strongest: body centre at the top m | 1.71 | 1.71 |
| push, A held 0.1 s: speed asked for m/s | 2.148 | 2.148 |
| push, A held 0.25 s or longer: speed asked for m/s | 4.5 | 4.5 |
| push: most speed added in one tick m/s | 1.5 | 1.5 |
| push: no push above m/s | 8.5 | 8.5 |
| rolling from the push limit: speed 3 s after the last input m/s | 8.485 | 8.485 |
| rolling from the push limit: speed 6 s after the last input m/s | 6.997 | 6.997 |
| rolling from the push limit: speed 10 s after the last input m/s | 5.134 | 5.134 |
| rolling from the push limit: way in these 10 s m | 72.86 | 72.86 |
| rolling: hands-off drag starts after s | 3 | 3 |
| manual, balance input 0.2: board angle steered for deg | 9.6 | 9.6 |
| manual, balance input 0.6: board angle steered for deg | 16.8 | 16.8 |
| manual, balance input 1.0: board angle steered for deg | 24 | 24 |
| manual wobble at 5 m/s: +- deg | 2.209 | 2.209 |
| manual wobble: swings a second | 1.5 | 1.5 |
| spin, ollie of 0.5 s, full spin input: turned deg | 173.9 | other formula |
| spin, ollie of 0.8 s, full spin input: turned deg | 309.3 | other formula |
| spin, ollie of 1.2 s, full spin input: turned deg | 453.7 | other formula |
| spin, ollie, full spin input: fastest deg/s | 501.3 | other formula |
| spin, free air of 0.5 s, full spin input: turned deg | 137 | other formula |
| spin, free air of 0.8 s, full spin input: turned deg | 216.9 | other formula |
| spin, free air of 1.2 s, full spin input: turned deg | 317.5 | other formula |
| spin, free air, full spin input: fastest deg/s | 331.3 | other formula |
| landing across: never bails by angle up to m/s | 9 | 9 |
| landing across at 10 m/s: bails past deg | 82.77 | 82.77 |
| landing across at 12 m/s: bails past deg | 69.22 | 69.22 |
| landing across at 15 m/s: bails past deg | 51.87 | 51.87 |
| landing across at 20 m/s: bails past deg | 31.8 | 31.8 |
| hard landing: bails past m/s down | 11.2 | 11.2 |
| hard landing: that is a fall of m | 6.4 | 6.4 |
| hard landing on stairs: bails past m/s down | 5 | 5 |
| hard landing on stairs: that is a fall of m | 1.276 | 1.276 |
| pump, 0.3 m stood up in 0.4 s at 6 m/s, radius 2.5 m: gain m/s | 4.4 | 4 |
| pump: most gain a second m/s2 | 11 | 10 |
| pump: none from this speed up m/s | 12 | other formula |

How to read it:
- "Body centre at the top" is where the pop sends the body's centre over the ground. The rise you see is that minus the centre's height when the
  board leaves the ground, which comes from the crouch animation (OPEN for Skate 1). The curves are flat up to 9 m/s in both games.
- The push speed is what the button asks for; the push animation decides when it arrives.
- Rolling is the speed model alone: the speed the game steers for, on the `smooth` surface, for the 10 s until the skater brakes with his foot (all three
  games; how hard is not worked out). The port rides 8.485, 7.016, 5.149 m/s and 72.99 m, so wheels and joints add next to nothing.
- "Full spin input" is the animation's spin value at 1; the stick reaches it through the wind-up animation.
- The pump line is one example with the smoothing settled, not a quarter pipe ride. In both games it sits at the cap most of the time.

## 3. Same formula and same values in Skate 1 and Skate 2

For these the readers found the same code in Skate 1's source and Skate 2's port, and s12-data found the same values in all three games. So the two
older sets should measure alike here. That Skate 3 (TU3) also has the same code was NOT checked by this session: where section 4 shows CE's Skate 3
and the port together, that is the evidence.

| Measurement | Same | Difference that is left |
| --- | --- | --- |
| Carve radius | steering curves, truck filter (0.165 s), trucks, wheels, deck | none found |
| Roll-out | surface friction, hands-off friction, stop drag | none found |
| Manual angle and wobble | angle, wobble, balance controller | Skate 2 halves the torque on the wrong wheels in one case |
| Grind speed loss | 0.48 x time curve x surface x type (50-50 on a thin rail 50, ledge 40) | none found between 1 and 2 |
| Grind contact distances | 50-50 and 5-0 0.13, boardslide 0.058, tipslide 0.05 | none found between 1 and 2 |
| Landing bail by angle and by drop | table above | none found between 1 and 2 |

Measured differences the sets must show: spin (Skate 1 follows the animation's spin value, Skate 2 has its own stick controller), pumping,
the board's hold on the feet, the push of a grind exit on ledges, and the extra bail rules of Skate 2.

## 4. The same inputs, measured

`tools/physics_refs/measure.py` feeds one list of raw pad inputs to CE and to the port, at the same three spots of Skate 2's city (a clear level road, its
kerb, a quarter pipe), and takes the numbers from each trace. `--ce EXE [--set skate2]`, `--port TEST_EXE`, `--table`. Easy physics, 60 ticks a second.

Measured 2026-12-25; the Skate 1 set again on 2027-01-01, with the board's turn to the clip's pose (`SKATE1_PHYSICS.md` row 130): CE `c5bdea13`, exe 19dc55df3975, one ride each:

| Column | Built from | Exe, sha256 starts |
| --- | --- | --- |
| Skate 1 set, Skate 2 set ("now") | CE `b5eac86a` = `c5a42b52` with two later rules for online play and falls | 850835e178a4 |
| "before", both sets | CE `5f2fc43e` | c5e0ec31bab6 |
| Skate 3 | stock CE `0e7c24f8`; no brake by itself after 10 s without input, newer builds have it | 4a674c6e6239 |
| Port | Wispp's port 0.3.9, `dbc36a2`, its trace test | 8bc7534e8adc |

- **Port**: every input 3 to 7 times (some of the shifted pushes twice), because **the port does not repeat itself**. Its runs part in the last digits while he drops
  onto the road. Most values then stay within 0.05 %, but the quarter pipe, the carve and the ollie into the curve scatter by 1 to 20 %. CE does repeat, bit for
  bit (3 runs on the Skate 2 set and 2 on the Skate 1 set, each made twice). So a value is held against the port's lowest and highest, never against one run.
- Left out: port runs that began before the street was loaded (he fell through it or stood too low; `measure.py` now refuses them), and two pipe rides where he
  hung on the 4 cm step at the start and came 10 % slower.

### What matches, what is only close, what is not known

**Matches** = between the port's lowest and highest, or at most 0.5 % beside them; for Skate 1 at most 1 % beside its own formula. Neither is proof of the real games
(see the strengths at the top).

| Subject | Skate 2 set against the port | Skate 1 set against its own formula |
| --- | --- | --- |
| Ollie, height | **matches**: 0.42 m after 2 ticks of crouch to 1.16 m from 30 ticks on, at most 0.3 % off. The fastest single tick upwards is 3 to 4 % faster after 2 ticks of crouch, 1 % after 10, and 0.2 % slower from 20 on | not known: 0.43 to 1.18 m; the rise comes out of the crouch animation |
| Flips and shuvit | **matches**: turned 359.6, 360.2, 360.8 and 185.9 degrees, turning speeds the same; the fastest single tick upwards is 0.2 to 2.5 % slower | not known: 362.0, 358.8, 363.2 and 185.8 degrees, from the animations |
| Turn in an ollie | **matches** in speed, 476 degrees a second; **only close** in angle, 275.4 against 273.8 degrees | **matches**: 502 degrees a second against 501 worked out; 285.5 degrees against 288.5 worked out for the same 45 ticks (1 % less); since 2027-01-01 he is 44 ticks in the air and turns 284.1 |
| Pushes, one by one | **matches the game's rule; the port misses it**: ordinary push 2.18, 3.12, 4.07 m/s against 2.18, 3.12, 4.07 in the port with that rule (2.16, 3.25, 4.15 without); mongo 3.17, 5.26, 7.35 against 3.17, 5.26, 7.36 (3.05, 5.18, 7.32 without). "Which foot pushes", below | the speed asked for matches, 2.148 m/s; 2.16, 3.17, 3.98 ordinary and 2.00, 3.67, 5.24 mongo come out of the push clips |
| Push held | **matches**: 95 % of the top speed after 2.58 s in both; top 8.50 against 8.52 m/s | **matches**: no push above 8.5 m/s, measured 8.55 |
| Rolling out | **matches**: stops after 10.8 s and 68.3 m, like the port; 8.485, 7.015, 5.147 m/s 3, 6 and 10 s after the last input against 8.485, 6.997, 5.134 worked out | **matches**: 8.487, 7.016, 5.149 m/s against the same formula |
| Carve | **matches** at the game's own truck tightness, 0.3: radius 3.75 against 3.74 to 3.77 m full, 14.83 against 14.78 to 14.94 m at half stick. At 0.7, Skate 3's own, he turns wider: 3.96 and 17.08 m | not known: 4.03 m full, 18.9 m half, both still at 0.7 |
| Manual | **matches**: 14.92 degrees, held 14.55 s; wobble 1 % larger | **matches** in angle: 14.94 degrees against 15.0 worked out; wobble not known (the formula is what he steers for, the board follows with 0.60 degrees) |
| Powerslide, 5 s | **matches**: 10.78 m against 10.70 to 10.75 m | not known: 9.97 m, from 7.3 m/s |
| Drop of 3.2 m | **the fall matches** ("When a fall is planned", below), and so does the time in the air of 20 of 21 jumps, to the tick. A run that begins in the air ends 2 ticks earlier than in the port, 44 against 46, from 3, 6 and 9 m alike: that is how such a run starts, not how he falls | the rule matches: 44 ticks |
| Landings across the way he rides | **matches**: six landings, 11 to 73 degrees across, at most 0.2 degrees off | **matches**: up to 71 degrees across, no fall; the formula has none below 9 m/s |
| Kerb grind | **matches**: 50-50 for 2.05 s in both, 3.15 against 3.13 m/s lost a second; starts at 6.78 against 6.73 m/s. **Which jump locks matches** too, by the distance to the kerb where he takes off: up to 0.85 m, not from 0.97 m on, against 0.91 and 1.05 m ("Which jump finds the kerb", below) | not known: 50-50 at 0.8 and 1.1 m, 5-0 at 1.4 m, 1.30 to 1.33 s, 2.6 to 2.7 m/s lost a second |
| Quarter pipe, rolled | **matches** within the port's own scatter, since 2026-12-29: 1.30 to 1.34 m high against 1.29 to 1.33 m, gains 2.39 to 2.54 against 2.29 to 2.52 m/s; on average 1 cm higher (below) | not known: 0.70 m, gains 1.73 m/s (0.72 and 2.03 on 2026-12-29; one ride each) |
| Quarter pipe, pumped | **matches** within the port's own scatter: 1.63 to 1.70 m high against 1.63 to 1.68 m, gains 3.06 to 3.39 against 2.89 to 3.43 m/s; three of four rides lie in the port's range | not known: 0.83 m, gains 2.07 m/s (0.95 and 2.55 on 2026-12-29, 1.01 and 2.52 before; one ride each, so how much of it is the start is not known) |
| Ollie into the curve | not settled: rides on to 0.90 to 1.53 m against 1.15 to 1.40 m; both scatter (below) | not measured |
| Pop out of a revert (the glitch, `SKATE2_PHYSICS.md` row 44b) | **matches**, since 2026-12-26: 2.75, 1.88 and 0.51 m at three timings against 2.66, 1.85 and 0.51 m, the time in the air to one tick; a player's own clip, its sticks read off the video: 3.23 m and 82 ticks against 3.17 m and 81 | not known: the rule is Skate 1's own; 3.20, 1.97 and 0.50 m at the same three timings since 2027-01-01 (before, he fell at two of them) |
| Ollie onto a 26 degree bank | the impact is close: 1.88 against 1.84 m/s lost where both touch down at the same spot (one ride each). How far he rides on is not settled, 0.78 to 0.90 against 0.38 to 0.91 m: the flights scatter (below) | not measured |

**When a fall is planned** (read in the three programs, 2026-12-25). Skate 1, Skate 2, Skate 3 and all three sets here do the same. A fall starts as free fall (state 200).
Its first tick asks the planner where the paths end, and again every 7 ticks; the answer is read before the state of the next tick is chosen, and if the best path
ends in 0.25 s or later (`MinTimeForTrajectoryToBeValid`, the same in all three) the fall goes on as a planned one (201). A path that hits nothing counts as -1 s.

| | Skate 1 | Skate 2 | Skate 3 |
| --- | --- | --- | --- |
| Asks in the free fall, every 7 ticks | 826889D0 | 82B5B878 | 82D346C0 |
| Is there an answer, is it late enough | 82695008 | 82B8D120 | 82D68800 |
| Stored for the choice of the state | 8262FEE0, bit 0x1000 | 82BBD764, bit 0x400 | 82DB56A0, bit 0x400 |
| 200 to 201 on that bit | 8269D020 | 82BA2178 | 82D8ADE8 |

The port has the same rule. In the middle of its runs it goes from 200 to 201 after 1 tick at most, as CE does. Only a run that begins in the air plans later, after 8 or
15 ticks: two such runs are equal bit for bit for 8 ticks, and then the same question is answered in one and not in the other. So the answer hangs on something outside
the script; INFERRED: its street is still loading. **The 2 ticks do not come from that**: planned after 8 ticks he stands at tick 48, after 15 at tick 47, CE at 45.
Nor from the height (first tick on the ground; both programs let him fall over from 9 m and neither does from 6):

| Dropped from | 3 m | 6 m | 9 m |
| --- | --- | --- | --- |
| Skate 2 set | 45 | 64 | 79, falls over |
| Port | 47 or 48 | 66 | 81, falls over |

So the two programs start such a run differently, by 2 ticks; which part of the start does it is not known. No jump is touched by it: of 21 ollies, flips and turned
landings 20 last equally long in both, and the one into the curve 35 against 34 ticks.

**Getting off the board while he rolls** (`measure.py --only off-`; port 2026-12-25 with the clip rule, 44 of 48 rides, each once; the Skate 2 set 2026-12-27, exe `eb587a78`, all 36 beside
the wall and on the bank and 2 on flat road). **He falls with reason 29 as often as in the port: 7 of the 32 rides both have, against 7 of 32.**
One press of Y, both stances, the same places in San Vanelona for both programs: flat road; a wall met at 40 degrees; a bank of 26 degrees straight up. The question was
whether fall reason 29 (off the board in the air for more than 0.1 s, a wheel down, a foot against the board) is Skate 2's own there or a fault of the set. The port does it too:

| Port / set | rides | left the board into the air (502, here 501) | falls | of these with reason 29 |
| --- | --- | --- | --- | --- |
| Wall, 3, 5, 7 m/s, the rides both have | 17 / 17 | 11 / 11 | 4 / 4 | 3 / 2 |
| Bank, 3, 5, 7 m/s, the rides both have | 15 / 15 | 9 / 10 | 4 / 5 | 4 / 5 |
| **Wall and bank together** | 32 / 32 | 20 / 21 | 8 / 9 | **7 / 7** |
| The set's rides without a port ride (wall 1, bank 3) | - / 4 | - / 3 | - / 2 | - / 2 |
| Flat road, 2, 4, 8 m/s (the set only 8 m/s) | 12 / 2 | 6 / 2 | 0 / 0 | 0 / 0 |

| Port's falls | m/s at the press | he falls, ticks after leaving the board | reason |
| --- | --- | --- | --- |
| wall, regular, 5, 0 ticks late | 5.57 | 16 | 1 and 29 |
| wall, regular, 7, 0 | 7.96 | 12 | 1 |
| wall, goofy, 5, 0 | 5.26 | 8 | 29 |
| wall, goofy, 7, 0 | 7.31 | 10 | 1 and 29 |
| bank, regular, 7, 4 | 7.96 | 8 | 29 |
| bank, regular, 7, 8 | 5.25 | 8 | 29 |
| bank, goofy, 5, 4 | 5.17 | 10 | 29 |
| bank, goofy, 7, 4 | 7.35 | 8 | 29 |

| The set's falls | m/s at the press | he falls, ticks after leaving the board | reason | the port's ride |
| --- | --- | --- | --- | --- |
| wall, regular, 7, 0 ticks late | 7.96 | 9 | 29 | falls after 12, reason 1 |
| wall, goofy, 5, 4 | 5.26 | 1 | 27 | no fall |
| wall, goofy, 5, 8 | 5.26 | 1 | 27 | no fall |
| wall, goofy, 7, 0 | 7.35 | 8 | 1 and 29 | falls after 10, 1 and 29 |
| bank, regular, 5, 8 | 4.59 | 8 | 29 | steps straight onto his feet (4.17 m/s) |
| bank, regular, 7, 4 | 7.96 | 8 | 29 | falls after 8, 29 |
| bank, regular, 7, 8 | 5.51 | 8 | 29 | falls after 8, 29 |
| bank, goofy, 5, 0 | 5.17 | 8 | 29 | no fall |
| bank, goofy, 7, 0 | 7.31 | 8 | 29 | no fall |
| bank, goofy, 5, 8 | 4.77 | 8 | 29 | not ridden |
| bank, goofy, 7, 8 | 7.19 | 8 | 29 | not ridden |

- **Which single ride falls is not the same**: 23 of the 32 end alike (11 of those never reach the air state), three fall with reason 29 in both. The port does not repeat itself and rode each once, so only the count is a comparison.
- **Reason 27 is not a fault of the set: the port falls by it on the same ride started 6 cm further along** (settled 2026-12-27, below). In the rides above it is two of the set's 18 at the wall and none of the port's 17.
- The port's foot-on-board flag is set in all of its 26 rides through the air, from the first tick on, also on the flat road. There the foot is off the board
  again by the 6th tick, before the 0.1 s have passed, so nobody falls. Whenever all three hold at once he falls on the next tick (7 of 7).
- **The board loses speed in the tick he leaves it, in the port as well and without a wall**: on the flat road 3.80 to 2.03, 7.67 to 4.66 and (goofy) 7.07 to 4.26 m/s. The set lost 7.07 to 4.10 and
  4.64 to 2.63 in two of the four falls seen here before, 8 to 9 ticks after leaving the board; those came from other rides (University and San Vanelona, exe `28696c02`), so they are no pair with these.
  The same rides now: 7.67 to 4.65 and (goofy) 7.07 to 4.27 m/s on the flat road, on his feet after 16 and 18 ticks against 16 and 17.
- 18 of the 44, all but one of them below 4.1 m/s at the press, step straight onto their feet 27 ticks after the press and never pass the air state: no reason 29 there.
- Not ridden: the port's wall-goofy-7-8 and bank-goofy-3-8, 5-8, 7-8, and the set's other 10 on flat road.

**Reason 27 beside the wall** (2026-12-27, exe `eb587a78`; the port's tracing copy now prints what the rule reads, `SKATE2_TRACE_FALL_ANGLE`). On every tick in the air off the board Skate 2 reads one angle (82B6CE38): the way
his body flies against the way he faces, plus, fading out over the first 0.2 s, how far his hips were turned when he left the board. Over 120 degrees he falls. Goofy, 5.26 m/s, both rides that fell in the set, each from
five starts along the way; the angle on the first tick in the air:

| Off the board at tick | program | -6 cm | -3 cm | the start above | +3 cm | +6 cm |
| --- | --- | --- | --- | --- | --- | --- |
| 356 (4 ticks late) | port | 116 | 109 | 118 | 115 | **122, falls** |
| 356 | set | 66 | 80 | **144, falls** | 55 | 55 |
| 360 (8 ticks late) | port | 112 | 111 | 110 | 114 | 104 |
| 360 | set | 115 | 105 | **125, falls** | **124, falls** | 106 |

- **The hips are the same in both**: 53.9 degrees in all 13 port rides and in all 10 of the set's that do not fall (there worked out from how far he turns; a falling ride prints no turn). Goofy they add to a bounce off this
  wall, regular they work against it: regular from the same start reads 15 in the set, 54 in the port. On the flat, without a bounce, everybody reads 53 to 59. So a goofy bounce of 66 degrees is enough.
- **The formula is the same in both**: worked out again from the port's printed inputs it gives the port's angle on all 226 ticks, to 0.0001 rad.
- **What differs is the moment he meets the wall**, 351 to 353 in the port and 354 to 356 in the set (the board's flat speed jumps by over 0.8 m/s), so at tick 356 the set is still in the middle of the bounce or not in it
  yet: 55, 55. Counted from the hit they agree: 3 to 5 ticks after it the port reads 109 to 122 (its rides at 356), 4 to 6 ticks after it the set reads 105 to 125 (its rides at 360). The later hit comes from the
  run-up: at tick 345 the set is 4 to 5 cm behind the port, from the +3 and +6 cm starts 25 to 26 cm; the scatter of the pushes, as in the rides above.
- Falls: 1 of the port's 10, 3 of the set's 10. Too few to call one more often than the other. Not proven: that the hit itself pushes his body the same way in both on the same tick; no pair of rides meets the wall alike.

**Which jump finds the kerb** (2026-12-25, started 0.5 to 1.7 m beside it, 0.9 to 1.6 m in steps of 0.1; the port three times each, always the same answer). By the place
where he starts the two look different: the set locks from 0.5 to 0.9 m and at 1.4 m, the port from 0.5 to 1.2 m. By the place where he takes off one border, between 0.91 and 0.97 m, fits both:

| Metres from the kerb at the take-off | the farthest that locks | the nearest that does not |
| --- | --- | --- |
| Skate 2 set | 0.85 | 0.97 |
| Port | 0.91 | 1.05 |

What differs is the way there. After the drop at the start of the run the port's skater stands 0.5 degrees towards the kerb and is 0.25 to 0.35 m closer after three pushes, ours
stands 0.2 degrees away from it and ends between 0.02 m farther and 0.08 m closer. The lock at 1.4 m is no scatter either: there he turns 1.5 degrees on the spot before the first push (next paragraph), so he
takes off 0.83 m from the kerb. A jump that will lock is steered at the take-off, in both programs: started 0.9 m or more beside it, it leaves
the ground with 1.1 to 1.45 m/s towards the kerb, the others with 0.35 to 0.46.

**Which foot pushes** (2026-12-25, exe `d5127991`; the Skate 2 set with `--no-retail-camera`, because that build's Skate 2 camera ends the game in a straight fall; the physics is the same
bit for bit without it). A tap of 0.1 s at ticks 180, 250 and 320, speed in m/s after each. A regular skater's ordinary push is A, a goofy skater's is X; the other button is mongo.

| | Regular, A: ordinary | Goofy, X: ordinary | Regular, X: mongo | Goofy, A: mongo |
| --- | --- | --- | --- | --- |
| Skate 2 set | 2.182, 3.118, 4.071 | 2.045, 3.639, 3.934 | 3.064, 5.571, 7.964 | 3.174, 5.260, 7.352 |
| Port, 3 runs | 2.161 to 2.178, 3.251 to 3.261, 4.137 to 4.175 | 2.094 to 2.119, 3.453 to 3.641, 3.989 to 4.057 | 3.062, 5.572, 7.964 | 3.049, 5.183, 7.319 |
| Port with the clip rule below | 2.178, 3.118, 4.068 | 2.094, 3.641, 3.936 | 3.062, 5.572, 7.964 | 3.172, 5.260, 7.356 |
| Skate 3 | 2.268, 3.314, 4.099 | 1.963, 3.402, 3.982 | 2.936, 5.543, 7.846 | 2.971, 5.172, 7.366 |
| Skate 1 set | 2.140, 3.235, 4.221 | 2.041, 3.406, 3.989 | 1.961, 4.660, 7.633 | 1.995, 3.669, 5.244 |
| Clips | `R_PUSHLSP_*_INTO`, `CYC1`, `CYC2` | the same | `R_PUSHLSP_*_MONGO_*` | the same |
| Force, ticks after the first press: Skate 2 set | 17, 19 to 24 | 17, 19 to 24 | 30 to 34, 37, 38 | 31 to 34, 37, 39 |
| Port | 17, 19 to 24 | 17, 19 to 21, 23, 24 | 30 to 34, 37, 38 | 31 to 34, 37, 38; with the clip rule 39 instead of 38 |
| Ticks that add speed: Skate 3 | 17 to 26, 28, 29 | 17 to 24, 26, 28 | 32 to 35, 38 | 32 to 35, 38 |
| Skate 1 set | 17 to 29 | 17 to 28 | 31 to 38 | 31 to 38 |

- **The ordinary push is weaker than the mongo push in the port and in stock Skate 3 too**, so 2.2 against 3.1 m/s is no fault of the set. On the Skate 1 set that begins with the second push.
  Both ask for the same 2.148 m/s at first. But the board gets the speed at which the clip moves the skater while the
  foot is down, at most 1.5 m/s a tick: the ordinary clip ends at 2.1 to 2.2 m/s, the mongo clip at 3.3 to 3.4 (port's log, `animation_speed`). Skate 1's mongo push gains evenly and ends at 1.96 to 2.00 m/s.
- **First difference to the port**: the second push of the regular skater. `B_PUSH_INTO` runs 0.0044 s past its end on tick 269; here that rest is dropped, in the port it is not. `B_PUSH_CYC2` then
  starts on tick 279 here and 278 there, and the speed parts at tick 273 (2.320 against 2.297 to 2.305) and 274 (2.321 against 3.08 to 3.16). It is the known fault of the port, in
  `actor_animation_tree_time.rs`: Skate 2's clip reader stops at the clip's end (82384368; `SKATE2_PHYSICS.md`, "One press"). **PROVEN by switching it**: with that one line in a copy of the
  port three of its four rows become ours. Nothing to change in Community Edition.
- The first goofy X push still differs by 0.05 to 0.07 m/s. INFERRED, the same rule: the rest is dropped when a mix changes by 0.0001 or more in that tick. At tick 197 his gentle mix changed by
  0.000128 here and 0.000028 in the port.
- Other pauses, 62 to 77 ticks: the regular skater's second push is 3.114 to 3.118 here, 3.248 to 3.252 in the port, 3.115 to 3.258 in the port with the rule. Skate 1 set, mongo: regular 4.38 to 4.66 and
  7.48 to 7.67, goofy 3.67 to 3.68 and 5.21 to 5.40 (77 not ridden); at 62 ticks the regular skater's third press was not taken.
- **Why regular and goofy differ: the games mix up their own two tables.** The graph picks the clip by whether he is mirrored, but the table with the clips' lengths and speeds by the pushing foot and
  whether he rides switch (left foot and not switch, or right foot and switch: ordinary; else mongo). A regular skater is mirrored and not in switch, so his ordinary push gets the mongo table and his mongo push
  the ordinary one. Read in Skate 2 (82AAE614 to 82AAE674), Skate 3 (82BAD37C to 82BAD3DC) and the Skate 1 source (`ComputeTargetCoefsFromSpeedAndStrength`), and seen in the port's log: at 3.062 m/s its mixes are
  0.6281 and 0.7243, the ordinary table's to four digits. All sets here do it too. It is theirs, so it stays.

**A standing skater who turns on the spot** (2026-12-25, exe `d5127991`, starts a few millimetres apart along the kerb: 17 in the port, 10 each here). It is the place, not a set.
Where he stands a joint between two road triangles runs under the board. While one back wheel is on it (skater between z 334.94 and 334.98) that wheel gets two contact points,
mostly under 5 mm apart, and he turns as he rolls; 4 cm away he does not. Every program does it, stock Skate 3 too:

| | Turns after it has set him down, at most | Fastest | Of the starts |
| --- | --- | --- | --- |
| Stock Skate 3 | 2.7 degrees | 3.9 degrees a second | 4 of 10 |
| Port | 2.5 degrees | 5.1 | 7 of 17 |
| Skate 2 set | 4.1 degrees | 3.1 | 5 of 10 |
| Skate 1 set | 4.7 degrees, 1.9 of them the slow turn below | 6.1 | 4 of 10 |

Which start meets the joint is chance: 87 ticks after the start his idle pose lets the board roll at 0.013 to 0.020 m/s, forwards from one start and backwards from the next.
At the first start measured the Skate 2 set rolled onto the joint, stock and the port away from it; that looked like a fault of the set. That the doubled contact is what turns him is
INFERRED: he turned in none of the ticks far from the joint, and in 520 of the 606 turning ticks of the Skate 2 set and stock the wheel had both points.
**The Skate 1 set also turns by itself everywhere**, 0.26 degrees a second on the 6 starts beside the joint. That is known and Skate 1's own: its machine code turns the same way on the same ticks
(`SKATE1_PHYSICS.md`, "The board turns by itself").

**Truck tightness** is the player's own setting in all three games (Create-A-Skater, 0 to 1). Only the value it starts with differs. Since 2026-12-25 the Skate 1 and
Skate 2 sets have their own trucks and wheels in Edit Skater > Other Physics, which start at these values (section 4: the Skate 2 carve at 0.3, the Skate 1 carve still at 0.7):

| | Skate 1 | Skate 2 | Skate 3 |
| --- | --- | --- | --- |
| A new skater, a player's entry after a reset | 0.3 (823195A0; the new skater from the source, `be_cac.cpp`) | 0.3 (8249AC1C, 8246B8F4) | 0.7 (8253D4BC) |
| The player's value goes to the physics | 8241557C | 823866B8 | 82593988 |
| A skater the game steers | 0.3 (824155B8) | 0.3 (823866F4) | 0.7 (82593640) |

Wheel hardness starts at 0.7 in all three.

No falls: none of the landings, pipe rides or manuals ends in one, in any column, before or after.

### The quarter pipe after row 49 (`SKATE2_PHYSICS.md`)

Row 49 (the body's place turned with the skater, not with the board) does what it should. Degrees from upright by ticks after the foot of the wall, one pumped ride each:

| Tick | 6 | 10 | 16 | 20 | 24 | 32 | 40 | 48 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| skater, before | 1.6 | 2.4 | 5.7 | 10.8 | 21.6 | 40.8 | 54.3 | 64.3 |
| skater, now | 2.2 | 5.1 | 11.8 | 19.0 | 25.7 | 37.0 | 48.9 | 55.7 |
| skater, port (one ride) | 1.8 | 4.4 | 12.8 | 20.7 | 27.1 | 37.8 | 48.0 | 55.6 |

One ride is not enough here: from starts 1 cm apart the pumped height of the same exe changes by up to 9 cm. So before, now and the port each rode from four starts 1 cm
apart, and where he reached the wall some ticks sooner (he rolls off a small step at the start) the crouch was let go as many ticks sooner:

| On four starts | Before | Now | Port |
| --- | --- | --- | --- |
| board against the port's on the way up, rolled: degrees off at most | 9.3 to 10.2 | 0.8 to 1.6 | |
| the same, pumped | 7.0 to 9.9 | 1.6 to 2.3 | |
| back axle further off the wall than the port's, at most, rolled | 73 to 77 mm | 3 to 10 mm | |
| the same, pumped | 52 to 68 mm | 6 to 21 mm | |
| highest point, rolled | 1.34 to 1.37 m | 1.33 to 1.35 m | 1.29 to 1.32 m |
| gain, rolled | 2.47 to 2.51 m/s | 2.50 to 2.57 m/s | 2.29 to 2.47 m/s |
| highest point, pumped | 1.67 to 1.70 m | 1.63 to 1.72 m | 1.63 to 1.68 m |
| gain, pumped | 3.11 to 3.36 m/s | 2.89 to 3.19 m/s | 2.89 to 3.43 m/s |

So row 49 puts the skater and the board right, but the height hardly moves: rolled he still comes 2 to 6 cm higher than in the port, pumped the two ranges overlap. The
"1.53 m against 1.43 m" of earlier notes came from another release of the crouch and one ride each. What is left of the rolled height was one tick in the lean, found on 2026-12-29:

**The lean one tick late** (row 58 of `SKATE2_PHYSICS.md`). The up he leans to was the board's of the tick before. In order, metres high / m/s gained, by start:

| Start | Rolled, set | Rolled, port | Pumped, set | Pumped, port |
| --- | --- | --- | --- | --- |
| -1 cm | 1.336 / 2.507 | 1.298 / 2.384 | 1.703 / 3.055 | 1.681 / 3.087 |
| 0 cm | 1.328 / 2.541 | 1.297 / 2.348 | 1.671 / 3.348 | 1.645 / 2.956 |
| +1 cm | 1.309 / 2.416 | 1.314 / 2.453 | 1.664 / 3.385 | 1.661 / 2.992 |
| +2 cm | 1.315 / 2.513 | 1.288 / 2.287 | 1.630 / 3.263 | 1.629 / 2.890 |
| +3 cm | 1.317 / 2.497 | 1.306 / 2.448 | | |
| +4 cm | 1.307 / 2.390 | 1.316, 1.327 / 2.454, 2.524 | | |
| +5 cm | 1.296 / 2.412 | 1.307 / 2.465 | | |

The port is not the same to the bit from one ride to the next (+4 cm twice), and the start decides more than the program: the same start is not the same place at the wall. What is left on average, 1 cm, is less than that.

**The landing fix (`3bc35de4`) had not taken it away** (2026-12-27, exe `eb587a78`, before row 58): all eight rides from the four starts are the same bit for bit as in "Now". It cannot reach the height: the fix works in
planned flights (state 201), and up to the highest point he is on his wheels in every ride, in the port too. By start, metres high / m/s gained:

| Start | Rolled, set | Rolled, port | Pumped, set | Pumped, port |
| --- | --- | --- | --- | --- |
| 0 cm | 1.333 / 2.573 | 1.297 / 2.348 | 1.630 / 2.892 | 1.645 / 2.956 |
| -1 cm | 1.353 / 2.516 | 1.298 / 2.384 | 1.719 / 3.105 | 1.681 / 3.087 |
| +1 cm | 1.334 / 2.525 | 1.314 / 2.453 | 1.679 / 3.142 | 1.661 / 2.992 |
| +2 cm | 1.333 / 2.499 | 1.288 / 2.287 | 1.648 / 3.185 | 1.629 / 2.890 |

One more difference, about 200 ticks after the highest point: rolled, the set is off the ground for 10 and 8 ticks from two of the starts (-1 and +1 cm), the port from none; pumped the set from all four
(16 to 19 ticks), the port from three (10 to 17).

### Landings and the board's own offset (Skate 2 set)

`--board-offset-trace`: after an ollie the game's landing offset lifts the animated board straight up, by 19 to 29 cm at its most (2 to 7 ticks after touchdown), over 1 cm for 11 to 17
ticks; 37 cm for 27 ticks after the 3.2 m drop, 1 to 4 cm for 2 or 3 ticks when he leaves a grind or a wall. On the ground it never turns the board (0.00
degrees); on a grind it lifts 20 to 21 cm for 38 ticks and turns it by 5 to 6 degrees. CE leaves this offset
out of the next reckoning (the `shortcut:` beside `record_com_to_deck` in `graph_skater.cpp`). It is larger than the 1 cm that s12-skate2 set as its limit, so the ten
ticks after touchdown were compared with the port:
- On flat ground ours and the port stay together: 19 landings touch down in the same tick, and the board's height differs by at most 1.1 mm and its tilt by at
  most 0.8 degrees. The one exception is the full spin (6.6 mm, 2.8 degrees in the first ticks), and there the two boards already come down 4 cm apart; two ticks
  later they are within 0.3 degrees again. So nothing on flat ground asks for the offset.
- In the curve of the pipe nothing can be said: an ollie that comes down there rides on to 0.90 to 1.53 m in ours (pop at 5 different ticks) and to 1.15 to 1.40 m in the
  port (pop at 3 ticks, 7 runs). Both scatter too much for one ride to prove a fault. With the landing fix (exe `eb587a78`) the five are the same bit for bit.
- On the 26 degree bank of San Vanelona (2026-12-27, exe `eb587a78`, each ridden once), started 14.0, 14.5 and 15.0 m before its foot; set / port:

  | Start | touches down, m up the bank | m/s 1, 5 and 20 ticks later | rides on to, m |
  | --- | --- | --- | --- |
  | 14.0 m | 0.261 / 0.364 | 3.202, 2.944, 1.855 / 3.391, 3.051, 1.908 | 0.779 / 0.911 |
  | 14.5 m | -0.002 / 0.048 | 3.663, 3.505, 3.125 / 2.146, 2.136, 1.614 | 0.899 / 0.380 |
  | 15.0 m | 0.024 / 0.023 | 3.457, 3.387, 2.815 / 3.136, 3.076, 2.660 | 0.808 / 0.711 |

  Only the 15.0 m pair touches at the same spot (5 mm apart). There the impact takes 1.88 m/s of the speed along in the set and 1.84 in the port; the set is 0.37 m/s faster along already in the air (5.17 against
  4.80), and that is the 10 cm. But the start alone changes the speed of the flight by 1 m/s in both programs (17 ticks after the pop 5.21, 4.19 and 5.27 m/s in the set, 5.32, 4.27 and 4.87 in the port), so one pair
  proves no fault. At 14.5 m the set touches at the very foot and the port just above it: no pair either.
- In all three the set takes off 29 to 32 cm further back at the same tick. 5 cm of that he already stands further back before he pushes; the rest comes from the first push: 3.05 m/s in the set, 3.17 in the port with the clip rule, so 5.17 against 5.26 before the bank. Tick by tick the
  set's push is the one the port gives without the rule, and the set itself gives both on the road, 3.17 or 3.05 by the tick of the press ("one push, 4 and 6 ticks later" below). INFERRED, as for the goofy X push: whether
  the rest of the clip is dropped hangs on a tiny change of the mix in that tick.
- The landing fix does run in these landings (`SKATE3_TRACE_PUMP=1`, one landing in the curve and the 14.0 m one, each on the exe before the fix and on `eb587a78`): on the tick he touches down the body measures
  0.930 m over the board instead of 0.939 in the curve, 0.876 instead of 0.930 on the bank. No pump starts from that. In the curve nothing else changes; on the bank he rides on to 0.779 instead of 0.777 m.

### What moved since 5f2fc43e

- Skate 2 set: 13 of 162 values by more than 0.1 %, six of them on the quarter pipe. Pushes, ollies, flips, spin, manual, grinds and falls did not move.
- Skate 1 set: 56 of 162 values, nearly all by under 1 %. Every run parts from the old one in tick 1, while he drops onto the road, which fits rows 101 to 103 of
  `SKATE1_PHYSICS.md` (how the ground is found); which row moves which value was not taken apart. The larger ones: ollie after 2 ticks of crouch 0.413 to 0.421 m,
  kickflip 1.154 to 1.164 m, pipe rolled 0.729 to 0.716 m (gain 1.93 to 1.71 m/s), pumped 0.956 to 1.008 m, the ollie turned for 26 ticks comes down one tick later and
  so at 11 degrees instead of 17. The pipe values are one ride each, and one ride moves by centimetres with its start (see the Skate 2 set above), so they prove no change.

### Every value

The Skate 1 column is the pass of 2027-01-01, the other columns that of 2026-12-25. Against its own pass of 2026-12-25 the Skate 1 set rises 1 to 2 % higher in every ollie and flip and comes
down up to one tick earlier; the carve is tighter and the quarter pipe lower. Which of the changes in between moved which value was not taken apart.

One ride of the sets against the port's lowest and highest; for the quarter pipe the four starts above count, not these rows. "inside" = within the port's range.
A dash = the run has no such value (he does not lock onto the kerb, or the run was not made). "locks" 1 = yes; states 401 = 50-50, 403 = 5-0.
The carve of the Skate 2 set is ridden at truck tightness 0.3, as the port's (2026-12-25, later; same exe, a saved goofy skater with that one value). At 0.7 it gives radius 3.958 and 17.08 m,
turn 103.1 and 24.4 degrees a second, bit for bit the ride without a saved skater. The Skate 1 and Skate 3 columns are at 0.7.
Reading aid: the Skate 1 set rolls slower into the pipe and the powerslide because its pushes are slower, so those rows are not the same ride at another physics.

| Input | Skate 1 set | Skate 2 set | Port (Skate 2), lowest to highest | Skate 2 set against the port | Skate 3 |
| --- | --- | --- | --- | --- | --- |
| standing ollie, crouch 2: rise m | 0.4286 | 0.4196 | 0.4183 | +0.3 % | 0.8003 |
| standing ollie, crouch 2: up speed m/s | 2.111 | 2.121 | 2.038 | +4.1 % | 3.576 |
| standing ollie, crouch 2: air ticks | 29 | 29 | 29 | inside | 45 |
| standing ollie, crouch 10: rise m | 0.8857 | 0.8744 | 0.8737 | +0.1 % | 1.012 |
| standing ollie, crouch 10: up speed m/s | 3.641 | 3.69 | 3.652 | +1.0 % | 4.149 |
| standing ollie, crouch 10: air ticks | 39 | 39 | 39 | inside | 44 |
| standing ollie, crouch 20: rise m | 1.17 | 1.156 | 1.156 | inside | 1.156 |
| standing ollie, crouch 20: up speed m/s | 4.92 | 4.967 | 4.977 | -0.2 % | 4.966 |
| standing ollie, crouch 20: air ticks | 45 | 45 | 45 | inside | 45 |
| standing ollie, crouch 30: rise m | 1.176 | 1.158 | 1.159 | inside | 1.158 |
| standing ollie, crouch 30: up speed m/s | 4.971 | 5.048 | 5.058 to 5.059 | -0.2 % | 5.048 |
| standing ollie, crouch 30: air ticks | 45 | 45 | 45 | inside | 45 |
| standing ollie, crouch 45: rise m | 1.177 | 1.16 | 1.16 | inside | 1.16 |
| standing ollie, crouch 45: up speed m/s | 4.973 | 5.052 | 5.062 | -0.2 % | 5.052 |
| standing ollie, crouch 45: air ticks | 45 | 45 | 45 | inside | 45 |
| standing ollie, crouch 60: rise m | 1.177 | 1.16 | 1.16 | inside | 1.16 |
| standing ollie, crouch 60: up speed m/s | 4.975 | 5.052 | 5.062 | -0.2 % | 5.051 |
| standing ollie, crouch 60: air ticks | 45 | 45 | 45 | inside | 45 |
| rolling ollie, crouch 2: rise m | 0.4297 | 0.4192 | 0.4179 | +0.3 % | 0.7998 |
| rolling ollie, crouch 2: up speed m/s | 2.112 | 2.107 | 2.047 | +3.0 % | 3.563 |
| rolling ollie, crouch 2: air ticks | 29 | 28 | 28 | inside | 44 |
| rolling ollie, crouch 30: rise m | 1.175 | 1.158 | 1.158 | -0.1 % | 1.159 |
| rolling ollie, crouch 30: up speed m/s | 4.986 | 5.042 | 5.054 | -0.2 % | 5.047 |
| rolling ollie, crouch 30: air ticks | 44 | 43 | 43 | inside | 43 |
| rolling ollie, crouch 60: rise m | 1.176 | 1.159 | 1.16 | inside | 1.16 |
| rolling ollie, crouch 60: up speed m/s | 4.99 | 5.048 | 5.06 | -0.2 % | 5.053 |
| rolling ollie, crouch 60: air ticks | 44 | 43 | 43 | inside | 43 |
| Kickflip: rise m | 1.183 | 1.153 | 1.153 | inside | 1.152 |
| Kickflip: up speed m/s | 4.497 | 3.842 | 3.941 | -2.5 % | 3.842 |
| Kickflip: air ticks | 44 | 43 | 43 | inside | 43 |
| Kickflip: ticks from the flick to the air | 14 | 14 | 14 | inside | 14 |
| Kickflip: flip turned deg | 362 | 359.6 | 359.6 | inside | 359.6 |
| Kickflip: flip rate deg/s (5 to 95 %) | 887.1 | 896.4 | 896.4 | inside | 896.4 |
| Kickflip: flip caught, ticks after the flick | 36 | 36 | 36 | inside | 36 |
| Heelflip: rise m | 1.146 | 1.132 | 1.132 | inside | 1.134 |
| Heelflip: up speed m/s | 5.621 | 4.545 | 4.562 to 4.563 | -0.4 % | 4.545 |
| Heelflip: air ticks | 44 | 44 | 44 | inside | 44 |
| Heelflip: ticks from the flick to the air | 14 | 14 | 14 | inside | 14 |
| Heelflip: flip turned deg | 358.8 | 360.2 | 360.2 | inside | 360.2 |
| Heelflip: flip rate deg/s (5 to 95 %) | 871.9 | 882.4 | 882.3 to 882.4 | inside | 882.3 |
| Heelflip: flip caught, ticks after the flick | 37 | 37 | 37 | inside | 37 |
| PopShuvit: rise m | 1.15 | 1.146 | 1.145 | inside | 1.147 |
| PopShuvit: up speed m/s | 4.246 | 4.438 | 4.526 | -2.0 % | 4.441 |
| PopShuvit: air ticks | 45 | 46 | 46 | inside | 46 |
| PopShuvit: ticks from the flick to the air | 15 | 15 | 15 | inside | 15 |
| PopShuvit: shuvit turned deg | 185.8 | 185.9 | 185.9 to 186 | inside | 185.9 |
| PopShuvit: shuvit rate deg/s (5 to 95 %) | 486.2 | 487 | 486.9 to 487 | inside | 487 |
| PopShuvit: shuvit caught, ticks after the flick | 33 | 34 | 34 | inside | 34 |
| 360Flip: rise m | 1.078 | 1.049 | 1.05 | inside | 1.052 |
| 360Flip: up speed m/s | 3.919 | 3.601 | 3.607 to 3.611 | -0.2 % | 3.613 |
| 360Flip: air ticks | 45 | 44 | 44 | inside | 44 |
| 360Flip: ticks from the flick to the air | 16 | 16 | 16 | inside | 16 |
| 360Flip: flip turned deg | 363.2 | 360.8 | 360.8 | inside | 360.8 |
| 360Flip: flip rate deg/s (5 to 95 %) | 834 | 857.1 | 857 | inside | 857.1 |
| 360Flip: flip caught, ticks after the flick | 43 | 43 | 43 | inside | 43 |
| 360Flip: shuvit turned deg | 358.1 | 358.5 | 358.5 | inside | 358.5 |
| 360Flip: shuvit rate deg/s (5 to 95 %) | 636.1 | 638.7 | 638.6 to 638.7 | inside | 638.6 |
| 360Flip: shuvit caught, ticks after the flick | 44 | 44 | 44 | inside | 44 |
| regular, A, ordinary: speed after push 1 m/s (`d5127991`) | 2.159 | 2.182 | 2.161 to 2.178 | +0.2 % | 2.268 |
| regular, A, ordinary: speed after push 2 m/s | 3.165 | 3.118 | 3.251 to 3.261 | -4.1 % | 3.314 |
| regular, A, ordinary: speed after push 3 m/s | 3.981 | 4.071 | 4.137 to 4.175 | -1.6 % | 4.099 |
| goofy, X, ordinary: speed after push 1 m/s | 2.043 | 2.045 | 2.094 to 2.119 | -2.3 % | 1.963 |
| goofy, X, ordinary: speed after push 2 m/s | 3.406 | 3.639 | 3.453 to 3.641 | inside | 3.402 |
| goofy, X, ordinary: speed after push 3 m/s | 3.996 | 3.934 | 3.989 to 4.057 | -1.4 % | 3.982 |
| regular, X, mongo: speed after push 1 m/s | 1.933 | 3.064 | 3.062 | +0.1 % | 2.936 |
| regular, X, mongo: speed after push 2 m/s | 4.628 | 5.571 | 5.572 | inside | 5.543 |
| regular, X, mongo: speed after push 3 m/s | 7.621 | 7.964 | 7.964 | inside | 7.846 |
| goofy, A, mongo: speed after push 1 m/s | 1.996 | 3.174 | 3.049 to 3.05 | +4.1 % | 2.971 |
| goofy, A, mongo: speed after push 2 m/s | 3.666 | 5.26 | 5.181 to 5.183 | +1.5 % | 5.172 |
| goofy, A, mongo: speed after push 3 m/s | 5.242 | 7.352 | 7.317 to 7.319 | +0.4 % | 7.366 |
| goofy, A, mongo: speed after push 4 m/s | 7.314 | 8.502 | 8.5 to 8.501 | inside | 8.501 |
| goofy, A, mongo: speed after push 5 m/s | 8.5 | 8.502 | 8.501 | inside | 8.504 |
| roll-out: speed at start m/s | 8.495 | 8.497 | 8.497 to 8.498 | inside | 8.502 |
| roll-out: speed after 5 s m/s | 6.982 | 6.983 | 6.984 | inside | 6.987 |
| roll-out: speed after 10 s m/s | 1.575 | 1.577 | 1.577 to 1.578 | -0.1 % | 4.693 |
| roll-out: speed after 20 s m/s | 0 | 0 | 0 | inside | 1.887 |
| roll-out: seconds to stop | 10.75 | 10.77 | 10.75 to 10.77 | inside | 31.78 |
| roll-out: metres | 68.29 | 68.29 | 68.3 | inside | 111.3 |
| one push, 1 ticks later: speed m/s | 1.994 | 3.175 | 3.046 | +4.2 % | - |
| one push, 2 ticks later: speed m/s | 1.993 | 3.174 | 3.049 | +4.1 % | - |
| one push, 3 ticks later: speed m/s | 1.995 | 3.174 | 3.05 | +4.1 % | - |
| one push, 4 ticks later: speed m/s | 1.995 | 3.048 | 3.048 to 3.049 | inside | - |
| one push, 5 ticks later: speed m/s | 1.996 | 3.173 | 3.05 | +4.0 % | - |
| one push, 6 ticks later: speed m/s | 1.996 | 3.05 | 3.049 | inside | - |
| top speed, push held m/s | 8.553 | 8.504 | 8.522 | -0.2 % | 8.511 |
| push held: seconds to 95 % | 1.633 | 2.583 | 2.583 | inside | 1.633 |
| carve-full: speed m/s | 5.66 | 7.091 | 7.086 to 7.088 | +0.1 % | 7.172 |
| carve-full: radius m | 4.032 | 3.748 | 3.736 to 3.765 | inside | 4.064 |
| carve-full: turn deg/s | 80.42 | 108.4 | 107.9 to 108.7 | inside | 101.1 |
| carve-half: speed m/s | 5.784 | 7.272 | 7.267 to 7.269 | +0.0 % | 7.331 |
| carve-half: radius m | 18.93 | 14.83 | 14.78 to 14.94 | inside | 17.05 |
| carve-half: turn deg/s | 17.51 | 28.1 | 27.88 to 28.19 | inside | 24.64 |
| spin ollie: rise m | 1.119 | 1.1 | 1.1 | inside | 1.101 |
| spin ollie: up speed m/s | 4.891 | 4.949 | 4.959 | -0.2 % | 4.952 |
| spin ollie: air ticks | 44 | 44 | 44 | inside | 44 |
| spin: turned in the air deg | 284.1 | 275.4 | 273.8 | +0.6 % | 279.2 |
| spin: peak rate deg/s (over 5 ticks) | 502.2 | 476.2 | 476.3 | inside | 478.3 |
| manual: ticks to lift | 25 | 27 | 27 | inside | 28 |
| manual: held s | 14.58 | 14.55 | 14.55 | inside | 14.53 |
| manual: angle deg | 14.95 | 14.92 | 14.92 | inside | 14.93 |
| manual: wobble deg (rms) | 0.597 | 0.7657 | 0.7582 to 0.7589 | +0.9 % | 0.7651 |
| manual: bailed | 0 | 0 | 0 | inside | 0 |
| powerslide: speed at start m/s | 7.313 | 8.5 | 8.497 to 8.498 | inside | 8.498 |
| powerslide: metres, not stopped | 9.971 | 10.78 | 10.7 to 10.75 | +0.3 % | 11.22 |
| powerslide: seconds | 5 | 5 | 5 | inside | 5 |
| drop: height m | 3.212 | 3.211 | 3.206 | +0.2 % | 3.211 |
| drop: ticks to the ground | 44 | 44 | 46 | -4.3 % | 44 |
| drop: fastest fall m/s | 10.33 | 10.33 | 10.54 | -2.0 % | 10.33 |
| drop: lowest under rest m | 0.02001 | 0.009548 | 0.02159 | -55.8 % | 0.009392 |
| land-4: rise m | 1.171 | 1.146 | 1.146 | -0.1 % | 1.149 |
| land-4: up speed m/s | 4.846 | 4.865 | 4.876 to 4.877 | -0.2 % | 4.872 |
| land-4: air ticks | 44 | 43 | 43 | inside | 43 |
| land-4: deck off the travel line at landing deg | 3.523 | 72.85 | 72.81 to 72.82 | inside | 71.72 |
| land-4: bailed | 0 | 0 | 0 | inside | 0 |
| land-8: rise m | 1.167 | 1.14 | 1.141 | -0.1 % | 1.143 |
| land-8: up speed m/s | 4.854 | 4.874 | 4.886 to 4.887 | -0.2 % | 4.882 |
| land-8: air ticks | 44 | 43 | 43 | inside | 43 |
| land-8: deck off the travel line at landing deg | 5.048 | 43.07 | 43 to 43.1 | inside | 43.69 |
| land-8: bailed | 0 | 0 | 0 | inside | 0 |
| land-12: rise m | 1.159 | 1.133 | 1.133 | -0.1 % | 1.136 |
| land-12: up speed m/s | 4.854 | 4.874 | 4.886 to 4.887 | -0.2 % | 4.882 |
| land-12: air ticks | 44 | 43 | 43 | inside | 43 |
| land-12: deck off the travel line at landing deg | 24.58 | 15.96 | 15.56 to 15.87 | +0.5 % | 18.35 |
| land-12: bailed | 0 | 0 | 0 | inside | 0 |
| land-16: rise m | 1.148 | 1.121 | 1.122 | inside | 1.123 |
| land-16: up speed m/s | 4.854 | 4.874 | 4.886 | -0.2 % | 4.882 |
| land-16: air ticks | 44 | 43 | 43 | inside | 43 |
| land-16: deck off the travel line at landing deg | 67.94 | 10.95 | 10.81 | +1.2 % | 11.66 |
| land-16: bailed | 0 | 0 | 0 | inside | 0 |
| land-20: rise m | 1.131 | 1.104 | 1.104 | inside | 1.106 |
| land-20: up speed m/s | 4.854 | 4.874 | 4.886 to 4.887 | -0.2 % | 4.882 |
| land-20: air ticks | 44 | 43 | 43 | inside | 43 |
| land-20: deck off the travel line at landing deg | 53.61 | 32.12 | 32.05 to 32.06 | +0.2 % | 35.91 |
| land-20: bailed | 0 | 0 | 0 | inside | 0 |
| land-26: rise m | 1.121 | 1.093 | 1.093 | -0.1 % | 1.095 |
| land-26: up speed m/s | 4.854 | 4.874 | 4.886 | -0.2 % | 4.882 |
| land-26: air ticks | 44 | 44 | 44 | inside | 44 |
| land-26: deck off the travel line at landing deg | 14.72 | 42.61 | 42.44 | +0.4 % | 46.11 |
| land-26: bailed | 0 | 0 | 0 | inside | 0 |
| grind, kerb 0.5 m aside: locks | 0 | 1 | 1 | inside | 1 |
| grind, kerb 0.5 m aside: state it locks in | - | 401 | 401 | inside | 401 |
| grind, kerb 0.5 m aside: speed at start m/s | - | 6.778 | 6.728 | +0.7 % | 6.828 |
| grind, kerb 0.5 m aside: speed at end m/s | - | 0.3291 | 0.3121 | +5.4 % | 0.319 |
| grind, kerb 0.5 m aside: seconds | - | 2.05 | 2.05 | inside | 2.05 |
| grind, kerb 0.5 m aside: speed loss m/s per second | - | 3.146 | 3.13 | +0.5 % | 3.175 |
| grind, kerb 0.8 m aside: locks | 1 | 1 | 1 | inside | 1 |
| grind, kerb 0.8 m aside: state it locks in | 401 | 401 | 401 | inside | 403 |
| grind, kerb 0.8 m aside: speed at start m/s | 4.554 | 6.78 | 6.741 | +0.6 % | 6.821 |
| grind, kerb 0.8 m aside: speed at end m/s | 1.157 | 0.3291 | 0.315 | +4.5 % | 0.3186 |
| grind, kerb 0.8 m aside: seconds | 1.3 | 2.05 | 2.05 | inside | 2.067 |
| grind, kerb 0.8 m aside: speed loss m/s per second | 2.613 | 3.147 | 3.135 | +0.4 % | 3.146 |
| grind, kerb 1.1 m aside: locks | 1 | 0 | 1 | -100.0 % | 0 |
| grind, kerb 1.1 m aside: state it locks in | 401 | - | 401 | not both | - |
| grind, kerb 1.1 m aside: speed at start m/s | 4.517 | - | 6.76 | not both | - |
| grind, kerb 1.1 m aside: speed at end m/s | 1.154 | - | 0.3213 | not both | - |
| grind, kerb 1.1 m aside: seconds | 1.3 | - | 2.05 | not both | - |
| grind, kerb 1.1 m aside: speed loss m/s per second | 2.587 | - | 3.141 | not both | - |
| grind, kerb 1.4 m aside: locks | 1 | 1 | 0 | +1 | 0 |
| grind, kerb 1.4 m aside: state it locks in | 403 | 403 | - | not both | - |
| grind, kerb 1.4 m aside: speed at start m/s | 4.671 | 6.767 | - | not both | - |
| grind, kerb 1.4 m aside: speed at end m/s | 1.104 | 0.3226 | - | not both | - |
| grind, kerb 1.4 m aside: seconds | 1.333 | 2.05 | - | not both | - |
| grind, kerb 1.4 m aside: speed loss m/s per second | 2.675 | 3.144 | - | not both | - |
| grind, kerb 1.7 m aside: locks | 0 | 0 | 0 | inside | 0 |
| pipe, rolled: comes back down | 1 | 1 | 1 | inside | 1 |
| pipe, rolled: speed on the flat before m/s | 4.041 | 5.161 | 5.166 to 5.176 | -0.1 % | 5.167 |
| pipe, rolled: speed on the flat after m/s | 5.767 | 7.734 | 7.513 to 7.648 | +1.1 % | 9.085 |
| pipe, rolled: gain m/s | 1.726 | 2.573 | 2.348 to 2.472 | +4.1 % | 3.918 |
| pipe, rolled: highest over the flat m | 0.7033 | 1.333 | 1.297 to 1.317 | +1.2 % | 1.344 |
| pipe, rolled: bailed | 0 | 0 | 0 | inside | 0 |
| land-pipe: rise m | 1.175 | 0.9977 | 0.9776 to 0.9777 | +2.0 % | 0.9785 |
| land-pipe: up speed m/s | 4.978 | 4.474 | 4.416 | +1.3 % | 4.409 |
| land-pipe: air ticks | 44 | 35 | 34 | +2.9 % | 34 |
| land-pipe: deck off the travel line at landing deg | 0.5858 | 4.095 | 2.355 to 3.548 | +15.4 % | 2.152 |
| land-pipe: bailed | 0 | 0 | 0 | inside | 0 |
| pipe, pumped: comes back down | 1 | 1 | 1 | inside | 1 |
| pipe, pumped: speed on the flat before m/s | 4.04 | 5.161 | 5.166 to 5.176 | -0.1 % | 5.167 |
| pipe, pumped: speed on the flat after m/s | 6.106 | 8.053 | 8.121 to 8.593 | -0.8 % | 10.01 |
| pipe, pumped: gain m/s | 2.066 | 2.892 | 2.956 to 3.426 | -2.2 % | 4.842 |
| pipe, pumped: highest over the flat m | 0.8328 | 1.63 | 1.645 to 1.668 | -0.9 % | 2.072 |
| pipe, pumped: bailed | 0 | 0 | 0 | inside | 0 |

## 5. OPEN

- Every number of the real Skate 1 and Skate 2 running (GAME). Footage or a console / emulator run would settle them.
- Skate 1: whether the measured ollie rise, flips, manual time and powerslide are those of the game. They come out of animations, state graphs and rigid
  bodies that the 60 % source cannot run, so there is nothing to hold the numbers of section 4 against.
- Grind speed loss in m/s: the force is known, the mass that it slows is not worked out.
- Skate 2 set against the port: the rest of the quarter pipe's height (not the landing fix), the 0.05 m/s at the start of a grind, and the 2 ticks of a run that begins in the air.
- The Skate 1 set's carve at Skate 1's own truck tightness (0.3): not run, the table has it at 0.7.
- The first push of a goofy skater with X: 2.045 m/s here, 2.094 to 2.119 in the port, also with the clip rule. The saved runs explain it ("Which foot pushes"), but the test, the same
  push a few ticks later, was not ridden.
- Not measured at all: falls, footplants, reverts, wall rides, stairs, riding fakie, hits by other skaters, online, other maps, and a player's hand on it.
