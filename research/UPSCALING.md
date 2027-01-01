# Upscalers and Ray Reconstruction: what there is, what it asks for (2026-12-29)

User, 2026-12-29: "ray reconstruction would be cool also anything to improve prof would be good". Read at the sources on 2026-12-29 (links below); nothing of it was
downloaded, built or measured here yet. HOST throughout: off by default, off = the game as it was.

**Decided (user, 2026-12-29): none of it.** "i dont rlly want dlss", "i dont want frame gen or upscale", then on Ray Reconstruction "okay scrap ray recon just optimise the rtx". Nothing of
NVIDIA's, AMD's or Intel's is in the build or on this PC (Ray Reconstruction's files were fetched for an hour and deleted). Do not offer it again; the facts below are kept so that nobody looks them up twice.

## Not wanted: an upscaler for every card

| | Vulkan | What comes with it | Licence | Cards |
|---|---|---|---|---|
| **FSR 3.1.4** (AMD, SDK tag v1.1.4, commit c6efa6bf) | GLSL source | 30 text files, 562,533 bytes; no DLL | MIT (GPL-compatible, the notice stays) | all |
| FSR 4.1.2 / 3.1.6 (SDK 2.4.0) | closed DLL (36 MB) | FSR 4 on RX 6000 on; other cards get 3.1.6 from it | the DLLs: binary only | all |
| XeSS 3.0.2 (Intel) | closed DLL (78 MB) | needs VK_EXT_mutable_descriptor_type off Intel | binary only | most |
| FSR 2.2.1 | GLSL source | 27 files, 517 KB; more ghosting than 3.1 | MIT | all |

**The one to take, if any: the GLSL of FSR 3.1.4 with a Vulkan host of our own** (an estimate of 500 to 800 lines; AMD's own host is 72 more files and a shader tool).
Known faults to patch: `rw_luma_history` is declared rgba8 for an RGBA16F image (SDK issue 161), SPD lacks a barrier round its counter (black frames on Intel, issue 216),
`PreviousFrameUpscaleSize()` for `UpscaleSize()` in reproject.h (3.1.6's one change).
Cost by AMD's table: 0.9 ms (RX 6800 XT) to 2.0 ms (RX 5700 XT) for 1440p Quality; 106 MB. No figure for an RTX 3070: to be measured.

Passes: prepare inputs, luma pyramid, shading change pyramid, shading change, prepare reactivity, luma instability, accumulate, RCAS.
Inputs: colour before the tone curve and before bloom / depth of field, linear (or an LDR picture without the HDR flag), depth (reversed, infinite), motion vectors (now -> before, without
the jitter), jitter Halton(2, 3) - 0.5 with 8 x (output / render)^2 steps, a reactive mask for what blends, exposure or its own, mip bias log2(render / output) - 1.
Steps: 1.0 (native), 1.5 Quality, 1.7 Balanced, 2.0 Performance, 3.0.

## Not wanted: Ray Reconstruction and DLSS (SDK 310.9.16, 2026-10-16)

- **Cards**: any RTX card, 20 and 30 series included. DLSS from driver 512.15, Ray Reconstruction from 580; the user's 621.40 does both.
- **Cost on an RTX 3070** (NVIDIA's tables, Performance mode = half the width and height):

  | | 1440p | 4K | memory at 1440p |
  |---|---|---|---|
  | DLSS, model K | 1.5 ms | 3.2 ms | 144 MB |
  | DLSS, model M (its default there) | 3.0 ms | 6.6 ms | 207 MB |
  | Ray Reconstruction, model F (default) | 6.2 ms | 13.6 ms | 274 MB |

  Ray Reconstruction takes the place of DLSS and of our own smoothing, so what counts is 6.2 ms against (upscaler + our smoothing).
- **Ray Reconstruction wants**: the noisy picture in linear HDR, diffuse and specular colour, normals, roughness, depth, motion vectors, and the reflections' ray length; noise without a fixed
  pattern (the sun's, lamps' and occlusion's 4 x 4 blocks are one). No dynamic resolution, no sharpening.
- **Vulkan**: VK_NVX_binary_import, VK_NVX_image_view_handle, VK_KHR_push_descriptor, buffer device address, timeline semaphores (asked for at run time). It changes the command
  buffer's state: everything is bound again after it.
- **Files**: headers 0.3 MB, nvsdk_ngx_d.lib 4.1 MB, nvngx_dlss.dll 59.0 MB, nvngx_dlssd.dll 48.3 MB (github.com/NVIDIA/DLSS, `lib/Windows_x86_64`).
- **Licence** (a reading, not legal advice): the two DLLs may go out inside a program, also a free one. Nothing found lets them, the .lib or the headers stand in a public repository. Whoever ships
  them credits NVIDIA with its marks (splash, about box, credits) and shows it to them two weeks before. And 4e: the SDK may not be used so that it comes under an open source licence; our shader
  files say GPL-3.0-only. Other free programs (Blender, Radiance, OptiScaler) therefore ship no DLL: the player puts it in a folder, and the driver's own `_nvngx.dll` loads it.

## Sources

github.com/NVIDIA/DLSS (LICENSE.txt, doc/DLSS_Programming_Guide_Release.pdf, doc/DLSS-RR Integration Guide.pdf), github.com/NVIDIA-RTX/Streamline (docs/ProgrammingGuideDLSS_RR.md),
github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK (v1.1.4, v2.4.0, issues 161, 216, 222), github.com/GPUOpen-Effects/FidelityFX-FSR2, github.com/intel/xess (v3.0.2),
projects.blender.org/blender/blender/pulls/153077, github.com/Minecraft-Radiance/Radiance.
