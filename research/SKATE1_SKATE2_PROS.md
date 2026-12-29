# The pros of Skate 1 and Skate 2 as whole skaters

2026-12-28, branch `claude/s1-s2-pros-68dcf9`. User: "Can u port the marquee and pros from skate 1 and 2". The marquee items were there
(MARQUEE_SKATE2_SKATE1.md); this is the pros themselves. Names, counts and measures only, no game data. Labels: R RECOVERED, I INFERRED,
P PROVISIONAL. State: built, tested and seen in the game ("What is checked" below).

## How it works
- A pro is a recipe name everywhere (lists, caches, a party's saved players, the online look). Theirs is their own game's recipe with a
  prefix: `s2_mike_carroll`, `s1_ip_eric`. `assets/foreign_pros.hpp` has the list and opens that game's `data/content/marquee.big`.
- `tools/deck_viewer/marquee_skater.hpp` builds him at run time as it builds Skate 3's, into the same cache
  (`private/cas/marquee/s2_mike_carroll.s3skater` ...). Nothing is converted beforehand.
- Listed after Skate 3's own, which stay as they are: Free Play's picker and Call Skater under the headings "Skate 2 Pros:", "Skate 2
  Others:", "Skate 1 Pros:", "Skate 1 Others:" (a row of that movie has a name and nothing else), Party Play as "Mike Carroll (Skate 2)".
  Not listed: a game that is not set up, or that is off in `cosmetics_sources` (config.ini, Edit Skater's Y filter).
- They need no unlock: Skate 3's save knows none for them.

## Who is listed (64)
| | Pros | Others |
|---|---|---|
| Skate 2 (36) | 27: every `characters_marquee` record with a name that is a pro | Big Black, Cuz, Freeway, Mike, Reda, Sammy, Seb, Shingo, Slappy |
| Skate 1 (28) | the 19 of its own Free Skate list (R, `BackEndState_FreeSkateOption::mCharacterTable`) | that list's Eric, Fabio, Freeway, Joel, Mike, Sammy, Shingo, Slappy, and Big Black |

Left out:
- `z_*` (props), `hand` (a cutscene's hand), `*_prop` and `cuz_can` (the same person holding something).
- `dem_bones` in both: Skate 3 has him.
- `ai_skater_NN` / `ambient_skater_NN`: nameless, and Skate 3's own list leaves its own out. `tutorial_male`, `tutorial_skater`,
  `a_hero_skater`: the stand-in for the player's skater; Skate 3's list has no such one either.
- `security_03` (Skate 2): no record in its `characters_marquee`. (Skate 3 lists its own as Steak.)
- `ip_seb` (Skate 1): a camera and a box are part of his hands, he has no board, and his game does not list him. Skate 2's Seb is there.
- `photographer_mike` (Skate 1): Mike in other clothes, no board.

## Stance, size, style
- Stance, Skate 2: R, its db.big `characters_marquee`, the same regular flag Skate 3's roster reads. Test `foreign_pros` checks every row.
- Stance, Skate 1's pros and Big Black: R, `NISBackEnd::Init` 0x83870DC0 (`mIsGoofy`). It agrees with Skate 2's records for all who are in both.
- Stance, Skate 1's other characters: **not in its files.** I: the same person's in Skate 2; Eric, Fabio and Joel are in no other game: goofy,
  the default record's value.
- Size: no game gives a pro a height. All 44 characters of Skate 1 stand on one skeleton, all of Skate 2 on Skate 3's. How big he is, is his mesh.
- Riding style: Skate 3 has none per pro in the picker's record, so there is nothing to carry over.

## Skeletons (measured, every part of every character)
- Skate 2's body joints ARE Skate 3's: 0.00 cm and 0.1 degrees apart (largest single one 0.8 cm). Only the faces differ, as Skate 3's own do.
  Its extra hair joints (20, on Rattray and Hsu) are in no Skate 3 skeleton: they ride on the head.
- Skate 1's 96 joints all exist in Skate 3 by name but stand elsewhere: shoulders 3.4 cm lower, elbows 3.2, head 2.6 cm further forward, and
  the twist joints and the right hand's turned half round (175 to 180 degrees). The BODY is where Skate 3's is (the shoulder's top at 1.486 m,
  Skate 3's at 1.46 to 1.49). So the mesh stays and hangs on Skate 3's joints (its inverse binds, from Skate 3's Mike Carroll), as Edit
  Skater does with Skate 1's bodies. In a bent pose the mesh stretches at most 2.4 mm more than on its own skeleton (99th percentile, three pros).
  Moving the mesh joint by joint onto Skate 3's was tried and dropped: hunched shoulders, up to 8 mm of stretch while standing.
- The boards are one model in all three games: 2508 triangles, seven bones, 0.0 cm apart.

## Materials
- Skate 2: the same shader names as Skate 3. Two differences. Its skin has no specular map: the shine is the diffuse alpha (I: on the same
  head in both games it follows Skate 3's specular map, correlation 0.62 to 0.71 on Carroll, Way and Cole; `skate2_skin_to_skate3`). Its
  boards are drawn as skin, Skate 3's as `default_skateboard`, with maps of the same values: they take that one.
- Skate 1: `skate1_maps_to_skate3` (moved out of cas_live_skater.hpp, now shared): normals repacked, the gloss into the alpha for cloth. Skin
  keeps its alpha at 255 and takes `default_skin`; hair takes `default_hair`.
- **Skate 1's hair (R, its `hairspec.psh`)**: the second UV pair is no place on a map. Its u says how much of a strand is hair (1) and how
  much is the fringe drawn over the skin (0): the tint goes from `diffuse_tint0` to `diffuse_tint` by it, and shine and rim are multiplied by
  it. Skate 3's hair program has neither, so both are painted into the cut's own picture (`paint_skate1_hair`): colour x tint, and the
  shine, which Skate 3 reads from the alpha (0 to 111), x that share. Before, the fringe had full shine: white streaks on Gonzales, Boulala
  and Way. A cut without the second pair is drawn by `hairnormalspec.psh` with `diffuse_tint` alone.
- Skate 3's hair programs read the cut-out at the second pair (HAIR_UVS.md), so a Skate 1 cut came out full of holes: 19 of the 20
  characters whose cut has one had been left out of Edit Skater. `read_cas_part_geometry` gives such a cut its first pair for both.
- Some Skate 1 outfits are two meshes with the same vertices and material, split by the bone limit alone (Eric, Mike). Edit Skater read one of
  them, so their trousers and shoes had one leg; it reads both now (`read_both_halves`).
- A Skate 1 cap sits among the hair (Joel, Sammy, Rattray, McKay, Gallant): the mesh with a colour picture and no cut-out is a hat.

## Online, demos, memory
- Online: the look is the name (`Look::Kind::Marquee`), no server change. An older game does not know the name and shows the default skater.
  This one without that game's files shows Skate 3's own version of him where there is one (`ForeignPro::skate3`), else the default skater.
- A demo does not name its pro (Skate 3's neither: a pro has no profile text). It plays back with the local skater, so it needs no files.
- Cloth: from their own game's `ropa2.big`, as its items have it. A part whose effect is not there is rigid.
- Skate 2's textures are swapped for its stored compressed ones on loading (`attach_archive_originals`); Skate 1's are all repacked and stay
  uncompressed (outfits are 1024 x 1024). P: the memory of several Skate 1 pros at once is not measured.

## What is checked
- By script, from the disc images: all 64 recipes are whole (every model and texture there), the measures above, and picture sheets of all 64
  (front, back, a bent pose on Skate 3's joints, the face from the front and the side): no broken joint, no stretched face, no missing part.
  The sheets are the script's own drawing (colour pictures only, no game shader).
- Tests written: `foreign_pros` (the list, the maps, a set-up without the files, stances against the disc), `foreign_pro_skaters` (all 64 built),
  `freeskate_options` (the lists with, without and switched off).
- In the game (2026-12-29, 6f1cfe74, hidden runs with the Vulkan validation layers: no messages): full build, 309 of 309 tests
  (`world_query_candidate` left out). All 64 in the Free Play picker from the front, back, side and the face twice: right faces, clothes,
  boards, names and headings, no broken joint. Ten ridden (push, crouch, ollie, flip, grind). Day, the sunny preset and moonlit night.
  A pro picked and loaded; Party Play lists all 64 and two took their turns; 3991 MB in that run. A demo played back bit for bit, with the local
  skater in it. Two clients on a local server: with the files the pro himself, without them Skate 3's version of him or the default skater.
- The first load of a pro builds him from the disc: 0.05 to 0.4 s, 4 to 5 s for a few with a cold disk.
