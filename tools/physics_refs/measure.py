#!/usr/bin/env python3
"""The same short pad runs in CE and in Wispp's Skate 2 port, and the numbers taken from each trace.

  measure.py --ce EXE [--set skate3]    CE (skate3_deck_viewer.exe) with a physics set; skate1 needs SKATE1_DATA = the disc image
  measure.py --port TEST_EXE            the port's trace test (research/PHYSICS_THREE_GAMES_MEASURED.md says how to build it)
  measure.py --table                    every result side by side, as markdown
  measure.py --selftest                 the measuring code on made-up traces; no game run
  --only a,b picks runs. A trace is made once per program and script and then kept (local/physics-refs/traces).

Everything runs at three spots of Skate 2's own city, which both programs load from the player's files. Results are written to
local/physics-refs/measured/<name>.json (ignored by git). Exit 2: could not run, 3: the user is playing."""
import argparse, json, math, os, re, shutil, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ce_run
from ce_run import WORK

MAP = "SanVanelona.skate"
# Every run starts at heading +z, 0.3 m over the ground. The heights are from the viewer's --dump-tris of the collision (2026-12-23).
ROAD = (564.8, -49.7, 365.0)  # the middle of a road in DT09: level within 4 mm and clear from z 360 to 700, 16 m between the kerbs
KERB = (572.84, -49.7, 335.0)  # its kerb: one straight grind edge from z 350.7 to 439.2, 0.22 m over the road
PIPE = (461.0, -37.33, 519.0)  # 15 m of flat, then a straight quarter pipe across the way: foot at z 534.1, lip at 536.5, 3.19 m up
# Places to get off the board at, with 21 m of level, empty ground before them: x, 0.3 m over that ground, z, the heading that leads there
WALL = (403.87, -49.48, 414.18, 255)  # an upright wall, 1.9 m high, met at 40 degrees
BANK = (429.39, -43.64, 480.25, 90)  # the foot of a plane bank of 26 degrees, 3.4 m high, straight up
# metres rolled and m/s 90 ticks after the last of one, two, three mongo pushes: the runs feet-regular-X and feet-goofy-A
MONGO = {"regular": ((2.81, 3.06), (8.77, 5.57), (17.56, 7.96)), "goofy": ((2.90, 3.17), (8.54, 5.26), (16.62, 7.35))}
SETTLE = 180
A, X, Y = 0x1000, 0x4000, 0x8000  # push with the right foot, with the left; get off the board
# skater.pat of Skate 2 (raw stick, up positive) - the same strokes for every game
FLICKS = {"Ollie": [(-0.245714, -0.942857), (0.371429, 0.908571)], "Kickflip": [(-0.028571, -0.691429), (0.908571, 0.417143)],
          "Heelflip": [(-0.291429, -0.622857), (-0.68, 0.714286)],
          "PopShuvit": [(0.257143, -0.942857), (0.862857, -0.451429), (0.908571, 0.36)],
          "360Flip": [(-0.965714, -0.268571), (-0.497143, -0.84), (0.211429, -0.988571), (0.908571, 0.405714)]}


FLICKS["Hardflip"] = [(-0.14, -0.98), (0.27, -0.95), (-0.07, -0.81), (-0.45, 0.89)]  # as a player did it (a clip of 2026-12-26), not a pattern
REVERT_POP = (10, 12, 14)
GRIND_OFFSETS = (0.5, 0.8, 1.1, 1.4, 1.7)  # closer than 0.4 the wheels scrape along the kerb
# Ticks after the pushes at which he lets go of the stick: 8 before the deck reaches the foot of the pipe, so he stands up in the curve (a rise on the
# flat gives nothing). The foot comes 121 ticks after the pushes on Skate 1's physics, 85 on Skate 2's, 99 on Skate 3's. Read the pump from the height:
# on the way back he stands up by himself, in the rolled run too.
CROUCH, LET_GO = 50, {"ce-skate1": 113, "ce-skate2": 77, "port-skate2": 77}


