# Bloom in the Graphics Overhaul

User, 2026-12-29: "also pls add a bloom effect to the graphics overhaul". Branch `claude/overhaul-bloom-5d340b`, with main 4cf775ce (ray tracing) in it.
HOST throughout: Skate 3 has none of this. Off by default, and off = the game as it was: no pass, no image, no pipeline.

Settings: Game Settings > Mods > Graphics Overhaul > Bloom (`picture_bloom`, `picture_bloom_strength` in storage.txt, never in a preset: user, 2026-12-29,
"dont make it auto on btw make it like the dof"; a preset saved by the first version holds the keys, they are not read); the Replay Editor's Graphics
tab, BLOOM (`picture_bloom` in an edit's `more`). In the code it is "picture bloom" (`==== picture bloom ====`), because `bloom` is the game's own and `light_bloom` the
lamps' halos. That row was called Light Bloom; it is **Light Halos** now, same key (`bloom_level`), same effect.

## 1. Three blooms, told apart

| | What | Where | With Bloom on |
|---|---|---|---|
| The game's own | highlights over a threshold, two small levels (1/4, 1/16), 8 bits, added after the tone curve | bloom.frag stages 0-5, park_postfx.frag | replaced |
| Skate 1's / 2's (Classic Look) | the same idea with their own weights, Skate 2's lens ghosts | skate1_post.frag, skate2_post.frag | replaced (as the overhaul's Depth of Field replaces Skate 1's far blur); their light meters still read their bright pass |
| Light Halos | a halo drawn round each lit lamp and neon tube | map.frag `host_light_halo`, ribbon_tube.frag | stays: its own setting |
| Bloom | everything bright in the finished scene | picture_bloom.frag | this |

**Why the game's own goes:** both take the same highlights and lay them round themselves. Together the small one draws a second, harder ring inside the soft one, and it is
added after the tone curve, where it washes out what is bright already.

**But not in a white flash.** A cut in a cutscene or a replay fades through white by opening the game's own bloom wide (ICE channel 13: threshold 1.4 -> -0.23). There the
game's own comes back by how far the threshold is below its default (`BloomParams::flash`, all of it from half a step on), so the flash is retail's.

## 2. How it is made

Drawn into the scene (8 bits, tone-mapped, before the last colour step), after ambient occlusion, rays (ray tracing's light with them), depth of field and the light meter. Every form of that last step
(the fast uber, a park's / the Replay Editor's set 286, Skate 1's, Skate 2's, HDR's) then has it without knowing: one place, no change in their shaders.

1. **To light.** The scene is `0.997 sqrt(1 - (1 - x)^2)` of the light x (map.frag `tone_out`), so x comes back exactly, up to the curve's end (3.4 x white).
   picture_bloom.glsl; the test checks all 8-bit values there and back.
2. **What spreads.** `picture_bloom_share`: soft, no hard threshold. Nothing in the shade, about a quarter of its light at white (a lit sign or a lamp at night is no brighter
   than that in the scene), 1.5 x at the curve's end, because what is cut off there (the sun, a glint) was brighter than the curve kept.
3. **Down and up** (Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare", SIGGRAPH 2014): 13 taps down through half-size pictures to about 8 lines, a
   3 x 3 tent back up, 16-bit float. The first step weights each group of taps by 1 / (1 + brightness), so a tiny bright pixel does not flicker.
   A level counts by its blur's size in the picture, not by its number, so 720 lines and a 4K video get the same width (render/picture_bloom.hpp).
4. **Back on.** Only what is brighter than the pixel's own share of it is added, in light, then through the tone curve again: a wide bright wall or sky gets no brighter
   by its own glow, so noon is not washed out. Half an 8-bit step of noise where something is added, so a wide glow has no bands.
5. **Held back.** `picture_bloom_kept`: at strength 1 the glow never adds more than 0.12 of light (0.4 x white), however bright the sky behind. Strength is taken after that, so
   the slider stays even.

**How the numbers were found** (by eye, 2026-12-29; `picture_bloom.glsl`, `falloff` in picture_bloom.hpp). The first version gave almost nothing below twice white and 4 x at the
curve's end. In the game that was wrong both ways: at night lamps and signs hardly glowed, and at University under Golden Hour, where the sky's whole middle is at the curve's end
with Bloom off too, the glow wiped out the bridge and the buildings before it. The flat share and the limit cure both: that sky stays as white as it was, and what stands before
it stays readable.

Not drawn: Performance Mode (the overhaul is paused), off-screen pictures (the skater photo, item previews), debug views, menu scenes without the map.

Sources: [Jimenez's slides](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/), [LearnOpenGL: physically based bloom](https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom)
(the taps' weights, checked there).
