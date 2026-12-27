# HDR output, and NVIDIA clips that look right (2026-12-23)

User: "i want you to work on full hdr support because when playing on rpcs3 all my clips would look terrible and overexposed when clipping
with nvidia". Settings: Game Settings > Video Settings > HDR, the launcher's Settings > Game, config.ini `hdr`, `hdr_white`, `hdr_peak`, `hdr_hud`. Auto by default (user, 2026-12-23: "make sure
it auto toggles on or off if user has hdr on and also calibrates itself to the users calibration already").

## 1. The colour chain, and where HDR joins it

| Step | Where | Range |
|---|---|---|
| World, sky, characters: light x exposure through Skate 3's tone curve `1.41 sqrt(0.5 (1 - (1 - x)^2))` | map.frag `tone_out`, the translated programs' own copy | 0 .. 0.997 in an 8-bit image |
| Ambient occlusion, God Rays, Sun Rays, Depth of Field | on that image | the same |
| The last colour step: x 1.41 (RECOVERED, c254.x), + bloom, Killed It matrix, colour cube | bloom.frag stage 5; parks and the Replay Editor: park_postfx.frag stages 0 and 4 | 0 .. 1.406, **cut off at 1** |
| Painted glow, fisheye, Replay FX, bones, menu blur, HUD | the passes after it | 0 .. 1 |
| Window: copy or bicubic, the HUD at the window's size | present.frag | 0 .. 1 |

So the tone curve already holds everything up to its own end; the output threw away what lay between 1 and 1.406 (the University's plaza at
noon, clouds, the sun's side of white walls). With HDR on:

- The scene and all its pipelines are exactly those of SDR: **no new variant of the world's shaders**, nothing for AMD / Intel to compile
  again, and nothing new at the shader switch the RTX 50 crash is at. The only change in map.frag is one line: half an 8-bit step of noise
  either way while HDR is on (`host_exposure.z`), because 181 steps from black to white would show as bands on an HDR screen.
  Checked again with the slim shaders (main b64334c6, 2026-12-23): HDR on and off ask for the same sets, mask for mask (University Golden Hour
  `0xb6380021`, StartPark `0x763807fd`). map.frag is main's file and those two lines, which read no texture and take no gradient, so the RTX 50 fix
  (65c6224c, the character programs' reads) is as S4M wrote it.
- The last colour step writes to a 16-bit float image without the cut. Every pass after it runs on a second set of images, small pipelines
  and descriptor sets (`HdrPost`, `swap_hdr` in vk_renderer.cpp), made the first time HDR comes on.
- hdr_output.frag turns the window's picture into HDR10 (BT.2020, ST 2084, 10 bits).

## 2. The numbers (renderer/shaders/hdr_math.glsl; ctest `hdr_output` compiles the same file)

- Up to white: `light = value^2.2 x white`. 2.2 is what an SDR screen does. (Windows shows SDR windows on an HDR desktop with the sRGB curve,
  which lifts the darkest shades a little: HDR blacks look slightly deeper than the same game in SDR on that desktop.)
- Above white: the tone curve squeezed the light there. Undone from white on, along the curve's own slope at white (3.056), its end is
  3.148 x white (plain 2.2 gives 2.116). Used: `x (1 + 0.488 t^4)`, t from white to the end; within 13 % of the exact inverse, whose slope
  has no end at the top (it would turn the 8-bit steps into spots). One factor for all three channels, from the brightest: no colour shift.
- Classic Look: after the older games' colour cubes and tinted bloom each channel's own part over white drew coloured bands and a ring round the sun, so the graded
  colour takes one gain, `hdr_gain`: from the brightest channel before the cube, times the least one after it (skate1_post.frag, bloom.frag flag 16).
- The screen: a peak under 3.148 x white eases the highlights in so the brightest meets it; a higher one changes nothing. No stretch.
- White: Windows' own SDR brightness (`SDRWhiteLevel` / 1000 x 80), at most half the peak. Peak: what Windows reports (DXGI
  `MaxLuminance`): the player's own Windows HDR Calibration when there is one, else the screen's EDID; 1000 without a usable number. On the user's PC the
  EDID says 400, the calibration made that morning ("HDR Calibrated Profile 23-12-2026", its MHC2 tag) 5300, and DXGI gives 5300. A
  number that high means the screen eases highlights in by itself; the picture goes to 3.148 x white (1259 nits at 400), the bloom on top of a low sun to about 5 x.
- HUD: a percent of the picture's white, multiplied in before it is blended, so its see-through parts look as before.
- HDR10 metadata carries the brightest the picture gets (the peak or 5 x white, the lower) and its white, so a screen that adapts to it does not dim the picture for light that never comes.

## 3. When it is on

- `hdr = auto`: the window's screen has Windows' HDR on (DXGI `GetDesc1`, ST 2084) and the driver lists HDR10 for it. `on`: the driver lists it.
  NVIDIA lists it only while Windows' HDR is on (RTX 3070, 621.40). Nothing in Windows or the driver is ever switched.
- Looked at four times a second: another screen, HDR switched, the screens changed (`IDXGIFactory1::IsCurrent`), and on coming back to the
  window (the SDR brightness slider sends nothing). A change makes the swapchain again, as a resize does.
- A new calibration is read when the player comes back to the game.
- Off, or no HDR screen: the swapchain, formats, passes and pictures of before.

## 4. Pictures and videos are always SDR

- Render Video and every `--render` run are SDR whatever the settings say.
- A screenshot, a clip's thumbnail or a skater photo draws that one frame through the SDR passes: the same picture as with HDR off (University without the overhaul: the same
  file; with Live Reflections 1 to 2 of 255 in the glass, whose mirror picture keeps the noise of the frames before). The screen
  shows that frame without its highlights (one frame).
