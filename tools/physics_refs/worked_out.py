#!/usr/bin/env python3
"""Reference numbers worked out from a game's own formulas and its own tuning values, as markdown: one column per game.

  worked_out.py SKATE1.iso SKATE2/data/db/db.big       (both read from the player's copy at run time; nothing is stored)

Formulas: the Skate 1 source, read function by function; Skate 2's port has the same ones except where a line says so.
Not the game running: what comes out of animations and rigid bodies is left out (research/PHYSICS_THREE_GAMES_MEASURED.md)."""
import math, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vault import Vault

DT = 1 / 60


def numbers(v, game):
    out = {}
    g = v.get("physics").floats("WorldGravity")[1]
    out["gravity m/s2"] = g

    # Toolkit_CalcGroundJump (toolkit.cpp:1612): the height of the body's centre over the ground at the top of the pop.
    jump = v.get("physics_jump")
    for speed in (0, 3, 6, 9):
        r = min(speed / jump.f("SpeedResponseMaxSpeed"), 1)
        for label, field in (("weakest", "Min"), ("strongest", "Max")):
            floor = jump.f("AbsoluteMinHeight")
            top = floor + (jump.f(field + "Height") - floor) * jump.graph(field + "HeightVsSpeed", r)
            out[f"pop at {speed} m/s, {label}: body centre at the top m"] = top

    # MapButtonPressToChangeVel (MotionGraphBehaviours.cpp:9361), Toolkit_CalcPushAcceleration (toolkit.cpp:335)
    motion, push = v.get("anim_motion", "pushing"), v.get("physics_push")

    def push_gain(hold, speed):
        return motion.graph("button_time_to_dv", min(hold / motion.graph("button_time_max", speed), 1))

    out["push, A held 0.1 s: speed asked for m/s"] = push_gain(0.1, 0)
    out["push, A held 0.25 s or longer: speed asked for m/s"] = push_gain(1, 5)
    out["push: most speed added in one tick m/s"] = push.f("MaxHumanPushDV")
    out["push: no push above m/s"] = push.f("MaxPushableSpeed")

    # UpdateSpeedModel (mutators.cpp:755) on level smooth ground: the speed it steers for after the last input. After 10 s without input the
    # skater also brakes with a foot (every game; its strength is not worked out), so nothing later is printed.
    surface, friction = v.get("physics_surfaces", "smooth"), v.get("physics_friction")
    speed, way = push.f("MaxPushableSpeed"), 0.0
    for tick in range(1, 601):
        drag = surface.graph("FrictionVsSpeedNew", speed)
        if tick * DT > friction.f("NoInputTime"):
            drag += friction.graph("FrictionVsSpeed_NoInput", speed)
        speed = max(speed - drag * DT, 0)
        way += speed * DT
        if tick in (180, 360, 600):
            out[f"rolling from the push limit: speed {tick // 60} s after the last input m/s"] = speed
    out["rolling from the push limit: way in these 10 s m"] = way
    out["rolling: hands-off drag starts after s"] = friction.f("NoInputTime")

    # CalcManualEffect (mutators.cpp:551)
    manual = v.get("physics_manual")
    for stick in (0.2, 0.6, 1.0):
        out[f"manual, balance input {stick}: board angle steered for deg"] = manual.f("MaxTiltAngle") * (0.75 * stick + 0.25)
    out["manual wobble at 5 m/s: +- deg"] = math.degrees(manual.graph("NoiseVsSpeed", 5) * manual.f("ProceduralNoiseScalar"))  # stored in radians
    out["manual wobble: swings a second"] = manual.f("ProceduralNoiseFreq")

    # The target rate in a planned jump (knownair.cpp:731, curve read at half the air time) and in free air (physicsair.cpp:245, at
    # twice the air time), followed by UpdateBodySpin (physicsreckoning.cpp:1345); Skate 2 has another controller
    if game == 1:
        air, reckoning = v.get("physics_airstates"), v.get("physics_reckoning")
        for label, stretch in (("ollie", 0.5), ("free air", 2)):
            for flight in (0.5, 0.8, 1.2):
                rate = angle = fastest = 0.0
                for tick in range(round(flight * 60)):
                    t = tick * DT
                    target = math.radians(air.f("MaxSpinSpeed")) * air.graph("BodySpinInputFilter", stretch * t)
                    limit = reckoning.graph("SpinSpeedMaxDelta", t)
                    rate += max(-limit, min(limit, (target - rate) * reckoning.f("SpinSpeedSmoothingFactor")))
                    angle += rate * DT
                    fastest = max(fastest, rate)
                out[f"spin, {label} of {flight} s, full spin input: turned deg"] = math.degrees(angle)
            out[f"spin, {label}, full spin input: fastest deg/s"] = math.degrees(fastest)

    # CheckForBadLandingWipeout (physicswipeout.cpp:707)
    bail = v.get("physics_wipeout")
    slow, fast, least = (bail.f(n) for n in ("MinSpeedBeforeCaringAboutLandingWipeout", "MaxSpeedForLandingWipeout", "MaxAngleForGoodLandingAtMaxSpeed"))
    out["landing across: never bails by angle up to m/s"] = slow
    for speed in (10, 12, 15, 20):
        angle = bail.graph("MaxLandingAngleForWipeoutGraph", (speed - slow) / (fast - slow)) * (math.pi / 2 - least) + least
        out[f"landing across at {speed} m/s: bails past deg"] = math.degrees(angle)
    for label, field in (("", "Ground"), (" on stairs", "Stairs")):
        down = bail.f("Wipeout_AirMaxSpeedInto" + field)
        out[f"hard landing{label}: bails past m/s down"] = down
        out[f"hard landing{label}: that is a fall of m"] = down * down / (-2 * g)

    # physicspumping.cpp:112-180; Skate 2: physical_player_pumping_update.rs:82-220. The body rises 0.3 m in 0.4 s at 6 m/s in a
    # transition of 2.5 m, the two smoothing filters settled.
    pump, speed, radius, ticks = v.get("physics_pumping"), 6, 2.5, 24
    rise = min(0.3 / ticks, pump.f("MaxDeltaHeightAllowedPerFrame"))
    gain = 0.0
    for tick in range(ticks):
        if game == 1:
            lever, fade = speed / (radius - pump.f("AverageHeightOfCentreOfMass")), 1
        else:
            lever, fade = speed / radius * pump.graph("PumpVsVel", speed), pump.graph("PumpVsTime", (tick + 1) * DT)
        gain += min(lever * fade * rise * pump.f("PumpEffectFactor"), pump.f("MaxAcceleration") * DT)
    out["pump, 0.3 m stood up in 0.4 s at 6 m/s, radius 2.5 m: gain m/s"] = gain
    out["pump: most gain a second m/s2"] = pump.f("MaxAcceleration")
    if game == 1:
        out["pump: none from this speed up m/s"] = pump.f("PumpMaxVelocityForPumping")
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    one, two = numbers(Vault(sys.argv[1]), 1), numbers(Vault(sys.argv[2]), 2)
    print("| Worked out | Skate 1 | Skate 2 |\n| --- | --- | --- |")
    for k in one:
        print(f"| {k} | {one[k]:.4g} | " + (f"{two[k]:.4g} |" if k in two else "other formula |"))


if __name__ == "__main__":
    main()
