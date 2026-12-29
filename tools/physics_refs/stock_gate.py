#!/usr/bin/env python3
"""The stock gate: stock Skate 3 physics of a build against the unchanged code (CE main 0e7c24f8), every tick, every bit.

  stock_gate.py EXE                 compare EXE (a branch's skate3_deck_viewer.exe): PASS, or the first tick that differs
  stock_gate.py EXE --only grind,manual    some of the lines (part of a name is enough); --list names them
  stock_gate.py --set-base EXE      make EXE the reference (built from 0e7c24f8's code); its records are made on first use
  stock_gate.py --prove             the reference against itself in fresh runs (must pass), then with one changed stick (must fail)
  stock_gate.py --selftest          the comparison on made-up records; no game run

Compared per tick: the seven board bodies before and after the step (44 words each), the queued forces, the truck targets, the
physics state, the board's contacts, the skater's 24 parts, and the game's own checksum over every body and part.
Exit 0 pass, 1 different, 2 could not run, 3 the user is playing. research/PHYSICS_THREE_GAMES_MEASURED.md "The stock gate"."""
import argparse, concurrent.futures, json, shutil, struct, sys, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ce_run
from ce_run import BODY, PART, REPO, WORK, WORD_NAMES

SCRIPTS = REPO / "tools/deck_viewer/scripts"
RESEARCH = REPO / "research"
UNIVERSITY = "University.skate"
# name, map, pad script, the physics states it must reach in the reference (a line that no longer gets there tests nothing)
LINES = [
    ("push-ollie-kickflip", UNIVERSITY, SCRIPTS / "ride_ollie_kickflip.txt", {100, 103, 201}),
    ("carve", UNIVERSITY, SCRIPTS / "carve.txt", {100}),
    ("manual", UNIVERSITY, SCRIPTS / "manual_roll.txt", {100}),
    ("trick-tour-grab", UNIVERSITY, SCRIPTS / "trick_tour.txt", {103, 201}),
    ("tre-flip-180", UNIVERSITY, SCRIPTS / "push_ollie_kickflip_tre180.txt", {100, 201}),
    ("powerslide", UNIVERSITY, SCRIPTS / "powerslide.txt", {101}),
    ("revert", UNIVERSITY, SCRIPTS / "revert_after_180.txt", {102}),
    ("grind-ledge", UNIVERSITY, SCRIPTS / "wipeout_bad_landing.txt", {401, 403}),  # named for a bail, but in Easy it locks onto the stairs' ledge
    ("wallride", UNIVERSITY, SCRIPTS / "wallride.txt", {201}),
    ("off-board-walk", UNIVERSITY, SCRIPTS / "offboard_walk_remount.txt", {500}),
    ("off-board-jump", UNIVERSITY, SCRIPTS / "offboard_jump.txt", {500, 501}),
    ("grind-coping", UNIVERSITY, SCRIPTS / "handplant.txt", {401, 403}),  # up a quarter pipe: in Easy it grinds the coping before the plant
    ("boneless", UNIVERSITY, SCRIPTS / "boneless.txt", {602}),
    ("hippy-jump", UNIVERSITY, SCRIPTS / "hippy_jump.txt", {100}),
    ("long-clip", UNIVERSITY, RESEARCH / "demo/clip_long.txt", {100, 201, 300, 500, 702}),
    ("real-pad-bail", UNIVERSITY, RESEARCH / "skate3_phys/grind_182128_32156.txt", {300, 500, 501, 702}),  # a player's own pad: bails, runs, gets back on
    ("real-pad-mount", UNIVERSITY, RESEARCH / "skate3_phys/runmount_182128_2300.txt", {500}),
    ("nose-manual", UNIVERSITY, RESEARCH / "skate3_phys/manual_nose_06.txt", {100}),
]


