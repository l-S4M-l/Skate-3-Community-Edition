# Graphics card compatibility (2026-12-23)

User: "swarm the game for compatibility issues for amd cards intel cards anything to avoid this type of this", after a friend's game lost
his graphics card (`VkResult -4`). The PCs the game is made on have NVIDIA cards only (RTX 4070 Ti SUPER, RTX 3070): **nothing below has run
on a real AMD or Intel card**. It was found by reading the renderer against the Vulkan specification and the limits of 28 real cards
(vulkan.gpuinfo.org, `tests/rendering/gpu_cards.tsv`), and tested on the RTX 3070 with Vulkan validation and with the Khronos profiles
layer pretending to be those cards.

## 1. What the game needs

| | Needed | Without it |
|---|---|---|
| Vulkan | 1.2 (1.3 where the card has it: `render/vulkan_mode.hpp`, `src/vulkan_compat.hpp`) | the card is passed over; none left: a message that names each card and why |
| Features | descriptor indexing (runtime arrays, non-uniform sampled images), sampler anisotropy | passed over, as above |
| Uniform buffer | 36,400 bytes (the frame block) | passed over |
| Texture descriptors | 16,465 a stage: plain sets, else update-after-bind ones | smaller per-map layouts; a map that needs more says so |
| BC textures, multi-draw indirect, subgroup vote, layered output, statistics queries | used where they are | decoded on the CPU / one draw each / plain shaders / the lamp loop / no statistics |
| 24-bit depth (shadow maps) | D24S8 where it is | D32S8 (every AMD card) |
| Shader libraries | NVIDIA only (an AMD driver crashed, 2026-12-10) | a dozen whole compiles a set: minutes |
| VK_EXT_device_fault, buffer markers | crash reports only | the pass times |

The numbers the renderer uses are in `renderer/include/skate3/render/card_limits.hpp`; ctest `gpu_card_limits` holds them against the 28 cards
and two of the old ones that have Vulkan 1.2 only (GT 730, R9 390).
A new size that depends on a map or a setting belongs there.

## 2. By brand (what differs from the PCs the game is made on)

- **AMD** (RX 5000 to 9000, integrated, Steam Deck):
  - No 24-bit depth format at all: the shadow maps run the 32-bit path, which no NVIDIA card takes.
  - `maxImageDimension2D` 16,384 (RX 9000: 32,768). NVIDIA: 32,768.
  - The driver returns "out of memory" when the card is full where NVIDIA's pages: section 3, M1.
  - 128 bytes of push constants on the oldest drivers and the Steam Deck's Windows driver: the game uses all 128, none to spare.
  - 4,096 memory allocations on RX 500 / Vega (their 2023-25 drivers); later ones have no limit.
  - Mapped card memory without Resizable BAR is 256 MB: only the moving vertices go there, with a way back to the PC's memory.
  - Subgroups of 64 or 32, and a texture number that differs between pixels must be marked: every one is (H2 below).
- **Intel** (Arc A / B, Iris Xe, UHD):
  - `maxImageDimension2D` 16,384. This is what stopped San Vanelona (bee1e5d1).
  - UHD and Iris Xe: 200 textures and 200 resources a stage in plain sets, 64 samplers, a million textures with update-after-bind: always that path.
  - Integrated (Arc 140V too): one memory heap, half of the PC's, counted as the card's own: what the game keeps for later is the PC's memory (M4).
  - The Windows driver has neither device fault reports nor markers: a lost card is placed by the last pass whose time came back.
  - UHD 630 (8th to 10th generation) has Vulkan 1.3 with driver 101.3111 (its report) or later.
  - 6th to 10th generation, driver 101.2115 (their last): a crash inside `vkCmdBeginRendering` at every start (GitHub issues 30 and 41, HD 530). Every
    Intel Windows driver before 101.3000 gets render passes (`dynamic_rendering_crashes`). No owner has confirmed it yet; whether 101.3xxx on those
    chips crashes too is not known.
- **NVIDIA**: 65,536 bytes a uniform buffer is the smallest of all three (the frame block is 36,400). GTX 10 to RTX 30 without Resizable
  BAR: a 214 MB window. GTX 600 and most GTX 700 cards have no Vulkan 1.3: they are drawn with 1.2.

## 3. Findings

Sure = the code or the driver's source shows it; likely = one link is inferred; unproven = no way to it was found. "Seen" is what a player sees.