class Pads:
    """Raw pad lines, one state per line; both programs read this text as it is."""

    def __init__(self, spawn=ROAD, stance=None, yaw=0):  # stance: "regular" or "goofy"; None = the skater each program starts with, goofy in both
        self.at, self.lines, self.marks, self.spawn, self.stance, self.yaw = 0, [], [], spawn, stance, yaw
        self.hold(SETTLE)

    def hold(self, count, left=(0, 0), right=(0, 0), buttons=0):
        raw = [max(-32768, min(32767, round(v * 32767))) for v in (*left, *right)]
        self.lines.append(f"{self.at} pad {buttons:04x} 0 0 {' '.join(map(str, raw))} {count}")
        self.at += count
        return self

    def mark(self, name):  # the tick a measurement starts at
        self.marks.append((name, self.at))
        return self

    def push(self, times=1, gap=70, button=A):
        for _ in range(times):
            self.hold(6, buttons=button).hold(gap - 6)
        return self

    def flick(self, name, crouch, left=(0, 0)):
        self.hold(crouch, right=(0, -1))
        points = [scaled(p) for p in FLICKS[name]]
        self.mark(name)
        for p in points[:-1]:
            self.hold(1, right=p)
        return self.hold(9, left=left, right=points[-1])


def scaled(p):
    """A pattern point as the raw stick that the game's own dead zone (0.25, full at 0.95) turns back into that point."""
    m = math.hypot(*p)
    r = 0.25 + 0.7 * min(m, 1.0)
    return p[0] / m * r, p[1] / m * r


def runs(column="ce-skate3"):
    r = {}
    p = r["pop"] = Pads()  # standing ollies: a quick flick up to a long crouch
    for crouch in (2, 10, 20, 30, 45, 60):
        p.flick("Ollie", crouch).hold(150)
    p = r["roll-pop"] = Pads().push(2)
    for crouch in (2, 30, 60):
        p.flick("Ollie", crouch).hold(150)
    p = r["flips"] = Pads().push(2)
    for name in ("Kickflip", "Heelflip", "PopShuvit", "360Flip"):
        p.flick(name, 30).hold(150)
    p = r["push"] = Pads()
    for n in range(1, 6):
        p.mark(f"{n}").push()
    p.mark("roll-out").hold(2700)
    for late in range(1, 7):  # one push, pressed a tick later each time: what it gives depends on where the clip before it stands
        r[f"push-late-{late}"] = Pads().hold(late).mark("push").push()
    for stance in ("regular", "goofy"):  # the back foot pushes (regular A, goofy X) or the front foot, mongo (regular X, goofy A)
        for key, button in (("A", A), ("X", X)):
            p = r[f"feet-{stance}-{key}"] = Pads(stance=stance)
            for n in range(1, 4):
                p.mark(f"{n}").push(button=button)
        back, front = (A, X) if stance == "regular" else (X, A)
        for speed, button, times in ((2, back, 1), (4, back, 3), (8, front, 3)):  # getting off while he rolls, at about this speed in m/s
            for late in (0, 2):  # and pressed this many ticks later
                r[f"off-flat-{stance}-{speed}-{late}"] = Pads(stance=stance).push(times, button=button).hold(20 + late).mark("off").hold(6, buttons=Y).hold(150)
        for place, (x, y, z, yaw), ticks, near in (("wall", WALL, 12, 0.56), ("bank", BANK, 6, 0)):  # there this many ticks after the first press, if he rolled on
            for times, (rolled, speed) in enumerate(MONGO[stance], 1):
                back_off = rolled + speed * ticks / 60 + near
                spawn = (round(x - back_off * math.sin(math.radians(yaw)), 3), y, round(z - back_off * math.cos(math.radians(yaw)), 3))
                for late in (0, 4, 8):
                    r[f"off-{place}-{stance}-{2 * times + 1}-{late}"] = \
                        Pads(spawn, stance, yaw).push(times, button=front).hold(20 + late).mark("off").hold(6, buttons=Y).hold(150)
    r["push-held"] = Pads().mark("held").hold(1200, buttons=A)
    for name, x in (("carve-full", 1.0), ("carve-half", 0.6)):  # 0.6 raw = half after the dead zone
        r[name] = Pads((ROAD[0] + 6, *ROAD[1:])).push(3).mark(name).hold(120, left=(x, 0)).hold(30)  # from the left kerb: it turns towards -x
    p = r["spin"] = Pads().push(2)  # the left stick held through a full ollie
    p.flick("Ollie", 60, left=(-1, 0)).hold(50, left=(-1, 0)).hold(120)
    r["manual"] = Pads().push(3).mark("manual").hold(900, right=(0, -0.6)).hold(60)
    r["powerslide"] = Pads().push(4).mark("slide").hold(240, left=(0.5, -0.866)).hold(60)
    r["drop"] = Pads((ROAD[0], ROAD[1] + 3, ROAD[2]))
    for ticks in (4, 8, 12, 16, 20, 26):  # an ollie turned further and further off straight: which landing bails
        r[f"land-{ticks}"] = Pads().push(3).flick("Ollie", 45, left=(-1, 0)).hold(ticks, left=(-1, 0)).hold(150)
    for off in GRIND_OFFSETS:  # an ollie along the kerb, further and further to its side
        r[f"grind-{off}"] = Pads((KERB[0] - off, *KERB[1:])).push(3).flick("Ollie", 30).hold(600)
    for late in REVERT_POP:  # Skate 2's revert pop glitch: once round with the left stick in a manual, and a hardflip before the revert ends
        p = r[f"revert-pop-{late}"] = Pads(stance="regular").push(2)
        for k in range(28):
            a = math.radians(30 + 400 * k / 27)
            p.hold(1, left=(math.cos(a), math.sin(a)), right=(0, -0.47))
        p.hold(late, right=(0, -0.47)).flick("Hardflip", 3).hold(200)
    r["pipe"] = Pads(PIPE).push(2).mark("rolled").hold(480)
    r["land-pipe"] = Pads(PIPE).push(2).hold(9).flick("Ollie", 30).hold(200)  # an ollie that comes down in the curve (at the speed of Skate 2 and 3)
    let_go = LET_GO.get(column, 91)
    r["pipe-pump"] = Pads(PIPE).push(2).mark("pumped").hold(let_go - CROUCH).hold(CROUCH, right=(0, -1)).hold(480 - let_go)
    return r


