# Skate 2 physics on Community Edition

What Skate 2's skating code does differently from Skate 3's (TU3), and how each difference is built behind `PhysicsSet::skate2`. The numbers are in
[PHYSICS_THREE_GAMES_DATA.md](PHYSICS_THREE_GAMES_DATA.md); this note is about the logic no number can do.

Addresses: **S2** = Skate 2 retail `default.xex` (10 December 2008, base 82000000), **S3** = Skate 3 title update 3. RECOVERED = both functions read
side by side. INFERRED = one side read, the other concluded. OPEN = not proven, so not built. The Skate 2 Rust port by Wispp was used to find
places to look at; nothing here rests on it alone.

## Approach

Skate 2 and Skate 3 are the same engine two years apart: most skating functions are the same code instruction for instruction. So Skate 2's physics
here is **Skate 3's code on Skate 2's numbers, with a small branch where the two games' code differs**. A `GraphSkater` gets its set once, when it is
loaded (`Paths::physics_set`), and never changes it. Every branch tests for the older set first, so a Skate 3 skater runs the code it always ran.
Numbers from data files are read from the player's own Skate 2 copy. Numbers that are part of Skate 2's program (not in any data file) are named in
the code with their address.

## 1. Graphs and clips

Both games drive the skater's animation with two state graphs (`ActionGraph_OnBoard`, `MotionGraph_OnBoard`): which trick follows which, when a
trick may be left, how fast a clip plays. Question: can Community Edition run Skate 2's own graphs and clips from the player's copy?

| Part | Answer | Why |
|---|---|---|
| Clips (`OnBoard.abin`): the poses | **No, keep Skate 3's** | The same animation. Same 36 bones, and the clips the games share are the same moves within packing noise. Skate 3 only stores the root 0.089 higher and takes it out of the hips and board again. Skate 2's bank lacks the three posture poses the runtime needs |
| Clips: how far the root moves per tick | **Yes, Skate 2's own** | The same noise is not small for a speed, and the push reads one from it: row 48 |
| Whole Skate 2 graphs | **No** | Getting off the board, walking and getting back on is another system in Skate 2: 184 states and its own physics states (502 to 505), none of it in Skate 3 or here |
| Skate 2's **on-board** part | **Yes** | It uses the same operations. The one it has alone, `ChooseRandomSketchyLanding` (S2 82AB2250: a random number modulo 5), is Skate 3's `ChooseRandomLanding numlandings=5` (S3 82BB0398). Every clip it names is in Skate 3's bank |

So the two files are joined when the skater is loaded (`animation/graph/src/older_graph.cpp`): Skate 3's graph, with everything below `OnBoard` taken
from the player's Skate 2 file. Skate 3's own parts stay for getting off and on the board and for bails. What the join does:

- A transition that leaves the board (Skate 2 `OffBoard...`, Skate 3 `Dismount...`) is Skate 3's, at the place where Skate 2 had its own.
- What the scoring and Skate 3's physics need from a state (`ScoringTrick`, `IsDoingTrick`, `FootPlanting`, ...) is added to Skate 2's state.
- Skate 3's own features are not: underflips, darkslides and dark catches, four extra late flips, the shove, the one-foot and body tweak intents,
  the higher pop out of a manual, the push-off after a bail.
- `DroppingIn` stays, because Skate 3's way of getting on the board leads there.

What this changes on the board (Skate 2 / Skate 3), from the two files:

| | Skate 2 | Skate 3 |
|---|---|---|
| Out of a grind into the air | blends 1.5 s | 0.3 s (1.0 s out of nose and tail slides and blunts) |
| Kickturn | plays at 1.3, from fakie 1.25; ends with its clip | 1.15 / 1.1; may end 0.35 s before the clip does |
| Boneless, fastplant, no-comply | clips follow each other, no blend | 0.1 s blends |
| Two-hand grab let go | plays at 3.0 | 2.0 with a 0.05 s blend |
| Grab held into a grind | goes on | ends |
| Grabs with no hands or feet (Superman, Christ air) | flow into each other | not there |
| Landing | the landing clip plays out | a crouching skater rides on after 0.2 s (0.3 spin, 0.4 sketchy) |
| Triple flips | go on from the second turn into their own last turn | catch points in between |
| Manual | ends on the skater's input or by losing balance | the physics can also end it |
| Grind grabs | start at once | only when crouched enough, with blends |

The ActionGraph is nearly the same (196 of 223 states equal). Seven gesture files (`.pat`) are the same in both games.

The fall itself is Skate 2's own again (row 26), under Skate 3's bail clips. The off-board states stay Skate 3's.

## 2. Differences in the code

Both functions read for every row, and a second reader who did not know my reasons tried to refute rows 1 to 47 from the listings: they stand
(the wording of rows 10, 26, 28, 29, 35 and 47 is corrected after it, and row 46 got its second half from it). Rows 48 to 51 are newer: one reader; 48 and 49 checked against kept traces (section 5), the group tables of 50 by running both games' builders. Numbers that come from the data files are in `research/PHYSICS_THREE_GAMES_DATA.md`, not here.

