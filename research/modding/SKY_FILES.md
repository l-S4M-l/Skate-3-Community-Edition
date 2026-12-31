# Sky files the Graphics Overhaul reads (HOST mod)

2026-11-24. The reader is `assets::load_hdr_image` (assets/src/host_graphics.cpp); PIZ is assets/src/exr_piz.cpp, DWAA / DWAB
(2026-12-04) assets/src/exr_dwa.cpp.

| File | What is read |
| --- | --- |
| `.hdr` (Radiance RGBE) | flat, old and new run-length scanlines, `-Y` or `+Y` |
| `.exr` (OpenEXR) | single-part scanline files; compression NONE, RLE, ZIPS, ZIP, **PIZ**, **DWAA** and **DWAB**; HALF, FLOAT or UINT channels named R, G, B (or one Y); no subsampling |

Not read: tiled, multi-part or deep `.exr` files, and the PXR24, B44 and HTJ2K compressions (the log names the one found:
`HOST_SKY sky ... could not be read: unsupported EXR compression (...)`, and the retail sky is shown). Since 2026-12-04 the
game also says so on screen, in its own popup ("The sky "..." can't be loaded: ... The original sky is shown instead.",
tools/deck_viewer/main.cpp after host_graphics_tick); before, a dropped file that could not be read was only in the log.

An image over 8192 x 4096 is averaged down by 2, 4, ... while it is read (each texel the mean of its block), so a 12k or
16k panorama loads. Both readers do this now; before 2026-11-24 only the `.hdr` reader did and a large `.exr` was refused.

## PIZ

Most HDRI sites save `.exr` files with PIZ, so before this two of the three `.exr` skies in the user's folder showed the
retail sky. A PIZ chunk is up to 32 lines:

1. the smallest and largest 16-bit value that occurs, and a bitmap of the values that occur;
2. Huffman-coded 16-bit words: canonical codes, their lengths sent 6 bits each with zero runs, and one extra symbol that
   repeats the previous word;
3. the words are a 2D wavelet transform, one plane per channel word (a FLOAT sample is two words), of each pixel's rank
   among the values that occur; the bitmap turns ranks back into values.

The format is OpenEXR's and the reader follows its reference implementation's algorithms
(docs/licenses/OpenEXR-BSD-3-Clause.txt).

## Checked

- `skate3_sky_dump <sky> <out.f32> [grid]` (assets/tools/sky_dump.cpp) decodes a file with the game's reader and writes it
  averaged to a small grid. The same file decoded by Blender 5.2 (its own OpenEXR), averaged the same way:

  | File | Format | Game | Worst relative difference over 98304 cells |
  | --- | --- | --- | --- |
  | autumn_field_puresky_4k.exr | PIZ, FLOAT, 4096 x 2048 | 1.5 s | 5.9e-8 |
  | DayEnvironmentHDRI046_12K-HDR.exr | PIZ, HALF + alpha, 12288 x 6144 (read as 6144 x 3072) | 5.1 s | 5.8e-8 |
  | rogland_clear_night_4k.exr | ZIP, FLOAT, 4096 x 2048 (control) | 0.9 s | 6.0e-8 |

  That is float rounding: the two decodes agree.
- ctest `host_graphics_sky_files` (tests/rendering/host_graphics_check.cpp, new as a ctest): two tiny PIZ files written by
  OpenEXR's encoder through Blender (tests/rendering/piz_samples.hpp: 19 x 35 HALF in two chunks, 9 x 5 FLOAT) decode
  exactly; a file cut short is refused; 27 copies with one damaged byte each either decode or are refused, none crashes;
  a 16384 x 4 image comes out 8192 x 2 with exact block means; PXR24 is refused by name.

## DWAA / DWAB (2026-12-04)

The user's `red sunset sky.exr` (4500 x 2250 HALF RGB, DWAA) showed the retail sky with nothing said ("why dont this load on
the hdri thing"): DWA was refused. DWAA (32 lines a chunk) and DWAB (256) are one lossy codec (OpenEXR's DwaCompressor,
DreamWorks); exr_dwa.cpp reads version 2 chunks:
- 11 little-endian u64 sizes, the channel rules (suffix, CSC index, scheme LOSSY_DCT / RLE / UNKNOWN, type), then the UNKNOWN
  (zlib), AC (PIZ's Huffman, `exr_huffman_decode`, or zlib), DC (zlib + the ZIP codec's delta and byte split) and RLE (zlib + EXR
  run lengths) parts.