- The exposure meter reads a frame every 15: those stay HDR and it gets the picture cut off at white.
- `SKATE3_HDR_DUMP=<file>` writes the 10-bit image the screen got in a screenshot's frame (that frame stays HDR). HOST diagnostic.

## 5. NVIDIA clips

Measured on the user's PC (NVIDIA App 11.0.9.603, driver 621.40):

- Older clips of games played without HDR are H.264, 8 bits, BT.709: SDR, and in the RPCS3 ones checked (one frame each) under 1 % of the picture is at white,
  so not overexposed. The clips made while the picture was HDR are HEVC Main 10, BT.2020 with ST 2084.
- The overlay's own texts (osc/assets/i18n/en_US.json, 1207 of them) have no choice between SDR and HDR recording: only "HEVC is used for HDR"
  and the codec pairs H.264/HEVC and H.264/AV1. So **the file follows the game's picture**. A blog that names such a switch gives no version or source.
- Windows' Auto HDR is on for both `rpcs3.exe` entries (`AutoHDREnable=2097`) and off for everything else
  (HKCU\Software\Microsoft\DirectX\UserGpuPreferences). Auto HDR makes an HDR picture of an SDR game.

From others: NVIDIA forum 556073 (a user, 2024): with Windows HDR on, a game without HDR, "the in-game visuals remain unchanged, but any recordings
... are horribly overexposed"; another there: turning Desktop Capture on fixed his. Forum 588105 (July 2026, App 11.0.8.299): SDR games on an HDR desktop no
longer recorded as SDR for one user. Forum 566306: HDR clips tagged BT.601. The release notes say 11.0.4 fixed "HDR video colors ... for HEVC and AV1".
YouTube takes PQ HDR and makes its own SDR version (support.google.com/youtube/answer/7126552). For Discord no statement about uploaded HDR files was found.

### What makes them overexposed: measured on the user's own clip (2026-12-23, 08:56)

A desktop recording with two game windows side by side, HDR off (left) and on (right), Windows' HDR on, SDR brightness 400 nits. Beside it the live desktop, read with DXGI
Desktop Duplication in 16-bit float (the light the screen is really sent):

| | Live desktop | In the clip, as tagged | In the clip, luma taken as video range |
|---|---|---|---|
| Window title bar (243 of 255) | 358 nits | 278 | 369 |
| The SDR game's white | 400 | 305 | 410 |

- The live desktop is as designed: the two windows agree at every level up to white (101 / 100, 272 / 269, 369 / 365 nits), the SDR one ends at 400, the HDR one goes on past 1100.
- The clip is HEVC Main 10, BT.2020, ST 2084: **an HDR file, the SDR game in it included.**
- Mistake 1: its luma is video range (no code under 64), its tag says full range (`pc`). A player that believes the tag shows it flat. (NVIDIA App 11.0.9.603.)
- Mistake 2: Windows puts an SDR game at the brightness of its slider, here 400 nits. Players that show HDR on a normal screen take about 203 nits as white (BT.2408; the picture was worked out here, not filmed from a player), so everything over half of
  the picture's light is cut off: "terrible and overexposed", **HDR in the game on or off**.
- So HDR Off in the game does not help a desktop recording. Windows' HDR off should: the older clips are tagged SDR, the desktop ones too, so Windows' HDR
  was most likely off then, and the RPCS3 ones measured are not overexposed (INFERRED: no clip was made with it switched off on purpose). NOT tested: NVIDIA's recording of the game itself (full screen, HDR off in the game) with Windows' HDR on.
- The remedy: Windows' HDR off before recording (Win+Alt+B). With `hdr = auto` the game follows by itself. Or Render Video, always SDR.
- An HDR clip can be put right afterwards: luma as video range, PQ to light, white at the slider's nits, BT.709. ffmpeg:
  `setparams=range=limited,zscale=tin=smpte2084:pin=2020:min=2020_ncl:rin=limited:t=linear:npl=400,format=gbrpf32le,zscale=p=709,tonemap=mobius:param=0.95:desat=0:peak=5,zscale=t=709:m=709:r=limited,format=yuv420p`

Auto HDR on rpcs3.exe adds a second cause there: an SDR game made brighter still. Not tested.

## 6. Cost

University spawn, 2560x1440, 4x MSAA, `SKATE3_HIDDEN_UNCAPPED=1 SKATE3_GPU_TIMING=1`, medians of about 30 windows of 120 frames, in turn, other chats' games
on the same card in most runs: the exe before 3.03 / 2.94 ms, HDR off 2.76 / 3.02, HDR on 3.12 / 3.15. Memory with HDR on: about 160 MB at 1440p (three
picture-sized 16-bit images, the parks' three, the window's), nothing with it off.

On main b64334c6 (the slim shaders), three rounds in turn: main 1.71 / 0.99 / 1.09 ms, merged with HDR off 1.11 / 0.98 / 1.43, HDR on 1.64 / 1.18 / 1.59 (the card changes its
clock at this load: no difference beyond that between main and HDR off).