| # | Skate 2 | Skate 3 | Effect on the skating | Built |
|---|---|---|---|---|
| 1 | Landing: the angle between board and travel is only looked at **above 9 m/s** along the ground (`MinSpeedBeforeCaringAboutLandingWipeout`). 82BA8518 | Looked at at any speed. 82D90D08 | Slow landings turned sideways are ridden out | `landing_angle_from` in `tools/deck_viewer/wipeout.hpp` |
| 2 | Powerslide: the wheels push with their **whole sideways friction**. 8297C270 | Only the part of it that brakes, plus a turn from two curves. 82D925E0 | A slide also turns the skater, more the further the board is turned; Skate 3 only slows down and turns by its curves | `whole_side_friction` in `slide_revert.hpp` |
| 3 | After a powerslide the board is straightened at **full** strength. 82B5ED30, 82B5FC68 | At 0.16 of it, for as long as the skater stays on the ground. 82D378C8 | The board snaps back into line after a slide instead of drifting on | `straighten_after_slide` in `ground_riding.hpp` |
| 4 | Speed to keep at the start of riding: the plain speed along the board. 82B5ED30 | The smaller of that and the same without the fall. 82D37680 | Small: only a landing with the board tilted | `entry_speed_along_ground`, same file |
| 5 | Wall ride: the line down the wall is cast in the same tick; the wall holds the board **also with no floor within 4 m**; the automatic jump off it only comes near the floor or after `WallRideMaxTime`; any fall speed is scaled for that jump. 8297E208 | Line from the tick before; no floor, no hold; also jumps when slower than 3 m/s after 0.1 s or within 1 s of the last wall; only falls up to 6 m/s are scaled. 82D93DF0, 82C01F10 | High walls can be ridden; a slow wall ride is not thrown off | `skate2_wall_ride_response` in `wallride.hpp` |
| 6 | The two foot forces stop on a wall by the wall time with this tick in it. 82B5FE14, 82B60494 | By the wall time of the tick before. 82D38800 | One tick | `wall_time_before_tick` in `ground_riding.hpp` |
| 7 | Nose and tail slides: a slide that ends pushes the board off like every other slide, below 0.75 m/s. 82B65D30 | Tips the board over the edge if there is a drop under it, else pushes below 1.5 m/s, and ends a stalled one early. 82D420A0, 82D421B0, 82D40DA0 | A blunt or nose slide on a ledge ends flat instead of tipping in | `tipslide_tips_over` in `grind_state.*` |
| 8 | What an edge is (rail, wide rail, ledge) is felt with short lines reaching **7 cm** up and down. 82AEA0E0, 82AE9C90 | **4 cm**, plus a line across just above the edge that forbids the grind if it hits something. 82C20728, 82C20C08 | Edges with a rounded or lower top count as ledges; an edge with something lying on it can be ground | `skate2_lines` in `grind_core.*` |
| 9 | Coming down near a rail, the search covers **2 m every way**, and any rail inside the lock distance counts, also one well below the landing point or a steep one. 82B8E4F0, 82B8F088 | 2 m to the sides, **0.5 m down, 4 m up**; a rail more than 0.4 m below the natural landing, or climbing more than about 64° from its start to its end, is left alone. 82D69C00, 82D6A840 | Skate 2 pulls the skater down onto a low rail; Skate 3 finds rails higher up | `GrindAssistLimits::skate2` in `grind_core.*`, `box_*` in `grind_game.*` |
| 10 | On a climbing rail the landing normal keeps its lean along the rail. 82B8F858 | It is turned square to the rail when it leans the way the rail runs; the other way it keeps its lean. 82D6AF58 with 82C1E170 | How the board is set down on a sloped rail | `grind_landing_normal` in `grind_core.*` |
| 11 | Scoring the landings: every path without a rail costs by its plain distance; the surface under the landing counts for a grind too, so over ground nobody can ride the skater lands to his own up vector. 82B8D8E0, 82B8E640 | The distance is stretched when the lock is short (`GrindLockDist` of the difficulty), and a grind skips the surface test. 82D68FE8, 82D69D68 | Which way a jump is steered when a rail is close | `SelectorSettings::skate2` in `air_trajectory.*` |
| 12 | A fall for which no predicted path finds ground goes on as it was: the board leads. 82B5B878 | Switches to the body's own arc and says the landing is 4 seconds away. 82D346C0 | Only falls of more than 40 m or 4 s | the same flag |
| 13 | In the air the skater's up goes to the landing normal along the **straight line** between the two. 82BA3B20 | By a part of the **angle**. 82D8DBD8 | Turning towards a steep landing starts slower: at 90 degrees 6.3 instead of 9 degrees in the first tick | `AirReckoningSettings::skate2` in `air_reckoning.hpp` |
| 14 | The board is turned towards a rail before it lands (the last 16 frames) by yaw and roll only, the yaw about the skater's own up; the heading is read one predicted frame earlier. 82B94438, 82992658, 82B93F68 | Also pitched for slides, the yaw about the rail's normal. 82D72810 with 82D71BB0, 82BDCFB0, 82D723D0 | Slides on a sloped rail land less lined up | `Settings::skate2` in `grind_air_adjust.hpp` |
| 15 | A boneless or no-comply keeps the speed its curves give. 82B729C0 | The launch is brought up to at least **1.92 m/s forward**. 82D4CC18 | From a standstill Skate 2's boneless goes up, not forward | `BonelessSettings::host_forward_floor` 0 |
| 16 | Footplant search in the air: starts **0.3 s** after the last state change, only while a toe is **off the deck** (else it starts over); the searched path begins one leg length under the body and follows the **body's own speed**; the foot goes out by itself when ground is under 0.3 s away. 82B5D238, 82B91B58, 82B91540, 82B91E58 | Starts after 0.1 s, keeps going with the feet on the deck, follows the predicted landing path, and the foot waits for the clip's `FootPlanting` mark. 82D36728, 82D6FD60, 82D6F5F0, 82D6F910, 82D70070 | A one-foot in the air near ground becomes a footplant more readily, but not right after the pop | `FootplantSettings::skate2` in `plants.hpp` |
| 17 | During a footplant the release point is fixed. 82B92DB0; the foot stands 2 cm off the contact on every axis (82B92488) | The stick moves the release point (82D70CE0); 2 cm along the landing normal | No steering during Skate 2's footplant | same |
| 18 | Hand plant: the ledge is taken as found (82B85010); the way out is searched with the **whole speed** at the top (82B8AEF8); the body is not lifted with the feet (82B86680); flat ground keeps the chosen side (82B5F848) | The ledge is probed and may be refused (82D613B0); the speed along the ledge is cut to **2 m/s** (82D66318); the body rises by the feet's height over it / 3.2 or / 5 (82D625C0); flat ground forgets the side (82D38430) | Hand plants carry on along the ledge instead of coming back down where they went up | `HandplantSettings::skate2` in `plants.hpp` |
| 19 | A landing that is a little off (the board up to 11.5 degrees from the way it goes) is **straight**. 823B1C38 | Straight only up to 2.9 degrees; between the two it is a grade of its own, for which no landing clip asks. 82DE61D0 | The straight landing clip plays more often. Scoring keeps Skate 3's grades | `skate2_straight` in `graph_skater.cpp` |
| 20 | The deck is a box, two side rails and the ten triangles of nose and tail. 82983EA0 | Two balls more: 3.5 cm radius, 2 cm under the deck, 23.5 cm out. 82C09290, 82C0A3E0 | Grinds and slides: the edge touches the deck itself next to the trucks, not a ball under it. The board turns 1 to 2 % harder (the balls count in its mass) | `skate2_deck` in `skate2_deck.hpp`; `main.cpp` has to call it once the set is known there (asked of s12-option) |
| 21 | "DangerZone" (the board is mid flip: no help towards a rail, landing by the clip, feet and legs hit the ground at any angle) comes from the clip alone. 82991228; nothing in 8298E9B0 | Also whenever the pose has the board more than 45 degrees on its side. 82BD8CB0 | Flips: Skate 2 helps towards a rail in the parts of a flip its clip leaves unmarked, also with the board on its side | `physics_set()` test in `main.cpp`, before the board offsets |
| 22 | A landing out of the predicted air always starts as **riding**. 82BA29F8 | As the clip's own state when the landing is in the danger zone (now or the tick before). 82D8B68C | Landing a flip late: one tick of real physics on the board first | `StateSelector::skate2` in `state_selector.hpp` |
| 23 | Jumping off the board at the last moment works. 82BA2930 | Less than 0.05 s before the ground, or while the foot comes off, it is a fall. 82D8B5B0, 82D8B69C | Getting off just before the ground | same |
| 24 | A fall may last **400** ticks (6.7 s) before the skater is put back. 82BA2380 | **300** (5 s) | Very high drops | same |
| 25 | What the animation is told about being on the ground: in **free air** never, until the state changes; in the predicted air from the **first touch** on. 823DD034, 823DD098 | In free air after 3 ticks with a touch; in the predicted air a touch counts from the **6th tick** on. 82DE5BA0 | A board that brushes something in free air keeps its air clip; right after a pop with a wheel still down Skate 2's clips see ground for a tick or more | `FilteredState::skate2` in `graph_skater.cpp` |
| 26 | **Falling**: the stick turns and leans the body until it touches something. The poses the stick picks are animation only and change nothing about the fall. 82B62610, 82B629E8, 82B63188, 82B62EF0, 82B63280 | Each bail pose has its own steering and spin; rolling on the ground, drifting, pushing off the ground with a button; every push and pose puts off the end (a third timer, 82D3EAA0). 82D3B9C8, 82D3C3F8, 82D3CB50, 82D3D660, 82D3C928, 82D3E678, 82D3EC08 | Falls are plain, and end after the same 3.5 s / 2.5 s lying still, which nothing puts off | `advance_skate2` in `wipeout_owner.hpp` |
| 27 | A fall from landing **too fast** takes the speed into the ground from the body only; the board bounces on. The board can still not touch other standing skaters. 82B621C8 | Also from the board, and it stops spinning; the board of a fallen skater hits others (offline; online that pair is off). 82D3B5E8 with 82C03940, 82C09160 | The board flies off after a big drop | `enter`, same file |
| 28 | A boardslide that ends by itself **on a rail** (it stalls, for example) is a fall: 82B638CC, 82B65490 ask for reason 10, 82334668 knows only 2 and 24 as steps off. The get-off button does nothing in a grind: Skate 2's action graph leaves for the feet only from the ground and the air | He steps off the board in both cases. 82DB9188 | Stalling on a rail costs a bail | `RequestInput::skate2` in `wipeout.hpp` |
| 29 | The ground's kind (smooth, rough, slow...) comes from the wheels that **touch**; no wheel down = smooth. 82983410 | A wheel in the air whose line reaches the ground still has one vote for it, a touching one four. 82C08818 | The first tick of a landing rolls as on smooth ground. Very small | `wheel_contact_surfaces` in `skeleton_feedback.hpp`, the vote in `main.cpp` |
| 30 | Every contact point of board and body with the ground goes to the solver. Buffer 82653028 and ground job 82655058 | Points of one flat patch (same two bodies, facing within 0.999, within 1 cm of one plane) are thinned to four. 82779D60, 82779E40, 82779EB0 | The deck or a fallen body lying on finely cut ground shares its weight over more points. Wheels rarely have more than four | `DeckProfile::thins_ground_contacts`, set by `skate2_deck` |
| 31 | No contact at a closed corner of the ground mesh. 8292D550 | The contact stays, tilted, when one edge there bends outward and the other inward by 14 to 90 degrees (cosine 0.97 to 0.001). 82AD3130 -> 82AD2E00 | A ledge that runs into a wall or a bank has no contact exactly in that corner. Small | `FixupSettings::bends_disabled_corners`, set by `skate2_deck` |
| 32 | A foot over the deck's area but under its top is lifted onto it from any depth. 829A5020 | Only from less than 0.3 m under it. 82BF0F38 | After a bail or a bad catch, feet that ended up under the board come out on top of it. On a normal ride the feet are never that deep | `SettingsPost::depth` in `foot_ik.hpp` |
| 33 | The trick graph can get the leg ready for a one-foot footplant from 0.5 s before the foot touches until it does. 82ABE2D0 | Until 0.1 s before. 82BBD7F0 | A footplant that is found very late still gets its leg pose | `footplant_prepare_from` in `stock_gameplay.hpp`, `Footplant::publish` |
| 34 | **The stick in a 5-0**: it turns the skater one way on the front truck and the other way on the back one (and once more the other way with the board switched). 82BA1490 at 82BA1770..82BA17D0 | The same way on both. 82D89F58 | The half of all 5-0s and nosegrinds that Skate 3 turned round goes back | `Control::translation_by_truck` in `grind_core.cpp` |
| 35 | The **right stick alone** moves along a rail. 824E6178 | Both sticks added up. 8259ACF0 | The left stick balances, and still turns the skater in a 5-0 in both games (`PhysGrindStabilityNudge`, 824E6198 / 8259AD68) | `produce_grind` in `intentions.cpp` |
| 36 | A flick for a **front or back flip** counts whatever is held; the body flips once a grab follows within its window. 824E49D8 | Thrown away unless a grab trigger is down already, and while a push button is held. 8259B1F0 | Flick first, grab after works | `gesture_permitted` in `gesture.cpp` |
| 37 | B or RB held changes nothing about a flick. 82AA40D0 | They mean a dark catch: a pop shuvit becomes a kickflip or heelflip, for the graph to catch dark side up. 82BA1C30, 8259AE44 | Without this a shuvit with RB held would have been a kickflip here | `produce_trick` in `intentions.cpp` |
| 38 | **The bail pose** follows the stick from the first tick, and both **triggers** add half of their way to its up-down part. 82AB01E8, 824E51B8..824E5208 | The stick alone, and only after it was centred, a bail was asked for or 80 ticks went by. 82BC01C0, 8259BC7C | The arms and legs answer at once | `gesture_at_once` in `wipeout.cpp`, `produce_wipeout` |
| 39 | A flick's strength has one scale: full up to a ratio of 1.75, none from 4.4. 823294B8 | In Hardcore 1.5 and 3.0. 826972B8 | Sloppy flicks pop as high as on Normal, in every mode | `gesture_difficulty` in `graph_skater.cpp` |
| 40 | Holding the board button (Y) still counts as no input. 824E49D8 | It counts as input. 8259A6C0 | The board slows a touch earlier while Y is held. Tiny | `no_input` in `intentions.cpp` |
| 41 | The left stick reaches a fall and a footplant as it is; the fall is steered from the direction of flight. 8232F588, 82B629E8 | The stick is first turned by the camera (82898B80 to 82898D20, marked by the fill of the fall 82D3EF84 and of the footplant 82D7112C) | Pushing the stick up pushes the falling skater on along his flight, not away from the camera | `remap` in `graph_skater.cpp` |
| 42 | Riding fakie is decided by the speed along the board (under -1 m/s at once, under -0.5 after 0.2 s), on the wheels, in a 50-50 and in a 5-0. In the air, in a trick and in the other grinds it stays as it was. 82AB45A0 | By the speed over the ground and which way it goes against the board; in the air by the flight against the board; every grind clears it. 82BB2330 | After a 180 in the air the skater still counts as he took off until he lands; out of a grind he rides away the way he really rolls | `riding_fakie.cpp` |
| 43 | Rolling down stairs (surface 8, over 1.5 m/s, the board tilted by more than 0.2) starts no trick, except out of a manual. 82337774 to 82337814 | Never blocked: the graph still asks, but 82DE56B0 has no such test and nothing else sets the mark | No ollies and flips in the middle of a stair set | `skate2_blocks_tricks_on_stairs` in `surfaces.hpp`; "in a manual" is a balance other than 0 (823946C4), the tilt that of the deck itself (8238B290) |
| 44 | A powerslide may start during a revert. 82AA8C20 | Not in the revert state (102). 82BA6FE0 | Revert straight into a slide | `slide_out_of_revert` in `stock_gameplay.cpp` |
| 45 | The pushing or braking foot looks for the ground with its own line: 0.28 m beside the middle of the board on its own side, from 0.3 above the foot to 0.7 below it, along the board's up. 829A3C40, 829A45E8 | It takes the line under the toe that everything else uses (from 0.33 above to 1.5 below, straight down, 0.03 thick). 82BEFC80 | Beside curbs and edges: whether a push is given up and how high the foot stands | `skate2_contact_line` in `foot_ik.hpp`. INFERRED: what the line may hit; it is the same call (slot 68 of the line server) as the camera's line against the world, 82BDD1E0 |
| 46 | How the body lies in a fall (its lean and twist, which pick the pose and what the stick does to it) is measured against straight up. 82373C98 | Against the ground under the fall or the ground it will hit, when that faces up. 82D3EEE8, 82D3C2B0 | Falling down a bank or stairs: another pose is mixed in. On flat ground the same | `fill` in `wipeout_owner.hpp` |
| | It is also worked out on every tick (82394214). | Only while falling (82D3EEE8), 0 before | The clips enter a fall one tick before the physics does: they start from how the body really lies, not from 0 | `hips_angles` in `wipeout.hpp`, handed out in `main.cpp` and `physical_leader.hpp` |
| 47 | **Riding** first works out the ground's direction and the skater's up (82B5F63C), then places the board's target (82994468), then pumps and pushes the board (82B5F7B8, 82B5F7C0). The foot's push (8297D118) and the height of a pop (8297DD6C) take the up of this tick in every state | Riding leaves the direction to a job that is fetched only after the forces (82D38018, 82D37F58), so they use the last tick's. The foot's push (82D931E8) and the pop (82D93618) take the up of the last tick in every state. Slide, revert and the clips on the ground work the direction out first, as in Skate 2 (82D3A8DC, 82D435F4, 82D33DF0) | One tick less delay in bumping into things, drag, turning, manuals, the foot's push, pumping and the height of a pop. By Community Edition's own measure of this order in Skate 3 up to about 0.1 m/s and 0.6 rad/s in a carve | `reckoning_before_update` in `graph_skater.cpp`, `force_up` and `update_pump` in `main.cpp` |
| 48 | **The push** takes its goal speed from how far the clip's root moves in a tick (8299098C to 82990A38, used in 8297B7A8). Skate 2 packed the clips coarser: in the slow hard push the root starts at once (0.89 m/s in the first frame) and is even | The same code (82BDA0D0, 82D948B8) and the same animation (length, range and scale are equal), packed finer: the root starts slowly (0.10 m/s) and peaks later and higher (3.6 against 2.3 m/s) | The foot grips at once and a first held push gains about 1 m/s less | `load_set_roots` in `set_graphs.hpp`, `PoseEvaluator::roots`. All 1,534 clips of equal length in both games; no push clip has another length. Built and measured on 206721c9: first held push 3.67 m/s, the port's 3.67 |
| 49 | **How far the body is from the board**, in the world (`mComToDeckWorldAnim`; 829A0380), is this tick's clip pose turned with the **skater's own frame** of the tick before (8298EDD4 hands over `Skeleton+0x2D40` `mAnimToBoardPos` = heading x `Reckoning+0x60` `mTransform`, written by 82994830 from the state's Update, 82994490). The ground reckoning (82BA4730), the pump (82B5F79C) and the paths in the air read it | The same code (82BEBF88, called at 82BD8D98 with +11856, the same matrix). Community Edition's Skate 3 turns the pose of the tick before with the **physical board** instead; section 4 | On a wall the board tilts first and the skater follows late. Fed with the board's tilt, he was told he already leaned and stayed upright longer: 7 degrees less than in the port 20 ticks up a quarter pipe. His weight then sits over the front wheels, the back wheels lift, the board stays 3 to 5 degrees flatter and he rides higher | `record_com_to_deck` and the second run of the ground reckoning in `graph_skater.cpp`; `lean_up_a_wall` in `set_graphs_tests.cpp` |
| 50 | **Online no two bodies touch**: no other skater, no board, and in a fall not his own board or his own arms and legs either. The group table lets every board and body (4, 6, 7) through every other one (82644080, network part from 82645474), and the step starts none of the jobs for pairs: 823A5700 looks at the game mode (823A5724), starts the ground job (823A57FC) and leaves (823A5804) before skater against skater (823A581C), props, walkers and cars. The tables of his own parts (8299C6E8, 8299CBE8) have no network test and need none | His own parts are switched off too, but a fallen skater still hits his own board, other fallen skaters and loose boards. 827679B4, 82BE848C, 82BE88F4 | Only in a fall in an online game | `groups_allow` in `DeckLab::tick`, `DeckProfile::skate2_solver`. Skate 1 differs from both (its row 104) |
| 51 | **Online the ground's contacts have no limit**, as alone: the same job, started without a number (823A57FC to 8236FCE8), its buffer handed on whenever it is full (82653028, 82653F38) | Online 80 for board and body together. 827641A0, 827642D8 | Only when he lies on a mesh of small triangles in an online game | `limited` in `DeckLab::tick` |

### What Skate 2 does not have

Darkslides (state 405) and grind tricks (state 202) start from two marks the trick graph sets, `IsDark` and `GrindTrick`. Neither word is in Skate 2's
program or graph, so with Skate 2's trick flow (section 1) they cannot start here either. No code needed.

Turning the body half round while jumping off the board in the air (`AirDismounting`, 82BDE8F8; Skate 2's 82993A40 has no such step) belongs to
Skate 3's off-board clips, which stay.

### Different, and not built

| Skate 2 | Skate 3 | Why not |
|---|---|---|
| With only part of the body on the drives, the bones pull twice as hard (8299F928), and the body is pushed back by its first part at half height (829960A4) | Once as hard (82BEB6F8); by an extra part (82BDA074) | Only while walking (the flag is set by 82BA8C00 / 82D913C0 alone), and walking stays Skate 3's (section 1) |
| Jumping onto the board from the feet is given up for an obstacle more than 0.5 m over the path (82B9BC78) | More than 0.1 m (82D79948) | The same |
| Being put somewhere else always starts riding anew (82BBF378) | Only when not riding already (82DB8DD4) | Only after a teleport; the board is set down and stands still in both |
| A skater whose hips move faster than about 71 m/s is set up again (8299ACDC, `MaxVelOfHipsBeforeRespawn` 5000) | Only when a number is broken (82BE6B78) | Community Edition has neither check. It is a guard against a broken state, not skating |
| In the air the board can be put back under the skater when it shoots off (8297A020: faster than 25 m/s, more than 5 m) | Not while only its turning is driven (82C05674) | Community Edition has no such step. The same kind of guard |
| Online, props are a second ground for the skater: the ground job takes the map and the prop pool (82642E50, 82643914 to 82643920), without a limit | A job of its own with a limit (8276434C, 827643A0) | Community Edition's props have no limit in either; that it is one job makes no difference that was found |
| Holding on to a car, five functions (82B711F0, 82B6F210, 82B70CF8, 82B6FDF8, 82ABD768) | 82D4B500, 82D49580, 82D4AFB8, 82D4A0C0, 82BBC390 | Community Edition has no holding on to cars |
| Going back to a normal body, the new weights turn into place with the next step (8299B4B0) | At once (82BE7280) | One tick after a fall or a teleport, with the body set down on its pose |
| A skater the game steers has truck tightness 0.3 (823863D0) | 0.7 (82593640) | Community Edition's player uses their own setting, as in both games |
| The board out of the hands (82B98298): lets go when a fall or the off-board state asks | May also let go again while it is coming back (82D75F00) | Off the board only |

## 3. Proven the same

Same steps in the same order; what differs is the numbers, which the data brings.

- **Bails**: ground 82BA6838 / 82D8F9E0, ground animation 82BA66D8 / 82D8F918, plants 82BA6EC0 / 82D8FDC0, body in the air 82BA70A8 / 82D8FEE8,
  air 82BA7798 / 82D90358, sensitive 82BA7CC8 / 82D906C8, balance 82BA7DB0 / 82D907B0, grind 82BA7F68 / 82D90898, board flipped over
  82BA8180 / 82D909B0, board acceleration 82BA8298 / 82D90AB8, vehicle 82BA8438 / 82D90C98, leaning 82BA8918 / 82D90FE8. The bad landing's
  tests of the speed into the ground, stairs and the side of a rail too.
- **Powerslide**: angle asked for, turning force, foot forces 8297D188 and 8297D370, order of the forces 82B61938 / 82D3A900. Skate 3's remap of
  the stick is off through its curve (0).
- **Riding** (the ground tick 82B5FC68 / 82D38800 and its order, enter 82B5ED30 / 82D37538 and leave 82B5F3E8 / 82D37B20 apart from rows 3 and 4):
  steering 8297BEB0 / 82D92440, trucks 8297ED80 + 82988BD8 / 82C040F0, speed wobble 82989080 / 82C0DBE8, push 8297B7A8 / 82D948B8, brake
  8297B360 / 82D94AE0, drag 8297B590 / 82D94A20, side friction 8297C478 / 82D92970, straightening 8297C6B0 / 82D92B60, turning 8297C8F8 /
  82D92CF8, pumping 82BA5D68 + 82BA6150 / 82D8F228 + 82D8F470 and its force 8297D480 / 82D933D0, speed model 8297FCA8 / 82C04F68, anti-flip
  8297E880 / 82D94190 and its nudge 82B60698 / 82D39338, manual 8297F500 / 82C047F0, bumping into things 8297B998 / 82D944E8, hang-ups 82B60870 /
  82D39510, halfpipe catches 82B60B88 / 82D39868, pinning 82B60D70 / 82D39A18, predicted board 82B5FAB8 / 82D38630. Steps only Skate 3 has here
  (the manual's brake tilt and end, pushing a slower goal in a manual, the factors of the difficulty) are off through the data.
  Which tick's directions they read is row 47. The velocity along the ground, Processed 416, and its length are
  made at the end of the tick before, with that tick's ground, in both (8238B290 / 82C02A80).
- **Grinds**: picking one 82B9EDB8 / 82D875A8 (all five tests, admission 82B9FE48 / 82D886B8, the contact boxes 82AE90E8, 82AE93D0, 82AE97C8 /
  82C1FB98, 82C1FDC0, 82C20130), when one is allowed 82BA1F80 / 82D8ABD8, balance and exit lean 82B9DA18, 82B9DF28, 82B9E3B0 / 82D86318, 82D86808,
  82D86C88, engagement 82B9E6C8, 82B9E7D0 / 82D86DE8, 82D86F00, the stick 82BA1490 / 82D89F58 apart from row 34, coping 82BA2080 / 82D8ACF0, curb and surface
  82AEA960, 82AEAAA8 / 82C21410, 82C216A0, landing on one 82AEAD48 / 82C21930. In the grind: boardslide 82B655D8, 82B654E8 / 82D419A0, 82D418B8,
  50-50 82B65AB0 / 82D41E38, 5-0 82B661C0 / 82D42808, friction 82B64118 / 82D3FD88 (Skate 3 knows one more surface, 13), alignment 82B63D98 /
  82D3FA18, pin 82B643E8, coping 82B64328, exit lean 82B64490, trucks 82B64550, noise 82B648E8, tip stability 82B65D88 / 82D42390, the exit push
  82B63BD0 / 82D3F850 and its numbers for the other four grinds, leaving on the stick 82B650E8, 82B65918 / 82D40D90. The pops: 2.5 for all, 2.61
  for slides (82B650D8, 82B65980, 82B667D0), the same numbers as Skate 3's Normal.
- **Close, not the same**: near a standstill (under 0.1 m/s) Skate 3 keeps the way the grind was going (82D87460), Skate 2 does not (82BA1E08). Not
  built: a grind that slow ends by itself.
- **Air**: the two air states 82B5D238, 82B5B878 / 82D35C58, 82D346C0 apart from row 12, enter and leave 82B5C758, 82B5B250, 82B5CF58 / 82D352D0,
  82D34388, 82D35920, the landing target 82B5CB80 / 82D35508, the speed after a pop 82B5BE28 / 82D34BC0, body spin 82B95FF8 / 82D8BF58 and how
  much of it 82B5D718 / 82D360B0, flips of the body 82BA5680, 82B5D5C8 / 82D8EC70, 82D35F40 (Skate 3's perfect flips and easy spins are off through
  the data), the skater's axes in the air 82BA5278, 82BA4078, 82BA4650 / 82D8D688, 82D8C4F8, 82D8C868. The predictor: launch 82B8C288 / 82D67848,
  the fan of paths 82B8BE00 / 82D67320, picking the winner 82B8D120, 82B8D570, 82B8D690 / 82D68800, 82D68C80, 82D68DA0, walls 82B8DFB8, 82B8D3D0 /
  82D69790, 82D68AF0, vert 82B8C6D0 / 82D67D08, rails 82B8EC20, 82B8E808, 82B8E9F8, 82AE89A0 / 82D6A398, 82D69F80, 82D6A168, 82C1F310. The speed
  at touch-down 82B5CFD0 / 82D35998. The board's turn towards a rail apart from row 14: 82B93100, 82B93248, 82B93AF0, 82B94060, 82B94188, 82B93940,
  82B94710, 82992A60 / 82D712E0, 82D71430, 82D71F40, 82D724E8, 82D72610, 82D71D50, 82D72B40, 82BDD630.
- **Not reached here**: Skate 3 can hold the time in the air (bit 3 of its Processed 2468; Skate 2 cannot). Nothing in Community Edition sets it.
- **Not built, off the board**: Skate 2 starts a running jump onto the board at a fixed speed (`RunMount` 5 m/s ahead and 1.6 up, `SprintMount` 7
  and 1.8; 82B5B440). Both marks come from its off-board states, which are not used here (section 1). Skate 3 instead cuts the upward speed of
  someone coming off his feet to 0.65 of it, at most 3 m/s (82D34388); that stays, since it belongs to Skate 3's off-board states.
- **Footplant, boneless, hand plant** apart from rows 16 to 18: the boneless state 82B726A0, 82B72760, 82B728C0 / 82D4C900, 82D4C9B8, 82D4CB18; the
  footplant state 82B72220, 82B72270, 82B72360 / 82D4C568, 82D4C5B0, 82D4C6A0, its reset 82B91410 / 82D6F440 and edges 82B919B8 / 82D6FBB0; the
  hand plant 82B72088 / 82D4C3D8, gate 82B85BB8 / 82D61D88, clock 82B87390 / 82D631A8, up and heading 82B86D90 / 82D62C88, curve 82B86BA0, 82B86408 /
  82D62AB0, 82D62408, arc 82B84508 / 82D608A0, choice of the landing 82B8B470 / 82D66948, hand 82B87668 / 82D633B0, choice of the ledge
  82B88128, 82B88840, 82B89D38 / 82D63D40, 82D64420, 82D651E0.
- **Jumping on the spot onto the board** (hippy jump) 8297D738, 82B733A8 / 82D79F00, 82D4D668: Skate 2 reads its two heights from the data, Skate 3
  has the same two numbers in its code.
- **Revert**: order of the forces 82B670F0 / 82D436E8, turning 82B671F0 / 82D43800. **The pop from the ground**: 82B5AD98 / 82D33E30 and 8297D910 /
  82D93618 (the limit on sideways speed, heights, how the pop follows the ground's curve). Only Skate 3 has a lowest pop out of a manual and a boosted
  pop; both hang on marks that Skate 2's trick flow does not set.
- **The board's body**: drag and turning force 82BADF78, 82BAE030, 82BADC20 / 82D9CD60, 82D9CE58, 82D9CB08; wheels 829855E0 / 82C0AA78 (round in every
  game: `WheelCapsuleLength` is 0); the springs of the trucks 829864D0, 829870D8, 82987550 / 82C0B770, 82C0C1F8, 82C0C268. Skate 2 has a second, softer
  spring whose damping follows the speed, but every place that picks one picks the hard one, which is Skate 3's (11, 10 and 0 from the data).
- **The falling body**: loose joints, weight, friction and drag 8299AF70 / 82BE6D60 (Skate 3 also turns the new weight into place at once: one tick), how
  strongly the pose holds it 8299F310 / 82BEB0C8, steering in the air 82B629E8 / 82D3DD40, drag when slow, the limit of 20 m/s, leaving the state 82B625D8 /
  82D3B990. The prediction of the impact looks 2 s ahead (Skate 3: 3 s). Skate 3 starts a fall off the feet near the walking speed (82BE75B0), Skate 2 does not;
  built with row 27.
- **What the body touches** 8298AF98 / 82BD4A30, the ground it ignores 8298BE60, squashed between two things 8298BBC8 / 82BD5770, how far the pose is off
  8298BFA8 / 82BD5A00, after the physics 8298DBF8 / 82BD80D8, the pose's drives 8299F680 / 82BEB488 (on the board), the clip's marks 829902A8 / 82BDA0D0, the shared
  part of all grinds 82B63808 / 82D3F4E8. One number differs only while already falling: how hard a touch counts for the sounds.
- **Which state comes next** 82BA2178 / 82D8ADE8, every state on the board apart from rows 22 to 24: riding, slide, revert, clip on the ground, both
  air states, grinds, leaving a grind, plants; off the ground 82BA33F0 / 82D8BD50, board moved by the clip 82991CD0 / 82BDC6C8, which grind 82BA31C8 /
  82D8BB28. The states off the board are ordered differently (Skate 2 has one more, walking with the board); not used here (section 1).
- **Riding's up direction** 82BA46D8 / 82D8C8F0: the same steps and numbers. When it runs is row 47.
- **One tick from the outside**: reading the input 82BBC4A0 / 82DB4048 (Skate 3 adds Easy's better surfaces, off through the data), the state 82BBDCA8 /
  82DB6120, before and after the solver 82BBDC00, 82BBE378 / 82DB5FA8, 82DB6CF0, handing out the results 82394138 / 82DB6EC0, when a grind may start
  82BBD8D0 / 82DB5CF8, the special surfaces 823331D0 / 82DB8120 (Skate 3 adds water, which only its maps have), the line tests under hips and toes
  82BBDF38 / 82DB63C0, the guard against flickering between grinds 82BA1CB8 / 82D8A828.
- **The solver**: building the rows 82938E08, 8293BA00 / 82AE10C8, 82AE3BC8, solving them 8293A548, 8293AED0 / 82AE27D0, 82AE30F0, 50 passes for one
  player and 25 online 823ACFB8 / 82763E00, 1/60 s, who can touch whom for one player 82644080 / 82765EF0 (both tables run and compared; online is row 50),
  two parts of one body push each other twice a tick, a against b and b against a (only a part against itself is left out) 826531B0 / 8277A5E0, no limit on the
  ground's contacts for one player 8236FCE8 / 827641A0, contact points 82654260 / 8277B720, the edges
  of the ground's triangles 8292CFE0, 8292D398 / 82AD2860, 82AD2CB0.
- **The board as a body**: wheels, trucks, joints, hook 82983860, 82985018, 82987550, 829855E0, 829883B0, 82988790 / 82C08C28, 82C0A6F8, 82C0C268,
  82C0AA78, 82C0CF60, 82C0D330, following the pose 8297F410, 82980478, 82980718, 829799C8 / 82C04708, 82C056B0, 82C05988, 82C01878, after the physics
  829829C0 / 82C07D20 apart from row 29, the turn asked for per tick 82981D80, 82982340 / 82C07000, 82C075B8.
- **Hands and feet on the board**: how they come and go 829A2AE8 / 82BEEC00, joint limits 82999CA8, 82999DA8 / 82BE58A8, 82BE59A8, which body parts touch
  each other 8299C6E8, 8299CBE8 / 82BE82C0, 82BE8728.
- **Skate 2's own switches** (`VerticalEnable`, `EnablePumping`, `UseJoints`, `UseComCorrectionOnPhysAirState`, `GrindLockToTipDist` 0) all stand where
  Skate 3's code always is.
- **The skater's own setup**: how tight the trucks and how hard the wheels are is the player's choice in both games and stays theirs. The Rust port says
  a new Skate 2 skater starts with looser trucks (0.3, Skate 3 0.7). In the game that 0.3 is what a skater steered by the game gets (823863D0); OPEN: the first value in a new profile.
- **Reading the sticks and buttons**: the button map and the dead zones (`config/input.cfg`, the same lines in both games), the input program 823DC188 /
  8296C350, raw and derived controller 824E3FB0, 824E42A8 / 82598FE0, 825992D8, the flick recogniser 82329370, 82329668, 825AD8A8 / 82697168, 826974A8,
  82696B18 and its seven pattern files, all 278 entries of flick to trick 82A9BE90 / 82B98F70, picking the trick 82AA40D0 / 82BA1C30 apart from row 37, the
  flick for a body flip 82AA5778, 82AA5990, 82AA5B38 / 82BA33B8, 82BA35E0, 82BA3790. Of the big list of button meanings 824E49D8 / 825999F0: riding, steering,
  hard turn, crouch, slides, manual, brake, push, kickturn, pumping, anticipation, tweaks, the board's fine turn, hand plant buttons, leaving a grind, grabbing
  the world, getting up. Only Skate 3 has the automatic push (the player's own option, so it stays).
- **What the two graphs do and ask**: their operations and conditions, 248 functions, compared by script (same float and vector instructions,
  constants and calls) and read wherever anything was left: turning 82AB5AF0, 82AB6598 / 82BB3830, 82BB4248, the filters of the sticks 82AB34C8,
  82AB3D68 / 82BB12C8, 82BB1B78, pushing 82AAEFD0, 82AAF128, 82AAF520 / 82BADCD0, 82BADE38, 82BAE210, sliding 82AB5088, 82AB5370 / 82BB2F60, 82BB31B0,
  body spin 82AAC6B0 / 82BAB640, bumps 82AB24E8 / 82BB0660, the machine that runs the graphs 823D02D8, 823C7758 / 82C14248, 82C13E58. Different are rows 42 and 44,
  the height of a pop (82AB0BF0 / 82BAEE90: only Skate 3 lets the flick's speed raise it; off through the data, `JumpHeightOverrideEnabled`) and
  `ComVelCompare` along X or Z (82AA64D0 / 82BA3FA8), which Skate 2's graph never asks for.
- **How fast the ground and the speed let the skater turn** 82BBD9E0 / 82DB5E10.
- **Slides on an edge from riding** 82BA0178 / 82D889A8: 0.65, 0.06 m (squared 0.0036), 0.75 m/s, 10 ticks, the two lengths of the truck.
- **The body and its limbs, the small functions** (screened by script, read by a helper, Skate 2 / Skate 3): 8297A268 / 82C02388, 8297AF00 / 82C013F0,
  8297A680 / 82C02840, 82986038 / 82C0B2C8, 829A2E80 / 82BEEEB8, 829A2278 / 82BEE390, 829A1DC8 / 82BEDF08, 829A40E8 / 82BF0198, 829A50A8 / 82BF0FA8,
  829A55B0 / 82BF1480, 829A1620 / 82BED780, 829A6018 / 82BF1F20, 82998D78 / 82BE4900, 8299EF90 / 82BEAB70, 82997EE0 / 82BE3B58, 82995D80 / 82BE1618,
  82991DA8 / 82BDC740, 8298F070 / 82BD9028, 829A01E0 / 82BEBD28, 82BA3ED8 / 82D8E1C0, 82BA43F0 / 82D8E3E0, 82BA5A08 / 82D8EAB0, 82BA5540 / 82D8D930,
  82B85FE0 / 82D62028, 82B88628 / 82D64218, 82B874A0 / 82D63280, 82B872B8 / 82D630D0, 82B5DF30 / 82D36880, 829A4DB0 / 82BF0D70 apart from row 32,
  829946B8 / 82BDFA88. Skate 3 also has gates for darkslides and for sitting on the ground in the legs' part; Skate 2's trick flow never opens them.
- **Who may pass through whom** 82359280 / 82DB5760, 82AB1BD8 / 82BAFDB8.
- **Clips**: start, end and hand-over of a clip 82AB7340, 82AB78F8, 82ABCC60 / 82BB4B38, 82BB5188, 82BBB910. Skate 3 only adds its posture and
  two blend options.

## Camera

On the Skate 2 set the camera is Skate 2's: its own two state graphs (Low and High, picked by the player's own Camera Angle), its own shots and
numbers from the player's copy, and its own rules. The graphs are read by `tools/deck_viewer/skate2_camera_graph.hpp`, the rules are the block
"skate 2" in `src/camera_rig.cpp`, switched on by `CameraRig::set_skate2`. No option, no menu row: the Physics row decides. If the player's copy has no
readable camera graph, the log says so and Skate 3's rules run on Skate 2's shots, as before. Replays, the replay editor's cameras, menus and cutscenes
are not touched.

How each row was proven: **run** = Skate 2's own machine code and `camera_rig.cpp` were run side by side on the same made-up rides (below); **read** =
both functions read, not run. Every row has a test in `tests/skate2_camera_tests.cpp`, the graphs in `tools/deck_viewer/skate2_camera_graph_tests.cpp`.

| # | Rule | Skate 2 | Skate 3 | Proof |
|---|---|---|---|---|
| 1 | Speed the camera goes by | The whole horizontal length, negative while the board rolls against the way it is ridden. 823B8240 | The part along the board | run |
| 2 | Air | The height is blended to the landing's over the time left, on the board only and if the drop is less than 3 m; the landing's slope is measured along the board; every landing shakes by the ground and the speed of the tick before. 82330E38 | The blend also follows a landing that changes in flight; the slope is the whole angle with a sign; only a landing into the ground shakes | run |
| 3 | Slope | Along the board's flat heading; which side faces the slope only changes on the ground, and standing still counts as facing up it. 823BB100 | Along the way he moves; the side changes in the air too | run |
| 4 | Speed of the followed point | That point's own, 0 on the tick the shot follows another point; a teleport does not snap the stance mirror. 823283C8 | The same, but the mirror snaps | read |
| 5 | Ground, air or grind | Air wins over grind, grind over ground; none of them: unchanged. 823BA7A8 | Ground first | run |
| 6 | Getting out of the way | Any contact of the camera asks for it. On a slope over 45 degrees, ridden across, it leaves along the ground's normal; in a fall it looks from behind him. 823BC698 | Only a camera pressed closer than its least distance asks, and it always goes back along the way he came | run |
| 7 | Height | Takes three tenths of the difference a tick on the ground and downwards in the air, a twentieth in a grind; a blend sets it directly. 823C6010 | Follows at once, with an offset of its own off the board | run |
| 8 | Falling back | A push: 3 s, 0.8 of it; a pump: 3 s, 0.88 (both from the player's copy); gone at 3 m from the point and when he rides at the camera; none in a fall; more than 10 m away the camera jumps there. 823B77F0 | Half a second; weaker from 4 m/s on, gone at 8 | run |
| 9 | Following another point | Carried on from where the camera stands. 82318AA8 | Adds one tick of its speed and takes the shake out first | run |
| 10 | Walls | Three lines from the middle, the head and 15 cm above the feet to the camera, 13 cm thick; one free line is enough; else the camera is pulled in at once and let out slowly; after ten tries the last good place. 823B3430, 823C16F0, 823C1BE0, 82BE4858 | Six lines: three to the camera and three to where it wants to be | run |
| 11 | Ground that falls away ahead | Five lines ahead and five down, read the tick after; only the elevation changes, at most half a degree a tick. 823BBC90, 823BBEE0, 823B9068, 823B8B48 | Ten lines too, but it also uses their normals, moves the camera further away and does less at speed | run |
| 12 | Which way the shot faces | A dead zone that shrinks with speed; standing still, it lines up with him after a while; the turn is **not** taken the short way round; in the air blended to the flight's heading if that goes further than 1 m. 8232A7E8, 8232A3B0, 823C5218, 8231D0F8 | Eight headings of its own (`camera_compass.hpp`) | run |
| 13 | What the camera is told | The board of the tick before; the point to look at sinks to the ground under a board in the air; the jump off the board keeps the last flight's numbers. 823ACED8, 823315C0 | Other points | read |
| 14 | Side of a ledge | Decided as the grind starts, by the grind's direction; slower than 0.3 m/s the last sides stay. 823BB7A8 | By the board's speed; under 0.001 m/s neither side | read |
| 15 | Shot changes | Skate 2's graph with its own blends, by name; a change right after a teleport cuts. | Skate 3's graph | read, every shot found in the player's copy |
| 16 | Teleport | Leaves the avoidance angles, the push and pump times and the shake alone. 82BE5828 | Clears them | run |
| 17 | Tilt | Always limited in its acceleration. | Only without the look stick | read |

The same in both, so shared: the angle, distance and position trackers, shot blending, the frame composer, lens and tilt, turning times, the slope and tremor
formulas, the shake (its sample file is the same byte for byte), the look stick, the trail of the last places.

**Side by side with Skate 2's code.** The game's rig update (823B7528, with everything it calls) was built by its own constructor (82BE4FD0) and run for
80,000 ticks on 40 made-up rides through four rooms (28 m down to 5 m wide, with balls to run into) next to `camera_rig.cpp`: 9,532 ticks with the
camera touching something. The manager's parts ran for 44,000 (rows 2, 3), 35,000 (row 12) and 35,000 ticks (row 11). Flags, states, timers and heights are the
same bits, angles and places the same but for rounding: Skate 2's angle and square root helpers are estimates (up to 0.0004 rad). 22 of the 40 rides part by more than 0.01 somewhere,
and each first parting was looked at. All are that rounding deciding a tie: in 20 a line that ends exactly at its own radius from a wall is a touch for one and free for the other, in one two
times are equal to the last digit, and in one a smoothed turn carries the rounding on until it passes 1 cm. Collision lines were answered by the same made-up room on both sides, so
the shape of a real line query is not part of this.

**The picture can jump in a tight spot, and that is Skate 2's rule.** Pressed closer to him than its least distance, the camera stays at the wall but goes on asking for the shot's full
distance; the moment one of its three lines is free it is there in one tick. Counted in 320,000 such ticks (160 rides, rooms down to 6 m wide): 3,895 jumps of more than half a
metre into or out of a blocked view, each the same in Skate 2's code to within 1 cm.

**Real rides through Skate 2's code.** Six rides of the running game (the 40 s test clip on Low and High, a quarter pipe, a player's own bail, the hill in DownTown, one with a teleport)
were recorded tick by tick, the rig before and after and every collision answer, and run through the same machine code: 9,160 ticks, 471 with the camera touching something. Nothing
parts: states, flags, timers and heights are the same bits, places within 0.15 mm, angles within 0.0004 rad. That is the rig (rows 1, 5 to 10, 16); its input that tick, the shot and the headings,
comes from our side. It found one fault, fixed since: a teleport in the middle of a ride reset the height as if it were the first picture, which cleared the way out at a wall
and moved the look-ahead by a tick. The shake's part that fades in over 5 s after a touch (8239F440 to 8239F48C) is the same in both games.

**A straight fall.** Row 11 looks along the ground speed, and below 1 m/s (`MinTestDistance`) along the skater instead. That test takes the whole speed, the fall included (823BBBBC to 823BBBEC), so in
a fall with no sideways movement at all the direction is 0 / 0, in every part of it (823B8BA0 to 823B8C0C; the length next to it is guarded, 823BBD74, 823BBDAC). Skate 2's line search drops a line unless a
part of it is longer than 2^-16 m, which "not a number" never is (8264EA58: 8264EAC0 to 8264EAD0). So no wall and no floor: 823B9068 takes the ground as `MaxDropDistance` (6 m) away (823B9128) and the camera
tips by at most half a degree that tick. Community Edition's search threw "Invalid broadphase bounds" there and **the game closed** (merged builds 65c0237c, d5127991 and c1acb754). Recorded positions of two
starts 0.3 m over the road give the tick to the number: regular 8, goofy 10; s12-refs found it on its own with four starts 1 m up. Now both older cameras hand their lines over through `finite_lines`
(`camera_rig.cpp`): one that is not a number hits nothing. The shared search and Skate 3's lines are untouched, on purpose: with the guard in the search itself 2,778 of 500,000 broken lines would have
changed their answer (1,000,000 whole ones none). Skate 3's own look-ahead normalises with a guard.

**No second fault of that kind.** Every division, root and normalise of Skate 2's camera and of Skate 1's (`skate1_camera.cpp`) was read: each is guarded, or its "not a number" ends in a clamp. Then both ran on
made-up rides in which every speed, length, time and direction is often exactly 0, with walls that touch the start of a line and blend shots of every kind: Skate 2 960,000 ticks and 12.8 million lines, only the
look-ahead's were not a number, no picture was; Skate 1 640,000 ticks and 1.0 million lines, none. Test: `straight_fall` in `skate2_camera_rules` (both stances, the viewer's own wall search; fails on the old code).

**Where the host differs from Skate 2, on purpose:**

- Teleport: here the picture cuts on the tick of the teleport, Skate 2 jumps one tick later. So that tick runs the rules twice, the second time as the tick after.
- The first picture: Skate 2's reference height starts at 1000 m and comes down three tenths of the way a tick, behind the loading screen. Here it starts at the skater's height.
- A clean start (a demo's first tick) builds the camera anew, because a teleport in Skate 2 leaves some of the run before. Otherwise a demo would not play back the same.
- Without a skater the board stands in for his root.
- The Realistic Mod's camera height, distance, Far Cam and shake work on top, as on Skate 3's.
- A grind on ground whose normal is exactly up gives Skate 2 no frontside angle ("not a number"), here a number. Nothing reads it: the shots and the avoidance that use it need a
  steep slope.

**OPEN**, so not built: moving cars, pedestrians and other skaters as things the camera avoids; fading the skater out when the camera is inside him, and rails between
them; the shots for skitching, races, the security chase, and the wind-up of a jump (their conditions are always false here). `runout` is the walk's own
"running out" (82342928 asks 823A6A38 front and 823A6A88 back), which comes with Skate 2's walk (s12-skate2 0d4007be, `s12-offboard-camera.patch`); until then it is
flags_2480 bit 7, which is not the same. Skate 2's camera lines name no surface mask (INFERRED, one side read), so water does not stop this camera. Whether the road shot is
used at all stays the player's `road_camera` setting; Skate 2 tests the road under the hips, here it is under the board.

**Six settings Skate 2 does not have** (`tools/retail_cache/physics_data.cpp`): the tenth reference weight and the avoidance override of a shot are 0, because Skate 2 reads nine weights
and no override; the three "fast" limits of the distance tracker are read by nothing; the 40 extra shots are never named by Skate 2's graphs.

## 4. Stock Skate 3: found on the way, not changed

Places where Community Edition's Skate 3 is not what TU3's code does. Stock has to stay as it is on this branch, so these are only listed.

1. The length of the board's tip in the search for a rail reads `DeckFrontEndSize` (0.13); TU3 (82D6ACE8, key 49F429AE2E66F063 at 82C00868) reads
   `DeckBackEndSize` (0.165). Skate 2's branch reads the right one (`grind_game.cpp`).
2. The score of a rail for a skater holding on to a car: TU3 82D69410..82D69458 sets it to 0 and then still takes the distance penalty off;
   `air_trajectory.cpp` leaves the penalty out. No effect while there are no cars to hold on to.
3. The time to a footplant's contact is published as 0 when nothing is hit; the games' reset value is -1 (82DE2FD4). No effect found in stock.
4. Both games look for a wall ride in a powerslide too (82B61A70, 82D3AA9C). The viewer's slide has no wall record, as its own comment says
   (`slide_revert.hpp`), so nobody rides up a wall out of a slide, on either set.

5. **How far the body is from the board** (row 49). For the user to decide; not touched. `graph_skater.cpp` turns the clip pose of the tick before with the physical board
   (marked HOST there: a stand-in from the first version, 467622bc). TU3 turns this tick's pose with the skater's own frame of the tick before:
   - Made: 82BD8D8C..8D98 calls 82BEBF88 with the record and `Skeleton+11856`; 82BEC060..C0A0 is centre of mass x matrix - board x matrix, kept in `Skeleton+11008`.
   - The matrix: 82BE05F4..061C, heading (`+12432`) x the frame at `Reckoning+816`, written by the state's Update (82BDF530, for example 82D38000), so after the record.
   - Used: 82BD8E8C..8EA0 puts it in Processed752; 82D8E70C and 82D8E714 hand it to the ground reckoning, which starts with it (82D8C930).
   - The real game says the same: in two recordings of the real Skate 3 (`tu3-20261212-210629`, `tu3-20261123-181321`; 16,251 ticks) Processed752 is the pose turned with the
     skater's frame to within 0.0000002 m on every tick. Turned with the board it is off by 0.4 degrees (median) on the flat, by 15 to 19 on a tilted board, up to 60.
   - What a ride would do differently: on the flat next to nothing; on walls, ramps and pipes the skater leans in with the board and not some ticks later, the back wheels lift less
     and he does not ride as high. In Skate 2's set section 5 has the numbers. Also touched: the pump, the longest turn of the up in the air, slides, reverts and landings.
   - How sure: the rule is certain (code and recordings). How much stock changes is not measured.

6. **Two parts are only tried on each other when their boxes meet**, in both games: 82653370 to 826533AC / 8277A798 to 8277A7D4, with the box the ground is searched with
   (826514C8 / 82777E70: the part, moved on by this tick, a twentieth larger). After that both reach 5 cm for each part (82BC5C90 / 82DC45D8) and nothing more (82643AA4 / 82765540,
   0). Community Edition's Skate 3 has the 5 and 5 cm but not the boxes, for a skater's own parts and for his own board: it makes contacts between parts that both games leave
   alone. Skate 2's set has the boxes now (`in_reach` in `DeckLab::tick`). Only in a fall: in the test a part held over
   the deck touches it from 9 cm further away without them (26 against 17 cm from its middle). How much a fall changes is not measured.

## 5. Measured in the game (2026-12-24, build of 618a7656)

24 short pad runs of `tools/physics_refs/measure.py` (branch `s12-refs`) on San Vanelona's road, kerb and quarter pipe, with `--physics-set skate2`.
**The reference is Wispp's Skate 2 port, not the game itself**: every "port" number below rests on it. All three columns are worked out again from the
kept traces with one version of the tool (the saved Skate 3 and port tables are from an older one and count shuvits differently).
146 values: 116 within 1 % or one tick of the port, 30 further off.

### Matches the port

| What | Skate 3 set | Skate 2 set | Port |
|---|---|---|---|
| Ollie after a 2 tick crouch, standing: rise | 0.800 m | 0.420 m | 0.418 m |
| the same, rolling | 0.800 m | 0.420 m | 0.418 m |
| Ollie after a 10 tick crouch: rise | 1.012 m | 0.874 m | 0.874 m |
| Ollie after 20 to 60 ticks: rise | 1.156 to 1.160 m | the same | within 0.001 m |
| Powerslide, 5 s from 8.5 m/s: way | 11.22 m | 10.72 m | 10.70 m |
| Ollie turned further and further: board off the travel line at landing (6 runs, none bails) | 11.7 to 71.7 deg | 11.1 to 72.9 deg | within 0.3 deg |
| Manual: ticks to lift, angle, time held | 28, 14.93 deg, 14.53 s | 27, 14.91 deg, 14.55 s | 27, 14.92 deg, 14.55 s |
| Kickflip, heelflip, shuvit, 360 flip: rise, ticks to the air, ticks in the air, catch | as Skate 2 | - | within 0.0005 m, 0 ticks; the board's path within about 1 deg |
| Top speed by pushing; rolling out, first 9 s | 8.50 m/s | 8.50 m/s | within 0.02; 0.003 m/s |
| Quarter pipe, rolled: speed gained | not measured | 2.454 m/s | 2.458 m/s |
| Kerb grind from 0.5 m: state, time | 401, 2.05 s | 401, 2.07 s | 401, 2.05 s |
| Reach of a grind, from where the board really pops | not measured | locks at 0.85 m, not at 1.10 m | locks at 0.79 m, not at 1.11 m |

### Only close

| What | Skate 2 set | Port | Cause |
|---|---|---|---|
| Speed after push 1, 2, 3 (one press each) | 2.83, 4.77, 7.16 m/s; 3.17, 5.26, 7.35 on 206721c9 | 3.05, 5.18, 7.32 | Row 48 was most of it. The 0.12 is the port's: it carries a rest of a clip over that Skate 2 throws away, below |
| Push held: first push; time to 95 % | 4.71 m/s; 1.63 s; first push 3.67 on 206721c9 | 3.67 m/s; 2.58 s | Row 48. The Skate 3 set: 4.90 m/s, 1.63 s |
| Carve, half stick: turn | 24.4 deg/s | 27.9 | The skater's gear, not the physics: truck tightness 0.7 here (the skater's own), 0.3 in the port. `SteeringScalar_TightTrucks` 0.7 makes that 0.79 against 0.91 = 1.152 times; 24.4 becomes 28.2 |
| Carve, full stick: radius | 3.98 m | 3.74 m | Mostly the same: the deck leans 16.1 deg here, 18.1 in the port |
| Quarter pipe, pumped: height | 1.58 m; 1.53 on 206721c9 | 1.43 m | Row 49, found after both runs: not the pump, the skater leans in late. Not measured again yet |
| Quarter pipe, rolled: height | 1.35 m; 1.34 on 206721c9 | 1.31 m | Row 49, as above |
| Drop from 3.2 m: ticks, fastest fall | 44, 10.33 m/s | 46, 10.54 | INFERRED: the two programs start the fall differently; the Skate 3 set gives the same numbers as the Skate 2 set |
| Fastest upward speed in a quick ollie, kickflip, shuvit | 2.12, 3.84, 4.44 m/s | 2.04, 3.94, 4.53 | OPEN. One tick's peak; the rise itself matches |
| Kerb grind: speed at the start | 6.84 m/s; 6.78 on 206721c9 | 6.73 m/s | 0.03 of the 0.05 left is there after the three pushes (7.35 against 7.32); the rest is OPEN |

### The first held push, tick by tick

Speed in m/s after each tick from 211 on, the first with the foot down. State, tick, foot and clip name are the same in all three runs (`PushContact.Right`,
`B_MONGO_PUSH_CYC1`, 211 to 218). The first value that differs is the root's step in frame 1 of `R_PUSHLSP_HSTR_MONGO_0_CYC1`: 0.0148 m in Skate 2, 0.0016 m in Skate 3.

| | 211 | 212 | 213 | 214 | 215 | 216 | 217 | 218 |
|---|---|---|---|---|---|---|---|---|
| Skate 2 set (Skate 3's clip) | 0.03 | 0.33 | 1.08 | 2.17 | 3.13 | 3.24 | 3.24 | 4.69 |
| Worked out from Skate 3's clip | 0.06 | 0.44 | 1.28 | 2.36 | 3.20 | 3.27 | 3.27 | 4.56 |
| Port (Skate 2's clip) | 0.47 | 1.25 | 1.75 | 2.07 | 2.20 | 2.20 | 2.20 | 3.65 |
| Worked out from Skate 2's clip | 0.63 | 1.37 | 1.91 | 2.16 | 2.16 | 2.16 | 2.16 | 3.61 |

"Worked out" has two free numbers (the share of the hard clip and the part of a frame it starts at), fitted on Community Edition's row only and then used for
the port's. So the port is right here, and Skate 2's own code says the same: unpacking (82C1ACD0, tables 82C1A7E0 and 82C1A380), step of the root (82B49AE0)
and push are the code of Skate 3 (82E89770, 82E891D8, 82E88C58, 82D178D8). Between two blocks of eight frames both take the later key and do not blend
(82B53EBC to 82B53EE8). Only the file differs.

Skate 1's push has the same cause and its own clips now too: ANIMATION_DECODER.md, "Skate 1's clips".

### One press: the last two ticks

**Settled: Community Edition does what Skate 2 does, the port does not.** A press of 6 ticks gives 3.17 m/s here and 3.05 in the port, because the contact clip
(`B_MONGO_PUSH_CYC1`) starts 0.37 of a frame earlier here. Its strongest step then falls into the ninth tick of the foot on the ground, not the eighth, and as a tick may
give at most 1.45 m/s the sum differs.

The clip before it (`B_MONGO_PUSH_INTO`) runs 0.38 of a frame past its end, and the next clip gets that rest. Whether the rest survives the tick between them depends on one rule:

- A mix of clips takes a new value only when it changed by 0.0001 or more (8207749C), and then puts its clips back to the same share of the new length: time / length x new
  length (S2 82B4D9A4, 82B4DC58, 82B4DCB0; TU3 82D25378).
- That time comes from the clip's own reader, which **stops at the clip's end**: min(time, length), S2 82384368 (table 82002BF8, entry 6), TU3 827B8B90. So a value that changes
  in this very tick throws the rest away. `ClipClock::sample_time` does this. The port hands out the raw time (`actor_animation_tree_time.rs`), so it never loses the rest.

The value that changes is `LStr_Vel_B`, the speed of the standing board (0.017 to 0.019 m/s here), so it is down to chance: the push clip player fed with our own run's speeds
starts the contact clip at 1.000 like the run did, and for 31 taps at other moments of the same wait 11 lose the rest and 20 keep it. Both 3.17 and 3.05 are Skate 2.
The same rule works in every later push. That it makes most of the 0.08 and 0.03 there is INFERRED, not worked out one by one.

### The quarter pipe: the skater leans in late (row 49)

He never leaves the ground: he turns round at 1.4 to 1.5 m on a wall of 3.2 m, so the lip, the pop, the leg spring and the body in the air play no part. The rolled ride
has the same fault, so it is not the pump either. The first value that differs is the skater's up (pumped, degrees from upright, by ticks after the foot):

| Tick | 6 | 10 | 16 | 20 | 24 |
|---|---|---|---|---|---|
| Skate 2 set | 1.5 | 1.6 | 3.8 | 6.7 | 13.5 |
| Port | 1.7 | 4.3 | 10.2 | 14.1 | 18.7 |
| The port's ride through our reckoning, body turned with the board | 1.3 | 1.5 | 4.5 | 8.4 | 14.7 |
| The same, body turned with the skater (row 49) | 1.3 | 2.7 | 8.0 | 13.5 | 20.2 |

The port's row is from its own log (`vert reckoning`). The last two rows are a calculation, not a run: only the reckoning, with the wall's facets, the board and its speed
from the port's kept ride and our body height. From tick 28 to 44 the last row runs 1.5 to 5 degrees ahead of the port. That lead comes from the inputs guessed there, not from
the code: with the inputs the port logged itself (`com_to_deck`, dynamic up, ground normal) our reckoning gives the port's up to 0.01 degrees until tick 26 and to 0.1 after it,
and the rolled pipe exactly. What a real run still has to show is therefore in the inputs: the body's place over the board, the board's way up the wall.
From there on: back wheels 107 mm off the wall against 62 (rolled 91 against 26), the board 3 to 5 degrees flatter.

### The pumped quarter pipe: what the next run must print

`SKATE3_TRACE_PUMP=1` (here) and `SKATE2_TRACE_VERT=1` (the port) print the same two lines per tick with the same names, so one run of `pipe-pump` each is
enough. `vert crouch` is how far he wants to bend his knees, `vert pump` what the board gets out of it. The pump only runs on the ground: line the two logs up by
`deck_y` on the flat before the pipe, then find the first tick from the foot of the pipe on where a value differs, in this order:

| First to differ | Then the cause is |
|---|---|
| `absorption`, `ground`, `minimum`, `deck`, `player` or `surface_speed` of `vert crouch` | What goes into the crouch: that value's own source |
| `crouch` or `disttocog` with the same inputs | The crouch itself (82BB7DA0 in Skate 3) |
| `body_com_to_deck` with the same `disttocog` the tick before | The pose: which clips are blended for that height |
| `height` with the same `body_com_to_deck` | The ground's direction (`normal`), so the order of the tick, row 47 |
| `pump`, `angular` or `accel` with the same `height` | The pump's curves or the turn of the ground |
| Nothing | Not the pump: what happens to the board after it |

`disttocog` is the height the crouch asks for, `body_com_to_deck` the one the animation has, `height` the same measured along the ground's normal: the pump's
input. `com_to_deck` at the end of `vert pump` is only here (the port's value of that name in `vert reckoning` has length 1).

### Not the same: braking by himself after 10 seconds

Both games' trick graphs brake a rolling skater after 10 s without input (`NoInputBrake`: `TimeSinceLastInput` over 10). The port does (last button at tick
466, brake at 1066, stopped 10.75 s into the roll-out). Community Edition never does, **on stock Skate 3 either** (31.8 s): `graph_skater.cpp` hands
the graph a fixed 0. Since then the Skate 2 set gets the real time (S2 82394CCC, read in 82AA39C8; `time_since_input` in `graph_skater.cpp`; NOT BUILT yet).
For stock Skate 3 the user has said yes; that is on the branch `idle-brake`, not here.

### Not measured

Falls, footplants, boneless, hand plants, wall rides, reverts, slides, 5-0s and nosegrinds, grabs, body flips, fakie, stairs, feet under the board,
closed corners: rows 1, 3 to 8, 10 to 19, 21 to 28 and 31 to 46 rest on the two listings and on the unit tests, not on a run next to the port. Row 47 (order of the
riding tick) is in every run above but has no test of its own. Skate 1: not measured here, its logic is not on this branch.

A Skate 2 or Skate 1 run on the long test clip pops twice where stock pops once (4 ticks air, 1 ground, 2 pop). That is no fault: the board is 8 cm further
right there and scrapes a ledge, and stock Skate 3 started 8 cm further right does exactly the same.

## 6. Scoring (2026-12-25)

On the Skate 2 set the score is Skate 2's: its numbers at run time from the player's own copy, its rules as branches in `src/scoring.cpp` (`s2`, or `older` for both), its names in
`tools/deck_viewer/trick_display_manager.hpp`. How the score looks stays the player's own choice. The numbers of all three games stand side by side in `SKATE1_PHYSICS.md`, section 8.
Skate 2 is close to Skate 3 here: same module, nearly the same numbers. Addresses are its retail `default.xex` of 10 December 2008 (base 82000000), **not** the ones in the Rust port's comments.

### Rules that differ

| # | Skate 2 | Skate 3 | Effect on the score |
|---|---|---|---|
| P1 | No clean landings; a sketchy one is named, and its factor is 1 in the data. 82BAFCA0, 823B1B18 | Clean x1.1, sketchy x0.9 | A landing neither earns nor costs |
| P2 | **269 scorables**: `gScorableInfo` 820614C8, entry for entry the start of Skate 3's | 332. 820862A8 | No darkslides, underflips, dark catches |
| P3 | Grinds, slides and manuals are measured by the whole way, steps from 1 mm on (82108F60). 823AA390 | By the part along the board's travel | A little more length |
| P4 | The spin is measured from the deck as it lies. 82BB3620 | From a frame of the skater's up and the deck's length | Small |
| P5 | A hippy jump gives its full points at any speed. 82BB5CE8 | A fifth below 4 m/s | |
| P6 | Its half turns: how far he turned against the board since the jump, 80 degrees to the good, paid in full. 82BB5DD8 | From the landing; half the points | |
| P7 | The score is never held in the air, and no grind is shut out. 82BB34A8, 823D4090 | Held on a locked path in the air (CE never sets it); a tipslide does not score | Tipslides score |
| P8 | The spin angle comes from the game's own arccosine. 82BB67B8, 8238CE50, 82377D98 | The same code, but CE's Skate 3 path uses atan2 | 0.02 degrees in 112 |
| P9 | The factors for something jumped over are multiplied in another order. 82BB2C78 | | The last bit |

Numbers: only the two landing factors, `GrindLengthScore` (Skate 1's) and the tricks' smallest times (grinds and slides 0.1 s for 0.2, coffin 0.01 for 0.5) differ from Skate 3's.

### What the tricks are called

Feed 82348168, names 8251CB10, end of a sequence 8231C378. Read, not run. As in Skate 1 (its section 8): the trick that began or what it became; a spin behind the trick instead of an entry of its own;
FS and BS without asking for goofy; a Cab by how he rides now; no Miracle Whip. The words come from the language file, as in Skate 3, and spins stand behind the same kinds of trick as there.
The words were compared too: Skate 2's language file (in `data/big/miscboot.big`, Global) has Skate 3's key and Skate 3's words for all 230 tricks with a text. One differs: a spin
without a trick is "FS Spin 360", in Skate 3 "FS 360".

### The same (read function by function, but for the rows above)

Holder: penalty 82BB13E8, end of a trick 82BB1600, 82BB16C0, reward 82BB17D8, end of a sequence 82BB18A0, run-out 82BB1778. Module: 82BAF388, 82BAFB18, step 82348928, switching 823348E8,
sequence 82332AD0, line 82345AA8, timers 82348840, multiplier 82BB05E0, animation 823AC930. Air: enter 82BB2640, update 82BB34A8, path 82BB3A98, flip 82BB3908, gaps 82BB3368, tricks 82BB3F78,
exit 82BB2DF0. Grind 82BB49D0. Ground 823A9FE0, worthy 823327D8. Hand plant 82BB55F8. Off board 82BB5C98. Hippy flip 82BB6568. Curves 8238DA38.

### Proven

**Beside Skate 2's own machine code**, as Skate 1's (its section 8), with hand plants, hippy jumps, run-outs, gaps and things under him: **760 rides, 1.14 million ticks, 21,838,046 numbers: all the
same to the last bit.**

- One thing it found is not built: at takeoff the game also adds the movable objects of the last 8 ticks to what he was over already (82BB29E8..82BB2A74). CE gives the score no movable objects on any
  set, so jumping over a bin is worth nothing here and something in the game. The count above is without them; with them 12 of 21,664,107 numbers differed, all from this.
- Not covered: how CE fills the inputs in play (`score_feed.hpp`), and the names.
- Tests, records and online: as in Skate 1's section. Not yet seen in the running game.
