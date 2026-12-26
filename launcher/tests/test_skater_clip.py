"""backend/skater_clip.py and gui/skater_stage.py on a made-up export (a box on a board): the game is never started."""
from __future__ import annotations

import json
import math
import struct
import time
from array import array
from pathlib import Path

import pytest

from backend import skater_clip as clip
from backend.errors import ValidationError


def make_export(folder: Path, falls: int = -1, backwards: int = -1) -> Path:
    """A 0.5 x 0.3 x 1.7 m box that does the whole script: it rides 0.1 m a frame along +y (Blender's axes) down a slope, is 0.5 m up in
    the air in each line's tricks, and goes back to the start for the next. In line `falls` it ends up flat on the ground, in line
    `backwards` it ends the other way round."""
    (folder / "textures").mkdir(parents=True)
    box = [(x, y, z) for x in (-.15, .15) for y in (-.25, .25) for z in (0.0, 1.7)]
    sides = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    corners = [i for a, b, c, d in sides for i in (a, b, c, a, c, d)]
    triangles = len(corners) // 3
    mesh = b"S3BXMSH1" + struct.pack("<2I", len(box), triangles) + b"".join(struct.pack("<3f", *p) for p in box)
    mesh += b"".join(struct.pack("<2f", p[1] + .5, p[2] / 1.7) for p in box) + bytes(8 * len(box)) + struct.pack(f"<{len(corners)}I", *corners) + struct.pack(f"<{triangles}I", *[1] * triangles)
    (folder / "skater.bin").write_bytes(mesh)
    seen = b""; starts = clip._starts()
    for k, (at, first, end) in enumerate(starts):
        begin = 0 if k == 0 else at // 2
        for f in range(end // 2 - begin):
            past = f + begin - (first + clip.LINES[k][1][0][0]) // 2; up = .5 if 10 < past < 25 else 0.0; way = -1 if k == backwards and past > 20 else 1
            seen += b"".join(struct.pack("<3f", way * x + 7, way * y + .1 * f, z * (.2 if k == falls and past > 25 else 1) + up - .01 * f) for x, y, z in box)
    (folder / "skater.pc2").write_bytes(b"POINTCACHE2\0" + struct.pack("<iiffi", 1, len(box), 1.0, 1.0, len(seen) // (12 * len(box))) + seen)
    materials = [{"name": "map", "albedo": None}, {"name": "skater shirt", "albedo": "textures/p1.png", "alpha_mode": 1, "alpha_cutoff": 0.5}]
    (folder / "scene.json").write_text(json.dumps({"fps": 30, "materials": materials, "skater": {"file": "skater.bin", "cache": "skater.pc2"}}), encoding="utf-8")
    return folder


def test_a_clip_for_each_line_all_ending_as_they_began(tmp_path: Path) -> None:
    skater = clip.read_export(make_export(tmp_path / "export", falls=4, backwards=7))
    assert len(skater.parts) == 1 and skater.parts[0].cutoff == 0.5
    made = list(clip.clips(skater.frames))
    assert [c.line for c in made] == [k for k in range(len(clip.LINES)) if k not in (4, 7, *clip.SPARES)]  # not the fall, nor the one that ends backwards
    for c in made:
        assert c.frames[0].tolist() == pytest.approx(made[0].frames[0].tolist(), abs=1e-3) == c.frames[-1].tolist()
        assert len(c.travel) == len(c.frames) and c.travel[0] == 0 and c.travel[20] - c.travel[10] == pytest.approx(1.0, abs=.02)  # 0.1 m a frame
        riding, air = c.frames[4], max(c.frames, key=lambda frame: min(frame[1::3]))
        # riding: his feet on the ground though the way slopes (the box stands upright on it: its edges 2.5 cm off), and himself in the middle
        assert min(riding[1::3]) == pytest.approx(0, abs=.03) and max(riding[1::3]) == pytest.approx(1.7, abs=.03) and max(riding[0::3]) == pytest.approx(.25, abs=.02)
        assert min(air[1::3]) == pytest.approx(.5, abs=.03)


def test_a_goofy_skater_is_seen_from_the_front(tmp_path: Path) -> None:
    frames = clip.read_export(make_export(tmp_path / "export")).frames
    right, left = next(clip.clips(frames)).frames[6], next(clip.clips(frames, from_his_left=True)).frames[6]
    assert left[0::3].tolist() == pytest.approx([-x for x in right[0::3]], abs=1e-3) and left[2::3].tolist() == pytest.approx([-z for z in right[2::3]], abs=1e-3)
    assert left[1::3].tolist() == pytest.approx(right[1::3].tolist(), abs=1e-3)
    stands = "CAS_RECORD player equipment (the demo's): truck tightness 0.3, wheel hardness 0.2, stance {}, style 2, posture 2"
    assert clip.goofy(stands.format("goofy")) is True and clip.goofy(stands.format("regular")) is False
    assert clip.goofy("MISSION_LEADER natural stance giovanni_reda: regular") is None


def test_the_viewer_turns_with_him() -> None:
    """A long curve: he is seen from beside all the way, never from behind."""
    frames = []
    for i in range(90):
        a = i * .02; x0, y0 = 5 * math.cos(a), 5 * math.sin(a)  # 0.1 m a frame round a 5 m circle, his length along it
        frames.append(array("f", [v for along in (-.4, .4) for up in (0, 1.7) for v in (x0 - along * math.sin(a), y0 + along * math.cos(a), up)]))
    seen, travel = clip.side_on(frames)
    assert travel[-1] == pytest.approx(8.9, abs=.1)
    for i in (15, 45, 75): assert max(seen[i][0::3]) == pytest.approx(.4, abs=.03) and max(map(abs, seen[i][2::3])) < .06


def test_the_script_does_every_line_from_the_marker_and_the_other_way_round() -> None:
    rows = clip.script().splitlines(); other = clip.script(goofy=False).splitlines()
    assert rows[-1] == f"{clip.end_tick()} end" == other[-1] and len(rows) == len(other)
    assert sum(row.endswith("hold DU 20") for row in rows) == len(clip.LINES) == sum(row.endswith("hold DU 20") for row in other)
    swapped = dict(zip((r.split(" ", 1)[1] for r in rows), (r.split(" ", 1)[1] for r in other)))
    assert swapped["flick 360Hardflip"] == "flick 360InwardHeelflip" and swapped["flick N_360Flip"] == "flick N_Laserflip"
    assert swapped["flick L_B_Heelflip skater_air.pat"] == "flick L_B_Kickflip skater_air.pat" and swapped["lflick SlideFs180"] == "lflick SlideBs180"
    assert swapped["left 0.851 -0.531 12"] == "left -0.851 -0.531 12" and swapped["hold X 30"] == "hold A 30" and swapped["hold A 7"] == "hold X 7" and swapped["hold X 37"] == "hold X 37" and swapped["trigger RT 255 24"] == "trigger LT 255 24"
    assert swapped["flick Ollie"] == "flick Ollie" and swapped["hold B 20"] == "hold B 20"


def test_a_cut_short_export_is_refused(tmp_path: Path) -> None:
    export = make_export(tmp_path / "export")
    (export / "skater.pc2").write_bytes((export / "skater.pc2").read_bytes()[:-20])
    with pytest.raises(ValidationError): clip.read_export(export)
    with pytest.raises(ValidationError): clip.read_export(tmp_path / "nothing")


def test_the_pictures_belong_to_one_look(tmp_path: Path) -> None:
    exe = tmp_path / "skate 3.exe"; exe.write_bytes(b"MZ"); profile = tmp_path / "gamedata" / "profile" / "SKATER.P"; profile.parent.mkdir(parents=True)
    bare = clip.look_key(exe); profile.write_bytes(b"red shirt"); red = clip.look_key(exe)
    assert bare != red == clip.look_key(exe)
    folder = tmp_path / "skater"; folder.mkdir()
    for made, count in enumerate((3, 2)):
        for i in range(count): clip.picture(folder, made, i).write_bytes(b"x")
    clip.keep(folder, clip.Reel(red, True, [0, 5], [[0, .1, .2], [0, .3]], [[[7, 8]] * 3, [[9, 1]] * 2]))
    kept = clip.kept(folder)
    assert kept.key == red and kept.left and kept.lines == [0, 5] and kept.travel == [[0, .1, .2], [0, .3]] and kept.places[1] == [[9, 1]] * 2 and [len(c) for c in kept.pictures] == [3, 2]
    clip.picture(folder, 1, 1).unlink(); assert clip.kept(folder) is None and clip.kept(tmp_path) is None


def test_a_session_does_not_film_him_again_and_new_clothes_do(tmp_path: Path) -> None:
    """User, 2026-12-25: "once it's done, it never happens again, right?" The game writes the whole save every time it runs."""
    exe = tmp_path / "skate 3.exe"; exe.write_bytes(b"MZ"); profile = clip.profile_file(exe); profile.parent.mkdir(parents=True)
    def key(career: bytes, skater: bytes, wrapped: bool) -> str:
        groups = b"".join(struct.pack(">4I", tag, 0, len(body), 1 << 24) + body + bytes(-len(body) % 4) for tag, body in ((0xA87DCAF2, career), (0x9946, skater), (0xF20E404A, career)))
        profile.write_bytes((b"MC02" + bytes(0x18) if wrapped else b"") + bytes(0x24) + groups + bytes(64)); return clip.look_key(exe)
    for wrapped in (True, False):
        first = key(b"one", b"red shirt", wrapped)
        assert key(b"a longer career", b"red shirt", wrapped) == first != key(b"one", b"new shirt", wrapped)


def test_the_spare_take_is_kept_when_he_falls_in_the_first(tmp_path: Path) -> None:
    lines = [c.line for c in clip.clips(clip.read_export(make_export(tmp_path / "export", falls=3)).frames)]
    assert clip.SPARES[15] == 3 and 15 in lines and 3 not in lines and 1 in lines and 2 not in lines


def test_the_board_he_drops_stays_behind_on_the_ground_and_he_on_his_spot() -> None:
    """For the speed glitch: down a slope of 5 in 100, the board left standing from frame 30 to 60, then back in his hands."""
    frames = []
    for i in range(90):
        x = .2 * i; board = 6.0 if 30 <= i < 60 else x
        him = [v for k in range(20) for v in (x + .1 * (k % 2), 0.0, -.05 * x + .09 * k)]
        frames.append(array("f", him + [v for k in range(8) for v in (board + .1 * k, 0.0, -.05 * (board + .1 * k))]))
    him = clip._without_the_board(frames); assert len(him(frames[0][0::3])) == 20 and clip._without_the_board(frames[:30]) is None
    for left in (True, False):
        seen, _ = clip.side_on(frames, left, him); ahead = -1 if left else 1
        for i in range(12, 78):
            own, board = seen[i][:60], seen[i][60:]
            assert sum(own[0::3]) / 20 == pytest.approx(0, abs=.01) and max(map(abs, board[1::3])) < .02, i
        assert seen[59][60] * ahead == pytest.approx(6 - .2 * 59 - .05, abs=.02)  # 5.8 metres behind him


def test_everything_he_does_is_mixed_by_his_speed(qapp) -> None:
    """User, 2026-12-25: "random but smoothly transition into each other": on at once while he is fast, a push when he is slow, now and then
    off the board for the speed glitch; every line once before any comes again."""
    from gui.skater_stage import SkaterStage
    push, cannonball, spare, slow, *fast = lines = [clip.PUSHING, *clip.GLITCHES, 5, 6, 7, 8, 9]
    travel = [[0, .3]] * 3 + [[0, .1]] + [[0, .3]] * 4  # 9 metres a second, line 5 ends at 3
    stage = SkaterStage(); stage.set_reel(clip.Reel("", False, lines, travel, [[[0, 0]] * 2] * 8, [[Path("none.png")] * 2] * 8)); order = []
    for _ in range(400): order.append(lines[stage.now]); stage._next()
    tricks = [line for line in order if line not in (push, cannonball, spare)]
    assert all(sorted(tricks[i:i + 5]) == [5, 6, 7, 8, 9] for i in range(0, len(tricks) - 5, 5)) and all(a != b for a, b in zip(tricks, tricks[1:]))
    after = {line: {b for a, b in zip(order, order[1:]) if a == line} for line in lines}
    assert after[slow] == {push, cannonball} and spare not in order and all(push in after[line] and after[line] & set(tricks) and cannonball not in after[line] for line in fast)
    assert after[push] | after[cannonball] <= set(tricks)  # never two of them in a row
    # he fell in the first take: the spare one then; what he has over the next clip's speed rolls out, it is not gone at once
    stage.set_reel(clip.Reel("", False, [push, spare, slow, 6], [[0, .3], [0, .3, .7], [0, .1], [0, .3]], [[[0, 0]] * 3] * 4, [[Path("none.png")] * 3] * 4))
    seen = set()
    for _ in range(200): seen.add(stage.reel.lines[stage.now]); stage._next()
    assert spare in seen
    stage.now, stage.at, stage.speed, stage.to_come = 1, 2, 12.0, [3]; stage.isActiveWindow = lambda: True; stage.began = stage.drawn = time.perf_counter() - .11; stage._step()
    assert stage.now == 3 and 2.5 < stage.over < 3 and 11 < stage.speed < 12
    stage.set_reel(None); assert not stage.timer.isActive()


def test_a_regular_skater_s_lines_are_recorded_again_the_other_way_round(tmp_path: Path, qapp, monkeypatch) -> None:
    from PyQt5.QtWidgets import QWidget
    from gui.skater_stage import Film
    exe = tmp_path / "skate 3.exe"; exe.write_bytes(b"MZ"); runs = []; owner = QWidget()
    film = Film(owner, lambda: str(exe), tmp_path / "skater", lambda: False)
    said = [b"CAS_RECORD player equipment: truck tightness 0.3, stance regular, style 2\n", b""]
    monkeypatch.setattr(film, "_run", lambda step, run: (runs.append((step, (run.work / "line.txt").read_text())), setattr(film, "step", step)))
    monkeypatch.setattr(film, "_kill", lambda: None)
    film.check(); film.process = type("Process", (), {"readAllStandardOutput": lambda self: said.pop(0)})()
    film._heard(); film._heard(); film.process = None
    assert runs == [("record", clip.script()), ("record", clip.script(goofy=False))]


def test_the_board_is_dropped_before_the_speed_glitch_never_carried_or_thrown() -> None:
    """User, 2026-12-25: "you have to drop the board to do the glitch", "make him do the cannonball"."""
    for line in clip.GLITCHES:
        moves = [what.split() for _, what in sorted(clip.LINES[line][1])]; order = [w[0] if w[0] in ("drop", "right") else w[1] for w in moves]
        assert order[:5] == ["Y", "drop", "0", "A", "X"] or order[:5] == ["Y", "drop", "A", "0", "X"]
        assert order[5:] == ["right", "RB", "Y"] and [w[1:3] for w in moves if w[0] == "right"] == [["0", "1"]]  # the stick up: a tuck
    assert clip._pressed("drop 10", True) == clip._pressed("drop 10", False) == "trigger LT 255 10"  # (RT throws it)


def test_the_runs_are_hidden_silent_and_never_touch_the_profile(tmp_path: Path) -> None:
    exe = tmp_path / "skate 3.exe"; exe.write_bytes(b"MZ"); own = tmp_path / "gamedata"; (own / "profile").mkdir(parents=True)
    (own / "profile" / "SKATER.P").write_bytes(b"red shirt"); (own / "config.ini").write_text("max_fps = 240\nfullscreen = on\n[mods]\nrealistic_mod = on\n", encoding="utf-8")
    record, export = clip.record_run(exe, tmp_path / "work"), clip.export_run(exe, tmp_path / "work")
    for run in (record, export):  # the game writes to its profile and settings: here to copies, with the mods that change his skating off
        given = {name: Path(run.command[run.command.index(name) + 1]) for name in ("--profile-dir", "--config", "--career-progress-save")}
        assert all((tmp_path / "work") in path.parents for path in given.values()) and (given["--profile-dir"] / "SKATER.P").read_bytes() == b"red shirt"
        assert given["--config"].read_text(encoding="utf-8").split() == "max_fps = 240 fullscreen = off [mods] realistic_mod = off".split()
    assert "realistic_mod = on" in (own / "config.ini").read_text(encoding="utf-8")
    assert "--hidden" in record.command and "--mute-audio" in record.command and "--saved-skater" in record.command
    assert "--hidden" in export.command and "null" in export.command and (tmp_path / "work" / "line.txt").is_file()
    assert clip.export_written("BLEND_EXPORT assembling with C:\\blender.exe") and not clip.export_written("BLEND_EXPORT writing x")


def test_the_skater_is_drawn_on_a_clear_background(tmp_path: Path, qapp) -> None:
    from PyQt5.QtGui import QColor, QImage
    from gui import skater_stage as stage
    export = make_export(tmp_path / "export")
    shirt = QImage(8, 8, QImage.Format_RGBA8888); shirt.fill(QColor(200, 30, 30)); shirt.save(str(export / "textures" / "p1.png"))
    skater = clip.read_export(export); views = next(clip.clips(skater.frames)).frames
    try: studio = stage.Studio(skater)
    except Exception as error: pytest.skip(f"no OpenGL on this computer: {error}")
    picture = studio.draw(views[6]); studio.close()
    w, h = picture.width(), picture.height()
    y = lambda metres: round(h * (stage.HIGH - metres) / (stage.HIGH - stage.LOW))
    assert picture.pixelColor(5, 5).alpha() == 0 and picture.pixelColor(w // 2, y(2.2)).alpha() == 0
    middle = picture.pixelColor(w // 2, y(.9))
    assert middle.alpha() == 255 and middle.red() > middle.green() * 2
    box = stage.Studio.box(views[6])  # what is kept of it: all of him, and little else
    seen = [(px, py) for px in range(0, w, 3) for py in range(0, h, 3) if picture.pixelColor(px, py).alpha()]
    assert all(box.contains(px, py) for px, py in seen) and box.width() < 1.4 * (max(x for x, _ in seen) - min(x for x, _ in seen)) and box.height() < 1.3 * (max(y for _, y in seen) - min(y for _, y in seen))