| | Cards | Seen | How sure | State |
|---|---|---|---|---|
| M1 the card's memory full | AMD (its driver refuses; NVIDIA's pages), 4 to 8 GB | the game closes: `vkAllocateMemory ... VkResult -2` | sure (AMD's open driver, xgl) | fixed: what does not fit goes to the PC's memory, `GPU_MEMORY the card is full` in the log |
| C1 the "Compiling shaders" bar stands at 95 % for minutes | AMD, Intel, NVIDIA in safe mode | "it got stuck" | likely the testers' stuck compiles | the bar counts what is done, and a loading screen that waits for shaders says so (it said nothing: 90 s here, minutes elsewhere); the compiles are still a dozen a set: open |
| C3 one failed shader set ended every later compile of the run | all; most on 8 GB PCs | plain hair and world until a restart | sure | fixed: once more, then only that set |
| C6 an error from the start-up compile | AMD, Intel, PCs short of memory | no start, every time | sure of the code | fixed: once more on one thread |
| M3 up to 24 shader compiles at once without libraries (~1 GB each) | AMD, Intel with 16 threads or more | the PC runs out of memory, freezes | sure of the code | fixed: the sets that run at once share the threads and memory |
| C2a a game closed while a set compiles starts it over | AMD, Intel | the same compile at every start | sure of the code | fixed: the cache is saved after each long compile |
| C2b ending a "stuck" game in Task Manager puts it in Shader Safe Mode until the driver changes | all | even slower compiles | sure (it happened to test runs stopped in a compile) | fixed: a crash the game sees turns it on at once, an ending with no trace only twice in a row (`shader_safe_mode.hpp`); old marks are dropped once |
| C4 no picture while a Skate 1 / 2 map's first set compiles | AMD, Intel (long) | "not responding" | sure | fixed: the loading screen is drawn |
| C5 pipelines kept for another texture layout were destroyed while kept | all; a map over 16,383 textures or 63 cube maps, or a card without the fixed layout | crash or lost card at the second map after it | sure of the code; no shipped map reaches it | fixed |
| C9 an exported video's process waited for the shader sets still compiling | all, minutes on AMD and Intel | the Replay Editor stays at "rendering" though the video is written | sure (3.5 minutes after the video was done, on this PC) | fixed: it ends as a closing game does |
| C7 a shader cache that cannot be written | all | "compiling shaders" at every start | sure | the log says why now |
| S1 the replay look's pictures were uploaded beside a frame being drawn | all | crash or lost card opening the Advanced Editor | sure of the code; hidden in a normal install | fixed |
| S2 / S5 no order between prop updates; uploads not made visible | AMD, Intel most | a prop one step behind | sure by the specification | fixed |
| S4 texture numbers of the world bank never checked | all | a bad number reads memory that is not there | unproven (every writer is right) | fixed: checked and logged at upload |
| D5 the window's surface lost (screens change, driver restart) | all | the game closes: `VkResult -1000000000` | sure of the code | fixed: made again |
| D1 a card was picked before it was checked | PCs with two cards | no start although the other card could | unproven (no real pair found) | fixed; `SKATE3_GPU=N` picks one |
| D7 an old `vulkan-1.dll` without Vulkan 1.3 | old drivers | closes with no message | sure of the code | fixed: the message (now for one without 1.2) |
| O1 no Media Foundation | Windows N, any card | "MFPlat.DLL was not found", no start | sure (the exe's import table) | fixed: only Render Video and video pictures need it |
| M4 textures kept between maps | integrated graphics | up to 1 GB of an 8 GB PC | sure of the code | fixed: a sixteenth of the heap there, 256 MB at least |
| M5 uploads while minimised | all | memory grows | likely | fixed |
| L1 a damaged map pack with too many mip levels | all, AMD and Intel first | crash on that map | sure of the code | fixed: refused with a message |
| H3 / H5 / H6 a mip level read inside a branch, `pow` of a rounded negative, one reversed `smoothstep` | AMD, Intel | specks at a picture's or snow's edge | likely, small | fixed, same picture on NVIDIA |
| H2 the mark for a texture number that differs between pixels was missing from the last operand of every read | AMD, Intel | blocks of wrong textures along material edges | sure by the specification; no report | fixed by the crash chat (9335c0ad, `spirv_nonuniform.hpp`) |
| D2 / D3 / D4 / O2 / O3 a crash or a lost card left no trace | all, only AMD and Intel owners can reproduce theirs | "it just closed" | sure | fixed: section 4 |

Already handled before this sweep (checked again): D24S8 to D32S8, BC and E5B9G9R9 support, subgroup operations, update-after-bind arrays,
push constants, push / uniform limits, descriptor pool sizes, varyings, present modes, HDR and 10-bit screens, minimised windows, exclusive
fullscreen, mapped memory, loops and array bounds in the shaders, derivatives after a discard, equal-depth passes, frames in flight, barriers.

## 4. What a crash leaves in last_run.log now

- `GPU 0 "name" discrete vendor= device= driver="..." vulkan= memory_mb= max_2d= ... passed over: why`: every card in the PC, at every start.
- `GPU_LOST at <call> frame= compiling_sets= shader_set=`: every lost card, whatever noticed it.
- `GPU_FAULT ...`: what the driver says (VK_EXT_device_fault, AMD and NVIDIA): a read or write of a bad address and which, or nothing for a hang.
  `SKATE3_DEVICE_FAULT=0` does not ask the driver for it.
- `GPU_CHECKPOINT ...` with Verbose Logging: how far the card got. NVIDIA's markers; else VK_AMD_buffer_marker; else (Intel) the pass times that came back.
- `CRASH code=0x... in <file>+0x...`: a crash in any DLL, an AMD or Intel driver's too. The log is on disk every second.
- `GPU_MEMORY allocations=N of M`, `GPU_MEMORY the card is full: ...`.
- `SKATE3_ROBUST_BUFFERS=1`: a read past a buffer's end gives 0. A lost card that stops with it on was such a read.

## 5. Open, and known risks

- **C1, the compile itself on AMD and Intel.** Without shader libraries a set is about a dozen compiles of a million-word shader, where NVIDIA
  needs 25 to 60 s for one. How long AMD's and Intel's compilers take has never been measured: the first thing to ask a tester. Ways
  down: libraries on for a card a tester has tried them on (`SKATE3_PIPELINE_LIBRARIES=1`), or one pipeline a shader with its blend, cull and
  depth states set while drawing.
- **C8.** With one compile at a time (4 threads or 8 GB) the quick set comes after the whole one, so it never helps.
- **H7.** A skater's pixel reads about 100 texels for its constants. AMD and Intel loop over the different values where NVIDIA does not:
  probably slow on the Steam Deck and integrated graphics. The world had the same and was moved to a buffer.
- **L2.** Menu pictures, cube maps and swapped skater textures are still one allocation each. `GPU_MEMORY allocations=` says how many; RX 500 and Vega allow 4,096.
- **O4 / O5.** Render Video uses the card's own video encoder beside the running game (a note in the code says that once lost the card), and one that
  fails after it started has no second try with the software encoder. `--encoder software` is the way round.
- **S6.** Skate 1's colour change between areas waits for the card up to 20 times a second. Skate 2's way does not.
- **D6.** A driver that never returns from a wait freezes the window for good; Windows' own 2-second limit normally ends it.
- **Rare losses in the first frames after a load** are in older notes, all on the makers' NVIDIA PCs: SKATERXL_MAPS.md (BigCity, 1 of 9, and
  Applewood), WORLD_STREAMING_TEXTURES.md (Zen, first submit), modding/SUBSURFACE_SKIN.md (frame 2, 1 of 20). Other GPU programs ran beside them each time,
  and one program's lost card can take the others with it. Never explained.
- The Steam Deck runs the Windows game through Proton (RADV): nothing here was tried on it. RADV has no `VK_EXT_full_screen_exclusive`, which the game checks.

## 6. Testers wanted

By what each would tell us, first one first:

1. **AMD RX 6600 / 6700 / 7600 / 7800 (any RX 6000 or 7000).** The largest untested group: AMD's compiler, the 32-bit shadow maps, a full card.
2. **Intel Arc (B580, A770, A750).** Two Arc bugs are fixed and neither fix is confirmed. Skate 2's San Vanelona is the test.
3. **Integrated graphics: Intel UHD / Iris Xe, AMD Radeon 680M / 780M.** Shared memory, slow compiles, the update-after-bind path.
4. **A 4 GB card: GTX 1650, RX 6500 XT, RX 5500 XT.** A full card.
5. **RX 9070, RX 5700; the Steam Deck.**

To paste:

> Looking for people with an AMD or Intel graphics card to try Skate 3 Community Edition for 15 minutes. Turn on Verbose logging first (launcher,
> Settings, Game).
> 1. Start the game, go to University and wait for "Compiling shaders" to finish. Time it, and tell me if the bar ever stops for more than 5 minutes. Don't close the game while it compiles.
> 2. Skate for 5 minutes. Look for flickering shadows, wrong or blocky textures, black spots or missing hair.
> 3. If you have Skate 2 set up, go to New San Van and skate for a bit.
> 4. Turn the Graphics Overhaul on and load the Golden Hour preset.
> 5. Open the Replay Editor and render a 10 second video.
> 6. Close the game normally and start it again: it should not compile the same shaders twice.
> Send me: your graphics card, how long the compile took, anything that looked wrong (with a screenshot), and gamedata\last_run.log, even if everything worked.
> If it crashes, send last_run.log BEFORE you start the game again: a new start overwrites it.

For one AMD and one Arc tester who are happy to try more: the fast compile, which is off for their cards since a driver crash. Windows, "Edit
environment variables for your account": add `SKATE3_PIPELINE_LIBRARIES` with the value 1, close the launcher (the icon by the clock too) and
open it again. How long does the compile take now? If the game crashes, send the log and delete that variable: asked for by hand, it stays on whatever
Shader Safe Mode says.