def lines():
    """The scripts above, and every demo in local/physics-refs/demos (copies: a real player's pad through the game's own loop)."""
    found = [(name, map_name, script, states, ["--script-input", script, "--advance-ticks", 60, "--frames", 3])
             for name, map_name, script, states in LINES]
    for demo in sorted((WORK / "demos").glob("*.s3demo")):
        found.append(("demo-" + demo.stem, UNIVERSITY, demo, set(), ["--demo-verify", demo]))
    return found


def record(exe, line, out, attempt=""):
    """Runs one line; raises when the run is not one to compare."""
    name, map_name, source, _, args = line
    began = time.time()
    code = ce_run.run(exe, map_name, args, out)
    log = (out / "log.txt").read_text(errors="replace")
    demo = "--demo-verify" in args
    if code not in ((0, 2) if demo else (0,)) or (not demo and "SCRIPT_DONE" not in log):
        raise RuntimeError(f"{name}: the run ended with {code}, see {out / 'log.txt'}")
    hashes = [l for l in log.split("SCRIPT_DONE")[0].splitlines() if l.startswith("HASH tick ")]
    (out / "hash.txt").write_text("\n".join(hashes))
    if not hashes or not (out / "words.bin").stat().st_size:
        raise RuntimeError(f"{name}: the run recorded nothing, see {out / 'log.txt'}")
    print(f"  ran {name}{attempt}: {len(hashes)} ticks, {time.time() - began:.0f} s", flush=True)
    return out


