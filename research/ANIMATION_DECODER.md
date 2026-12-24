# Animation clip decoder (VBR) checked against TU3 code

2026-10-26, Claude.

**Question.** The C++ project gets its stock animation clips through the Rust
reference's VBR decoder. Is that decoder a faithful port of TU3, or an
approximation?

**Answer.** TU3's own decode routines were executed on the stock bank bytes and
compared with the Rust decoder.

- **Under the Rust host arithmetic**, TU3's code reproduces the Rust decoder
  word for word: 23,040 of 23,040 words on OLLIE_LOW_G, the riding cycle and
  RIG_TPOSE.
- **Under the project's Xenon VMX reference candidate**, the only differences
  are last-bit rounding: 388 of 64,800 words on all viewer clips, worst
  absolute error 4.8e-7.

So the decoded clips are the game's data. The Rust VBR decoder is structurally
exact. Its PC arithmetic is the only gap, and the decoder says so itself.

## Method: guest-memory listing interpreter

`tools/listing_interpreter` executes ReXGlue listings of TU3 functions over a
flat big-endian guest memory.

- **Memory:** the mapped TU3 image (`research/private/tu3/tu3-mapped.bin`), a
  heap, a stack and the bank file.
- **Arithmetic:** vector and single-precision operations use the same
  `listing::Machine` backend as the transcriber. Integer, memory and branch
  semantics are exact.
- **Refusals:** unknown mnemonics, unmapped addresses and missing code are
  refused rather than guessed.
- **Instructions:** 107 distinct ones are exercised.
- **New VMX semantics:** `lvsl`/`lvsr`, `vsl`/`vsr`, `vspltb`,
  `vsububm`/`vsubuwm`, `vrfim`/`vrfin`, `vcuxwfp`, `lvlx`, `lvewx`, plus:
  - `vlogefp`: exact log2. Its only use here is `floor(log2(2..9))` at
    `82E895A8`.
  - `vupkd3d128` (raw immediate 4): only modelled for a zero source. Lane 3 is
    1.0 and lanes 0–2 are poisoned with NaN, so any use of them would show up
    as a mismatch. None did.
- **Code run (`research/private/tu3/anim_closure.py` closure listing):**
  - CRT table initializers `82F96D58..6DF8`;
  - FetchSys setup `82D20298`, which allocates the 21,968-byte decoder and
    registers the S/Q/T channel types at +0/+16/+32 with stride 48, then runs
    the decoder constructor `82E891D8` (IDCT tables `82E88C58`);
  - per part, InitPerAnim `82E88FA8` with header unpack `82E8A780`;
  - per frame, the block-start sum of `82D1E0E4..E13C`, then frame output
    `82E89A60` with bits `82E8A928`, transform `82E89770` and writer
    `82E88BA0`.
- **Host stubs (two only):** the engine allocator, reached through the vtable
  call at `82E89300`/`82D20338` (bump allocation, zeroed), and memset
  `82EE5E80`.
- **Reference side:** `tools/compare_vbr_decode` (an unchanged Rust
  `VbrDecoder`) exports each part's bank offsets and decoded words. The two
  are compared by `skate3_vbr_differential` (`--rust-policy` selects the
  diagnostic host arithmetic).
- **Test:** ctest `vbr_decode_tu3_vs_rust` runs the viewer clips. It is
  private-input gated.

## Full-bank result

Every clip in both banks (`OnBoard.abin`, `OffBoard.abin`; 3,324 names) was
exported in 18 chunks under `private/vbr-all-banks/` and checked. That is
1,053,136 frames and 47,391,120 SQT words.

| Arithmetic policy | Exact words | Result |
| --- | --- | --- |
| Rust host | 47,391,120 / 47,391,120 | Bit-exact |
| Reference VMX candidate | 46,922,969 | 468,151 last-bit differences (about 1%), worst absolute 1.9e-6 |

## IDA cross-check

IDA Pro 9.5 ran headless:

```
idat -A -t -pppc -S ida_dump_functions.py
```

with `SKATE_IDA_TARGETS` set to the seven routines, producing database
`tu3-vbr-crosscheck.i64`. IDA decoded all 1,362 instructions. Every difference
from the ReXGlue listings falls into one of these classes:

| Class | Count | Explanation |
| --- | --- | --- |
| VMX128 extended registers | 111 | IDA's known VMX128 extended-register error, e.g. v94 where nothing writes it |
| `0` vs `r0` operand form | 39 | Display only |
| Aliases | 87 | Display only |
| `vmaddfp` printed operand order | 9 | Display only |
| `insrwi` aliases | 2 | IDA's alias does not match the raw shift; hand-decoding 5149442E and 5146402E agrees with ReXGlue's `rlwimi` |
| `vupkd3d128` type | 1 | IDA prints 1, ReXGlue prints raw immediate 4, which is type 4 >> 2 = 1 |

The aliases are `srwi`, `slwi`, `clrlslwi`, `clrrwi`, `vmr128`, `extrwi` and
`extlwi`.