# --- one row per tick, the same for both programs ---------------------------------------------------------------------------------

class Row:
    __slots__ = ("state", "pos", "vel", "right", "up", "fwd")

    def __init__(self, state, *v):
        self.state = state
        self.pos, self.vel, self.right, self.up, self.fwd = v


def read_ce(path):
    return [Row(t.state, *(t.deck(w) for w in (4, 8, 16, 20, 24))) for t in ce_run.ticks(path)]


def read_port(path):
    rows = []
    lines = Path(path).read_text().splitlines()
    names = lines[0].split("\t")
    first = [names.index(n) for n in ("x", "vx", "rightx", "upx", "fwx")]
    for line in lines[1:]:
        if line.startswith("#"):
            print(f"{path}: {line}")
            break
        c = line.split("\t")
        rows.append(Row(int(c[names.index("phys")]), *(tuple(map(float, c[i:i + 3])) for i in first)))
    return rows


def flat(v):
    return math.hypot(v[0], v[2])


def air(rows, begin, end):
    """First airborne stretch (states 200..299) that starts in begin..end: (first air tick, first tick back)."""
    for i in range(begin, min(end, len(rows))):
        if 200 <= rows[i].state < 300:
            j = i
            while j < len(rows) and 200 <= rows[j].state < 300:
                j += 1
            return i, j
    return None


def turns(rows, what, i, j):
    """Degrees the deck rolls ("flip") or its nose swings round over the ground ("shuvit") in each tick of i..j, from where it points: in a
    trick the game moves the board along an animation, and the body's spin word is about half of what the board really does."""
    angle = [math.degrees(math.atan2(r.right[1], r.up[1]) if what == "flip" else math.atan2(r.fwd[0], r.fwd[2])) for r in rows[i:j + 1]]
    return [(b - a + 180) % 360 - 180 for a, b in zip(angle, angle[1:])]


def bailed(rows, i, j):
    return any(300 <= r.state < 400 for r in rows[i:j])