def body_difference(label, a, b, width, names):
    for i in range(len(a) // 4):
        x, y = a[4 * i:4 * i + 4], b[4 * i:4 * i + 4]
        if x != y:
            word = i % width
            field = WORD_NAMES.get(word & ~3, f"word {word}") + (f".{'xyzw'[word & 3]}" if word & ~3 in WORD_NAMES else "")
            return f"{names[i // width]} {field} {label}: {struct.unpack('<f', x)[0]:.9g} -> {struct.unpack('<f', y)[0]:.9g}"
    return None


BOARD = ["truck/wheel body %d" % i for i in range(6)] + ["deck"]


def first_difference(base, other):
    """None, or (tick, what) of the first tick two record folders differ in."""
    a, b = (base / "words.bin").read_bytes(), (other / "words.bin").read_bytes()
    ha, hb = (base / "hash.txt").read_text().splitlines(), (other / "hash.txt").read_text().splitlines()
    if a == b and ha == hb:
        return None
    found = None
    if a != b:
        ia, ib = ce_run.ticks(base / "words.bin"), ce_run.ticks(other / "words.bin")
        for ta in ia:
            tb = next(ib, None)
            if tb is None:
                found = ta.tick, "the reference goes on, this build's record ends"
                break
            what = [f"physics state {ta.state} -> {tb.state}"] if ta.state != tb.state else []
            if ta.tick != tb.tick:
                what.append(f"tick number {ta.tick} -> {tb.tick}")
            if ta.trucks != tb.trucks:
                what.append("truck targets %s -> %s" % (struct.unpack("<2f", ta.trucks), struct.unpack("<2f", tb.trucks)))
            what.append(body_difference("before the step", ta.before, tb.before, BODY, BOARD))
            if ta.forces != tb.forces:
                tags = [[struct.unpack_from("<I", f, i)[0] for i in range(0, len(f), 28)] for f in (ta.forces, tb.forces)]
                what.append(f"queued forces (tags {tags[0]} -> {tags[1]})")
            what.append(body_difference("after the step", ta.after, tb.after, BODY, BOARD))
            if ta.contacts != tb.contacts:
                what.append(f"board contacts ({len(ta.contacts) // 40} -> {len(tb.contacts) // 40})")
            what.append(body_difference("after the step", ta.parts, tb.parts, PART, ["skater part %d" % i for i in range(24)]))
            what = [w for w in what if w]
            if what:
                found = ta.tick, "; ".join(what)
                break
        else:
            extra = next(ib, None)
            if extra:
                found = extra.tick, "this build's record goes on, the reference ends"
    for i in range(max(len(ha), len(hb))):  # the checksum also sees what the record has no room for (the last parts, all their words)
        x, y = ha[i] if i < len(ha) else "none", hb[i] if i < len(hb) else "none"
        if x != y:
            tick = int((x if x != "none" else y).split()[2])
            if found is None or tick < found[0]:
                found = tick, f"the checksum over all bodies ({x.split()[-1]} -> {y.split()[-1]})"
            break
    return found or (-1, "the record files differ in a place no tick shows")


def states(folder):
    return {t.state for t in ce_run.ticks(folder / "words.bin")}


def reference(line, fresh=False):
    """The reference's record of a line, made once per reference exe, script and arguments."""
    exe = Path(json.loads((WORK / "base.json").read_text())["exe"])
    name, map_name, source, must, args = line
    home = exe.parent / "records" / f"{name}-{ce_run.sha(source.read_bytes(), map_name, *[a for a in args if a != source])}"
    if fresh:
        return record(exe, line, home.with_name(home.name + "-again"), " (reference, again)")
    if not (home / "done").exists():
        record(exe, line, home, " (reference)")
        missing = must - states(home)
        if missing:
            raise RuntimeError(f"{name}: the reference run never reaches state {sorted(missing)} (it reaches {sorted(states(home))}): fix the line")
        (home / "done").touch()
    return home


def check(exe, line, prove=False):
    name = line[0]
    base = reference(line)
    if prove:
        mine = reference(line, fresh=True)
    else:
        mine = record(exe, line, exe.parent / "runs" / name)
    different = first_difference(base, mine)
    if different and not prove and first_difference(base, reference(line, fresh=True)):
        raise RuntimeError(f"{name}: the reference itself no longer repeats its record, so this PC's files changed: run --prove")
    return different


def gate(exe, chosen, prove=False):
    began, bad, broken, ticks_seen = time.time(), 0, 0, 0
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        jobs = {pool.submit(check, exe, line, prove): line for line in chosen}
        for job in concurrent.futures.as_completed(jobs):
            name = jobs[job][0]
            try:
                different = job.result()
            except ce_run.UserPlaying as e:
                pool.shutdown(cancel_futures=True)
                print(f"NOT RUN: {e}")
                return 3
            except Exception as e:
                broken += 1
                print(f"ERROR {e}", flush=True)
                continue
            if different:
                bad += 1
                print(f"DIFFERENT {name}: first at tick {different[0]}: {different[1]}", flush=True)
            else:
                print(f"same      {name}", flush=True)
    result = 1 if bad else 2 if broken else 0
    print(f"{'PASS' if not result else 'FAIL' if bad else 'INCOMPLETE'}: {len(chosen) - bad - broken} of {len(chosen)} lines identical, "
          f"{bad} different, {broken} could not run, {time.time() - began:.0f} s")
    return result


def prove(chosen):
    code = gate(None, chosen, prove=True)
    if code:
        return code
    # The gate must also be able to fail: the same line with the left stick let back a little for one tick (it is full from 0.95 on).
    line = next(l for l in lines() if l[0] == "carve")
    script = WORK / "carve-changed.txt"
    script.write_text(line[2].read_text().replace("45   left 1 0 60", "45   left 1 0 60\n60   left 0.9 0 1"))
    changed = record(Path(json.loads((WORK / "base.json").read_text())["exe"]), (*line[:2], script, line[3], ["--script-input", script, *line[4][2:]]),
                     WORK / "carve-changed", " with one stick value changed")
    different = first_difference(reference(line), changed)
    print(f"one changed stick value (script tick 60): {'found, first at tick %d: %s' % different if different else 'NOT FOUND'}")
    return 0 if different else 1


def selftest():
    import tempfile
    assert ce_run.is_the_users(("1", "skate 3.exe", '"skate 3.exe" ')) and ce_run.is_the_users(("1", "skate.3.exe", '"skate.3.exe" ')) and ce_run.is_the_users(("1", "skate3_deck_viewer.exe", ""))
    assert not ce_run.is_the_users(("1", "skate3_deck_viewer.exe", "x retail a --hidden")) and not ce_run.is_the_users(("1", "skate2_core-0b.exe", "x"))
    assert not ce_run.is_the_users(("1", "skate3_pop_lab.exe", "x")) and not ce_run.is_the_users(("1", "skate3.exe", "x --headless=true"))
    real, lab, ours = (ce_run.game_processes, ce_run.BESIDE), ("1", "skate3_pop_lab.exe", "x --hidden"), ("2", "skate3_deck_viewer.exe", "x --hidden")
    ce_run.game_processes = lambda: [lab, ours]
    for ce_run.BESIDE, slots in ((False, [ours]), (True, [lab, ours])):
        assert ce_run.running_unless_played() == slots
    ce_run.game_processes, ce_run.BESIDE = real
    def make(folder, change=None, count=3):
        folder.mkdir(parents=True)
        blob, hashes = b"", []
        for t in range(count):
            w = [float(t)] * (7 * BODY)
            forces, state = [(3, 1.0)], 100
            if change and change[0] == t:
                if change[1] == "state": state = 201
                if change[1] == "deck": w[6 * BODY + 9] += 1e-3
                if change[1] == "force": forces.append((5, 2.0))
            blob += struct.pack("<2I2f", t, state, 0, 0) + struct.pack(f"<{7 * BODY}f", *[float(t)] * (7 * BODY)) + struct.pack("<I", len(forces))
            blob += b"".join(struct.pack("<I6f", tag, *[v] * 6) for tag, v in forces) + struct.pack(f"<{7 * BODY}f", *w)
            blob += struct.pack("<I", 1) + struct.pack("<I9f", 2, *[0.0] * 9) + bytes(24 * PART * 4)
            hashes.append(f"HASH tick {t} {'bad' if change and change == (t, 'hash') else 'aa'}")
        (folder / "words.bin").write_bytes(blob)
        (folder / "hash.txt").write_text("\n".join(hashes))
        return folder
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        base = make(d / "base")
        assert first_difference(base, make(d / "same")) is None
        tick, what = first_difference(base, make(d / "deck", (1, "deck")))
        assert tick == 1 and what.startswith("deck velocity.y after the step"), what
        assert first_difference(base, make(d / "state", (2, "state"))) == (2, "physics state 100 -> 201")
        assert first_difference(base, make(d / "force", (0, "force")))[1] == "queued forces (tags [3] -> [3, 5])"
        assert first_difference(base, make(d / "hash", (1, "hash")))[0] == 1
        assert first_difference(base, make(d / "short", count=2))[0] == 2
        assert first_difference(base, make(d / "long", count=4))[0] == 3
    print("selftest ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("exe", nargs="?")
    ap.add_argument("--only")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--set-base")
    ap.add_argument("--prove", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if a.set_base:
        exe = ce_run.install(a.set_base)
        (WORK / "base.json").write_text(json.dumps({"exe": str(exe), "from": str(Path(a.set_base).resolve())}, indent=1))
        print(f"the reference is {exe}")
        return 0
    chosen = [l for l in lines() if not a.only or any(o in l[0] for o in a.only.split(","))]
    if a.list:
        print(*(f"{l[0]:28} {l[2]}" for l in chosen), sep="\n")
        return 0
    if not chosen:
        ap.error("no line has that name (--list)")
    if not (WORK / "base.json").exists():
        ap.error("no reference yet: --set-base EXE, a skate3_deck_viewer.exe built from 0e7c24f8")
    if a.prove:
        try:
            return prove(chosen)
        except ce_run.UserPlaying as e:
            print(f"NOT RUN: {e}")
            return 3
    if not a.exe:
        ap.error("which exe?")
    return gate(ce_run.install(a.exe), chosen)


if __name__ == "__main__":
    sys.exit(main())