- LOSSY_DCT: 8 x 8 blocks, DC per block and component, AC zig-zag with 0xff nn zero runs and 0xff00 block ends, OpenEXR's
  inverse DCT, Rec. 709 YCbCr -> RGB for an R G B set, round to half, then the curve back to linear (x^2.2 to 1, e^(2.2 (x-1))
  above).
- Found on the way: assets/src/zlib_inflate.cpp refused a dynamic block with an empty distance code (zlib's own output for
  data with no repeats: the DWAA sample's RLE part). zlib allows it; so does the reader now (inflate_tests has that stream).

Checked against OpenEXR's own decode (Blender 5.2 reading the files):
- the user's sunset: 30 373 352 of 30 375 000 values identical, the rest within 0.27 % (float rounding in the DCT / colour
  transform near a half's rounding edge); a ZIP copy re-saved by Blender (`red sunset sky (zip).exr`) also loads.
- ctest `host_graphics_sky_files`: tests/rendering/dwa_samples.hpp, two files written by OpenEXR's encoder through Blender
  (21 x 40 HALF RGBA DWAA: lossy DCT + alpha as RLE + a chunk stored as is; 24 x 20 FLOAT RGB DWAB) decode to exactly
  OpenEXR's values; 64 copies with one damaged byte decode or are refused, none crashes.

## Not checked

- PIZ with data needing the 16-bit wavelet path is only covered by the two real skies above (by hand), not by ctest: a
  sample with more than 16384 distinct values in a chunk would be too large to embed.

## Shipped looks (2026-12-20)

User: "make some graphics overhaul presets to ship using the hdris i got in my downloads". Twenty-five built-in presets now (six at
first) in `modding/data/graphics-overhaul/presets/*.txt` (the same format 1 files Save New Preset writes), their skies in `skies/`:
2048 x 1024 half-float `.exr`, DWAA (~0.6-1.7 MB each; Red Night 1024 x 512 ZIP 1.3 MB; 15.2 MB in all) averaged down by OpenCV INTER_AREA from Poly Haven's 4k-16k `.hdr`
(values clipped at 65000 for half; the clear sun of Sunny Day peaked at 71 509 after averaging). Credits:
`docs/licenses/PolyHaven-HDRIs-CC0.txt` (copied as `CREDITS.txt` beside them).

- Size (user: "is there any ways to make it smaller without fucking up qual"): ZIP 15.5 MB, PIZ the same, DWAA 7.1 MB. Decoded by the game's
  reader (skate3_sky_dump, 1024-wide grid) against the ZIP files, tone-mapped x / (1 + x) at the median: worst 0.7-1.4 / 255, mean < 0.09 / 255,
  energy within 0.5 % (Sunny Day's sun). Red Night's near-black red sky showed 12 / 255, so it stays ZIP. OpenCV's DWAA (its bundled
  OpenEXR 2) is refused by the game's reader ("bad EXR chunk line") and OpenCV cannot read it back either; Blender 5.3's (OpenEXR 3) reads.
  Not looked into: why the game refuses OpenEXR 2's DWAA.
- Found by `shipped_looks()` (modding/src/builtin_mods.cpp): `modding/data/graphics-overhaul` under the working folder (packed in
  skate 3.exe, tools/playtest_files.txt), else `<exe>/mods/graphics-overhaul/looks` (post-build copy: deck viewer and mods_check).
- The Presets page lists the player's own first; a shipped one whose name the player already used is hidden. Loading a shipped look
  copies its sky into `local/mod-data/graphics-overhaul/skies` (import_sky), so the Sky row lists it after; a player's file of the
  same name is used as is.
- 2026-12-24, user: "make some more presets for the graphics overhaul also get rid of sun rays and keep on godrays", then
  "like keep sunrays but dont use any of them in the presets". Every shipped preset has God Rays on and Sun Rays off; the Sun
  Rays setting itself is unchanged. Seven new ones. No preset-format change: every key needed was already there.
- Every look turns on Dynamic Lighting (the sun's direction comes from the sky) and leaves Street Lamps on Auto. "Sun" is the
  sun temperature (blank: the sky's own). God is God Rays' strength.
  | Preset | Sky | Rot | Bright | Sun | God | Fog | Other |
  | --- | --- | --- | --- | --- | --- | --- | --- |
  | Autumn Evening | Autumn Evening | 180 | -2 | 4200 K | 6 | medium smog 130 % from 30 m, brightness 80 % | autumn foliage, bloom 4 |
  | Big Sky | Wide Sky | 195 | -1 |  | 8 | light 60 % from 150 m |  |
  | Blue Hour | Blue Hour | 0 | -3 |  | 7 | medium night blue 90 % from 30 m, brightness 60 % | lamps 5 at 3000 K, bloom 7 |
  | Bright Morning | Bright Morning | 90 | -1 |  | 7 | light 80 % from 100 m |  |
  | Cherry Blossom | Sunny Day | 0 | -1 | 5500 K | 6 | light purple 100 % from 40 m | cherry blossom foliage, bloom 6 |
  | City Dusk | Golden Hour | 195 | -3 | 3000 K | 6 | medium purple 120 % from 40 m, brightness 70 % | lamps 7 at 3000 K, bloom 7 |
  | Driiftys Look | Moonlit Night | 0 | -7 |  | 7 | heavy 250 % from 10 m, brightness 90 % | autumn foliage, lamps 7 at 2500 K, bloom 7 |
  | First Light | Misty Dawn | 195 | -3 | 4500 K | 8 | medium blue 220 % from 10 m, brightness 85 % | lamps 5 at 3000 K, bloom 7 |
  | Foggy Night | Overcast | 315 | -4 |  | 9 | medium grey 350 % from 10 m | lamps 12 at 2800 K, bloom 10 |
  | Frozen Night | Blue Night | 0 | -3 | 10000 K | 5 | heavy blue 120 % from 10 m, brightness 130 % | winter foliage, lamps 6 at 8000 K, bloom 7, traced: lamp_brightness 9 |
  | Full Moon | Sunny Day | 150 | -5 | 11000 K | 6 | light night blue 100 % from 60 m, brightness 80 % | lamps 3 at 3200 K, bloom 6 |
  | Golden Hour | Golden Hour | 210 | -1 | 3500 K | 9 | medium smog 70 % from 80 m | bloom 6 |
  | Harvest Gold | Overcast | 195 | -1 | 2800 K | 9 | medium smog 170 % from 20 m, brightness 110 % | autumn foliage, bloom 6 |
  | Misty Dawn | Misty Dawn | 345 | -1 | 4000 K | 8 | heavy 150 % from 5 m | bloom 6 |
  | Moonlit Night | Blue Night | 165 | -4 |  | 5 | medium night blue 80 % from 40 m, brightness 90 % | lamps 7 at 2800 K, bloom 7 |
  | Neon Night | Purple Night | 210 | -4 |  | 7 | medium blue 150 % from 15 m, brightness 140 % | lamps 9 (hue 0.53, sat 0.9), bloom 8 |
  | Old Street Lamps | Autumn Evening | 30 | -5 |  | 8 | medium smog 130 % from 25 m, brightness 180 % | lamps 9 (hue 0.1, sat 0.9), bloom 8, traced: lamp_brightness 7 |
  | Overcast | Overcast | 90 | -1 | 7000 K | 4 | medium grey 130 % from 40 m, brightness 90 % |  |
  | Purple Night | Purple Night | 0 | -4 |  | 7 | heavy 100 % from 15 m, brightness 130 % | lamps 6 (hue 0.74, sat 0.85), bloom 7 |
  | Red Night | Red Night | 0 | -6 |  | 6 | heavy 140 % from 10 m, brightness 150 % | lamps 10 (hue 0, sat 1), bloom 6 |
  | Spring Morning | Bright Morning | 240 | -1 | 4300 K | 8 | medium 120 % from 20 m, brightness 85 % | spring foliage, traced: sun_temperature_kelvin 4800 |
  | Summer Haze | Sunny Day | 195 | -1 | 4500 K | 8 | medium smog 200 % from 10 m | summer foliage, bloom 7 |
  | Sunny Day | Sunny Day | 0 | -1 |  | 7 | light 50 % from 150 m |  |
  | Toxic Green | Green Night | 0 | -5 |  | 7 | medium green 220 % from 10 m, brightness 180 % | lamps 8 (hue 0.27, sat 0.9), bloom 8, traced: sky_brightness -4 |
  | Winter Day | Bright Morning | 0 | -1 | 8000 K | 5 | light grey 160 % from 30 m, brightness 120 % | winter foliage, bloom 6 |
  Red Night (2026-12-20, user: "a red night preset where all the lights are red and the sky is dark as fuck", "more red"): a
  grey sky with red lamps and red fog stayed grey-pink (the ambient is the sky's), the red sky is what turns it red. Driiftys
  Look (2026-12-20, user: "can u add my current graphics overhaul settings as a preset") is the user's storage.txt as is (his sky
  was the 16k qwantani_night_puresky); only Sun Rays was switched off since. Its Depth of Field, Surface Detail and Ambient
  Occlusion are not in a preset. Names are letters, digits and spaces.
- Skies added: Misty Dawn = citrus_orchard_road_puresky, Autumn Evening = citrus_orchard_puresky, Blue Hour =
  kloppenheim_07_puresky tinted (luminance x (0.22, 0.45, 1.15)), Purple Night = qwantani_night_puresky tinted (luminance x
  (0.55, 0.22, 1.0), made from the shipped Moonlit Night.exr). Same way as above: 2048 x 1024, DWAA from Blender.
- 2026-12-29, user: "re work all the current presets in order to make them look good with rtx on and off but make it a toggle in the presets ray tracing on or off", "and make
  more presets iyw and use qual checking agents to make them as good as pos". All were judged from pictures with ray tracing off and on, twice, and retuned; ten are new. Driiftys Look
  and Bright Morning are as they were. What came out of it:
  - Moonlit Night.exr is brown-grey, so every night on it looked the same. Blue Night and Green Night are tinted from it (luminance x (0.40, 0.78, 1.75) and (0.45, 1.05, 0.22)).
  - Below sky brightness -5 the ground gets no darker, only sky and fog do; fog under about 70 % brightness is nearly black by night. Street Lamps Auto: off by day, about two thirds
    at -3, full from -4.
  - Sky Rotation turns the picture; it moves the sun's light with Sunny Day alone (the only sky whose sun is clear enough).
  - Big Sky.exr had a red sun of six texels at its horizon, at about 1/36 of a sun's strength, and the scene was lit by it. Wide Sky.exr is the same sky with its brightest texels
    clamped to 9 x the median: no sun of its own, so the game's lights the scene. (A new name: a player's copy of the old file would have stayed in use.)
  - A preset's `rt_<key>` line takes the place of `<key>` while Path Tracing is on (not `rt_sky`). The Presets page's Ray Tracing row switches all of ray tracing and the shown
    preset's look with it; what the player changed since loading it stays (builtin_mods.cpp other_look).
- God Rays are not Sun Rays: they march the sun's shadow map for 50 m, so they give soft shafts and haze near the skater and no
  glow across the sky. Golden Hour (was Sun Rays 7) and Big Sky (6) lost that glow; more God Rays strength only partly makes up
  for it. At 9-10 on the day looks nothing washed out.
- Judging the new ones: a teal night blew out white and was dropped for Purple Night; a tinted or rotated sky made Cherry
  Blossom washed out or purple, so it uses the plain Sunny Day sky.
- Left out: the three hdri-skies.com files (751, 763, 809): their free licence's redistribution terms could not be confirmed. Poly
  Haven files with ground in them (moonless_golf, satara_night, minedump_flats) not used.
- ctest mods_builtin: a fresh profile lists the shipped looks; every one loads from the menu, copies its sky, decodes
  (host_sky_status ready), has Dynamic Lighting and God Rays on, Sun Rays off, lamps on Auto (lit only at night); every file in
  `presets/` is in that list.
- Not checked: maps other than University and Downtown, by hand with a pad, a packed playtest build (the packed path is the glow
  paint's, unchanged).
