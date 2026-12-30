# HD textures: larger copies of the game's own, locked to the player's game files

User, 2026-12-22: "MAKE A SCE, UPSCALE ALLLL GAME TEXTURES FOR SKATE 3 ONLY IF ITS GOOD WELL DO THE REST LOCK IT BEHIND THE HASH OF THE
ISO SO IT CANT BE GOT WITHOUT IT". Community Edition only. Skate 1 and Skate 2 have packs of their own since 2026-12-25 ("Skate 1 and
Skate 2" below), Skate It's maps since 2026-12-30 ("Skate It"). Player's side: docs/MODDING.md "HD textures".

## The lock

A pack holds no game texture. Each picture is sealed on its own (AES-256-GCM through Windows' bcrypt: `tas/seal.hpp`, the TAS lock's file,
as for the sealed shaders) under

    SHA-256("skate 3 community edition hd textures\0" + u32 format, width, height, faces, levels + the bytes of the game's own texture)

and listed by `tas::key_id` of that key, which says nothing about it. So:

- The key is made from the player's own files at load time. It is stored nowhere: not in the pack, the game, the repo or the tool.
- It is of the texture's bytes, not of the ISO file: every correct dump opens the pack, however it was packed or extracted.
- A game texture that is missing or differs by one byte has another key: the pack has nothing under it and the game's own texture is used.
  A damaged picture fails its seal: the same. Nothing is refused with a message box and nothing stops loading.
- Textures under 32 x 32 are left out: so few bytes could be guessed, and they are the key.

What it cannot do: anyone who owns the game can open the pictures and pass them on. No lock on a file the player must be able to open stops
that. It keeps the pack useless to somebody without the game.

## What is enlarged

`skate3_hd_textures list` reads every .big (RX2 entries and the assets in the world's stream cells) in 12 s: 17,708 different textures in
the content and DLC archives.

| kind | textures | million pixels | |
|---|---|---|---|
| world and object colour (diffuse, decal, cut-outs) | 2,996 | see below | enlarged |
| the skaters' colour (clothes, skin, boards; diffuse and decal by the cas_db) | 2,885 | 496 | enlarged, 2x |
| baked light (lightmaps) | 5,652 | 523 | left alone |
| normal maps | 1,645 | 98 | left alone |
| specular and other masks, environment cubes, noise | about 1,130 | 65 | left alone |
| small resident twins of the streamed textures | 2,760 | 7 | left alone: only seen far away |
| far-away world (proxy archives) | 1,380 | 51 | left alone: resident, only seen far away |
| menus, HUD, fonts | 2,391 and 3,024 linear ones | | left alone |

A model made for pictures damages the data maps: normals stop being unit length, and masks and baked light get detail nobody made. The world
keeps a small copy of each texture resident and streams the large one with the four nearest 100 m cells (WORLD_STREAMING_TEXTURES.md), so
only the large copy is enlarged and the video memory cost stays with what is near.

## The chain

    skate3_hd_textures list <work> <game .big folders>                  textures.tsv: every texture once, its kind, where it is
    python tools/hd_textures/upscale.py select <work>/textures.tsv ids.txt [--archive worldDIST_University]
    skate3_hd_textures dump <in> ids.txt <game .big folders>            the originals as RGBA (on this PC only: never shipped)
    python tools/hd_textures/upscale.py run <in> <out> --model X.pth    stops and resumes; waits while a game is on the screen
    skate3_hd_textures pack <pack.s3hd> <out> <game .big folders>       BC1 (BC3 with alpha), every mip, each sealed

`run --while-playing 0.5` does not wait for a game to end: the card serves every other program first (the idle scheduling class) and, while a
game is up, rests as long as it worked after each of the model's layers. The pictures are the same to the byte; a 512 texture then takes 14 s
in place of 5. (Used for two hours on 2026-12-23: 26 million source pixels an hour and a full PC while the user played. With the card to itself:
about 280, and less than half a processor core: the model made its attention masks on the processor again for every other block, which took 8 to 17
cores; `load_model` keeps them on the card now.)

`upscale.py`: a texture that goes on at its opposite edge is padded with that edge, so it stays seamless; the model's result is corrected so
that its broad colour (over 8 texels) is the original's again (a model may shift colours; corrected texel by texel, the compression noise the
model took out came back as a grain); alpha (gloss, or a cut-out's edge) is enlarged with a bicubic
filter, never the model. 4x, at most 2048 pixels a side (a 1024 texture gets 2x).

Every finished picture was shrunk back and compared with the original (2026-12-24): typically 1.4 of 255 off a texel, broad colour under 1. The
model had smoothed strong grain too (asphalt, gravel, rough walls: up to 20 of 255), and such ground looks flat from a distance, so `with_grain`
puts back what is missing where that is over 4 of 255 on average: 620 pictures, from 7.1 off to 3.9. Three pictures of soft edges (lights, a
patch, hair on skin) came out with hard ones and are left to the game (`SOFT`).

The model: PBRify's `4x-PBRify_UpscalerV4` (made for game textures; the PBRify_Remix project is CC0-1.0), through PyTorch and spandrel. Compared on 12 University
textures (stone, wood, grass, signs, graffiti, needles, asphalt) with a bicubic copy and with PBRify's faster `RPLKSRd_V3`: the fast one takes
0.9 s a texture and leaves a woven pattern on asphalt and concrete, V4 takes 4.4 s on an RTX card and does not. Neither runs in half precision.

The pack file (`assets/include/skate3/assets/hd_textures.hpp` has the format) goes into a `.sce` as `mod/<name>.s3hd`; several files are
read as one.

## In the game

`hd::best(extract_xenos_texture(...))` replaces the stored texture where a district, a world cell, a sky, a park object or the object
dropper takes one (`world_district.cpp`, `world_texture_stream.cpp`, `park_models.cpp`, `object_dropper.cpp`), and where a skater's or a
board's RGBA texture is matched to the game's stored one (`cas_originals.cpp`: the player, the pros, called and online skaters), on the
threads that load them. So a built skater's file never changes with the packs, and its pictures stay block-compressed in video memory. A
texture the game paints on, tints or lays together matches nothing there and stays as it is, and so do custom items and Edit Skater's
preview while its menu is open. (First tried in the skater's builder, as RGBA: the 17 pros of University alone took
1.1 GB of video memory and 5 s of loading.) Skate 1's and Skate 2's items have a second kind of key: see "Skate 1 and Skate 2".
The packs are opened once, at the start of `deck_viewer_main`. With no pack nothing is hashed.
The launcher (`launcher/backend/hd_textures.py`) keeps the enabled packs in `gamedata\hd_textures`, as hard links
where the drive allows (a pack is gigabytes), and allows 16 GiB for such a package instead of 512 MiB / 1 GiB.

## The University sample (2026-12-23)

583 textures: University's 403 and the 180 its skaters wear (skaters always 2x). Hidden runs at the map's normal spawn, 2560 x 1440, the user's
config and skater, RTX 4070 Ti SUPER, on main b64334c6 + this branch; other sessions' games shared the card.

| | .sce | video memory (peak) | gpu_ms at the spawn, median of 4 | first frame, median of 7 (fastest) |
|---|---|---|---|---|
| no pack | | 1245 MB | 0.853 | 12.3 s (10.6) |
| all 2x | 388 MB | 1437 MB | 0.844 | 14.2 s (10.7) |
| world 4x, skaters 2x | 979 MB | 1565 MB | 0.854 | 15.0 s (11.7) |

The first frame varies by 6 to 17 s between runs of one kind, so its difference (1 to 3 s) is only an order of size. No "card is full" line.

What is seen: grass and tree bark gain most (blades in place of a smear), joints between slabs and lettering a little; from the game's camera
the difference is small, on the skater hardly any; 2x and 4x look nearly the same. The whole game: 2,262 world and object textures + 2,885 of
the skaters, 863 million pixels, about 5 h on this card (University's rate); 3.2 GB at 2x, 6.2 GB with the world at 4x.

## The whole game (2026-12-24)

`HD Textures.sce` 1.0.0: 5,144 textures, 7,171 MB (world 4x: 2,262 in 4,602 MB; skaters 2x: 2,882 in 2,570 MB). The launcher's
own code installs it in under a minute. Hidden uncapped runs at each map's normal spawn, 2560 x 1440, the user's config and skater, RTX 4070 Ti
SUPER, build b64334c6 + this branch, one run each, before the grain was put back (the sizes are the same):

| map | video memory (peak), without / with | fps, without / with | first frame, without / with |
|---|---|---|---|
| University | 1274 / 1914 MB | 872 / 911 | 16.0 (first run of the day) / 12.3 s |
| DownTown | 1315 / 2083 MB | 930 / 932 | 12.5 / 13.5 s |
| Industrial | 1183 / 2079 MB | 886 / 913 | 12.5 / 12.3 s |
| StartPark | 785 / 1361 MB | 733 / 792 | 10.5 / 10.5 s |
| MegaPark | 785 / 1361 MB | 756 / 750 | 10.7 / 10.6 s |
| MaloofMoneyCup | 813 / 1261 MB | 1043 / 1067 | 10.3 / 10.3 s |
| DLC_DW_MegaCompund | 929 / 1441 MB | 925 / 925 | 10.8 / 10.9 s |
| AGPark | 944 / 1456 MB | 1024 / 1006 | 11.2 / 11.7 s |

So 450 to 900 MB more video memory and no difference in fps (the differences are other programs on the PC). Every run ended clean, no "card is
full" line; the stills keep their colours and show no seams.

A scripted 40 s ride (`research/demo/clip_ride.txt`), twice each by turns: University 518 and 546 fps without, 520 with; DownTown 569 and 569
without, 545 and 563 with: about 2 to 3 %. The longest stalls are the same with and without (they are in the game's own ticks, `host_ms`). The four nearest
100 m cells load in the background in up to 0.3 s in place of 0.05 s; the small resident copies are on the screen until then. (One University
ride with the pack is not counted: 278 fps while four other processes of this work used the disk and the processor.)

## Skate 1 and Skate 2 (2026-12-25)

User: "start on skate 1 and skate 2 make a separate sce files". Two more packs, `assets/mods/hd_textures_skate1` and `_skate2`, each opened by
that game's own files alone. A pack holds the city (4x) and the clothes, boards and heads the skater can wear from that game (2x).

**The cities** needed no new lock: San Van, New San Van and Skate 2's DLC worlds load their textures through the same code as Skate 3's maps, so
`hd::best` finds them. Only Skate 1's sky went round it (`load_skate1_sky`, now fixed). The builder reads both games' disc images directly
(`mount_container`), and Skate 1's loose world files.

**The clothes** are not worn as the game stores them: the builder of the skater's file lays them out anew (Skate 1 keeps a cloth's gloss in a
second texture; it goes into the colour's alpha), and `cas_originals.cpp` keeps no original for another game's item. So their key is of the
picture the game made: `hd::picture_key(width, height, rgba)`, the same hash over a one-level b8g8r8a8 texture. Where no stored original
was found, `run_jobs` asks `hd::best_picture`. The tool's `worn` command makes the same pictures with the game's own code
(`skate1_cloth_gloss` is shared by both), so tool and game cannot drift apart unseen: a changed rule changes the key and the pack finds nothing.

    skate3_hd_textures list <work> Skate_1.iso
    python tools/hd_textures/upscale.py select <work>/textures.tsv ids.txt --without createacharacter marquee livingworld DIST_Proxy
    skate3_hd_textures dump <city in> ids.txt Skate_1.iso
    skate3_hd_textures worn <worn in> <Skate 3's createacharacter.big> Skate_1.iso
    python tools/hd_textures/upscale.py run <city in> <city out> --model X      (and <worn in> <worn out> --scale 2)
    skate3_hd_textures pack city.s3hd <city out> Skate_1.iso
    skate3_hd_textures pack worn.s3hd <worn out> <worn in>
    python tools/hd_textures/upscale.py sce "HD Textures Skate 1.sce" 1.0.0 city.s3hd worn.s3hd --mod hd_textures_skate1

Skate 2 the same way (`--without createacharacter marquee livingworld worldproxy worldmisc`, its DLC folder beside the disc image).

**The cities, checked (2026-12-25).** Every enlarged picture was compared with its original (difference shrunk back to the original's size,
median: 1.8 of 255 per texel, 0.9 over a wider area) and the oddest looked at by eye. Left out as too soft: 7 of Skate 1, 8 of Skate 2 (`SOFT` in
upscale.py). Packed: San Van 1,127 pictures, 968 MB; New San Van and the DLC worlds 2,203 pictures, 2,127 MB.

Hidden runs, 2560x1440, no frame cap, the user's config and skater, a 42 s ride (two without / two with the pack):

| map | fps (median) | video memory | first frame |
|---|---|---|---|
| New San Van | 615, 607 / 607, 594 | 2.1 / 2.4 GB | 17.3, 17.5 / 19.4, 18.6 s |
| San Van | 736, 746 / 737, 664 | 1.8 / 2.7 GB | 21.8, 17.0 / 21.1, 20.5 s |

The 664 ride was a one-off: repeated two days later the same ride ran at 815 and 821 fps with the pack and 830 without. No "card is full"
line in any run. The DLC worlds, standing at the start: School 854 fps and 1.0 GB without, 860 fps and 1.25 GB with; Community Center, Parkade,
Fantasy Plaza and Maloof Money Cup 838 to 1001 fps and 1.0 to 1.3 GB with it (not measured without), all right by eye.
The gain on their ground is small, most of its detail is in the bump texture, which the packs leave alone.

**The clothes.** Skate 2 (2026-12-27): 1,899 pictures, 2,019 MB. All compared as the cities (median 1.4 of 255 per texel, 1.3 over a wider area).
Averages did not show the model's worst fault here, light flakes and smears on soft folds of plain cloth, so a second check looked for places
where the enlarged picture is brighter or darker than anything within two texels while the game's own is nearly flat: the 48 with most of it
were looked at by eye, 6 are left out (in `SOFT` too; `run` skips those). The rest of the folds came out sharper than the game's.
The package: 4.1 GB, installed, on and off through the launcher's own code.
Skate 1 (2026-12-28): 2,962 pictures, 3,937 MB (median 1.2 of 255 per texel, 1.35 over a wider area). All compared the same two ways, the 119
oddest looked at by eye, 12 left out: whitish grain on dark folds, made-up glints and wrinkles on skin. The package: 4.9 GB, installed, on and off
the same way.

Left out: hair of Skate 1 (its strands are laid out in the game), the marquee decks, tinted or painted items, and 454 Skate 1 textures
whose material does not say what they are.

## Skate It (2026-12-30)

The colour textures of its 14 maps at 4x, `assets/mods/hd_textures_skateit`. The Wii's textures go through `hd::best` in
`load_district_impl` (world_district.cpp) as the game decodes them (CMPR -> BC1, RGB5A3 -> BGRA8, every stored mip): the key is of those
bytes, so a change to `decode_skate_it_texture` closes the pack. The water, the video screens, the environment cubes and the map
menu's pictures are read elsewhere and stay the game's own.

    skate3_hd_textures list <work> skate_it.iso                         (the decrypted image, or Dolphin's extracted folder)
    python tools/hd_textures/upscale.py select <work>/textures.tsv ids.txt
    skate3_hd_textures dump <in> ids.txt skate_it.iso
    python tools/hd_textures/upscale.py run <in> <out> --model X
    skate3_hd_textures pack skateit.s3hd <out> skate_it.iso
    python tools/hd_textures/upscale.py sce "Skate It HD textures.sce" 1.0.0 skateit.s3hd --mod hd_textures_skateit

1,637 different textures (`list` takes a second): 266 lightmaps, 207 shine maps, 74 masks and a few more are left alone, 24 are colour and
shine in one and are left out as for the other games. 1,020 to enlarge, small ones: 322 are 128 x 128, 262 are 64 x 64, 3 are 512 x 512, 22.4
million pixels in all. Packed: 1,015 pictures, 283 MB.

All 1,020 compared with their originals as the other packs (median 2.7 of 255 per texel, 0.14 over a wider area) and for flakes and made-up lines
along the edges; about 160 of the oddest and 16 at random looked at by eye. Five of 32 x 32 are left out (`SOFT`): twigs, threads, pale spots and a frame the
game's picture does not have.

Hidden runs at each map's own spawn, 1920 x 1080, the user's config and skater, RTX 4070 Ti SUPER: all 14 maps load with the pack and end clean, no "card is
full" line. Matrix, Paris and X Games with and without it from the same place: same colours, the skater unchanged. The gain is clear on Paris's and Matrix's
ground and small in X Games (more grain in the concrete, its large painted lines stay soft).

A 22 s ride in Paris, no frame cap, two without / two with by turns: median 1040, 1232 / 973, 1154 fps. With the pack 6 % lower in both pairs, less than the
same ride differs from itself. First frame 11.1, 9.3 / 9.5, 9.2 s. The pack adds 6 (Plan B) to 35 MB (Community Center) to a map, reckoned from the pictures' sizes: too
little for the process's memory counter, whose peak was about 640 MB in every run.

## Checks

- ctest `hd_textures` (no game data): the right texture opens its picture; one changed byte, another shape, a damaged picture, a pack file cut
  short, a pack deleted while playing and no pack at all give the game's own texture.
- In the game: a pack with a wrong byte in every picture and a second one cut in half: a log line each, the game's own textures, the video
  memory of no pack, a clean end.
- The 979 MB sample .sce through the launcher's own code: installed, on (hard links in `gamedata\hd_textures`), off (gone from there).
- launcher `tests/test_hd_textures.py`; `upscale.py self-check`.
- The whole pack (2026-12-24): eight maps, two scripted rides, the .sce installed, on and off through the launcher's own code.
- NOT checked: riding around by hand, travel between maps, online, a card with little memory (it needs up to 0.9 GB more), a slow disk, other PCs.
