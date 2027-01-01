# Skate 1, 2 and 3: the physics numbers side by side

What each game's own files say, field by field. Read by session s12-data on 23 December 2026.

Tags: **RECOVERED** = read from the game's files or code. **INFERRED** = follows from the files, but the code that uses it was not
followed to the end. **OPEN** = not proved; nobody may fill it in by feel.

- Every value: [PHYSICS_THREE_GAMES_DATA.tsv](PHYSICS_THREE_GAMES_DATA.tsv) (1,784 values: class, collection, field, 64-bit key, type, Skate 1, 2, 3).
- Named code constants of Skate 1 and 2: [PHYSICS_THREE_GAMES_CONSTANTS.tsv](PHYSICS_THREE_GAMES_CONSTANTS.tsv) (904 constants of physics, animation, input and camera).
- Read twice: once by a Python reader made for this, once by the port's own C++ reader. All 31,491 values the two could compare are the same, bit for bit.
  The constants were looked up a second time by a separate search; every one agrees.
- These tables are for reading. The game never reads them: it reads the player's own copy at run time.
- Not in them: the numbers of the movable objects (`livingworld_dynamicobject_characteristics`, Skate 2 and 3). The Skate 2 set reads that class straight from the player's Skate 2: [SKATE2_PHYSICS.md](SKATE2_PHYSICS.md), step 6a.

## 1. The short answer

Of 1,784 values that touch skating, **911 are the same in all three games**. 441 differ only in Skate 3, 351 only in Skate 1, 8 only in
Skate 2, and 73 differ in all three. Most of those are for things the older game does not have at all (off board, skitching,
hand plants, difficulty).

Gravity, trucks, wheels, deck, steering, heading, friction, all 84 surface values, grinds, brakes, reverts, manuals (one Skate 3 field aside) and the pop height curves
are the **same numbers**. So the different feel comes from a short list of numbers, from the code around them, and from the
animation graphs.

### The ten differences that matter most for the feel