The interpreter's exact match with the Rust decoder is independent behavioural
confirmation of the ReXGlue decoding.

## Consequences

- **RIG_TPOSE scale.** TU3 decodes the same scale words, so the 5.7 mm
  joint-anchor issue is **not** a decoder artefact. Its cause is how the
  initialization pose producer consumes RIG_TPOSE (still open).
- **Playback.** The remaining animation gaps are all in playback:
  - the graph and blend tree;
  - frame selection and interpolation (`82D20788`, `82D1DE08`, in Rust's
    `pose_sample.rs`; since run under the interpreter, next section);
  - SkeletonRootFrames;
  - IK.

  The same interpreter now checks the pose path (next section).

## TU3 interpreter check of the pose path

2026-10-27, Claude. The same interpreter now runs the playback side: the timed
fetch (`FetchSys::GetSQTs 82D20160` -> `BatchFetch 82D20788` ->
`Vector_ExtractPackedNVBR 82D1DE08` -> `DecompressTwoConsecFrames 82E89B80` /
`DecompressFrame 82E89A60`, `TrajectoryCalculation 82D178D8`), a real
`AnimCommandSystemImpl` (ctor `828CF6D8`) running every pose op, the hierarchy,
the scalar weight paths, all recorded pose command lists, and the ACS in the
game's deferred (command + job) mode. Harness, stubs and full results:
ANIMATION_GRAPH.md, "TU3 interpreter check of the pose path".

Summary (Rust host arithmetic): every compared word is exact except SQT scale
lane 3, which TU3 fills with scale.x (two-frame extraction) or 1.0 (one-frame)
where the C++ / reference pose has 1.0; that lane is never consumed. The game's
skater ACS is deferred (ACSParams word 13 = 1) and quantises clip times
(1/1456.35 s previous, 1/1023.5 s steps) and blend weights (1/8191) before the
same arithmetic runs; the C++ evaluator equals that path only when fed the
quantised values.

**Interpreter changes.** `tools/listing_interpreter/interpreter.cpp` now decodes
each listing line once (mnemonic -> enum, operands -> integers); unknown
mnemonics still load and are refused only when executed. The VBR differential
is unchanged (64,800 / 64,800 words host, 388 VMX-candidate differences).
Faults now name the guest instruction (`--debug` adds the registers); `watch`
observers (no replacement) and `unstub` were added. Semantics added, each from
the PowerPC / VMX128 definition and commented in the source:

- executed by the pose path: `and`, `bdnzf`, `dcbzl`, `divw.`, `extsw`, `fadd`,
  `fcmpu`, `fctidz`, `fctiwz`, `fdivs`, `fmsubs`, `fneg`, `fnmsubs`, `fsel`,
  `lfsu`, `lhzu`, `mfocrf`, `mr.`, `sradi`, `srawi.`, `stwx`, `subfc.`,
  `subfe`, `vand`, `vcmpgtfp[.]` (policy compare, CR6), `vmrglw`,
  `vmsum3fp` (policy Dot3), `vrsqrtefp` (policy estimate), `vxor`, `xori`;
- added from the same listings, not executed by these runs: `add.`, `and.`,
  `andc`, `andi.`, `bdnzlr`, `bdzf`, `bdzlr`, `clrlwi.`, `cmpd[i]`,
  `cmpld[i]`, `dcbf`, `divw`, `divwu`, `extsb`, `extsh`, `fabs`, `fnmadds`,
  `fsub`, `ldu`, `lwarx`, `mulld`, `nop`, `nor`, `not`, `or.`, `oris`,
  `rldicl`, `rldicr`, `rldimi`, `sraw`, `srw`, `stdu`, `stfiwx`, `stfsx`,
  `sthu`, `stvlx`, `stvrx`, `stwcx.`, `subf.`, `subfc`, `twllei`, `vminfp`,
  `vnor`, `vrefp`, `xor`.

Undefined cases stay refusals: `divw` by zero or INT_MIN/-1, `divwu` by zero,
`mfocrf` with other than one field, a taken `twllei` trap, `vupkd3d128`
outside its modelled case. Documented choices for bits the ISA leaves
undefined: `fctiwz` high word 0 (only the low word is stored/read), `mfocrf`
unselected fields 0 (the listings extract the selected bit), `divw` high word
sign-extended; `lwarx`/`stwcx.` model one guest thread (the store succeeds
while the reservation from `lwarx` is held); `dcbzl` zeroes the whole 128-byte
line, so host-made buffers are sized like the game's SQT lists (+256 bytes).

# Skate 1's clips (codec 3): the root

2026-12-24, Claude. Skate 1's code was read in its own listing. Built in: `skate1_root_keys` and `load_set_roots`
(`tools/deck_viewer/set_graphs.hpp`), `ClipRoots::sampling` (`pose_evaluator.hpp`).