def measure(name, pads, rows):
    out, marks = {}, pads.marks
    ends = [t for _, t in marks[1:]] + [len(rows)]

    def pop(label, at, end):
        a = air(rows, at, at + 40)
        if not a:
            out[f"{label}: no air"] = 1
            return None
        ground = rows[at].pos[1]
        flight = rows[a[0]:a[1]]
        out[f"{label}: rise m"] = max(r.pos[1] for r in flight) - ground
        out[f"{label}: up speed m/s"] = max(r.vel[1] for r in flight)
        out[f"{label}: air ticks"] = a[1] - a[0]
        if bailed(rows, a[0], end):
            out[f"{label}: bailed"] = 1
        return a

    if name in ("pop", "roll-pop"):
        prefix = "standing" if name == "pop" else "rolling"
        for (n, at), end, crouch in zip(marks, ends, (2, 10, 20, 30, 45, 60) if name == "pop" else (2, 30, 60)):
            pop(f"{prefix} ollie, crouch {crouch}", at, end)
    elif name.startswith("revert-pop"):
        pop(f"pop out of a revert, {name[11:]} ticks late", marks[0][1], len(rows))
    elif name == "flips":
        for (n, at), end in zip(marks, ends):
            a = pop(n, at, end)
            if a:
                out[f"{n}: ticks from the flick to the air"] = a[0] - at
                for what in ("flip", "shuvit"):
                    turn = turns(rows, what, at, a[1])
                    total = sum(turn)
                    if abs(total) < 90:
                        continue
                    so_far = [abs(sum(turn[:i + 1])) for i in range(len(turn))]
                    first, last = (next(i for i, s in enumerate(so_far) if s >= f * abs(total)) for f in (0.05, 0.95))
                    out[f"{n}: {what} turned deg"] = abs(total)
                    out[f"{n}: {what} rate deg/s (5 to 95 %)"] = (so_far[last] - so_far[first]) * 60 / (last - first)
                    out[f"{n}: {what} caught, ticks after the flick"] = last + 1
    elif name == "push":
        for (n, at), end in zip(marks[:-1], ends):
            out[f"speed after push {n} m/s"] = max(flat(r.vel) for r in rows[at:end])
        at = marks[-1][1]
        tail = rows[at:]
        out["roll-out: speed at start m/s"] = flat(tail[0].vel)
        for s in (5, 10, 20):
            if len(tail) > s * 60:
                out[f"roll-out: speed after {s} s m/s"] = flat(tail[s * 60].vel)
        stop = next((i for i, r in enumerate(tail) if flat(r.vel) < 0.1), None)
        if stop is not None:
            out["roll-out: seconds to stop"] = stop / 60
        out["roll-out: metres" if stop is not None else f"roll-out: metres in {len(tail) / 60:.0f} s"] = \
            sum(flat(r.vel) for r in tail[:stop]) / 60
    elif name.startswith("feet-"):
        for (n, at), end in zip(marks, ends):
            out[f"{name[5:].replace('-', ', ')}: speed after push {n} m/s"] = max(flat(r.vel) for r in rows[at:end])
    elif name.startswith("off-"):
        at, label = marks[0][1], name[4:].replace("-", ", ")
        state = [r.state for r in rows[at:]]
        left = next((i for i, n in enumerate(state) if n in (501, 502)), None)  # off the board in the air: 501 here, 502 in the port
        fall = next((i for i, n in enumerate(state) if 300 <= n < 400), None)
        run = next((i for i, n in enumerate(state) if n in (500, 504) and i > (left or 0)), None)  # on his feet
        out[f"{label}: speed when Y is pressed m/s"] = flat(rows[at - 1].vel)
        out[f"{label}: falls"] = int(fall is not None)
        for what, tick in (("off the board", left), ("on his feet", run), ("the fall", fall)):
            if tick is not None:
                out[f"{label}: ticks to {what}"] = tick
    elif name.startswith("push-late"):
        out[f"one push, {name[-1]} ticks later: speed m/s"] = max(flat(r.vel) for r in rows[marks[0][1]:])
    elif name == "push-held":
        out["top speed, push held m/s"] = max(flat(r.vel) for r in rows[marks[0][1]:])
        out["push held: seconds to 95 %"] = next(i for i, r in enumerate(rows[marks[0][1]:]) if flat(r.vel) >= 0.95 * out["top speed, push held m/s"]) / 60
    elif name.startswith("carve"):
        steady = rows[marks[0][1] + 60:marks[0][1] + 120]
        heading = [math.atan2(r.vel[0], r.vel[2]) for r in steady]
        rate = abs(sum(math.remainder(b - a, math.tau) for a, b in zip(heading, heading[1:]))) * 60 / (len(steady) - 1)
        speed = sum(flat(r.vel) for r in steady) / len(steady)
        out[f"{name}: speed m/s"] = speed
        out[f"{name}: radius m"] = speed / rate if rate > 1e-3 else math.inf
        out[f"{name}: turn deg/s"] = math.degrees(rate)
    elif name == "spin":
        a = pop("spin ollie", marks[0][1], len(rows))
        if a:
            turn = turns(rows, "shuvit", *a)
            out["spin: turned in the air deg"] = abs(sum(turn))
            out["spin: peak rate deg/s (over 5 ticks)"] = max(abs(sum(turn[i:i + 5])) for i in range(len(turn) - 4)) * 12
    elif name == "manual":
        at = marks[0][1]
        pitch = [math.degrees(math.asin(max(-1, min(1, r.fwd[1])))) for r in rows[at:at + 900]]
        up = [i for i, p in enumerate(pitch) if abs(p) > 5]
        out["manual: ticks to lift"] = up[0] if up else -1
        if up:
            down = next((i for i in range(up[0], len(pitch)) if abs(pitch[i]) < 2), len(pitch))
            held = pitch[up[0] + 30:down] or [0]
            mean = sum(held) / len(held)
            out["manual: held s"] = (down - up[0]) / 60
            out["manual: angle deg"] = abs(mean)
            out["manual: wobble deg (rms)"] = math.sqrt(sum((p - mean) ** 2 for p in held) / len(held))
            out["manual: bailed"] = int(bailed(rows, at, len(rows)))
    elif name == "powerslide":
        at = marks[0][1]
        out["powerslide: speed at start m/s"] = flat(rows[at].vel)
        stop = next((i for i in range(at, len(rows)) if flat(rows[i].vel) < 0.3), None)
        out["powerslide: metres" if stop else "powerslide: metres, not stopped"] = sum(flat(r.vel) for r in rows[at:stop]) / 60
        out["powerslide: seconds"] = ((stop or len(rows)) - at) / 60
    elif name == "drop":
        low = min(r.pos[1] for r in rows)
        first = next((i for i, r in enumerate(rows) if r.pos[1] < rows[-1].pos[1] + 0.02), len(rows))
        out["drop: height m"] = rows[0].pos[1] - rows[-1].pos[1]
        out["drop: ticks to the ground"] = first
        out["drop: fastest fall m/s"] = -min(r.vel[1] for r in rows)
        out["drop: lowest under rest m"] = rows[-1].pos[1] - low
    elif name.startswith("land-"):
        a = pop(name, marks[0][1], len(rows))
        if a:
            r = rows[a[1] - 1]
            off = abs(math.degrees(math.remainder(math.atan2(r.fwd[0], r.fwd[2]) - math.atan2(r.vel[0], r.vel[2]), math.pi)))
            out[f"{name}: deck off the travel line at landing deg"] = off  # 0 straight or backwards, 90 across
            out.setdefault(f"{name}: bailed", 0)
    elif name.startswith("grind-"):
        on = [i for i, r in enumerate(rows) if 400 <= r.state < 500]
        kerb = name.replace("grind-", "grind, kerb ") + " m aside: "
        out[kerb + "locks"] = int(bool(on))
        if on:
            i, j = on[0], next((k for k in range(on[0], len(rows)) if not 400 <= rows[k].state < 500), len(rows)) - 1
            out[kerb + "state it locks in"] = rows[i].state
            i += 15  # the landing on the edge is over
            if j - i > 30:
                out[kerb + "speed at start m/s"], out[kerb + "speed at end m/s"] = flat(rows[i].vel), flat(rows[j].vel)
                out[kerb + "seconds"] = (j - i) / 60
                out[kerb + "speed loss m/s per second"] = (flat(rows[i].vel) - flat(rows[j].vel)) * 60 / (j - i)
    elif name.startswith("pipe"):
        foot, n = PIPE[2] + 15.1, "pipe, " + marks[0][0]
        up = next((i for i, r in enumerate(rows) if r.pos[2] > foot), None)
        down = up and next((i for i in range(up + 10, len(rows)) if rows[i].pos[2] < foot), None)
        out[f"{n}: comes back down"] = int(bool(down))
        if down:
            out[f"{n}: speed on the flat before m/s"] = before = flat(rows[up - 30].vel)
            out[f"{n}: speed on the flat after m/s"] = after = max(flat(r.vel) for r in rows[down:down + 60])
            out[f"{n}: gain m/s"] = after - before
            out[f"{n}: highest over the flat m"] = max(r.pos[1] for r in rows[up:down]) - rows[up - 30].pos[1]
            out[f"{n}: bailed"] = int(bailed(rows, up, down))
    return out


