# Foliage Season (Graphics Overhaul > Enhancements)

`foliage_season` in `graphics-overhaul/storage.txt`: original, spring, summer, autumn, winter, cherry_blossom (0..5), sent as
`host_glow_params.z` (vk_renderer.cpp, `HostLighting::foliage_season`). Off / Original = no change. HOST display choices throughout.

## Spring, Summer, Autumn, Winter (2026-12-23)

User: "can u make the trees actually change with the foliage season stuff summer and spring do the same thing and i want the snow on
winter trees".

- **Which materials** (`render::plant_kind`, renderer/src/visual_map.cpp): by the diffuse texture's name, in flag bits 16..17 of the
  world material (the look-slot byte, which only actors use: `visual_material_flags::look_slot`). Leafy (turns in autumn), evergreen
  (pines, palms, hedges, ivy, yucca: stays green), wood (bark, trunks, bare branches, the solid part of a tree), or nothing. Read from the
  names of University, DownTown, Industrial, Skate 1's and Skate 2's maps; a Skate It material goes by its own name (no retail block); a
  custom map's materials are left out. The effect alone (family 9 `tree.default`, 10
  `animated.tree`), which chose them before, also draws gates, fences, lamps and wires, misses University's hill pines
  (`environmentsimple.alphatest`), and misses every plant of Skate 1 (`model_stenciltree`, `model_tree`: family 0), so the setting did
  nothing there.
- **Which pixels** (map.frag `host_season`): the leaf's own texel, by how far its green stands over the mean of its red and blue: bark, brown
  or grey, is at most 0.09, leaves are 0.13 and up. The old mask (green over red, of the lit pixel) missed most of
  `FallTreeTOP_dark`, the main tree of DownTown and Industrial (median -0.05), and what it caught it mixed in at 0.66: Spring, Summer and
  Original looked the same.
- **Colours**: the leaf's luminance x a tint, varied by a smooth world-space noise (about 8 m, a little per branch), so neighbours differ and
  every level of detail of one tree agrees.
- **Snow**: on faces that look up, and on a card where a step up the painted plant (4.5 % of the picture, so as deep as the plant is big) is
  open, read as a blur half that wide: clumps on the tops of branches, their edges the leaves' own. Inside a solid crown or a row of trees
  painted as one wall it lies where that step is darker than here (a bough's lit top). It is tied to the texture, so it moves with the leaf,
  and its amount is about the same near and far (simulated on the textures at 8, 30 and 90 m: a leafy crown 0.35 / 0.36 / 0.37, a pine 0.32 /
  0.32 / 0.33, an oak 0.32 / 0.30 / 0.26, University's painted pine wall 0.25 / 0.25 / 0.23); past a pixel a step it goes over to an even dusting.
  Trunks and a hedge's solid sides get patches on their weather side. "Up" is the geometry's own (screen derivatives): the stored normals of the
  plaza's thin trunks point straight up and drew them white all over. The snow takes the leaf's own light
  (the lit pixel over the texel's albedo), so it works with Dynamic Lighting, at night and on the other games' scales.
- **Cost**: compiled in only while a season 1..4 is on (`OFF_SEASON`, vk_renderer.cpp `map_frame_off`), so picking one compiles its shaders once.
  With it compiled in and Original picked, main and this version run at the same moment were level at Downtown's trees (2560x1440: 3.02 / 3.50 ms, best
  window / median, against 3.00 / 3.66; one after the other, on a busy card, it had read 0.5 ms slower). A season's own cost: not measured.
- **Tried and left out: bare winter trees.** The leaf cards have no branches painted behind the leaves, so taking leaves away leaves crumbs in the
  air, and a higher alpha cut-out takes almost nothing away (the alpha is nearly on / off). A bare tree would need another texture
  (`sur_Foliage_Branch_02_D` is one) on the crown's cards.
- Baked Cube Maps' pictures were taken with the original trees: glass that shows them keeps those. Ray-traced reflections have the season's
  leaves (without the snow on them): the leaf's mask and its colours are in `host_outdoors.glsl`, for map.frag and ray_shade.glsl.

## Cherry Blossom (5), 2026-12-16

User: "i want cherry blossom trees like in where the tree season changes are".

- Pink = mix of a mid pink (1.78, 0.74, 1.04) and a pale pink (1.56, 1.10, 1.22) by a smooth world-space shade
  (two crossed sines of world x/z, ~35-70 m wavelength) so neighbouring trees differ with no hard seams, and a little
  paler where the leaf was yellow-green. The leaf's luminance is lifted (x1.5 + 0.05) so blossom reads lighter than leaves.
- It keeps the first version's rule: family 9 / 10 materials only, the leaf by the lit pixel's green over its red.
- It also tints conifers (they are the same materials); a tint cannot tell a pine from a cherry.
- Cost: none measurable. University, hidden 1600x900, SKATE3_GPU_PASSES total 2.77-2.87 ms Cherry vs 2.85-2.95 ms Original.
- Checked: hidden runs on University (plaza tree, 312,80,-425), DownTown and Industrial spawn views; heavy fog; Christmas
  decorations on (University). Not checked: a night sky (no night HDRI on this PC), by hand in the menu.
- A real blossom look (petal clusters, white-pink flowers, no pink pines) would need blossom textures swapped in for
  the leaf cards of broadleaf trees only, and a per-tree id; the shader has neither. Falling petals: no leaf-fall or
  petal particle exists to reuse, so not done.
