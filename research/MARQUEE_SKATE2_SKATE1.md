# Skate 2 and Skate 1 marquee items: what is in the files, and what Edit Skater takes

Step 1 of adding them to Edit Skater (2026-12-24, branch claude/marquee-s1-s2-8cdaf8). Names and counts only, no game
data. Found with `skate3_foreign_cosmetics_tests` and `SKATE3_MARQUEE_OTHERS=<out.txt>` (arguments: Skate 3 game
data, Skate 2 data, Skate 1 data): every part of each game's `data/content/marquee.big` against every item Edit Skater
had before (Skate 3's, its DLC packs', its marquee characters', Skate 2's and Skate 1's Create-a-Skater ones).
"Already there" = the same picture (64 x 64 mean colour difference under 1 of 255) on a mesh of the same size (vertex
count within 10 %, box within 3 cm).

(The characters themselves, as whole skaters: SKATE1_SKATE2_PROS.md.)

## Where they are
- Skate 2: `marquee.big` on the disc, 63 recipes, the same layout as Skate 3's. Scene props (`z_*`), the skeleton
  (`dem_bones`) and a guard (`security_03`) are not wardrobe (as for Skate 3).
- Skate 2 DLC (the six packs): **no characters, recipes or models**. They hold worlds, missions, sounds, menus and
  unlock lists; what they unlock are Create-a-Skater items Edit Skater already has. Nothing to add.
- Skate 1: `marquee.big` on the disc, 46 recipes. Built differently: a character's "Leg" part is its whole outfit,
  pants, shoes, bare arms, neck and sometimes a cap, welded into one or two meshes that do not touch each other. The
  pants, shoes and caps are taken out of it piece by piece; arms and neck are left (the skater has their own). Caps are
  also welded to some haircuts. The hair has no colour picture: it is made from its strand maps and takes the hair
  colour. Left out: eyelashes and beards (not items in Edit Skater), the posed cutscene hand, the undershirts inside
  the outfits.

## Counts in Edit Skater (after the looks-wrong and broken ones were left out)
| | Skate 2 | Skate 2 DLC | Skate 1 |
|---|---|---|---|
| tops | 25 | 0 | 19 |
| pants | 28 | 0 | 26 |
| shoes | 32 | 0 | 29 |
| hats | 10 | 0 | 11 |
| hair | 8 | 0 | 6 |
| glasses, wrist, rings, necklaces | 8 | 0 | 0 |
| props | 3 | 0 | 0 |
| boards (deck, trucks and wheels as one item) | 37 | 0 | 37 |
| **items** | **151** | **0** | **128** |
| already there, not listed twice | 140 | 0 | 18 |
| left out: looks wrong on another skater | 8 | 0 | 26 |
| left out: broken in the file | 0 | 0 | 4 |

Skate 1's Eric Shirt has a second style, worn open, on Skate 3's own open shirt (2026-12-29, `kOpenShirts`; research/CREATE_A_SKATER.md
"The undershirt came through"). Counted once above.

The lists of what was left out and why are `kSkate2LeftOut` / `kSkate1LeftOut` in `assets/src/marquee_repeats.hpp` (the game
logs each one). Broken: the pants and shoes of Skate 1's Eric and Mike have only one side.

## Per character (part names as the recipes have them)
### Skate 2
- `ai_skater_01`: new: hair, shirt, shoes, skateboard, pants
- `ai_skater_02`: new: osiris_libra_shoes, cargo_shorts, skateboard, short_sleeve_polo; already there: hair
- `ai_skater_03`: new: shoes, hair, pants, skateboard, shirt
- `ai_skater_04`: new: shirt, shoes, skateboard, pants
- `ai_skater_05`: new: shirt, shoes, pants, hat; already there: skateboard
- `ai_skater_06`: new: skateboard; already there: shoes, curly_hair, jeans, hoodie
- `ai_skater_07`: new: none; already there: hair_ponytail, hoodie_medium_hood_down, osiris_libra, skateboard, yoga_pants
- `ai_skater_08`: new: none; already there: spikebraid_hair, shortsleeve_tshirt_medium1, osiris_south_bronx1, skateboard, denim_pants_medium1
- `ai_skater_09`: new: none; already there: shortsleeve_tshirt1, shoes_globe_tb, skateboard, cargo_pants, new_era
- `alex_chalmers`: new: shirt, skateboard, pants, hat_mesh; already there: hair_mesh, shoes
- `attiba_jefferson`: new: shirt, feet, skateboard, pants
- `attiba_jefferson_prop`: new: camera; already there: shirt, feet, skateboard, pants
- `big_black`: new: none; already there: hair_mesh, shirt, shoes, skateboard, pants, hat_mesh, Black_ring
- `brayden_szafranski`: new: shoes, skateboard, pants, hair_mesh, shirt
- `chris_cole`: new: hair_mesh, shirt, shoes, skateboard, pants, wristbands, walletchain; already there: ring
- `chris_haslam`: new: chris_haslam_shoes, hair_mesh, chris_haslam_cords, skateboard, chris_haslam_tshirt, wristband; already there: hat_mesh
- `colin_mckay`: new: shoes, skateboard; already there: shirt, pants, hat_mesh
- `cuz`: new: hair_mesh, shirt, skateboard, pants; already there: shoes
- `cuz_can`: new: none; already there: hair_mesh, shirt, shoes, popcan, skateboard, pants
- `danny_way`: new: hair, shirt, danny_way_pro_shoe, skateboard, pants
- `darren_navarette`: new: hair, shirt, shoes, skateboard, pants, hat, glasses
- `dennis_busenitz`: new: hair_mesh, shirt, shoes, skateboard, pants
- `eric_koston`: new: eric_koston_tshirt, eric_koston_pro_shoe_koston_ltd_shoes, skateboard, eric_koston_pants, eric_koston_cap, eric_koston_shirt, eric_koston_ring
- `freeway`: new: hair, shirt, skateboard, pants; already there: shoes
- `giovanni_reda`: new: shirt, shoes, skateboard, pants, hat_mesh; already there: hair_mesh
- `giovanni_reda_prop`: new: video_camera; already there: hair_mesh, shirt, shoes, skateboard, pants, hat_mesh
- `jake_brown`: new: none; already there: jake_brown_pro_shoes, hair_mesh, hat_mesh, jake_brown_pants, skateboard, jake_brown_tshirt
- `jason_dill`: new: shoes, skateboard; already there: pants
- `jerry_hsu`: new: shoes, skateboard; already there: hair, shirt, pants
- `john_cardiel`: new: hair_mesh, shirt, shoes, skateboard, pants, cap_mesh
- `john_rattray`: new: osiris_rattray_templer_shoes, skateboard; already there: hair, shirt, pants, hat
- `lucas_puig`: new: shirt, lucas_puig_pro_shoes, skateboard, pants; already there: hair
- `marc_johnson`: new: none; already there: shirt, shoes, skateboard, pants, hat
- `mark_appleyard`: new: shoes, skateboard; already there: hair_mesh, mark_appleyard_tshirt, pants, hat_mesh
- `michael_burnette`: new: shirt, shoes, skateboard, pants; already there: hair_mesh
- `michael_burnette_prop`: new: none; already there: hair_mesh, shirt, shoes, camera, skateboard, pants
- `mike`: new: none; already there: hair, hoodie, shoes, bag_mike, skateboard, pants
- `mike_carroll`: new: shirt, mike_carroll_pro_shoes, skateboard, pants; already there: hair
- `mike_prop`: new: none; already there: hair, hoodie, shoes, bag_mike, crowbar, skateboard, pants
- `pat_duffy`: new: skateboard; already there: hair_mesh, pat_duffy_shirt, shoes, pat_duffy_pants, cap_mesh
- `pj_ladd`: new: shoes_pj_ladd, skateboard; already there: hair, hat, pants, shirt
- `ray_barbee`: new: skateboard; already there: pants, shirt, hair, shoes
- `rob_dyrdek`: new: rob_dyrdek_shoes, skateboard, rob_dyrdek_pants, rob_dyrdek_hat, rob_dyrdek_hoodie
- `ryan_gallant`: new: shoes, skateboard, pants, hat; already there: shirt
- `ryan_smith`: new: shoes, skateboard; already there: shirt, pants, hat_mesh
- `sammy`: new: none; already there: hair_sammy, shirt, shoes, piercing_sammy, skateboard, sammy_pants
- `sammy_prop`: new: none; already there: hair_sammy, shirt, shoes, piercing_sammy, bolt_cutter, skateboard, sammy_pants
- `seb`: new: seb_sweater, seb_shoes, skateboard, seb_jeans
- `seb_prop`: new: none; already there: seb_sweater, seb_shoes, bull_horn, skateboard, seb_jeans
- `shingo`: new: hair_mesh, shirt, shoes, skateboard, pants
- `slappy`: new: shirt, shoes, skateboard, pants, hat
- `slappy_prop`: new: keys; already there: shirt, shoes, skateboard, pants, hat
- `terry_kennedy`: new: terry_kennedy_tshirt, terry_kennedy_pro_flip_shoes, skateboard, terry_kennedy_pants, terry_kennedy_ring, terry_kennedy_watch, terry_kennedy_bracelett; already there: terry_kennedy_pendant
- `tutorial_male`: new: hair_hat, globe_encore, skateboard, tutorial_jean, tutorial_hat, tutorial_hoodie
### Skate 1
- `a_hero_skater`: new: outfit (jeans_slimfit_patduffy_LOD), hero_hair_h, nhero_skater_skateboard_h; already there: hero_loose02_slvs_nko_LOD
- `alex_chalmers`: new: outfit (jeans_regular_alexchalmers_LOD), alex_chalmers_hair_LOD, windbreaker_alexchalmers_LOD, alex_chalmers_skateboard_LOD
- `ali_boulala`: new: ali_boulala_skateboard_LOD, ali_hair_LOD, outfit (pants_suit_hip_aliboulala_LOD), jacket_blazer_aliboulala_LOD
- `ambient_skater_01`: new: ambient_skater_01_skateboard
- `ambient_skater_02`: new: ambient_skater_02_skateboard
- `ambient_skater_03`: new: ambient_skater_03_hair, ambient_skater_03_skateboard
- `ambient_skater_04`: new: ambient_skater_04_hair1, ambient_skater_04_skateboard
- `ambient_skater_05`: new: ambient_skater_05_skateboard
- `ambient_skater_06`: new: ambient_skater_06_skateboard
- `ambient_skater_07`: new: ambient_skater_07_hair1, ambient_skater_07_skateboard
- `ambient_skater_08`: new: ambient_skater_08_skateboard
- `ambient_skater_09`: new: ambient_skater_09_hair, ambient_skater_09_skateboard
- `ambient_skater_10`: new: ambient_skater_10_hair, ambient_skater_10_skateboard
- `ambient_skater_11`: new: ambient_skater_11_hair, ambient_skater_11_skateboard
- `ambient_skater_12`: new: ambient_skater_12_hair, ambient_skater_12_skateboard
- `big_black`: new: outfit (jeans_baggy_bigblack_LOD), big_black_skull_LOD, tshirt_bigblack_LOD
- `chris_cole`: new: outfit (jeans_slimfit_chriscole_LOD), chris_cole_hair_LOD, chris_chole_skateboard_LOD; already there: tshirt_loose02_slvs_nko_ccole_LOD
- `chris_haslam`: new: outfit (cords_slimfit_hip_chrishaslam_LOD), chris_haslam_hair_LOD, tshirt_chrishaslam_slvs_nko_LOD, chris_haslam_skateboard_LOD
- `colin_mckay`: new: outfit (jeans_lo_colinmckay_LOD), colin_mckay_hat_LOD, colin_mckay_eyelashes_LOD, tshirt_long_colinmckay_LOD, colin_mckay_skateboard_LOD
- `danny_way`: new: outfit (jeans_regular_lo_dannyway_LOD), dway_hair_LOD, dannyway_skateboard_LOD; already there: tshirt_loose_slvs_nko_dannyway_LOD
- `dennis_busenitz`: new: outfit (workpants_baggy_hip_dbusenitz_LOD), dennis_hair_LOD, hoodie_down_dbusenitz_LOD, dennis_busenitz_skateboard_LOD
- `ip_eric`: new: outfit (clothes_fused_eric_LOD), eric_hair_LOD, shirt_buttonup_slvl_fc_eric_LOD, ip_eric_skateboard_LOD
- `ip_fabio`: new: outfit (cuff_fabio_jeans_baggy_hip_LOD), fabio_hair_LOD, jersey_basketball_fabio_LOD, ip_fabio_skateboard_LOD
- `ip_freeway`: new: slappy_skateboard_LOD, freeway_beard_LOD, outfit (cuff_workpants_freeway_LOD), mack_jacket_slvl_fc_freeway_LOD
- `ip_joel`: new: outfit (cuff_khaki_pants_slimfit_joel_LOD), joel_hair_LOD, john_rattray_skateboard_LOD; already there: tshirt_long_slvs_ip_joel_LOD
- `ip_mike1`: new: outfit (cuff_jeans_slimfit_hip_mike_LOD), mike_hair_LOD, Mike1_skateboard_LOD; already there: hoodie_down_pky_zpx_mike_LOD
- `ip_sammy`: new: outfit (cuff_denim_tight_lo_ipSammy_LOD), sammy_hair_LOD, tshirt_loose_slvs_nko_fml_sammy_LOD, sammy_skateboard_LOD
- `ip_seb`: new: outfit (cuff_jeans_regular_hip_seb_LOD), hoodie_down_seb_LOD
- `ip_shingo`: new: outfit (cuff_jeans_slimfit_shingo_LOD), shingo_hair_LOD, tshirt_loose02_slvs_nko_shingo_LOD, shingo_skateboard_LOD
- `ip_slappy`: new: slappy_eyelashes, outfit (ip_slappy_legs_LOD); already there: slappy_skateboard_LOD, ss_button_ip_slappy_LOD
- `jason_dill`: new: outfit (jeans_hip_jasondill_LOD), jason_dill_hair_LOD, jason_dill_skateboard_LOD
- `jerry_hsu`: new: jerry_hsu_skateboard_LOD, jerry_hsu_hair_LOD, outfit (jeans_slimfit_jerryhsu_LOD), cardigan_jerryhsu_LOD
- `john_rattray`: new: outfit (cords_slimfit_hip_johnrattray_LOD), john_rattray_hair_LOD, hoodie_down_johnrattray_LOD; already there: john_rattray_skateboard_LOD
- `mark_gonzales`: new: outfit (clothes_fused_markgonzales_LOD), gonzales_hair_LOD, shirt_buttonup_markgonzales_LOD, tie_markgonzales_LOD, mark_gonzalez_skateboard_LOD
- `mike_carroll`: new: outfit (cords_regular_hip_mcarroll_LOD), mike_hair_LOD, tshirt_loose_slvs_nko_mcarroll_LOD, Mike_carroll_skateboard_LOD
- `pat_duffy`: new: pat_duffy_skateboard_LOD, pat_duffy_hair_LOD, outfit (pat_duffy_legs_LOD), tshirt_patduffy_LOD_new
- `paul_rodriguez`: new: outfit (paul_rodriguez_legs_LOD), paul_rodriguez_hair_LOD, tshirt_long_paulrodriguez_LOD, paul_rodriquez_skateboard_LOD
- `photographer_mike`: new: mike_hair_LOD, outfit (photo_mike_clothes); already there: hoodie_down_pky_zpx_mike_LOD
- `pj_ladd`: new: outfit (pj_ladd_clothing_LOD), pj_ladd_eyelashes, pj_ladd_skateboard_LOD; already there: tshirt_long_slvs_nko_PJ_LOD
- `rhyan_gallant`: new: outfit (rhyan_gallant_legs_LOD), rhyan_gallant_eyelashes, rhyan_gallant_skateboard_LOD; already there: tshirt_long_ryangallant_LOD
- `rob_dyrdek`: new: outfit (rob_dyrdek_legs), rob_dyrdek_eyelashes, rob_dyrdek_skateboard_LOD; already there: tshirt_long_robdrydek_LOD
- `ryan_smith`: new: outfit (ryan_smith_legs_LOD), ryan_smith_hair_LOD, tshirt_collared_slvl_ryansmith_LOD, ryan_smith_skateboard_LOD
- `terry_kennedy`: new: terry_kennedy_skateboard_LOD, terry_kennedy_hair_LOD, outfit (terry_kennedy_pants_LOD); already there: tshirt_terryK_slvs_nko_LOD
- `tutorial_skater`: new: outfit (cjeans_slimfit_LOD); already there: tutorial_skater_skateboard_LOD, tutorial_skater_skull_LOD, hero_loose02_slvs_nko_LOD