**Question.** The foot's push takes its speed from how far a clip's root moves in a tick (Skate 1: 82673780). Skate 1 packs its clips another way
than Skate 2 and 3. What does its root do, and what does that change?

**Answer.** Skate 1 does not pack the root at all. It stores the animation the two later games packed, so its push speeds up by the same amount every
frame. In Skate 3 the packing bent that line. The end speed is nearly the same, the way there is not.

## Format (RECOVERED)

The bank is one file for everything, `data/anim/animationDB.abin` in `data/big/anim.big`: 2,197 records, 1,430 of them clips, all with codec word 3.
The record and clip headers are Skate 3's. A part of a clip:

| Bytes from the start of the part | What |
| --- | --- |
| 0, 8, 16 | One bit per bone: has it keys for its scale, its rotation, its translation |
| 24 | Bits 1 to 6: bones less one. Bits 7 to 24: bytes per frame. Bit 30: translations in 16 bits, except the first bone's. Bit 31: rotations as four floats, else in 32 bits |
| 28 | Where the first frame starts, from the start of the part |

Frames follow each other, no blocks, no transform. The unpacking is 82260218 (the one the game runs) and 822621D8 (the same without vector instructions).

- The root's translation is three plain floats. No clip has a key for the root's rotation or scale, so the reader refuses one instead of guessing.
- Between two frames Skate 1 always blends. Skate 3 (82D1E0B0 to 82D1E0E0) and Skate 2 (82B53EBC to 82B53EE8) take the later key at the edge of a block of
  eight. That the player's skater blends is set where it is made (827CA130: mode 1; the hands have 0).
- Times are stored with the same steps as in Skate 3.
- Not read here: the other bones. The poses stay Skate 3's.

## Checks

| Check | Result |
| --- | --- |
| Clips both games have at equal length | 865, all decode. 340 clips of single channels are left out, as for Skate 2; 186 have another length; 39 are only in Skate 1 |
| CE's step of the root against Skate 1's own code, run instruction by instruction: 12 random times in each of the 865 clips | 82260218: 103,800 values, 2,352 differ in the last bits, at most 0.000003. 822621D8: 25,950 values, all equal to the bit |
| Way of the root over a whole clip against Skate 3's | Half within 0.8 mm, 90 % within 1 cm, the largest 4.8 cm of 3.27 m |
| Skate 1's root, transformed and rounded the way Skate 3 packs | 42,256 of 42,312 terms are Skate 3's. The rest is in 13 clips whose animation was changed between the games; none is a push |
| Clips with a push contact of strength 1 | 80, all of equal length in both games, so no push is left on Skate 3's root |

## What it changes

All 80 push clips of Skate 1 speed up evenly: from standing 0 to about 5 m/s (hard) or 0 to 1.1 (soft), when rolling 8.5 to 12.1 or 12.5
(hard) or to about 9.2 (soft). Against Skate 3's packing of the same clip the speed of a frame differs by at most 0.28 m/s in half of them. The largest:

| Clip | Largest difference in one frame |
| --- | --- |
| Slow hard push, mongo (`R_PUSHLSP_HSTR_MONGO_0_CYC1`, `_LEFT_CYC1`) | 2.11 m/s |
| The same, turning right | 1.57 m/s |
| Hsu's slow hard and fast soft push | 1.71, 1.70 m/s |
| Dill's slow hard push | 1.23 m/s |
| Every other one | at most 0.82 m/s |

First push from standing, speed after each tick. **Worked out, not measured**: the model of SKATE2_PHYSICS.md section 5, with its two numbers fitted on Community
Edition's own run on Skate 3's clip, and one push adding at most 1.5 m/s per tick, as in all three games on Easy. It only shows what the clip changes:
Skate 1's own rules for when a press counts are not in it.

| | Skate 3's clip | Skate 1's clip | Skate 2's clip |
| --- | --- | --- | --- |
| Mongo, button held | 0.06 0.44 1.28 2.36 3.20 3.27 3.27 4.56 | 0.23 0.76 1.36 1.97 2.57 3.17 3.78 4.38 | 0.63 1.37 1.91 2.16 2.16 2.16 2.16 3.61 |
| Mongo, one press: after the last tick | 2.43 | 2.25 | 2.57 |
| Normal foot, held | 0.33 0.53 0.60 0.97 1.79 2.46 2.46 2.56 3.55 3.71 3.79 4.41 | 0.15 0.48 0.87 1.26 1.65 2.03 2.42 2.81 3.20 3.58 3.97 4.36 | 0.00 0.00 0.35 1.30 2.14 2.39 2.39 3.42 3.42 3.65 4.17 4.17 |
| Normal foot, one press: after the last tick | 2.31 | 2.28 | 2.11 |

Over all six directions the first push ends between 0.29 m/s slower and 0.06 faster than on Skate 3's clips (held), and between 0.42 slower and 0.11 faster (one press).

NOT BUILT into the game yet: the changed files compile with the project's flags, and `set_graphs_tests.cpp` was compiled alone and passes with all three games.