| # | What | Skate 1 | Skate 2 | Skate 3 | Where |
|---|---|---|---|---|---|
| 1 | **Difficulty** | none: one set of numbers | none: one set of numbers | Easy, Normal, Hardcore | class `physics_mode` exists only in Skate 3 (section 2) |
| 2 | **Push**: most speed one push may add | 1.5 | 1.5 | Easy 1.5, Normal 0.6 falling to 0.5, Hardcore 0.5 falling to 0.25 | `physics_push/default.MaxHumanPushDV`; Skate 3 `physics_mode.MaxPushDVStart/End` |
| 3 | **Pumping** | strength 6 at any speed, nothing at 12 or faster; another formula (from the curve's radius, rising and falling body both count) | strength 18, times 1.97 when slow, fading from 8.8 up; counts only a rising body | as Skate 2, but times 4 when slow | `physics_pumping/default` `PumpEffectFactor`, `PumpVsVel`, `PumpMaxVelocityForPumping`; code |
| 4 | **Powerslide**: how the stick turns the board | straight: half a stick is half the turn | straight, as Skate 1 | when fast, after 0.5 to 1.5 seconds, half a stick gives only 0.13 of the turn; and a second sliding force by slip angle | Skate 3 `physics_slide/default` `Hash_DE162591FD9D91D7` (blend by speed) into `slide_input_remap`, `Hash_91282E2CC4252731`, `Hash_02AD93E5ABA231D2`. The older games carry `slide_input_remap` but their slide code never reads it: RECOVERED |
| 5 | **Speed wobble** (plus up to 8 for tight trucks and a low crouch, in all three) | starts at 12, full at 22 | same as Skate 1 | Normal starts at 15, full at 33, half as strong; Easy 22, quarter; Hardcore 12, full at 30 | `physics_speed_wobble/default` `SpeedStart`, `SpeedRange`, `AmplitudeVsSpeed`; Skate 3 `physics_mode` |
| 6 | **Turning in the air** | no `physics_bodyspin` class; heading may adjust 135 degrees | body spin curves; 90 degrees, up to 135 on steep ground | as Skate 2 plus three more spin curves | `physics_bodyspin`, `physics_airstates.MaxHeadingAdjustAngle` / `MaxHeadingAdjustVsUpY` |
| 7 | **Board stuck to the feet**: how the board turns to the clip's pose | spring 3600, damping 62.4, at most 10: the whole gap in one tick | 20000, 283, at most 10: about half the gap a tick | as Skate 2 | `physics_animation/default` `SkateboardHookStrength`; the rest is in the code, `SKATE1_PHYSICS.md` row 130. His hips on the board: `HookSoftDsp` 3600 / 5000, `HookSoftDmp` 62.4 (code) / 400 |
| 8 | **Leaving a grind** | every exit pushes sideways with force 90 to 120; blend into the air 1.5 | 50-50 and 5-0 on a ledge push with 10, on a rail 100 / 120; blend 1.5 | sideways force OPEN; blend 0.3 (1.0 for nose and tail slides) | code constants (section 4), motion graph |
| 9 | **Pop with little stick** | 1.33 to 1.71 | 1.33 to 1.71 | Easy always 1.71, Normal 1.33 to 1.71, Hardcore 1.21 to 1.71 | `physics_jump/default` `MinHeight`, `MaxHeight`; Skate 3 `physics_mode.JumpMinHeight/JumpMaxHeight` |
| 10 | **Tricks that exist** | 117 action states: no off board, grind grabs, finger flips, one-foots, hand plants, footplants, hippy jump, skitching | 224: has all of those | 234: also underflips, dark catch, darkslides, more late flips | action graph (section 6) |

Also worth knowing:

- The grind magnet (`GrindLockDist`) is 0.9 in Skate 1, Skate 2 and Skate 3 Normal, 1.35 on Easy and 0.15 on Hardcore.
- Landing sideways: Skate 1 and 2 do not look at the angle at all below 9 m/s along the ground
  (`MinSpeedBeforeCaringAboutLandingWipeout`). Above it the limit is graph(x) times a right angle, x running from 0 at 9 m/s to 1 at
  27.77 m/s (`MaxLandingAngleForWipeoutGraph`, `MaxSpeedForLandingWipeout`; `MaxAngleForGoodLandingAtMaxSpeed` is 0). RECOVERED from both games' code.
  Skate 3's ready-made curve `Hash_4F08D9BAE6831524` allows 2 to 3.7 degrees more, before the difficulty's own factor.
- A body flip starts on its own after 0.8 seconds in the air in Skate 1 and 2 (`MinAirTimeForBodyFlip`); Skate 3 takes 0.8 to 1.2 by the slope
  you will land on (`Hash_AA79C93673533C5B`). RECOVERED.
- Braking in a manual: Skate 3 aims at a tilt of its own (`BrakeTiltAngle`), the older games keep the normal one. RECOVERED.

Units as the games store them: speeds in metres per second, angles in the unit the field's own code uses. Row 8 is INFERRED: the numbers
are RECOVERED, the way the older code uses them follows from the names and from Skate 3's code.

## 2. What Skate 1 and 2 have instead of Easy, Normal and Hardcore

**Nothing: one fixed set of numbers.** Neither game has a class `physics_mode`. What Skate 3 keeps per difficulty sits in the
older games as single values in the ordinary classes, or as constants in the code.

Skate 3's own `physics_mode/default` record holds Skate 2's numbers: in every row below where both have a number, the two are equal.
Skate 3 Normal is that record with 6 values changed: both push limits, the two wobble values, and the two for manual balance.

| Skate 3 `physics_mode` field | What it does | default | Easy | Normal | Hardcore | Motorized | Skate 2 | Skate 1 | Where the older games keep it |
|---|---|---|---|---|---|---|---|---|---|
| `JumpMinHeight` | lowest pop | 1.33 | 1.71 | 1.33 | 1.21 | 1.33 | 1.33 | 1.33 | `physics_jump/default.MinHeight` RECOVERED |
| `JumpMaxHeight` | highest pop | 1.71 | 1.71 | 1.71 | 1.71 | 1.71 | 1.71 | 1.71 | `physics_jump/default.MaxHeight` RECOVERED |
| `Hash_BE3F74F978D777E5` | lowest pop out of a manual | 1.33 | 1.53 | 1.33 | 1.33 | 1.33 | 1.33 | 1.33 | the same `MinHeight`: the older games have one lowest pop. INFERRED |
| `JumpHeightOverrideEnabled` | a fast flick of the stick may raise the pop | true | true | true | false | true | no such thing (false) | no such thing (false) | both older games' `SetTrickHeight` hands on the trick height alone; Skate 3 adds a `JumpHeightOverride` from the flick's speed RECOVERED |
| `MaxPushDVStart` / `MaxPushDVEnd` | most speed one push adds, slow / fast | 1.5 / 1.5 | 1.5 / 1.5 | 0.6 / 0.5 | 0.5 / 0.25 | 1.5 / 1.5 | 1.5 | 1.5 | `physics_push/default.MaxHumanPushDV`, one value at all speeds RECOVERED |
| `AutoPushEnabled` | pushes by itself | false | true | false | false | false | no such thing | no such thing | false |
| `GrindLockDist` | how far a grind pulls you in | 0.9 | 1.35 | 0.9 | 0.15 | 0.9 | 0.9 | 0.9 | `physics_trajectory/default.GrindLockToCentreDist` (`GrindLockToTipDist` is 0) RECOVERED value |
| `Hash_3097A69281990652` / `Hash_FA4CDBAE0DFD1FAD` | pop out of a 50-50, 5-0, backslash: weak / strong | 2.5 / 2.5 | 2.5 / 2.5 | 2.5 / 2.5 | 0.5 / 2 | 2.5 / 2.5 | 2.5 | 2.5 | code constant `kGrindCommonJumpVert` RECOVERED |
| `Hash_B2B1170AFFC8AC69` / `Hash_1B3E9F9C836D287D` | pop out of a boardslide | 2.61 / 2.61 | 2.61 / 2.61 | 2.61 / 2.61 | 1.61 / 2 | 2.61 / 2.61 | 2.61 | 2.61 | code constant `kBoardslideJumpVert` RECOVERED |
| `Hash_703829BD711E54DE` / `Hash_0F2473E9125079F0` | pop out of a nose or tail slide | 2.61 / 2.61 | 2.61 / 2.61 | 2.61 / 2.61 | 1 / 2 | 2.61 / 2.61 | 2.61 | 2.61 | code constant `kTipslideJumpVert` RECOVERED |
| `PumpEffectFactor` | pump strength | 18 | 18 | 18 | 18 | 18 | 18 | **6** | `physics_pumping/default`, same name RECOVERED |
| `PumpEffectFactorAbsorption` | speed lost by a bad pump | 1 | 1 | 1 | 9 | 1 | 1 | 1 | `physics_pumping/default`, same name RECOVERED |
| `Hash_D77AFD320B6241C5` | most speed a pump adds per second | 10 | 10 | 10 | 8 | 10 | 10 | **11** | `physics_pumping/default.MaxAcceleration` RECOVERED |
| `Hash_09D1AEE3D7D8A4A7` | most speed a pump takes per second | 0 | 0 | 0 | 8 | 0 | 0 | 0 | `physics_pumping/default.MaxDeceleration` RECOVERED |
| `UnintentionalPumpScalar` | pump you did not ask for | 0.7 | 1 | 0.7 | 0 | 0.7 | 0.7 | no such field | `physics_pumping/default`, same name. Skate 1's pump code has no such factor (1). RECOVERED |
| `Hash_77AFCE78FE1206CA` | speed where wobble starts | 12 | 22 | 15 | 12 | 25 | 12 | 12 | `physics_speed_wobble/default.SpeedStart` RECOVERED value |
| `Hash_5B57F2CCCCEEF430` | wobble strength | 1 | 0.25 | 0.5 | 1 | 0 | no such factor (1) | no such factor (1) | INFERRED |
| `MaxAutoBodySpinSpeed` | automatic body spin | 8 | 8 | 8 | 0.5 | 8 | 8 | 8 | `physics_airstates/default`, same name RECOVERED |
| `EasyBodySpins` | spins with help | false | true | false | false | true | no such field | no such field | false. INFERRED |
| `PerfectBodyFlips` | flips with help | false | true | false | false | false | no such field | no such field | false. INFERRED |
| `Wipeout_GroundXZAcceleration` | bump that throws you off | 7.1 | 9 | 7.1 | 7.1 | 7.1 | 7.1 | 7.1 | `physics_wipeout/default`, same name RECOVERED |
| `WipeoutCheckForBadLanding` | bail on a sideways landing | true | true | true | true | false | always checks | always checks | code RECOVERED |
| `Hash_D978550D6DB4E6F7` | how forgiving that check is | 1 | 1.5 | 1 | 1 | 1 | no such factor (1) | no such factor (1) | INFERRED |
| `Hash_CC890A3BDCF6290A` | bail when squashed | true | false | true | true | false | always checks | on (`kWipeoutSkeletonSquashedEnabled`) | code RECOVERED |
| `Hash_2B913C786BEFF4CD` | bail when falling upside down | true | false | true | true | true | has the limits | has the limits | `physics_wipeout/default.Wipeout_AirFallingMinUpY` -0.7, `..MaxAngle` -0.4 in all three; the older games always check. RECOVERED |
| `Hash_84CB2F459F3FC811` | braking in a manual: spin speed from which the correcting force works | 4 | 4 | 5 | 2 | 4 | no such force (never) | no such force (never) | both older games' manual code always hands back a correcting force of zero RECOVERED |
| `Hash_F8CBC0F5FEF2240E` | braking in a manual: correct the board (true) or end the manual (false) | false | false | true | true | false | neither | neither | true with a speed never reached does neither; only Skate 3's motion graph has `PhysicsWantsManualExit` RECOVERED |
| `Hash_5548109D7B0CB70C` | bad surfaces count as better ones | false | true | false | false | false | no such field | no such field | false. INFERRED |
| `MotorEnabled` / `MotorTopSpeed` | motor | false / 0 | false / 0 | false / 0 | false / 0 | true / 90 | no such field | no such field | off |

## 3. How to read a value from the older games

- **Not set means zero.** RECOVERED. If a class defines a field and a record does not set it, both older games hand the code a block of zeros
  (`Attrib::DefaultDataArea`). Shown as `not set (0)`.
- **`-` means the game has no such field at all.** That is not zero. Nothing may be made up for it: the reader's list says for each one what
  happens and why.
- Values of a child record come from its parents when it does not set them itself, as the games do.

| Game | Files (from the game's own disc) | Classes | Records | Field names known |
|---|---|---|---|---|
| Skate 1 | `data/db/skater.vlt`, `skater.bin` | 147 | 4,252 | all 2,907 |
| Skate 2 | `data/db/db.big`: `skater.vlt`, `skater.bin` | 304 | 4,596 | 2,932 of 4,350 |
| Skate 3 | `db.big`: `skaterschema.vlt/.bin`, `skatercollections.vlt/.bin` | 329 | 6,849 | 2,922 of 4,980 |

Fields whose name is not known are shown as `Hash_` plus their 64-bit key; the key is the same in all games, so they compare just as well.
Skate 1 spells one class `physics_feetiK`; it is listed as `physics_feetik`.

### Skating classes one game does not have

| Missing in | Classes |
|---|---|
| Skate 1 and 2 | `physics_mode`, `physics_biped`, `physics_wipeout_control` |
| Skate 1 | `inputlistener`, `physics_bodyspin`, `physics_deck_wobble`, `physics_footplantmanager`, `physics_handplantmanager`, `physics_handplantpositionselector`, `physics_handplanttrajectory`, `physics_landingondeck`, `physics_skatecontroller`, `physics_skaterik`, `physics_skeletonik`, `physics_state_boneless`, `physics_state_offboard`, `..._air`, `..._jump`, `..._pushing`, `physics_state_skitching`, `anim_handplant`, `anim_skitching`, `anim_wipeout`, `anim_moveobjects`, `camera_shots`, `camera_droppredictor` |
| Skate 1, records | `anim_motion/finger_flip`, `/hippy_flip`, `/locomotion` |

### Records with a different layout

| Record | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|
| `physics_skeleton_drives`, one body part | 24 bytes: ragdoll drive, ragdoll drive at start, collision drive, collision drive at the root, compliant, priority | 32 bytes: ragdoll at start, ragdoll, controlled, end, collision, collision at the root, compliant, priority | 36 bytes: Skate 2's with one more number after `end`: the strength of the limbs you steer in a bail, Skate 3 only (1 for every part) |
| `anim_motion/auto_pump.auto_pump_max_crouch` | one number, 0.95 | curve of four points | curve of four points |

## 4. Constants in the code of Skate 1 and Skate 2

RECOVERED. Both older games keep more tuning as named constants in the program: in the list, Skate 1 has 417, Skate 2 762. 275 have the same name in both, and only 6 of those have a different value. Skate 3's retail program has no names for them, so its side is OPEN here. The constants are part of the program, not of a data file.

| Section | Constant | Skate 1 | Skate 2 |
|---|---|---|---|
| Physics_Grinds_Pairs | kMaxPairDist | 0.6 | 0.1 |
| Physics_States_5050 | k5050ExitNudgeForce | 100.0 | 10.0 |
| Physics_States_5o | k5_OExitNudgeForce | 120.0 | 10.0 |
| Physics_States_Boardslide | kContactDist_Boardslide | 0.058 | 0.06 |
| Physics_States_Tipslide | kContactDist_Tipslide | 0.05 | 0.06 |
| Physics_Teleport | kLWTestRadius | 0.4 | 0.6 |

In only one of the two, and felt on the board:

| Section | Constant | Skate 1 | Skate 2 |
|---|---|---|---|
| Physics_States_5050 | k5050ExitNudgeForce_Rail | - | 100.0 |
| Physics_States_5o | k5_OExitNudgeForce_Rail | - | 120.0 |
| Physics_States_GrindCommon | kGrindCommonExitLift | 125.0 | - |
| Physics_States_5050 | k5050ExitLift | - | 0.0 |
| Physics_States_5050 | k5050ExitLift_Rail | - | 125.0 |
| Physics_States_5o | k5_OExitLift | - | 0.0 |
| Physics_States_5o | k5_OExitLift_Rail | - | 125.0 |
| Physics_States_Boardslide | kBoardslideExitLift | - | 125.0 |
| Physics_States_Backslash | kBackslashExitLift | - | 125.0 |
| Physics_Grinds_Control | k5_OGrabGrindHoldUpMultiplier | - | 10.0 |
| Physics_Grinds_Pairs | kMaxPairDistY | - | 0.02 |
| Physics_Manual | kWrongWheelScalar | - | 0.5 |
| Physics_Pumping | kTimeToConsiderPumpingMode | - | 0.5 |
| Physics_Reckoning_BodySpin | kBodySpinBlend | - | 1.0 |
| Physics_Reckoning_BodySpin | kBodySpinDerivativeScalar | - | 1.5 |
| Physics_Reckoning_BodySpin | kBodySpinInputBlend | - | 0.2 |
| Physics_Reckoning_BodySpin | kBodySpinInputFade | - | 0.96 |
| Physics_Reckoning_BodySpin | kDerivativeThreshold | - | 0.1 |
| Physics_Reckoning_BodySpin | kMaxAutoSpinMag | - | 2.0 |
| Physics_Reckoning_BodySpin | kMaxBodySpinSpeedToForceAutoAdjust | - | 0.02 |
| Physics_Skateboard_Drives | kSkateboardLinSoftDriveDisp | - | 5000.0 |
| Physics_Skateboard_Drives | kSkateboardLinSoftDriveStr | - | 0.5 |
| Physics_Skateboard_Drives | kSkateboardSoftDriveDisp | - | 20000.0 |
| Physics_Skateboard_Drives | kSkateboardSoftDriveStr | - | 10.0 |
| Physics_Skateboard | kMaxJumpError | - | 7.0 |
| Physics_States_Boardslide | kTruckAvoidForce | - | 10.0 |
| Physics_States_Boardslide | kTruckClearance | - | 0.16 |
| Physics_States_Boardslide | kVelDampingScalar | - | 20.0 |

By their names, Skate 1 lifts and pushes the board the same way off everything, and Skate 2 does that only on rails: off a ledge its 50-50 and 5-0 leave with a tenth of the sideways push and no lift. INFERRED: the code that picks between the two is for the logic sessions.

## 5. Every value that differs, by system

Only rows that differ. The rows that are the same, and the values of classes Skate 1 does not have, are in the TSV. `physics_mode` is in section 2. `physics_wipeout_control` (126 values, stick control while bailing) and `physics_biped` (13, walking) exist only in Skate 3 and are only in the TSV. Curves are written `input:output`.

### Air, pop and body spin

**`physics_airstates`**. 28 values compared, 18 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | MaxHeadingAdjustVsUpY | - | curve 0:135 0.7117264:135 0.7785016:131.625 0.8501629:118.6071 0.8925081:102.2143 0.9136808:94.01786 0.9364821:90 1:90 | curve 0:135 0.7117264:135 0.7785016:131.625 0.8501629:118.6071 0.8925081:102.2143 0.9136808:94.01786 0.9364821:90 1:90 |
| default | Hash_136FA41A2878E71E | - | 7 | 7 |
| default | Hash_0E3C6CBCE1494428 | - | 1.8 | 1.8 |
| default | Hash_BAC43A7A1C428AAF | - | 5 | 5 |
| default | Hash_F92BFCF1F71C9361 | - | 1.6 | 1.6 |
| default | MaxHeadingAdjustAngle | 135 | 90 | 90 |
| default | Hash_AA79C93673533C5B | - | - | curve 0:1.2 0.1254072:1.2 0.3110749:1.2 0.4967427:1.11 0.5700326:1.01 0.6954398:0.8614286 0.8648208:0.8 1:0.8 |
| default | MinAirTimeForBodyFlip | 0.8 | 0.8 | - |
| default | MaxAutoBodySpinSpeed | 8 | 8 | - |
| default | UseComCorrectionOnPhysAirState | false | false | - |

**`physics_bodyspin`**. Skate 1 has no such class. 7 of 11 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_D7C6855B7814D048 | - | - | curve 0:2.25 0.05537459:5.528571 0.1335505:7.553572 0.2508143:7.971429 0.4039088:7.682143 0.6677524:6.653571 1.026059:5.560714 2:3.664286 |
| default | Hash_BEA30B5DC6AFF26A | - | - | curve 0:1 0.08306189:0.9071429 0.1547231:0.8285714 0.237785:0.7535715 0.3778502:0.6714286 0.5553746:0.5821428 0.7736157:0.5071428 1:0.4964286 |
| default | DerivativeBodySpinVsTime | - | curve -0.4967427:0 -0.3745928:0.05 -0.252443:1 0:1 0.1351792:1 0.228013:0.6285715 0.3371335:0.3857143 0.5:0.2857143 | curve -0.4967427:0 -0.3745928:0.05 -0.2540717:1 0:1 0.1351792:1 0.228013:0.6285715 0.3371335:0.3857143 0.5:0.2857143 |
| default | Hash_3974F0228331EB22 | - | - | curve -0.5:0 -0.3680782:0.05714286 -0.2557003:1 -0.03257328:1 0.04397392:1 0.07166123:1 0.09609121:1 0.5:1 |

**`physics_jump`**. 19 values compared, 13 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | HippyJumpMinHeight | - | 1.35 | 1.35 |
| default | Hash_7461BF1DEF2599D0 | - | 1.65 | 1.65 |
| default | AbsoluteMinHeight | 1 | 0.95 | 0.95 |
| default | MaxHeight | 1.71 | 1.71 | - |
| default | MinHeight | 1.33 | 1.33 | - |
| default | VerticalEnable | true | true | - |

**`physics_reckoning`**. 54 values compared, 50 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | DynamicSpeedMaxDeltaGraphZ | curve 0:0.07094592 0.1547231:0.09797299 0.2850163:0.152027 0.3778502:0.2736486 0.7459283:0.847973 0.8387622:0.9493243 0.9462541:0.9898649 1:1 | curve 0:0.07094592 0.1742671:0.2364865 0.3257329:0.4898649 0.4527687:0.9155405 0.514658:1 0.6156352:0.8175676 0.7557003:0.2398649 1:0.0608108 | curve 0:0.07094592 0.1742671:0.2364865 0.3257329:0.4898649 0.4527687:0.9155405 0.514658:1 0.6156352:0.8175676 0.7557003:0.2398649 1:0.0608108 |
| default | DynamicSpeedMaxDeltaXScale | 12 | 24 | 24 |
| default | VertJumpAlignMinJumpDirY | 0.85 | 0.85 | 0.8 |
| default | VertJumpAlignMaxGroundNormalY | 0.15 | 0.15 | 0.2 |

**`physics_trajectory`**. 53 values compared, 46 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | GrindPenaltyVsDistToGrind | curve 0:-1000 0.03298048:-764.286 0.06376221:-610.714 0.1150652:-428.5714 0.1876222:-278.5714 0.2902279:-142.8571 0.3818404:-50.00001 0.45:0 | curve 0:-1000 0.03298048:-764.286 0.06376221:-610.714 0.1150652:-428.5714 0.1876222:-278.5714 0.2902279:-142.8571 0.3818404:-50.00001 0.45:0 | curve 0:-1000 0.03664498:-764.286 0.0708469:-610.714 0.1278502:-428.5714 0.2084691:-278.5714 0.3224754:-142.8571 0.4242671:-50.00001 0.5:0 |
| default | TrajectoryMaxTime | 3.5 | 4 | 4 |
| default | TrajectoryMaxDrop | - | 40 | 40 |
| default | RequiredAngleVsHeight | - | curve -0.5:1.7 -0.4087948:1.7 -0.2312703:1.542143 -0.08143324:1.056429 0:-0.01214283 0.08469057:-1.117143 0.2719869:-1.687857 0.5:-1.7 | curve -0.5:1.7 -0.4087948:1.7 -0.2312703:1.542143 -0.08143324:1.056429 0:-0.01214283 0.08469057:-1.117143 0.2719869:-1.687857 0.5:-1.7 |
| default | GrindLockToTipDist | 0 | 0 | - |
| default | GrindLockToCentreDist | 0.9 | 0.9 | - |
| default | NumTrajectories | 7 | - | - |

### Push, pump, powerslide, manual, wobble

**`physics_push`**. 5 values compared, 3 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_501D5581043D7D3C | - | - | 8 |
| default | MaxHumanPushDV | 1.5 | 1.5 | - |

**`physics_pumping`**. 23 values compared, 11 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | PumpVsVel | - | curve 0:1.971429 2.241042:1.492857 4.612378:1 7.009772:1 8.807817:0.9642857 10.68404:0.5714286 12.19544:0.1571429 14.20195:0.007142857 | curve 0:4 2.449511:2.442857 4.560261:1.1 7.009772:1 8.807817:0.9642857 10.68404:0.5714286 12.19544:0.1571429 14.20195:0.007142857 |
| default | PumpVsTime | - | curve 0:1 0.4022801:1 0.5065147:0.8964286 0.5716612:0.7321429 0.6530945:0.4321429 0.7410423:0.2464286 0.8615635:0.1142857 0.995114:0.09642857 | curve 0:1 0.4022801:1 0.5065147:0.8964286 0.5716612:0.7321429 0.6530945:0.4321429 0.7410423:0.2464286 0.8615635:0.1142857 0.995114:0.09642857 |
| default | CompressionVsDeckAngle | curve 0:0 0.06086956:0.2533784 0.1119565:0.4189189 0.1630435:0.6013514 0.2391304:0.7668919 0.3163044:0.8817568 0.3706522:0.929054 0.5282609:1 | curve 0:0 0.06086956:0.2533784 0.1119565:0.4189189 0.1630435:0.6013514 0.2391304:0.7668919 0.3127036:0.8783784 0.3706522:0.929054 0.5282609:1 | curve 0:0 0.06086956:0.2533784 0.1119565:0.4189189 0.1630435:0.6013514 0.2391304:0.7668919 0.3127036:0.8783784 0.3706522:0.929054 0.5282609:1 |
| default | MinChangeInCOMBeforePumping | 0.006 | 0.004 | 0.004 |
| default | MaxDeltaHeightAllowedPerFrame | 0.02 | 0.006 | 0.006 |
| default | PumpEffectFactor | 6 | 18 | - |
| default | PumpEffectFactorAbsorption | 1 | 1 | - |
| default | UnintentionalPumpScalar | - | 0.7 | - |
| default | EnablePumping | true | true | - |
| default | MaxAcceleration | 11 | 10 | - |
| default | MaxDeceleration | 0 | 0 | - |
| default | PumpMaxVelocityForPumping | 12 | - | - |

**`physics_slide`**. 6 values compared, 1 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | slide_input_remap | curve 0:0 0.1140065:0.05357143 0.237785:0.1571429 0.3534202:0.5142857 0.480456:0.7035714 0.6270359:0.8428571 0.8729641:0.95 1:1 | curve 0:0 0.1140065:0.05357143 0.237785:0.1571429 0.3534202:0.5142857 0.480456:0.7035714 0.6270359:0.8428571 0.8729641:0.95 1:1 | curve 0:0 0.05374593:0.005357145 0.1530945:0.01607143 0.2638437:0.03571428 0.3827361:0.0732143 0.5309446:0.15 0.6775244:0.3357143 1:1 |
| default | Hash_02AD93E5ABA231D2 | - | - | curve 0:0 1.270358:0.03928572 2.833876:0.1107143 5.04886:0.2714286 7.882736:0.6571429 9.087948:0.9607143 10.16287:1 20:1 |
| default | Hash_91282E2CC4252731 | - | - | curve 0:0 8.208468:3.692857 24.82085:22 50.61889:22 69.18566:14.3 85.60261:8.721429 97.52443:5.264286 120:0 |
| default | Hash_DE162591FD9D91D7 | - | - | curve 0:0 2.81759:0 3.876221:0.08928572 5.309446:0.2571429 6.791531:0.7 7.931596:0.9178572 8.794788:1 10:1 |
| default | PowerSlideForceYOffset | -2 | -0.1 | -0.12 |

**`physics_manual`**. 26 values compared, 25 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | BrakeTiltAngle | - | - | 30 |

**`physics_speed_wobble`**. 13 values compared, 10 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | AmplitudeVsSpeed | curve 0.001141552:0 0.1712329:0.1587838 0.2671233:0.3952703 0.402968:0.597973 0.5799087:0.6824324 0.7568493:0.7466216 0.8789954:0.8310811 1:1 | curve 0.001141552:0 0.1712329:0.1587838 0.2671233:0.3952703 0.402968:0.597973 0.5799087:0.6824324 0.7568493:0.7466216 0.8789954:0.8310811 1:1 | curve 0.001141552:0 0.1824104:0.05743241 0.3273616:0.1756757 0.4869707:0.4189189 0.6302931:0.625 0.7568493:0.7466216 0.8762215:0.9222973 1:1 |
| default | SpeedRange | 10 | 10 | 18 |
| default | SpeedStart | 12 | 12 | - |

### Feet, board hook, carving, body motion

**`physics_animation`**. 73 values compared, 54 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_67E37E9B7D679C93 | - | 0 0 0 0 | 0 0 0 0 |
| default | ScaleQuicknessAtSpeed | - | curve 0:1 9.446254:1 11.49837:0.9392857 15.30945:0.5392857 17.36156:0.2928571 18.33876:0.15 19.18567:0.05 20:0 | curve 0:1 9.446254:1 11.49837:0.9392857 15.30945:0.5392857 17.36156:0.2928571 18.33876:0.15 19.18567:0.05 20:0 |
| default | LandingOnDeckBLendVsTime | - | curve 0:1 0.01693811:1 0.03543975:0.9357143 0.05368075:0.7285714 0.07035827:0.5071428 0.09719872:0.2607143 0.1206515:0.06428572 0.16:0 | curve 0:1 0.01693811:1 0.03543975:0.9357143 0.05368075:0.7285714 0.07035827:0.5071428 0.09719872:0.2607143 0.1206515:0.06428572 0.16:0 |
| default | SpeedWobbleTurnBlend | curve 0:1 0.02931596:1 0.3175896:0.04 1:0.02 | curve 0:1 0.02931596:1 0.3469055:0.1875 1:0.1953125 | curve 0:1 0.02931596:1 0.3469055:0.1875 1:0.1953125 |
| default | LandingSketchyTwistSpin | curve 0:0 0.2667683:0 0.6493902:0.5416666 1:1 | curve 0:0 0.2667683:0 0.6493902:0.5416666 1:1 | curve 0:0 0.2605863:0.5069444 0.5618892:0.8125 1:1 |
| default | AnimationTurnDirFilter | 0.03 0.02 0.01 0.04 | 0.01 0.04 0.01 0.05 | 0.01 0.04 0.01 0.05 |
| default | SkateboardHookStrength | 10 | 1 | 1 |
| default | Hash_57DE6FA1C14EE909 | - | 10000 | 10000 |
| default | QuicknessMaxDelta | 0.01 | 0.0035 | 0.0035 |
| default | HookSoftDsp | 3600 | 5000 | 5000 |
| default | HookSoftDmp | - | 400 | 400 |
| default | HoldingMinVal | 0.005 | 0.02 | 0.02 |
| default | HoldingMaxAcceleration | 0.01 | 0.02 | 0.02 |
| default | HoldingBlendUp | 0.03 | 0.02 | 0.02 |
| default | AnimationTurnWobbleScalar | 0.3 | 1 | 1 |
| default | UseJoints | true | true | - |
| default | QuicknessMaxDeltaVsLeanDelta | curve 0:0.1554054 0.04723127:0.1621622 0.1726384:0.1959459 0.3794788:0.2094595 0.5211726:0.2094595 0.6791531:0.2094595 0.8680782:0.1959459 1:0.1790541 | - | - |
| default | AnimationTurnDirFilterSlow | 0.01 0.04 0.01 0.05 | - | - |
| default | QuicknessMaxLeanDelta | 0.08 | - | - |

**`physics_feet`**. 22 values compared, 14 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | AntiFlipTorqueZ | curve 0:0 0.1612378:0 0.228013:0.02285714 0.3371336:0.08571433 0.509772:0.1971429 0.6693811:0.2942856 0.9022802:0.4 1:0.4 | curve 0:0 0.2068404:0 0.2736156:0.03857143 0.3355049:0.08285715 0.509772:0.1971429 0.6693811:0.2942856 0.9022802:0.4 1:0.4 | curve 0:0 0.2068404:0 0.2736156:0.03857143 0.3355049:0.08285715 0.509772:0.1971429 0.6693811:0.2942856 0.9022802:0.4 1:0.4 |
| default | LandingOnDeckOffset | - | -0.04 | -0.04 |
| default | LandingOnDeckEffectScalar | - | 0.8 | 0.8 |
| default | FootForceOffset | 1 | 0.22 | 0.22 |
| default | AbsorptionFootForceScalar | - | 10 | 10 |
| default | AbsorptionFootForceRearScalar | - | 0.5 | 0.5 |
| default | Hash_19C804C3E3E2B566 | - | 0.71 | - |
| default | WallRideMaxWallY | 0.5 | 0.5 | - |

**`physics_feetik`**. 5 values compared, 0 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| postphysicsik | IKBoneOnDeckBBox | 0.2 0.06 0.4 0 | not set (0) | 0 0 0 0 |
| postphysicsik | distToeTop | 0.025 | not set (0) | 0.025 |
| postphysicsik | distToeTip | 0.03 | not set (0) | 0.03 |
| postphysicsik | distToeSole | 0.01 | not set (0) | 0.01 |
| postphysicsik | distToeSide | 0.02 | not set (0) | 0.02 |

**`anim_carving`**. 10 values compared, 3 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | slowMagMap | - | curve 0:1.1 0.2386018:1.1 0.4628876:1.1 0.6299088:1.1 0.8303343:1.1 1.03076:1.1 1.226413:1.1 1.426839:1.1 1.632037:1.1 1.822918:1.1 2.013799:1.1 2.204681:1.1 2.428967:1.1 2.662796:1.1 2.887082:1.1 3.14:1.1 | curve 0:1.1 0.2386018:1.1 0.4628876:1.1 0.6299088:1.1 0.8303343:1.1 1.03076:1.1 1.226413:1.1 1.426839:1.1 1.632037:1.1 1.822918:1.1 2.013799:1.1 2.204681:1.1 2.428967:1.1 2.662796:1.1 2.887082:1.1 3.14:1.1 |
| default | slowAngleMap | - | curve 0:0 3.14:3.14 | curve 0:0 3.14:3.14 |
| default | quickMagMap | - | curve 0:1.1 0.1861094:1.1 0.4056231:1.1 0.5821885:1.1 0.7348936:1.1 0.9830396:1.1 1.259818:1.1 1.436383:1.1 1.632037:1.1 1.822918:1.1 2.032888:1.1 2.328754:1.1 2.481459:1.1 2.763009:1.1 2.968207:1.1 3.14:1.1 | curve 0:1.1 0.1861094:1.1 0.4056231:1.1 0.5821885:1.1 0.7348936:1.1 0.9830396:1.1 1.259818:1.1 1.436383:1.1 1.632037:1.1 1.822918:1.1 2.032888:1.1 2.328754:1.1 2.481459:1.1 2.763009:1.1 2.968207:1.1 3.14:1.1 |
| default | quickAngleMap | - | curve 0:0 0.2045603:0.1557025 0.4449186:0.376281 0.6239088:0.5060331 0.8233551:0.7266116 0.9870033:0.94719 1.196678:1.180744 1.452378:1.492149 1.62114:1.725703 1.784788:1.907355 2.014919:2.114959 2.204137:2.348512 2.413811:2.49124 2.613257:2.659917 2.863844:2.893471 3.14:3.14 | curve 0:0 0.2045603:0.1557025 0.4449186:0.376281 0.6239088:0.5060331 0.8233551:0.7266116 0.9870033:0.94719 1.196678:1.180744 1.452378:1.492149 1.62114:1.725703 1.784788:1.907355 2.014919:2.114959 2.204137:2.348512 2.413811:2.49124 2.613257:2.659917 2.863844:2.893471 3.14:3.14 |
| default | blend_lean_in | curve 0:0 0.07381193:0.025 0.1557128:0.08571429 0.252275:0.2071429 0.3331648:0.3571429 0.3938321:0.525 0.4610718:0.7428572 0.5:1 | curve 0:0 0.1416939:0.04285714 0.2508143:0.1107143 0.3713355:0.2464286 0.6107492:0.8357143 0.728013:0.9357143 0.8566776:0.975 1:1 | curve 0:0 0.1416939:0.04285714 0.2508143:0.1107143 0.3713355:0.2464286 0.6107492:0.8357143 0.728013:0.9357143 0.8566776:0.975 1:1 |
| default | slowAngleOffset | - | 0 | 0 |
| default | quickAngleOffset | - | 0.45 | 0.45 |

**`anim_motion`**. 106 values compared, 95 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| auto_pump | auto_pump_max_crouch | 0.95 | curve 0:0.15625 2.006515:0.7578125 3.205212:0.9296875 8:0.9453125 | curve 0:0.15625 2.006515:0.7578125 3.205212:0.9296875 8:0.9453125 |
| body_flip | extend_bodyflip_gesture | 0.3 | 0.3 | 0.1 |
| jumping | offboard_preland_disttocom_vel_multiplier | - | not set (0) | 1 |
| grind_height | max_grind_disttocog | 0.95 | 0.95 | 0.85 |
| inair_disttocog | Hash_3153BF8F1D1BD2E3 | - | curve 0:1.792857 0.2442997:1.085714 0.5179153:0.6642857 0.8045602:0.3428572 1.042345:0.15 1.348534:0.03571429 1.638436:0 2:0 | curve 0:1.792857 0.2442997:1.085714 0.5179153:0.6642857 0.8045602:0.3428572 1.042345:0.15 1.348534:0.03571429 1.638436:0 2:0 |
| inair_disttocog | offboard_preland_disttocom_vel_multiplier | - | 1 | 1 |
| inair_disttocog | landingondeck_disttocog | - | 0.51 | 0.51 |
| hippy_flip | antic_length_to_hippy_height | - | curve 0:0 0.07736156:0.03214286 0.1522801:0.08571429 0.22557:0.1607143 0.3200326:0.2892857 0.3843648:0.4642857 0.4413681:0.6821429 0.5:1 | curve 0:0 0.07736156:0.03214286 0.1522801:0.08571429 0.22557:0.1607143 0.3200326:0.2892857 0.3843648:0.4642857 0.4413681:0.6821429 0.5:1 |
| locomotion | Hash_320F3450E99AB013 | - | 0.0125 | 0.0125 |
| locomotion | Hash_F2CDCA4243861327 | - | 0.0125 | 0.0125 |
| finger_flip | Hash_E0C1407B688858AD | - | curve 0:1 0.08143322:0.9107143 0.1563518:0.7714286 0.2092834:0.5642857 0.259772:0.3428572 0.3379479:0.1642857 0.4218241:0.07857143 0.5:0 | curve 0:1 0.08143322:0.9107143 0.1563518:0.7714286 0.2092834:0.5642857 0.259772:0.3428572 0.3379479:0.1642857 0.4218241:0.07857143 0.5:0 |

**`inputlistener`**. Skate 1 has no such class. 10 of 11 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_05BA8B52C23B3481 | - | curve 0:1 0.1856678:1 0.286645:1 0.4201954:1 0.6172639:1 0.7263843:1 0.8338762:1 1:1 | curve 0:1 0.04071661:1 0.1123779:1 0.1824104:0.5357143 0.6270359:0.6892857 0.7100977:0.9464286 0.8094463:1 1:1 |

**`skater_breadcrumbs`**. 9 values compared, 7 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | MinDistBeforeNewBreadCrumb | 1 | 1 | 1.5 |
| default | CapsuleRadiusForCollisionTest | 0.7 | 0.7 | 0.5 |

### Wipeouts and collision

**`physics_wipeout`**. 86 values compared, 47 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_4F08D9BAE6831524 | - | - | curve 9.256667:1.6 11.74126:1.297277 14.12932:1.032478 17.05407:0.7838382 20.41898:0.5729586 23.6256:0.4108791 26.27748:0.3028571 27.77:0.2628572 |
| default | WipeoutGroundLightDMOScalar | - | 3 | 3 |
| default | WipeoutAirLightDMOScalar | - | 3 | 3 |
| default | Wipeout_OB_VehicleScalar | - | 0.35 | 0.35 |
| default | Wipeout_OB_VehicleContact | - | 6 | 6 |
| default | Wipeout_OB_SkeletonMaxDisp | - | 0.3 | 0.3 |
| default | Wipeout_OB_SkeletonMaxContactArms | - | 20 | 20 |
| default | Wipeout_OB_SkeletonMaxContact | - | 20 | 20 |
| default | Wipeout_OB_MinSpeed | - | 0 | 0 |
| default | Wipeout_OB_MaxSquash | - | 0.6 | 0.6 |
| default | Wipeout_OB_Air_SkelMaxDisp | - | 0.15 | 0.3 |
| default | Wipeout_OB_Air_SkelMaxContact | - | 3.5 | 10 |
| default | Wipeout_OB_Air_MinSpeed | - | 2 | 2 |
| default | Wipeout_GroundVehicleScalar | - | 0.35 | 0.35 |
| default | Wipeout_GroundVehicleContact | 8 | 9 | 9 |
| default | Wipeout_GroundSkitchingScalarArms | - | 5 | 5 |
| default | Wipeout_GroundSkitchingScalar | - | 5 | 5 |
| default | Wipeout_GroundSkitchingContact | - | 9 | 9 |
| default | Wipeout_GrindXZDeck | - | 6 | 6 |
| default | Wipeout_AirYTrick | 0.1 | 0.6 | 0.6 |
| default | TeleportMinTimeForAutoReset | - | 3.5 | 3.5 |
| default | TeleportMinTimeAfterSettlingForAutoReset | - | 2.5 | 2.5 |
| default | TeleportMaxTime | 6 | 20 | 20 |
| default | TeleportAutoResetFadeOutTime | - | 0.5 | 0.5 |
| default | SkateboardRestitution | 0.9 | 0 | 0 |
| default | MaxSpeedLandingOnBoard | - | 11.5 | 11.5 |
| default | Hash_F784AC3BA4422FFD | - | 11 | 11 |
| default | LinearDrag | - | 0 | 0 |
| default | DynamicDriveWeightVelControlled | - | 0.0075 | 0.0075 |
| default | DynamicDriveWeightVelCollision | - | 0.1 | 0.1 |
| default | DeckAccSkitchScalar | - | 4 | 4 |
| default | AngularDrag | 0.01 | 0.5 | 0.5 |
| default | Hash_472174920C68FBE3 | - | - | 1 |
| default | MaxLandingAngleForWipeoutGraph | curve 0:0.9966216 0.1286645:0.8108108 0.252443:0.6452702 0.4039088:0.4898649 0.5781759:0.3581081 0.7442997:0.2567568 0.8859935:0.1824324 1:0.1385135 | curve 0:0.9966216 0.1286645:0.8108108 0.252443:0.6452702 0.4039088:0.4898649 0.5781759:0.3581081 0.7442997:0.2567568 0.8859935:0.1824324 1:0.1385135 | - |
| default | MaxBoardAngleOnLanding | 1.6 | 1.6 | - |
| default | Wipeout_GroundXZAcceleration | 7.1 | 7.1 | - |
| default | MaxAngleForGoodLandingAtMaxSpeed | 0 | 0 | - |
| default | MaxSpeedForLandingWipeout | 27.77 | 27.77 | - |
| default | MinSpeedBeforeCaringAboutLandingWipeout | 9 | 9 | - |

**`physics_collision`**. 23 values compared, 19 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | GroinLocalOffset | -0.15 0 0 0 | -0.15 0 0 0 | -0.1 0.05 0 0 |
| default | GroinRadius | 0.084 | 0.1 | 0.12 |
| default | ForceYOffset | -0.26 | -0.05 | -0.05 |
| default | FaceRadius | 0.1 | 0.15 | 0.15 |

**`anim_wipeout`**. Skate 1 has no such class. 6 of 8 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | blend_gesture_y | - | 0.1 | 0.05 |
| default | blend_gesture_x | - | 0.1 | 0.05 |

### Skeleton

**`physics_skeleton`**. 43 values compared, 22 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | TruckTiltWobbleScalar | - | 0.1 | 0.1 |
| default | TruckTiltScalar | 0.75 | 0.9 | 0.9 |
| default | SmallObjectMassThreshold | - | 5.5 | 5.5 |
| default | SkateRootYOffset | - | 0.95 | 0.95 |
| default | Hash_7D9DA127EDF84236 | - | 100000 | 100000 |
| default | SkateRootCapsuleRadius | - | 0.34 | 0.45 |
| default | SkateRootCapsuleLength | - | 0.4 | 0.1 |
| default | RestitutionRagdollHead | 0.01 | 0.01 | 0 |
| default | RestitutionRagdoll | 0.01 | 0.01 | 0 |
| default | RestitutionNormal | 0.4 | 0.01 | 0 |
| default | FrictionRagdollHead | 0.02 | 0.02 | 0.9 |
| default | FrictionRagdoll | 0.95 | 0.95 | 0.9 |
| default | CollisionEffectTime | 0.8 | 0.16 | 0.16 |
| default | FootOnDeckPadding | 0.05 0.06 0.05 0 | - | - |
| default | PostIKPadding | 0.02 0.1 0.03 0 | - | - |
| default | IKOnPadding | 0.075 0.1 0.03 0 | - | - |
| default | IKOffPadding | 0.045 0.1 0.045 0 | - | - |
| default | WipeoutFeetOffset | 0.06 | - | - |
| default | FeetIKMaxBlendDelta | 0.25 | - | - |
| default | FeetIKDisplayBlendValues | true | - | - |
| default | IKOffHeight | 0.4 | - | - |

**`physics_skeleton_bones`**. 25 values compared, 24 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | PART_SKATEBOARD_ROOT | 1 1 0x00010000 3 1 0 | 100 1 0x00010000 3 1 0 | 1 1 0x00010000 3 1 0 |

**`physics_skeleton_drives`**. 46 values compared, 1 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | PART_SPINE3 | 0.2 0.3 0.2 0.0001 0x01000000 2 | 0.06 0.4 0.2 0.4 0.2 0.0001 0x01000000 2 | 0.06 0.4 0.2 0.4 1 0.2 0.0001 0x01000000 2 |
| default | PART_SPINE2 | 0.1 0.3 0.2 0 0x01000000 2 | 0.06 0.4 0.2 0.4 0.2 0.1 0x01000000 2 | 0.06 0.4 0.2 0.4 1 0.2 0.1 0x01000000 2 |
| default | PART_SPINE1 | 0.1 0.3 0.2 0 0x01000000 2 | 0.06 0.4 0.2 0.4 0.2 0.1 0x01000000 2 | 0.06 0.4 0.2 0.4 1 0.2 0.1 0x01000000 2 |
| default | PART_SPINE | 0.1 0.3 0.2 0.1 0x01000000 2 | 0.06 0.4 0.2 0.4 0.2 0.1 0x01000000 2 | 0.06 0.4 0.2 0.4 1 0.2 0.1 0x01000000 2 |
| default | PART_RIGHTUPLEG | 0.1 0.01 1 1 0x01000000 1 | 0.002 0.05 0.35 0.02 0.25 0.25 0x01000000 1 | 0.002 0.05 0.35 0.02 1 0.25 0.25 0x01000000 1 |
| default | PART_RIGHTTOEBASE | 0.1 1 0.5 1 0x01000000 0.5 | 0.2 0.02 0.02 0.05 0.5 0.5 0x01000000 0.5 | 0.2 0.02 0.02 0.05 1 0.5 0.5 0x01000000 0.5 |
| default | PART_RIGHTSHOULDER | 0.2 0.5 1 0.001 0x01000000 0.5 | 0.1 0.1 0.5 0.1 0.5 0.001 0x01000000 0.5 | 0.1 0.1 0.5 0.1 1 0.5 0.001 0x01000000 0.5 |
| default | PART_RIGHTLEG | 0.025 0.01 1 1 0x01000000 1 | 0.002 0.05 0.2 0.02 0.25 0.25 0x01000000 1 | 0.002 0.05 0.2 0.02 1 0.25 0.25 0x01000000 1 |
| default | PART_RIGHTHAND | 0.05 0.3 0.5 0 0 0 | 0.06 0.1 0.35 0.02 0.5 0 0 0 | 0.06 0.1 0.35 0.02 1 0.5 0 0 0 |
| default | PART_RIGHTFOREARM | 0.1 0.5 0.5 0 0 0.2 | 0.1 0.1 0.35 0.02 0.5 0 0 0.2 | 0.1 0.1 0.35 0.02 1 0.5 0 0 0.2 |
| default | PART_RIGHTFOOT | 0.1 1 0.5 1 0x01000000 0.5 | 0.2 0.01 0.05 0.2 0.5 0.5 0x01000000 0.5 | 0.2 0.01 0.05 0.2 1 0.5 0.5 0x01000000 0.5 |
| default | PART_RIGHTARM | 0.1 0.5 0.5 0 0 0.5 | 0.1 0.1 0.5 0.02 0.5 0 0 0.5 | 0.1 0.1 0.5 0.02 1 0.5 0 0 0.5 |
| default | PART_NECK1 | 0.9 1 1 0.001 0x01000000 2 | 0.2 0.18 0.18 0.18 1 0.001 0x01000000 2 | 0.2 0.18 0.18 0.18 1 1 0.001 0x01000000 2 |
| default | PART_NECK | 0.9 1 0.5 0.001 0x01000000 2 | 0.2 0.18 0.18 0.18 0.5 0.001 0x01000000 2 | 0.2 0.18 0.18 0.18 1 0.5 0.001 0x01000000 2 |
| default | PART_LEFTUPLEG | 0.1 0.01 1 1 0x01000000 1 | 0.002 0.05 0.35 0.02 0.25 0.25 0x01000000 1 | 0.002 0.05 0.35 0.02 1 0.25 0.25 0x01000000 1 |
| default | PART_LEFTTOEBASE | 0.1 1 0.5 1 0x01000000 0.5 | 0.2 0.02 0.02 0.05 0.5 0.5 0x01000000 0.5 | 0.2 0.02 0.02 0.05 1 0.5 0.5 0x01000000 0.5 |
| default | PART_LEFTSHOULDER | 0.2 0.5 1 0.001 0x01000000 0.5 | 0.1 0.1 0.5 0.1 0.5 0.001 0x01000000 0.5 | 0.1 0.1 0.5 0.1 1 0.5 0.001 0x01000000 0.5 |
| default | PART_LEFTLEG | 0.025 0.01 1 1 0x01000000 1 | 0.002 0.05 0.2 0.02 0.25 0.25 0x01000000 1 | 0.002 0.05 0.2 0.02 1 0.25 0.25 0x01000000 1 |
| default | PART_LEFTHAND | 0.05 0.3 0.5 0 0 0 | 0.06 0.1 0.35 0.02 0.5 0 0 0 | 0.06 0.1 0.35 0.02 1 0.5 0 0 0 |
| default | PART_LEFTFOREARM | 0.1 0.5 0.5 0 0 0.2 | 0.1 0.1 0.35 0.02 0.5 0 0 0.2 | 0.1 0.1 0.35 0.02 1 0.5 0 0 0.2 |
| default | PART_LEFTFOOT | 0.1 1 0.5 1 0x01000000 0.5 | 0.2 0.01 0.05 0.2 0.5 0.5 0x01000000 0.5 | 0.2 0.01 0.05 0.2 1 0.5 0.5 0x01000000 0.5 |
| default | PART_LEFTARM | 0.1 0.5 0.5 0 0 0.5 | 0.1 0.1 0.5 0.02 0.5 0 0 0.5 | 0.1 0.1 0.5 0.02 1 0.5 0 0 0.5 |
| default | PART_HIPS | 0.4 1 1 1 0x01000000 2 | 0.2 0.3 0.1 0.4 0.5 0.5 0x01000000 2 | 0.2 0.3 0.1 0.4 1 0.5 0.5 0x01000000 2 |
| default | root_drive_scalar | - | 0.1 | 0.1 |
| default | root_drive_end_scalar | - | 0.1 | 0.1 |
| default | Hash_138976EAF99DF926 | - | - | 0 |
| default | Hash_14A2DDDD0A35C267 | - | - | 0 |
| default | RagdollSoftStrength | - | 100 | 100 |
| default | Hash_1E6BDF62043784FC | - | - | 0 |
| default | Hash_24D5AA7F214A901C | - | - | 4 |
| default | Hash_28446A9E25DCC04C | - | - | 100 |
| default | Hash_6C6CCD16A0A438AD | - | - | 0 |
| default | Hash_7379F8AB250BF611 | - | - | 10 |
| default | RagdollDriveScalar | 0.2 | 1.2 | 1.2 |
| default | root_drive_start_scalar | - | 1 | 1 |
| default | root_drive_controlled_scalar | - | 0.5 | 0.5 |
| default | Hash_B59D493B3DB372C8 | - | - | 0 |
| default | Hash_BD3E4F132848A588 | - | - | 10 |
| default | Hash_C313093118C7A83F | - | - | 4 |
| default | Hash_C4B564DFD233CF04 | - | - | 0 |
| default | Hash_D7652B4B19BB4747 | - | - | 100 |
| default | CollisionSoftDisp | - | 25000 | 25000 |
| default | Hash_E1B89BB09D725EEC | - | - | 15 |
| default | CollisionSoftStrength | - | 100 | 100 |
| default | RagdollSoftDisp | - | 100000 | 100000 |

**`physics_skeleton_joints`**. 27 values compared, 11 the same in all three.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | JOINT_SPINE3_RIGHT_SHOULDER | 0 1.1 1 0.5 0.5 | 0 1.1 1.1 0.5 0.5 | 0 1.1 1.1 0.5 0.5 |
| default | JOINT_SPINE3_NECK | 0 1 1 0.5 0.5 | 0 1.2 1 0.5 0.5 | 0 1.2 1 0.5 0.5 |
| default | JOINT_SPINE3_LEFT_SHOULDER | 0 1 1.1 0.5 0.5 | 0 1.1 1.1 0.5 0.5 | 0 1.1 1.1 0.5 0.5 |
| default | JOINT_RIGHT_UPLEG_LEG | 0 1.4 1.6 1 1 | 0 2.5 2.5 1 1 | 0 2.5 2.5 1 1 |
| default | JOINT_RIGHT_SHOULDER_ARM | 0 1.4 1.7 0.5 0.5 | 0 1.6 3.1 0.5 0.5 | 0 1.6 3.1 0.5 0.5 |
| default | JOINT_RIGHT_LEG_FOOT | 0 1.2 1.6 0.5 1 | 0 2.5 2.5 0.5 1 | 0 2.5 2.5 0.5 1 |
| default | JOINT_RIGHT_FOREARM_HAND | 0 1.2 1.1 1 1 | 0 1.9 2.1 1 1 | 0 1.9 2.1 1 1 |
| default | JOINT_RIGHT_FOOT_TOE_BASE | 0 1 1 0.5 0.5 | 0 1.2 1.2 0.5 0.5 | 0 1.2 1.2 0.5 0.5 |
| default | JOINT_RIGHT_ARM_FOREARM | 0 1.8 2.3 0.5 1 | 0 2.1 2.4 0.5 1 | 0 2.1 2.4 0.5 1 |
| default | JOINT_LEFT_UPLEG_LEG | 0 1.4 1.6 1 1 | 0 2.5 2.5 1 1 | 0 2.5 2.5 1 1 |
| default | JOINT_LEFT_SHOULDER_ARM | 0 1.5 2.3 0.5 0.5 | 0 1.6 3.1 0.5 0.5 | 0 1.6 3.1 0.5 0.5 |
| default | JOINT_LEFT_LEG_FOOT | 0 1.3 1.6 0.5 1 | 0 2.5 2.5 0.5 1 | 0 2.5 2.5 0.5 1 |
| default | JOINT_LEFT_FOREARM_HAND | 0 1.9 1.2 1 1 | 0 1.9 2.1 1 1 | 0 1.9 2.1 1 1 |
| default | JOINT_HIPS_SPINE | 0 1.2 1.3 1 1 | 0 1.4 1.6 1 1 | 0 1.4 1.6 1 1 |
| default | JOINT_HIPS_RIGHT_LEG | 0 1.6 1.5 1 1 | 0 2.5 2.5 1 1 | 0 2.5 2.5 1 1 |
| default | JOINT_HIPS_LEFT_LEG | 0 1.8 1.9 1 1 | 0 2.5 2.5 1 1 | 0 2.5 2.5 1 1 |

### Off board, skitching, hand plants, foot plants, thrown board

**`physics_state_offboard`**. Skate 1 has no such class. 16 of 21 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | GrabBoxSizeGrabbing | - | 0.8 1 0.9 0 | 0.9 0.8 1.01 0 |
| default | GrabBoxSize | - | 0.6 0.8 0.7 0 | 0.8 0.8 1.01 0 |
| default | Hash_E8C68CDBC3A35230 | - | curve 0:0 0.1449511:0 0.271987:4 0.3762215:7.714285 0.5276873:16.57143 0.7035831:38 0.8843648:76 1:80 | curve 0:0 0.232899:0 0.3192182:2.571429 0.4039088:6.857143 0.5276873:16.57143 0.7035831:38 0.8843648:76 1:80 |
| default | TurnVsStickAngle | - | - | curve 0:1.7 0.1596091:1.36 0.5635179:1.159643 0.6921824:0.8628572 0.757329:0.6114286 0.9185668:0.08571429 0.97557:0 1:0 |
| default | Hash_DF759B46440F16E9 | - | - | curve 0:0 0.05374593:0 0.3387622:0.08928572 0.4511401:0.2535714 0.5032573:0.5071428 0.5472313:0.8928571 0.6156352:1 0.9983714:1 |

**`physics_state_offboard_air`**. Skate 1 has no such class. 10 of 12 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | TrajectoryOffset | - | 0 -0.82 0.4 0 | 0 -0.6 0 0 |
| default | Hash_AB0D9EAEBFC584E9 | - | - | 0.9 |

**`physics_state_offboard_pushing`**. Skate 1 has no such class. 19 of 28 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_1CECE1CC07C5CD94 | - | curve 0:0.001 10.91205:0.09285714 23.2899:0.1821429 33.38762:0.2714286 42.50814:0.35 55.70033:0.4964286 76.38437:0.7178571 100:1 | curve 0:1 9.120521:1 27.1987:1 43.48534:1 76.38437:0.925 85.99348:0.8321428 92.99674:0.7142857 100:0.4678572 |
| default | Hash_456327819B750B4E | - | curve 0:1 0.01302932:0.8178571 0.0286645:0.6642857 0.05407164:0.4892857 0.08013028:0.3392857 0.1159609:0.1892857 0.1631922:0.03571429 0.2:0 | curve 0:1 0.0247557:1 0.0762215:1 0.1061889:1 0.139088:1 0.1628665:1 0.176873:1 0.2:1 |
| default | Hash_57D37D696363167E | - | curve 0:0 22.8013:0.06785715 46.25407:0.1678571 65.47231:0.2428571 84.36482:0.3392857 108.4691:0.475 158.6319:0.7321429 200:1 | curve 0:1 37.13355:1 58.63192:1 76.2215:1 90.55375:1 148.2085:0.9 183.7133:0.6785714 200:0.5107143 |
| default | Hash_791421DDAF54C2D5 | - | 4000 | 20 |
| default | Hash_AD327350D151B1E3 | - | 20000.1 | 6 |
| default | Hash_B46764285AD1DC5F | - | 10000 0 4000 0.1 | 20 0 40 0.1 |
| default | Hash_D9821C963B1AF858 | - | -100000 | 0 |
| default | Hash_DF79539DBDA006EE | - | 4000 0 200 0.1 | 20 0 40 0.1 |
| default | Hash_FDE807D9B85A6AC2 | - | 0.3 | 0 |

**`physics_state_skitching`**. Skate 1 has no such class. 62 of 67 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_2C7533BE2CFAD9B0 | - | 0.6 | 0.9 |
| default | Hash_8E3C1298E8072745 | - | 0 0.74 0 0 | 0 0.86 0 0 |
| default | Hash_978B2A7533B6675D | - | 0.5 0.7 2 0 | 0.48 0.45 2 0 |
| default | Hash_B7A817055629EC4B | - | 0.2 | 0.1 |
| default | Hash_D6DADEF53150D408 | - | 0.5 0.5 0.4 0 | 0.5 0.46 0.4 0 |

**`physics_skatecontroller`**. Skate 1 has no such class. 8 of 16 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | ThrownSkateboardPitchScalar | - | 0.3 | 0.1 |
| default | ThrownSkateboardRollScalar | - | 0.35 | 0.1 |
| default | Hash_5DD7F2ABBCFD9C78 | - | - | 90 |
| default | ThrownSkateboardYawScalar | - | 0.4 | 0.2 |
| default | ThrownSkateboardPitchTarget | - | 30 | 20 |
| default | ThrownSkateboardLaunchPitch | - | 35 | 18 |
| default | ThrownSkateboardVelocity | - | curve 0:2 2:2 3:1.8 4:1.4 5:1.1 6:0.8 7:0.6 8:0.5 | curve 0:3 2.019544:2.067857 2.980456:1.703571 3.876221:1.403571 4.869707:1.167857 5.993485:0.9214286 7.736156:0.6642857 9.022801:0.5357143 |
| default | Hash_21490BC7264F1FA8 | - | -1 | - |

**`physics_footplantmanager`**. Skate 1 has no such class. 14 of 19 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_164B0A6D1BFD0A02 | - | curve 0:1 0.00495114:1 0.0134202:0.8428571 0.02644951:0.3428572 0.04026058:0.175 0.0515961:0.1071429 0.0665798:0.04285714 0.08:0 | curve 0:1 0.00990228:1 0.0268404:0.8428571 0.05289902:0.3428572 0.08052116:0.175 0.1031922:0.1071429 0.1331596:0.04285714 0.16:0 |
| default | Hash_52436D9F4FE56BCB | - | 7 | 10 |
| default | Hash_0DE0027B9913C5D5 | - | 0.84 | 0.88 |
| default | LegLengthOnLanding | - | 0.88 | 0.92 |
| default | Hash_8EFBEFBEA4F7E70E | - | - | 0.88 |

**`physics_handplantmanager`**. Skate 1 has no such class. 19 of 22 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_F61B0FB73C39311B | - | curve 0:0 0.1302932:0.1357143 0.2850163:0.3214286 0.4120521:0.4892857 0.534202:0.6214285 0.6905537:0.8071429 0.8175896:0.9357143 1:1 | curve 0:0 0.09771987:0.2535714 0.2214984:0.4821429 0.3827361:0.7 0.54886:0.8071429 0.6905537:0.8857143 0.8175896:0.9357143 1:1 |
| default | Hash_D4EF764AF4D5F1CA | - | curve 0:0 0.1026059:0.02857143 0.252443:0.125 0.4087948:0.2785714 0.5960912:0.5035715 0.7687296:0.7892857 0.8811075:0.9285714 1:1 | curve 0:0 0.1579805:0.1964286 0.3289902:0.35 0.485342:0.475 0.6433225:0.5857143 0.7931596:0.7678571 0.8811075:0.8821428 1:1 |
| default | Hash_A046D0516C0BD62B | - | 0.9 | 0.8 |

**`physics_handplantpositionselector`**. Skate 1 has no such class. 6 of 10 values are the same in Skate 2 and Skate 3.

| Collection | Field | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|---|
| default | Hash_0ACB7AAE2662FBB2 | - | curve 0:3.0625 1.858306:3.0625 4.252443:3.0625 7:3.0625 | curve 0:4.8125 1.858306:4.8125 4.252443:4.8125 7:4.8125 |
| default | Hash_CF7F668AB995380D | - | curve 0:0.7999998 2.428339:0.7999998 4.799674:0.7999998 7:0.7999998 | curve 0:0.7999997 2.428339:0.7999997 4.799674:0.7999997 7:0.7999997 |
| default | Hash_8348DA199CC87B7A | - | curve 0:2.1 1.778502:2.1 3.522801:2.1 7:2.1 | curve 0:2.8 1.778502:2.8 3.522801:2.8 7:2.8 |
| default | Hash_F27F622CAE33BD50 | - | curve 0:2 1.75:2 3.5:2 7:2 | curve 0:1.333333 1.75:1.333333 3.5:1.333333 7:1.333333 |

### Classes whose every compared value is the same in all three games

`physics` (13), `physics_ai` (14), `physics_brakes` (6), `physics_camera` (3), `physics_friction` (6), `physics_grinds` (38), `physics_grinds_air` (18), `physics_hat` (8), `physics_heading` (11), `physics_headtracking` (5), `physics_revert` (5), `physics_rider` (23), `physics_speed_conservation` (7), `physics_steering` (11), `physics_surfaces` (84), `physics_world` (1), `physicstrucks` (16), `physicstrucks_drives` (8), `physicswheels` (13), `animation_drives` (12), `ballspring` (9), `recognizer` (51), `slowmotion_controller` (2), `state_controller` (1).

## 6. Gestures, action graph, motion graph

### Gesture patterns (`.pat`: the stick shapes a trick needs)

RECOVERED, compared byte for byte. **Skate 2 and Skate 3 have the same seven files.**

| File | Skate 1 against Skate 3 |
|---|---|
| `skater.pat`, `skaterls.pat` | the same |
| `skater90.pat`, `skatern90.pat` | different shapes: Skate 1's tricks at 90 degrees are drawn turned another way and with tighter limits (pop shove-it 0.20 and 0.25 against 0.35) |
| `skater_air.pat` | different: one extra pattern `L_BS_Shuvit`, other coordinates |
| `skater_fingerflip.pat`, `skaterstep.pat` | do not exist in Skate 1 |

Skate 1 keeps them in `data/state` inside `miscload.big`, the later games in `data/joystick`.

### Action graph (what the stick and buttons ask for)

RECOVERED from `actiongraph_onboard` (Skate 1: XML; Skate 2 and 3: `.stategraph`). 705 / 1,494 / 1,608 elements, 117 / 224 / 234 states.

- **No number differs on any matching item**: the 55 limits (crouch angles 0.52 and 1.05, board adjust 0.785 and 2.355, kickturn 0.3, brake after 10 without input, and so on) are the same in all three.
- **No Skate 1 state is missing later.** The later games only add: 104 states in both Skate 2 and 3, 3 in Skate 2 only, 13 in Skate 3 only.

| Item | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|
| Coffin | `Dismount` and both grabs | both pushes and both grabs | as Skate 2 |
| Both pushes at once on the ground | a normal push | also `HippyJumping` | `HippyJumping` is asked first |
| Board adjust up or down with a grab | can fall back to a normal grab | tail or seatbelt grab, nose or crail grab; no fallback | as Skate 2 |
| Late flips | six | six | ten, and also from the ollie, nollie, kickflip and heelflip gestures |
| Underflips, dark catch | - | - | yes |
| Grind grabs, one-foots, finger flips, Superman, hand plant, footplant, boneless | - | yes | yes |
| Off board | - | yes, with running and side steps | yes, rebuilt |

### Motion graph (which animation plays, and the blends)

RECOVERED from the motion graph files. 621 / 1,354 / 2,088 states; 403 / 807 / 1,276 `PlayAnimation` entries. 618 of Skate 1's 621 states have a
partner in Skate 3, and 359 of 377 matched `PlayAnimation` entries have the same clip, times and blends. Crouch (11 of 11) and revert (9 of 9)
are the same.

| Item | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|
| Grind into the air, blend time | 1.5 | 1.5 | 0.3 (nose and tail slides 1.0) |
| Kickturn, play speed (from fakie) | 1.3 (1.25) | 1.3 (1.25) | 1.15 (1.1) |
| Kickturn, may leave before the clip ends by | 0.01 | 0.01 | 0.35 |
| Powerslide out into a push, blend time | 2 | 1 | 1 |
| Pop still counts as "from a manual" after leaving it for | 0, must be in the manual | 0.1 | 0.1 |
| Push into the crouch | at any time | not while the first foot starts its push | as Skate 2 |
| Double grab, exit play speed | 3 | 3 | 2 |
| Landing, may go back to riding when you crouch after | - | - | 0.2 straight, 0.3 spin, 0.4 sketchy |
| Physics can end a manual (`PhysicsWantsManualExit`) | - | - | yes |
| Blunts and nose blunts | one clip | two: back slash and rail | as Skate 2 |
| Bail starts with | one clip, 0.2 | brace or flail by time to the ground (0.75), stick control | as Skate 2 plus gestures, water, push off |

OPEN: what each named behaviour and condition does inside each game's code (the logic sessions), the time unit, and what Skate 3's new
attribute `applyPosture` does.

### Animation timing

RECOVERED from the clips themselves: 1,430 clips in Skate 1, 2,902 in Skate 2, 3,324 in Skate 3. Length = (frames - 1) / frames per second.

**Pop and flip timing is the same in all three games.** Every ollie, nollie and flip clip has the same length and the same marked windows,
and the graph runs them in the same order with the same blends. So a plain ollie or flip does not feel different because of its animation.

| Clips | Skate 1 | Skate 2 | Skate 3 |
|---|---|---|---|
| Ollie, nollie and flips, on the ground (`_G`) | 0.200 s | same | same |
| `OLLIE_LOW_A` / `OLLIE_HIGH_A` | 0.467 / 0.300 s | same | same |
| Varial heelflip (`_D`), start of its `DANGERZONE` window | 0.017 s | 0.033 s | 0.033 s |
| Last loop of a kickflip / heelflip, high (`T_HI_*_CYC3`) | 0.867 / 0.933 s | same | 0.433 / 0.467 s |
| Grind loops (lipslide aside) | 1.93 to 1.97 s | 2.0 s | 1.0 s |
| Brake in a nose manual, loop (`M_NOSEBRAKE_N_0_CYC`) | 3.93 s | same | 1.47 s |
| Landings | 0.5 s and more | same | 0.017 to 0.033 s longer |
| Push, last step out (54 clips) | 0.3 s and more | 0.017 to 0.033 s longer | as Skate 2 |
| Push itself, manuals, reverts, powerslides, grabs in | same | same | same |

- The board leaves the ground about 0.15 seconds after the trick starts, in all three. INFERRED: the clip is 0.2 long and the graph moves on 0.05 before its end.
- No game marks a pop or a catch in its clips. There is no ordinary catch clip either; only Skate 3's dark catch has one.
- The longer landings and push ends are the same motion stored at 60 instead of 30 frames per second, with one more frame at the end.
- OPEN: the exact tick of the pop; what `DANGERZONE` and `CANBRANCH` do in Skate 2 and 3's code; whether Skate 3's half-length grind loops are cut or
  play faster (the kickflip loop is cut).

## 7. A value the older game does not have: what the game gets

Every value both games have goes over as it is. For the rest, `tools/retail_cache/physics_data.cpp` has one row per field, and loading stops when a field is in no row: nothing is ever made up. `physics_mode` is in section 2. S1 = read in Skate 1's source, S2 = read in the Skate 2 port.

### What the older game does instead

| Game | Class | Fields | It gets | Why |
|---|---|---|---|---|
| both | `physics_airstates` | `Hash_AA79C93673533C5B` | the game's own `physics_airstates/default.MinAirTimeForBodyFlip` | S1 knownair.cpp CalculateBodyFlipSpeed, S2 known air state: one time on every slope |
| both | `physics_manual` | `BrakeTiltAngle` | the game's own `physics_manual/default.MaxTiltAngle` | S1 CalcManualEffect, S2 manual effect: braking keeps the angle |
| both | `physics_slide` | `Hash_DE162591FD9D91D7` | 0 | S1 slideground.cpp, S2 slide ground: the stick turns the slide as it is |
| both | `physics_slide` | `Hash_91282E2CC4252731`, `Hash_02AD93E5ABA231D2` | 0 | S1 toolkit.cpp, S2 slide ground: no second slide force |
| Skate 2 | `camera_shots` | `Hash_D70C95EDC16A7DFC` | 0 | S2 WriteToShot reads nine reference weights, not this tenth |
| Skate 2 | `camera_shots` | `OptionAvoidanceOverride` | 0 | S2 WriteToShot: no shot of its own turns the avoidance off |
| both | `physics_wipeout` | `Hash_4F08D9BAE6831524` | built from the older game's numbers | S1 physicswipeout.cpp, S2 air bad landing |
| Skate 1 | `physics_airstates` | `MaxHeadingAdjustVsUpY` | the game's own `physics_airstates/default.MaxHeadingAdjustAngle` | S1 knownair.cpp: one limit on every slope |
| Skate 1 | `physics_animation` | `HookSoftDmp` | worked out from the spring | S1 physicsskeletondrives.cpp HookSetLinearSoftHips |
| Skate 1 | `physics_animation` | `ScaleQuicknessAtSpeed` | 1 | no such curve in the class (INFERRED) |
| Skate 1 | `physics_pumping` | `PumpVsVel`, `PumpVsTime` | 1 | S1 physicspumping.cpp has no such curve |
| Skate 1 | `physics_trajectory` | `TrajectoryMaxDrop` | a limit nothing reaches | S1 SetupFakeBodyPrediction is given TrajectoryMaxTime only |
| Skate 1 | `physics_wipeout` | `Wipeout_GrindXZDeck` | a limit nothing reaches | S1 CheckForGrindWipeout has no such test |
| Skate 1 | `physics_wipeout` | `Wipeout_GroundVehicleScalar`, `WipeoutGroundLightDMOScalar`, `WipeoutAirLightDMOScalar`, `Wipeout_GroundSkitchingScalar`, `Wipeout_GroundSkitchingScalarArms`, `DeckAccSkitchScalar` | 1 | S1 CheckForGroundWipeout / CheckForAirWipeout: only the skater and flip factors |
| Skate 1 | `physics_wipeout` | `Wipeout_GroundSkitchingContact` | the game's own `physics_wipeout/default.Wipeout_GroundVehicleContact` | S1 CheckForVehicleWipeout: one limit |
| Skate 1 | `physics_wipeout` | `LinearDrag` | 0 | S1 wipeoutground.cpp: linear drag only once the bail is over |
| Skate 1 | `physics_skeleton` | `SmallObjectMassThreshold` | 0 | S1 physicsskeletoncollision.cpp weighs no objects |
| Skate 1 | `physics_deck_wobble` | the whole class | 0 | no such class: the deck does not wobble by itself |
| Skate 1 | `physics_skeletonik` | `FootOnDeckPadding` | the game's own `physics_skeleton/default.FootOnDeckPadding` | same field, other class |
| Skate 1 | `physics_skeletonik` | `PostIKPadding` | the game's own `physics_skeleton/default.PostIKPadding` | same field, other class |
| Skate 1 | `physics_skeletonik` | `IKOnPadding` | the game's own `physics_skeleton/default.IKOnPadding` | same field, other class |
| Skate 1 | `physics_skeletonik` | `IKOffPadding` | the game's own `physics_skeleton/default.IKOffPadding` | same field, other class |
| Skate 1 | `physics_skeletonik` | `WipeoutFeetOffset` | the game's own `physics_skeleton/default.WipeoutFeetOffset` | same field, other class |
| Skate 1 | `physics_skeletonik` | `FeetIKMaxBlendDelta` | the game's own `physics_skeleton/default.FeetIKMaxBlendDelta` | same field, other class |
| Skate 1 | `physics_skeletonik` | `FeetIKMaxBlendDeltaOut` | the game's own `physics_skeleton/default.FeetIKMaxBlendDelta` | one rate, in and out (INFERRED) |
| Skate 1 | `physics_skeletonik` | `IKBoneOnDeckBBox` | the game's own `physics_feetiK/postphysicsik.IKBoneOnDeckBBox` | same field, other class |

### Skate 3's value stays, and it does not matter

| Game | Class | Fields | It gets | Why |
|---|---|---|---|---|
| both | `physics_wipeout` | `Hash_472174920C68FBE3` | as it is | only off the board |
| both | `physics_push` | `Hash_501D5581043D7D3C` | as it is | auto push only, and that is off |
| both | `physics_wipeout_control` | the whole class | as it is | the stick in a bail is Skate 3's; the older logic leaves it off |
| both | `physics_skeleton_drives` | 13 fields | as it is | the stick in a bail is Skate 3's; the older logic leaves it off |
| both | `animation` | 18 fields, records it lacks | as it is | cloth, not skating |
| Skate 2 | `physics_bodyspin` | `Hash_3974F0228331EB22`, `Hash_BEA30B5DC6AFF26A`, `Hash_D7C6855B7814D048` | as it is | EasyBodySpins' curve, and that is off |
| Skate 2 | `physics_footplantmanager` | `Hash_8EFBEFBEA4F7E70E` | as it is | nothing in CE reads it |
| Skate 2 | `physics_skatecontroller` | `Hash_5DD7F2ABBCFD9C78` | as it is | nothing in CE reads it |
| Skate 2 | `camera_shots` | records it lacks (40 shots) | as it is | Skate 2's camera graphs never name them |
| Skate 2 | `camera_tracker` | `FastSpeedClamp`, `Hash_E2D9D0FAAB8CB7F3`, `FastAccelerationClampMax` | as it is | nothing in CE reads it |
| Skate 1 | `physics_biped` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_state_offboard` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_state_offboard_air` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_state_offboard_jump` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_state_offboard_pushing` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_skatecontroller` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_landingondeck` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `anim_moveobjects` | the whole class | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_footplantmanager` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `physics_handplantmanager` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `physics_handplantpositionselector` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `physics_handplanttrajectory` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `physics_state_boneless` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `anim_handplant` | the whole class | as it is | Skate 1 has no hand plants, foot plants or bonelesses |
| Skate 1 | `physics_state_skitching` | the whole class | as it is | Skate 1's physics has no skitching state |
| Skate 1 | `anim_skitching` | the whole class | as it is | Skate 1's physics has no skitching state |
| Skate 1 | `physics_skaterik` | the whole class | as it is | nothing in CE reads it |
| Skate 1 | `anim_wipeout` | the whole class | as it is | the stick in a bail is Skate 3's; the older logic leaves it off |
| Skate 1 | `anim_motion` | records it lacks | as it is | finger flips, hippy flips, walking: not in Skate 1 |
| Skate 1 | `anim_motion` | `Hash_3153BF8F1D1BD2E3`, `Hash_320F3450E99AB013`, `Hash_F2CDCA4243861327` | as it is | nothing in CE reads it |
| Skate 1 | `anim_motion` | `Hash_E0C1407B688858AD`, `antic_length_to_hippy_height` | as it is | Skate 1 has no hippy jump |
| Skate 1 | `anim_motion` | `offboard_preland_disttocom_vel_multiplier`, `landingondeck_disttocog` | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_jump` | `HippyJumpMinHeight` | as it is | Skate 1 has no hippy jump |
| Skate 1 | `physics_jump` | `Hash_7461BF1DEF2599D0` | as it is | nothing in CE reads it |
| Skate 1 | `physics_animation` | `LandingOnDeckBLendVsTime` | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_animation` | `Hash_67E37E9B7D679C93`, `Hash_57DE6FA1C14EE909` | as it is | nothing in CE reads it |
| Skate 1 | `physics_airstates` | `Hash_136FA41A2878E71E`, `Hash_0E3C6CBCE1494428`, `Hash_BAC43A7A1C428AAF`, `Hash_F92BFCF1F71C9361` | as it is | nothing in CE reads it |
| Skate 1 | `physics_feet` | `LandingOnDeckOffset`, `LandingOnDeckEffectScalar` | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_skeleton` | `SkateRootYOffset`, `SkateRootCapsuleRadius`, `SkateRootCapsuleLength` | as it is | Skate 1 never leaves the board |
| Skate 1 | `physics_skeleton` | `Hash_7D9DA127EDF84236` | as it is | nothing in CE reads it |
| Skate 1 | `physics_skeleton` | `TruckTiltWobbleScalar` | as it is | scales the deck wobble, and that is 0 |
| Skate 1 | `physics_wipeout` | `Hash_F784AC3BA4422FFD` | as it is | nothing in CE reads it |
| Skate 1 | `physics_wipeout` | 11 fields | as it is | Skate 1 never leaves the board |
| Skate 2 | `physics_biped` | the whole class | as it is | Skate 3's walking code, not used on this set (`skate2_offboard_*.hpp`, s12-skate2 0d4007be); Skate 2 has no such class |
| Skate 2 | `physics_state_offboard` | `TurnVsStickAngle`, `Hash_DF759B46440F16E9` | as it is | Skate 3's walking code, not used on this set (`skate2_offboard_*.hpp`, s12-skate2 0d4007be); Skate 2 has no such number |
| Skate 2 | `physics_state_offboard_air` | `Hash_AB0D9EAEBFC584E9` | as it is | Skate 3's walking code, not used on this set (`skate2_offboard_*.hpp`, s12-skate2 0d4007be); Skate 2 has no such number |

### OPEN: Skate 3's value stays until somebody proves better

| Game | Class | Fields | It gets | Why |
|---|---|---|---|---|
| Skate 1 | `physics_bodyspin` | the whole class | as it is | Skate 1 spins by MaxSpinSpeed and BodySpinInputFilter, logic of its own |
| Skate 1 | `inputlistener` | the whole class | as it is | stick limits, no such class |
| Skate 1 | `anim_carving` | `slowMagMap`, `slowAngleMap`, `slowAngleOffset`, `quickMagMap`, `quickAngleMap`, `quickAngleOffset` | as it is | Skate 1 has no stick map for turning |
| Skate 1 | `physics_feet` | `AbsorptionFootForceScalar`, `AbsorptionFootForceRearScalar` | as it is | Skate 1's states pass the factor themselves |
| Skate 1 | `physics_trajectory` | `RequiredAngleVsHeight` | as it is | when a grind may take you by its height |
| Skate 1 | `physics_skeleton_drives` | `root_drive_start_scalar`, `root_drive_scalar`, `root_drive_controlled_scalar`, `root_drive_end_scalar` | as it is | the bail's root drives |
| Skate 1 | `physics_skeleton_drives` | `CollisionSoftDisp`, `CollisionSoftStrength`, `RagdollSoftDisp`, `RagdollSoftStrength` | as it is | constants in S1 physicsbonedrives.cpp |
| Skate 1 | `physics_wipeout` | `DynamicDriveWeightVelControlled`, `DynamicDriveWeightVelCollision` | as it is | how the bail's drives fade |
| Skate 1 | `physics_wipeout` | `TeleportMinTimeForAutoReset`, `TeleportMinTimeAfterSettlingForAutoReset`, `TeleportAutoResetFadeOutTime` | as it is | getting up by itself after a bail |


## 8. OPEN

| What | Who can settle it |
|---|---|
| Skate 3's own code constants (section 4): the retail program has them without names | logic sessions, per constant |
| Which camera Skate 1 uses: it has no `camera_shots` class | s12-skate1 |
| The rows of section 7 marked OPEN | logic sessions |