# --- running ----------------------------------------------------------------------------------------------------------------------

def trace(exe, column, name, pads):
    """The trace of one run, made once per program, script and column."""
    port = column.startswith("port")
    x, y, z = pads.spawn
    text = "\n".join(pads.lines) + f"\n{pads.at} end\n"
    if port:  # the port starts on the given spot; CE takes it from its command line and drops the deck from 1 m up
        text = f"0 spawn {x} {y} {z} {pads.yaw}\n" + text
    out = WORK / "traces" / f"{column}-{exe.parent.name if not port else ce_run.sha(exe.read_bytes())}" / f"{name}-{ce_run.sha((text if port else f'{pads.spawn}{text}') + (pads.stance or '') + (str(pads.yaw) if pads.yaw and not port else ''))}"
    result = out / ("trace.tsv" if port else "words.bin")
    if (out / "done").exists():
        return result
    script = WORK / "scripts" / f"{column}-{name}" / "trace.txt"
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text(text, newline="\n")
    if port:
        shutil.rmtree(out, ignore_errors=True)
        (out / "saves").mkdir(parents=True)
        env = dict(os.environ, SKATE2_SAVE_ROOT=str(out / "saves"), SKATE2_SCRIPT=str(script), SKATE2_TRACE_OUT=str(out))
        if pads.stance:
            env["SKATE2_STANCE"] = pads.stance  # a switch of our measuring copy of the port; Wispp's own test ignores it
        if name.startswith("off-"):
            env["SKATE2_TRACE_FOOT_ON_BOARD"] = "1"  # the same copy: wheels down, a foot against the board, falls asked for
        with open(out / "log.txt", "wb") as log:
            code = ce_run.watched([str(exe), "original_selected_live_facade_script_trace", "--ignored", "--nocapture"], 600, env=env, stdout=log)
    else:
        args = ["--spawn", f"{x},{y - 1},{z}", "--spawn-yaw", str(pads.yaw), "--script-input", script, "--frames", "3", "--board-offset-trace"]  # the trace only prints
        if pads.stance:
            args += ["--natural-stance", pads.stance]
        if name.startswith("off-"):
            args += ["--offboard-trace", "--wipeout-trace"]
        if column != "ce-skate3":
            args += ["--physics-set", column.removeprefix("ce-")]
        code = ce_run.run(exe, MAP, args, out)
    if code != 0 or not result.exists():
        raise RuntimeError(f"{column} {name}: exit {code}, {out / 'log.txt'}")
    # with an unusable copy of the older game CE skates on Skate 3's physics and only says so in its log
    if not port and column != "ce-skate3" and not re.search(rf"^PHYSICS_SET {column[3:]}\b(?! cannot)", (out / "log.txt").read_text(errors="replace"), re.M):
        raise RuntimeError(f"{column} {name}: the set was not loaded, {out / 'log.txt'}")
    start = (read_port if port else read_ce)(result)[SETTLE - 1]
    # the port can start before its street is loaded: he falls through it, or stands 8 cm too low; right is 0.21 to 0.25 m under the spot ("drop": 3 m more)
    if start.state != 100 or not 0.2 < (y - start.pos[1]) % 3 < 0.27:
        raise RuntimeError(f"{column} {name}: not standing when the script begins, run it again")
    (out / "done").touch()
    return result


