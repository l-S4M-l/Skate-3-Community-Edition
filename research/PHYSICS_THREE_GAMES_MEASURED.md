# Skate 1, 2 and 3 physics: the measuring stick

Session s12-refs, branch `s12-refs`, 2026-12-23. Tools: `tools/physics_refs/`. Field values: `PHYSICS_THREE_GAMES_DATA.md` (s12-data).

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
kerb, a quarter pipe), and takes the numbers from each trace. `--ce EXE [--set skate2]`, `--port TEST_EXE`, `--table`.

<!-- MEASURED -->
Not run yet: the user was playing.

## 5. OPEN

- Every number of the real Skate 1 and Skate 2 running (GAME). Footage or a console / emulator run would settle them.
- Skate 1: rise of an ollie in metres, flip speed and catch time, how long a manual can be held, powerslide stopping distance, and how the crouch
  time becomes the pop's strength. They come out of animations, state graphs and rigid bodies that the 60 % source cannot run.
- Grind speed loss in m/s: the force is known, the mass that it slows is not worked out.