def save(column, results):
    path = WORK / "measured" / f"{column}.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    old = json.loads(path.read_text()) if path.exists() else {}
    path.write_text(json.dumps(old | results, indent=1))


def table():
    columns = {p.stem: json.loads(p.read_text()) for p in sorted((WORK / "measured").glob("*.json"))}
    print("| Input | " + " | ".join(columns) + " |\n|" + " --- |" * (len(columns) + 1))
    for run in runs():
        keys = dict.fromkeys(k for c in columns.values() for k in c.get(run, {}))
        for k in keys:
            print(f"| {k} | " + " | ".join(f"{c[run][k]:.4g}" if k in c.get(run, {}) else "-" for c in columns.values()) + " |")


def selftest():
    level = ((1, 0, 0), (0, 1, 0), (0, 0, 1))
    all_runs = runs()
    # A made-up ollie: 3 m/s up under 9.8 m/s2, measured back.
    pads = all_runs["pop"]
    rows = [Row(100, (0, 0, 0), (0, 0, 0), *level) for _ in range(pads.at)]
    at, y, v = pads.marks[0][1], 0.0, 3.0
    for i in range(at + 5, at + 200):
        v -= 9.8 / 60
        y += v / 60
        if y <= 0:
            break
        rows[i] = Row(201, (0, y, 0), (0, v, 0), *level)
    got = measure("pop", pads, rows)
    assert abs(got["standing ollie, crouch 2: rise m"] - 9 / 19.6) < 0.03 and got["standing ollie, crouch 2: air ticks"] == i - at - 5, got
    assert got["standing ollie, crouch 10: no air"] == 1
    # A circle of 4 m at 6 m/s.
    pads = all_runs["carve-full"]
    rows = [Row(100, (0, 0, 0), (6 * math.sin(1.5 * t / 60), 0, 6 * math.cos(1.5 * t / 60)), *level) for t in range(pads.at)]
    assert abs(measure("carve-full", pads, rows)["carve-full: radius m"] - 4) < 1e-6
    # One full roll in half a second (30 ticks from the 3rd after the flick), then still.
    pads = all_runs["flips"]
    at = pads.marks[0][1]
    def roll(t):
        a = math.tau * min(max(t - at - 3, 0), 30) / 30
        return (math.cos(a), math.sin(a), 0), (-math.sin(a), math.cos(a), 0), (0, 0, 1)
    rows = [Row(201 if at + 3 <= t < at + 50 else 100, (0, 0, 0), (0, 0, 0), *roll(t)) for t in range(pads.at)]
    got = measure("flips", pads, rows)
    assert abs(got["Kickflip: flip turned deg"] - 360) < 1e-6 and got["Kickflip: flip caught, ticks after the flick"] == 32, got
    assert abs(got["Kickflip: flip rate deg/s (5 to 95 %)"] - 720) < 1e-6 and "Kickflip: shuvit turned deg" not in got, got
    pads = all_runs["off-flat-regular-2-2"]
    after = [100] * 7 + [103] * 5 + [501] * 9 + [300] * 20
    rows = [Row(state, (0, 0, 0), (0, 0, 2), *level) for state in [100] * pads.marks[0][1] + after]
    got = measure("off-flat-regular-2-2", pads, rows)
    assert got == {f"flat, regular, 2, 2: {k}": v for k, v in {"speed when Y is pressed m/s": 2, "falls": 1, "ticks to off the board": 12, "ticks to the fall": 21}.items()}, got
    x, y = scaled((0, -1))
    assert (x, y) == (0, -0.95) and abs(math.hypot(*scaled((0.3, 0.4))) - 0.6) < 1e-9
    for name, p in all_runs.items():
        assert p.lines and p.at < 6000, name
    print("selftest ok:", ", ".join(f"{n} {p.at}" for n, p in all_runs.items()))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for flag in ("--ce", "--port", "--only"):
        ap.add_argument(flag)
    ap.add_argument("--set", default="skate3", choices=("skate3", "skate2", "skate1"))
    for flag in ("--table", "--selftest"):
        ap.add_argument(flag, action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if a.table:
        return table()
    if not (a.ce or a.port):
        ap.error("--ce, --port, --table or --selftest")
    broken = 0
    for exe, column, read in ((a.ce and ce_run.install(a.ce), f"ce-{a.set}", read_ce), (a.port and Path(a.port), "port-skate2", read_port)):
        for n, p in runs(column).items() if exe else ():
            if not any(part in n for part in a.only.split(",")) if a.only else n.startswith("off-"):  # 48 rides: only when asked for
                continue
            try:
                save(column, {n: measure(n, p, read(trace(exe, column, n, p)))})
                print(f"{column} {n}: measured", flush=True)
            except ce_run.UserPlaying as e:
                print(e)
                return 3
            except Exception as e:  # one run that fails must not hide the others
                broken += 1
                print(f"ERROR {column} {n}: {type(e).__name__}: {e}", flush=True)
    return 2 if broken else 0


if __name__ == "__main__":
    sys.exit(main())
