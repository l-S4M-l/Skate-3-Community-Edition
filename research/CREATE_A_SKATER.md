# Create-A-Skater (Edit Skaters > Edit Skater), TU3 FrontEndState_CaC

Date: 2026-10-31. Goal (user): implement all of Edit Skater 1:1. Labels: **V** verified in TU3 code / data, **I** inferred,
**HOST** a port stand-in. Image: `private/menu/tu3-mapped.bin` (base 0x82000000). Decompiles: a copy of the partial-symbol DB
(`research/private/tu3/symbols/sk83_tu3-cas.i64`, scripts `cas_dump.py` / `cas_dump2.py`, output `cas*/`); the supplied
struct/enum types are from another build and misname fields, so `this` is retyped to `char *` (`cas_dump2.py`) and offsets are
mapped by hand (below). Working notes / generated tables: `research/private/cas/` (ctor stores, option table, decompile
extracts). Data export: `tools/cas/cas_export.py` -> `private/menu/cas/`.
The measurements quoted below as foreign_cosmetics_tests / data test "INFO ..." (and SKATE3_MARQUEE_BOARD_DUMP) checked nothing and were taken out on
2026-12-29; to measure again: `git show 29d1c70f:assets/tests/foreign_cosmetics_tests.cpp`.

## Front-end state (V)

- `Sk8::FE::FrontEndState_CaC`: vtable 0x82303940 (OnEnter 0x825FB0F8, OnUpdate 0x825FBAE8, OnLeave 0x825FB1D0, ReceiveInput
  0x825FC7E8, OnMenuSelect 0x825FE3C0, OnMenuHilight 0x825FEDB8), ctor 0x825F4B98 (builds the option table), SetScreenState
  0x82600AF8, PushScreenState 0x82600780, PopToScreenState 0x82600820, PopScreenState 0x826008C0, back 0x825FC768 (stack of
  one -> Finish 0x82603290, else pop), CAC_OnThumbnailSelect 0x825FD9F0.
- Natives: GameCmdTranslator::Initialize 0x825A3070 registers the `CAC_*` set (handler names there are shifted by one; the
  addresses that answer each name are in research/private/cas). GetNumItems 0x825A7308, GetTitleText 0x825A7190 (menu 10 ->
  the option's title, menu 30 on a deck -> ID_CUSTOM_EDITDECK, else the menu record's title), GetFilterText "#",
  GetInfoPanelType 0x825A74F0 (banner state 1 "petes", 2 "blurb", Merchandise: thumbnails -> part status / remove "blurb",
  else "noblurb"), IsPartNew 0x825A7600 (NewFilter), GetBannerType 0x825A7988 (0 slappys, 1 petes, else none),
  ButtonHelpTextA 0x825A7A08 (record c: 0 "#", 1 ID_COMMON_SELECT except the main menu's truck / wheel rows, 2
  ID_COMMON_ACCEPT), ButtonHelpTextB 0x825A7B28 (record d: 0 "#", 1 ID_CAC_EXIT, 2 ID_COMMON_BACK, 3
  ID_CAC_CHANGE_GRAPHIC), GetReceiptBalance "", GetColours 0x825A77D8 (3 floats per colour, the cac_colour swatch).
- Option table (this+64, 48 bytes each: title, description, sub-menu, filter object, item type, morph key, camera key, body
  key): 115 options; menu records 0x8302FA10 + 48 m (name, title, movie layout = SetState value, banner, A-text c, B-type d,
  current index +24, window +28, options vector +32), 37 menus, static option lists at 0x83026778 (12 ints per menu, -1
  terminated). Both tables are compiled into `assets/src/create_skater.cpp` (generated from the image).
- Menus: 0 Shops, 1 Merchandise, 2 Accessories (Glasses, Wrist, Necklaces, Rings), 3 Skateboards (Decks, Trucks, Wheels),
  4/5 upper / lower tattoo regions, 6 tattoo categories (dynamic 21+i), 7/8 tattoo adjust, 9 Piercings (not reachable in
  retail), 10 part thumbnails, 11 tattoo thumbnails, 12 graphic categories, 13/14 brand / team graphics, 15 Edit Skater
  (Body Mods, Merchandise, Edit Style, Trucks, Wheels), 16 Edit Style (4 gestures, Stance, Style, Posture), 17 Body Mods
  (Gender, Skin, Hair, Body Shape, Facial Presets, Face Modification, Facial Hair (male only), Upper / Lower Body Tattoo),
  18 Skin, 19 Body Shape, 20 Hair, 21 Facial Hair, 22 Face Modification (Eyes, Brow, Nose, Jaw, Mouth, Chin), 23..28 their
  sliders, 29 Facial Presets, 30 Edit Clothing (Color / Style / graphic rows, dynamic), 31 Filters, 32 Brand filters,
  33 shirt graphic location, 34..36 shirt / board / hat graphic adjust. Movie layouts: 0 list, 1 thumbs, 2 style, 3 morph,
  4 scale, 5 tattoo, 6 thumbscustom; movie SetState 50 UpdateItemValue, 52 UpdateWallet, 53 UpdateThumbnailIcon.
- Value rows (ReceiveInput, left / right): trucks / wheels +-0.1 clamped 0..1 (labels < 0.35 loose / soft, <= 0.75 medium,
  else tight / hard; integer value round(v*10)); gestures cycle the unlocked list (37 gestures, table this+6192: name key +
  animation key); posture / style 0..3 wrap; stance toggles; hair / facial hair / brow style cycle the filtered part list
  (bald = remove for males); presets cycle cac_presets of the gender; wear style cycles alternates; colour rows step the zone's
  colours clamped (not wrapped). Morph rows (OnUpdate): held stick X / D-pad past cac_fe_morph_settings threshold 0.1 move the
  normalized value by 0.01 per 60 Hz tick, clamp 0..1, ApplyMorph; Body Shape Size drives fat above 0.5 and thin below
  (0x825FB5B8). LT / RT turn the skater (sub_82536818). Part thumbnails preview the highlighted part on the 32nd tick
  (the dT 16 sum passes 500). Timing: "Input timing" below.
- Labels: HALifyString = upper case, spaces to underscores: ID_CAC_HAIRSTYLE_<HairStyle>, ID_CAC_FACIAL_HAIR_<style>,
  ID_CAC_EYEBROW_<style>, ID_CAC_SKINTONE_<SkinNormal>, ID_CAC_WEAR_STYLE_OPTION_<n>; gender row ID_CAC_CHOOSE_GENDER_MALE /
  FEMALE.

## Part database (V)

- TU3 CACPart (CACPart::SetUp 0x82DDE1B8, raw record from 0): u64 model +0, u64 material +8, u32 cost +16, five float4
  (StampBorderConstraint, StampUVConstraintQ1..Q4) +20..+99, u8 ComponentType +100 then nine u8 flags (case-insensitive
  alphabetical: IsColourizable, IsDefault, IsDefaultWearStyle, IsLayeredType, IsLogoable, IsNecklaceRemoved, IsSkinned,
  IsTattooViewingChoice, IsUsedInGame; 0xFF missing), 44 u16 string ids (alphabetical, AlternateMaterialName ..
  WearStyle; 0xFFFF missing). CACPart pointer offsets: +32 slot, +36..+68 flags, +72 + 4 k string field k. Checked against
  GetThumbnailPath (Gender +124, MaterialVariantName +176, ModelName +180), the hair lookup (HairStyle +140) and skin tone
  (SkinNormal +208).
- Source (corrected 2026-11-11, research/CAS_PART_TABLE.md): TU3 reads the part table from the binary
  content/createacharacter.big recipe/createacharacter/cas_db_*.recipe (CACPartDB::Initialize 0x82DDC668: the character-recipe
  schema, then a string container and 4593 RawPartDataV6 records, sorted by slot then model / material id descending, then
  the part hacks sub_82DDD2F8). The authored .xml twin (comp -> mod -> lod 0 matvar = 4595 rows; model `ud` + material `ud`
  fields) has two more rows TU3 has no part for (pedestrian_low materials: the white "Stripes" jacket bug), authoring order,
  and "on" / "off" / "no" where the table has "1" / "0". The port reads the .recipe (PartDb::load_recipe); the .xml rows
  (PartDb::load(CasDb)) are the fallback and the comparison in cas_dlc_tests.
- Thumbnails: `fe\cas\<gender>\<slot>\<ModelName>_<MaterialVariantName>` lower case (feet use the skater's gender), from
  big/fedynamic.big (2099 RX2, uniform size); `fe\cas\general\remove` for the remove entry; tattoos `fe\cas\tattoo\`, logos
  `fe/cas/logos/logo_object_<name>`.
- DLC (2026-11-03, R; `assets/cas_sources.hpp`, side-session notes `cas-dlc.md`): the DLC packs ship cumulative copies of the
  database (`cas_db_xfd1ca62f_010` Danny Way, `_012` After Dark, `_015` Skate.Create; 5096 parts, a strict superset of `_000`) plus
  their part RX2s, textures, `data/fe/cas` thumbnails and English strings. TU3 globs `cas_db*.recipe` over every device and loads
  the newest (sub_8257F9B8); GetParts hides a part whose DlcID names a version no mounted file has (sub_825806C8: DlcID 1 and 4,
  72 parts, are never shown). The viewer builds PartDb from that XML at runtime (equal to parts.txt row for row for `_000`), reads
  parts / textures / thumbnails from base + DLC bigs and chains the packs' strings after the base localization.
- PORT POLICY (not retail): the promotion-code items (Dr Pepper Cans hat and tees, Window Shades / Robot glasses, EA caps,
  Kensington socks, Planet Earth deck, the Emerica / etnies promo shoes) are always unlocked: `assets/cas_unlock_policy.hpp`.

## Filters (V, vtables 0x82304308..0x82304710)

GetParts (CASSimManager 0x825368A8): parts of every slot the filter affects (AffectsSlot = slot test), skip DLC parts not
owned, Accept, skip IsUsedInGame, then PruneWearStyles. UpdatePartsList (0x82603480) ANDs the option filter, the gender filter
(Male Parts = not female, Female Parts = not male), Special Filter (0x825F33A0: hide cac_throwback_pack_inventory /
cac_dlc_first_gear_pack_inventory unless granted as CLOTHING_SPONSOR or CLOTHING_UNLOCK), Hidden When Locked (0x825F35A8,
cac_hidden_unlocks: CLOTHING_SPONSOR cac_promo_drpepper1, cac_promo_ps3_invite; the port grants these two by PORT POLICY) and
the Filters menu choice. Unlock = UnlockablesBackEndCore::IsUnlocked 0x82503AE0 (category, FNV-1 of the name; the save's
grants or a DLC .unlock file's). Slot filters accept IsUsedInGame unset; TShirts = TopType tshirt /
ls_tshirt; Button Shirts / Hoodies / Jackets / Sweaters = TopType buttonshirt / hoody / jacket / sweater; Socks = SockStyle !=
tiny; Hair Style = HairModelType full; Eyebrow / Facial Hair Style = heads matching the current head's Gender, SkinTone,
HairlineShadowColour / Style and FacialHairStyle (brow) or EyebrowStyle (facial hair), males never style7; piercings by
Location; New / Owned / Locked / DLC / brand (ManufacturerID == sponsor) as named.

## Cameras, bodies, colours, morphs, presets (V data, cac_* collections)

- cac_camera (47): position, look-at point (both get the set offset 0x830B7D10 = (0, 200, 0), static init 0x82F728B0,
  in CasCamera::SetTargetState 0x82531868; the cac_body position gets it too), a third value, FOV, shadow settings; the option table's camera key selects one
  (hat, chest, legs, feet, face, wrist_left, skateboard, skatetruck, skatewheel, body, head, eyes, brow, nose, jaw, mouth,
  chin, tattoo regions, custom shirt locations; default / standing elsewhere). cac_body (69): the pose (CAS_Stand, ...),
  position -1, 0, -7.05 and turn (Hash_4591287983616615; standing / front 260, left_arm 181.9, ...) of the skater in the set.
  Port: the deck viewer turns the skater by (turn - 260) degrees for the current body key on top of LT / RT (the sign
  checked by the left-arm tattoo screen showing that arm; HOST: no blend between bodies).
- cac_colour (56, family = parent default_<zone>): swatch RGBA, base RGB, highlight RGB, value string (e.g. skin light /
  dark), sort order. cac_colour_zone (11): COLOURIZED_SLOT and default colour.
- cac_morph_params (20): zone, target order, target name (fat, thin, local_*), range 0..0.5 default 0.25. 
- cac_presets: per gender ID_CAC_PRESET_NN, eye / skin colour refs and normalized morph values. The Facial Presets row
  (ReceiveInput, R) uses the leaf presets (GetCollections): the number Hash_0DF636FBCE4D41B0 moves by +-1 clamped to 0..the
  gender's highest (no wrap); 0 (custom) calls RestoreToLastUndoPoint (parts and colours; morphs stay); otherwise
  sub_82604208 applies Hash_9FC1E6E6BACC7ECB morphs except global_fat / global_thin, then SetColourForZone for every
  Hash_08C2C7A755AF4140 (cac_colour_zone, cac_colour) pair (eye colour swaps the eye part, skin re-tones).

## Colours (V)

- COLOURIZED_SLOT 0..12 (13 slots): 0 hat, 1 hair, 2 skin (head), 3 skin2 (arms), 4 skin3 (legs), 5 skin4 (bare torso), 6 eye,
  7 eyebrow, 8 facial hair, 9 top, 10 sock, 11 skateboard, 12 bottom. GetColourZoneForComponent 0x82541310 maps 3..5 to the
  skin zone 2; cac_colour_zone gives each zone its default colour (Hash_74DF44D2C52AFC68, e.g. red_clothing) and colour family
  (Hash_9EE25A772ECA5BD4). GetColourForZone 0x825388B8: the record's colour, else the zone default.
- SetColourForZone 0x82538060: eye (6) swaps the eye part (CACPartDB::GetAlternateEyeColourPartID 0x82DDC078: the first Organ
  part of the current Gender whose EyeColour string = the colour's value string); skateboard (11) installs
  GetAlternateBoardColourPartID 0x82DDC160 (the first SkateBoard part with IsLogoable set, IsUsedInGame clear and DeckColour =
  the value string; kInvalidPartID when none); every other zone calls Customizations::SetColourization(base, highlight, part).
  Hair (1) also sets key 8 (facial hair) with no part.
- The parts a colour tints (the record's apply-to parts the recipe's rgb blocks carry): CASAssembler::CorrectColours 0x8253FFA8
  and CorrectHair 0x82540538 (SetCustomColourApplyToPartID 0x82DDFBB0): 1 the hair part; 2 / 3 / 4 the head / arms / legs
  unconditionally; 5 the outer torso if IsSkinned (+60), else the inner torso if IsSkinned; 9 the outer torso if IsColourizable
  (+36) and not IsSkinned; 10 socks, 12 pants, 0 hat if IsColourizable. (CASPlayerInitializer::GetPartIDForColourSlot 0x8253D110,
  used when a player loads, also requires IsColourizable on hair / head / arms / legs - which only 4 female hair parts have; the
  default recipe's blocks match CorrectColours, so the port uses that.) Data check: the default skater's recipe blocks 1/2/3 =
  hair / head / arms with medium_brown_hair / skin_light_2 base and highlight.
- Render: i_modulateColor1 = cac_colour base (Hash_97462E6ABC78A423), i_modulateColor2 = highlight (Hash_BC3B0D9B2DB64358)
  (I: same-name binding as Skate 2; the default recipe's base / highlight equal the instance_modulate_colors the default banks
  carry). Parts without a colour take white.
- HOST (2026-11-28): hex colours (`#RRGGBB` record colours, Hue / Saturation / Brightness / Colour Code rows), every item
  recolourable (an item without a colour mask is tinted whole on the GPU, host colour slots 13..20) and recolours drawn in place
  without a rebuild: research/modding/CUSTOM_COSMETICS.md "Recolouring and hex colours".
- Port: CasSession::set_colour (SetColourForZone part swaps), colour_target / zone_colour (CorrectColours), profile `tint
  <slot> base highlight` lines; tools/cas/cas_build.py writes them into each part's native profile and the GLB base factor.

## Native shading for every part (HOST pipeline, V against the shipped banks)

Each CAS model's RX2 names its shader (`character.<variant>`); VLT `material_character <variant>` gives the effect and m_params
(as tools/export_character_inputs.py does for the default skater). 12 effects occur over the CAS models: cac_cloth, cac_face,
cac_hair, cacstamp_shift, cacstamp_skin, defaultcharacter (the default skater's) plus cac_alpha, cac_cloth_ropa, cacstamp_cloth,
cac_hair_ropa, character_skin, cacstamp_cloth_ropa (livingworld_stamp on one model is left out). tools/generate_character_shader.py
`--extra-programs ... --programs-meta private/character-native-programs.json` translates all 12 (the 6 existing programs are
byte-identical, the default sidecar regenerates byte-identical); cas_build.py `part_profiles` makes a bank per selected part with
generate_character_shader.make_bank and the part's decoded textures. Rebuilding the default skater's 10 parts this way reproduces
private/character-native.s3matx bit for bit (banks and textures).

## Stamps: tattoos, brand / team graphics (V unless marked; full spec with addresses in the side-session notes `cas-stamps-spec.md`)

- Data: stamps are the Misc-slot parts (440: 170 tattoos with TattooCategory 1..3, the rest logo_object graphics).
  sub_8253E4D8(brand, team, tattoo, category) walks GetParts(10) by MaterialVariantName: RemovePlaceholderStamps 0x8253EC90
  drops "logoEmpty"; "logo_" only in brand lists, "team_logo_" only in team lists; tattoo lists keep TattooCategory = the
  category's number (Hash_C283F7484D8204B6), or no category when the category's Hash_4E26F3294AAED961 is set (category1);
  other lists drop "tattoo_"; "team_brand_logo_" never. Brand list sorted by MaterialVariantName (comparator 0x82535188);
  tattoo list gets the remove placeholder first. Thumbnails "fe/cas/logos/logo_object_%s" (0x8223AE60); descriptions: tattoo
  -> ID_CAC_PART_<MODEL>_<VARIANT> (sub_8253DEA0), brand / team -> ID_CUSTOM_LOGO for every entry (0x825FF160 quirk).
- Record (Customizations +23780): one stamp per KEY (0 hat, 1 shirt, 2 board, 3 upper tattoo, 4 lower tattoo; path =
  MaterialVariantName, the Misc material id, the target part), and per ZONE SLOT (0 shirt, 1 upper, 2 lower, 3 board, 4 hat)
  a location (-1 none) and a placement {Rotate, Scale, TranslateX, TranslateY}; isTopless while no outer torso is worn.
  Correct's tail 0x8253F9D0 drops keys 0..2 whose part is missing or not IsLogoable. Default placements per region
  [male, female] at 0x830442B8, location -> region tables 0x83044438.., cameras / bodies per location 0x83044528.. /
  0x830445C8.. (all in assets/src/create_skater.cpp).
- Flows: Body Mods > Upper / Lower Body Tattoo (menus 4 / 5) -> region (a placed tattoo asks ID_CAC_*_TATTOO_CHANGE_
  CONFIRMATION) -> sets zone, location, sentinel {0, 1, -1, -1}, camera / body, takes the shirt off (saving its graphic) or
  swaps the pants for the white retro shorts (the Tattoo Pants filters match no part, so the fallback ids) -> categories (6)
  -> tattoos (11): placeholder removes, else ApplyStamp -> table default -> adjust 7 / 8. Edit Clothing (30) on an
  IsLogoable part: 100 (shirt) -> location (33, table default) -> 12, or 103 -> 12; 101 / 102 -> brand / team (13 / 14) ->
  ApplyStamp -> adjust 34 / 35 / 36 (board / hat take location 0 and the default there); 104 removes. Adjust screens: A
  keeps (Merchandise; tattoos: Body Mods with shirt / pants back), B back to the list, key 4 (Y, the movie's "Reset") table
  default, key 5 (X) shirt / pants toggle (the spec's X / Y labels were swapped; the host maps Y -> 4, X -> 5); per frame LB - RB rotate x0.01, L-stick Y scale x-0.1 (max 15), R-stick translate x-0.005 / x0.005, then the fit
  test (the stamp's StampBorderConstraint corners, through the inverse of the transform below, inside the part's
  StampUVConstraintQn rectangle) with the translation pushed back (+0.001) and Scale grown x1.001 until it fits (I: the
  push-back's sign bookkeeping).
- Render: CharacterEntity::CreateCopyFromComponents 0x82C25AE0 gives the stamped part the stamp material's "decal" texture
  (i_decal); the cacstamp vertex programs compute the decal coordinate from the second UV set with i_customGraphic (c190 /
  c191, a 2 x 3 affine). SkaterPresEntity 0x82784B88 stores each zone's placement and builds it with 0x82C2E3A8, run
  concretely (research/private/tu3/vmx_run.py, with the rw swizzle table its static initializer 0x82F83480 fills):
  U = s (cos r u - sin r v) + 0.5, V = 2 s (sin r u + cos r v) + 0.5 with u = x + tx - 0.5, v = y + ty - 0.5 (matches the
  game function to 1e-6 over varied inputs). Port: as TU3, the part's i_decal is the stamp sheet itself and the decal
  coordinate is i_customGraphic x the second UV. The cacstamp pixel programs sample i_decal at interpolant o0.zw (all four
  translated programs), so map.frag puts the mapped coordinate there for a stamped part (bank word 12 = zone slot + 1),
  clamped half a texel inside the sheet (so outside the stamp the sheet's edge texels repeat; a retail sheet's are clear at every
  mip). A player's own picture (Custom Logos, bank word 13) is clear only in its 2-texel mip 0 border, and the renderer's blitted
  mips average that into the picture's edge colours: a minified fetch (a grazing angle, a small stamp) smeared them over the part
  (user 2026-12-10: streaks down a shirt's sides, a cross over the back when small). HOST: map.frag fetches such a picture as clear
  outside its 0..1 square (s3_host_stamp_outside / s3_stamp_texel), as assets::cas_tattoo_chart already samples the other tattoos.
  The map comes from the frame (FrameParams::cas_graphics, which the set fills from
  the record every frame, so the adjust screens move / scale / rotate it live with no rebuild) or, outside the set, from the
  bank (words 20..25, the placement it was built with; tools/cas/cas_build.py custom_graphic). Choosing another stamp still
  rebuilds (a new texture), as TU3 loads its sheet.
- Gameplay D-pad gestures (side-session notes `cas-gameplay-gestures.md`): the record's four ids {Up, Down, Left, Right}
  (+8220..+8232) reach CharacterGesture::Update 0x82BAA320 through ISkaterAnim +56; the port already has the node
  (animation/host/src/motion/gesture.cpp, B_GSTR_<NAME>_<BOTH|RIGHT|LEFT>_<INTO|CYC|OUT> from OnBoard.abin) and the D-pad intents,
  and now feeds the selections from the record (GraphSkater::set_gesture_selections) with force_brake_bypass true
  (sub_82594AA8: no FE state 55 / 27 in play). The Down slot scatters pedestrians for 180 s in TU3 (Living World, not ported).
- Shaders: cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a) (the tattoo sheets are opaque, ink on white);
  cacstamp_cloth / cacstamp_shift blend lerp(base, decal.rgb, decal.a) (logo sheets have transparent edges); so the bake
  repeats the sheet's edge texels outside the stamp (I: a clamped sampler), which is neutral for both. The held deck is
  the viewer's articulated retail board (private/retail-board/board.s3skater) dressed with the build's Retail_SkateBoard
  bank; tools/retail_board_export.py now also exports the deck's second UV so its graphic lands (both deck models share the
  primary UV layout; only skateboard_stampable has the stamp chart).

## Gestures, posture, gender in the set (V / I)

- PlayGestureAnimation 0x82604AD0 runs from OnMenuHilight on the four gesture rows and when a row's gesture changes. The clips
  are data/anim/cac_<gender>_<gesture>.abin in miscload.big (CAC hierarchy, 131 bones; bones 0..65 have CAS_STAND's parents);
  the shipped axe files have no clip (nothing plays). Three of the port's table clip names were wrong (getouttheway,
  getoutahere, thumbsdown). Port: tools/cas/bake_gestures.py bakes them to CASC clips; the deck viewer plays one once over the
  CAS_Stand loop, then the loop resumes (HOST: switched, not blended). The gesture clips animate SKATEBOARD_ROOT but park it
  at a fixed (0.651, -1.0, 0) in the CAC frame in every frame (the cac_viewer banks' parked board track), a metre under the
  floor, so the held deck leaves view while a gesture plays and returns with the loop (the port follows the authored track;
  I: TU3 shows the same).
- The set's waiting loop is cac_edit_<gender> CAS_STAND (Character::CASAnimationManager::LoadBaseAnims 82532E58 requests
  cac_edit_male / cac_edit_female), not cac_viewer_*: its right hand grips the held board and SKATEBOARD_ROOT is authored in
  the grip, so the deck is root x SKATEBOARD_ROOT global x inverse(board root bind) with no hand offset (Drifty's
  research/CREATE_A_CHARACTER_POSES_AND_FINGER_ANIMATION.md, merged from origin/main 0b5e024). The port bakes both with
  tools/cas/bake_cas_clip.py --bank-path <game>/data/anim/cac_edit_<gender>.abin (CASC v2, 66 bones); the earlier
  cac_viewer clip left the hand open beside a hand-tuned deck. Gestures (the same 66 CAC bones) and the posture poses
  layer over it; the cac_body turn and LT / RT turn the presentation root and the held deck together.
- Camera FOV: the cac_camera FOV is not a tan-lens angle. The native projection (827FFDD0..D8, 82802BDC..C84) scales y by
  1 / (fov radians x 2 / pi), so the host lens is 2 atan(fov / 90) (35 -> 42.5 deg); the per-menu shots used the raw value
  before and framed too tight (the "face-high" close-ups).
- Twist / helper joints: the CAS clips animate bones 0..65 only; the sleeves and shoulders of the clothing skin to the
  presentation helper joints (LeftArmTwist, RightArmTwist, ...), which TU3 derives every frame from their drivers (82474A80,
  the same pass the gameplay skater uses). The viewer runs that pass on the CAS pose too (drivers' local rotations from the
  CAS globals); copying the arm matrix rigidly instead made a pose-dependent flap on the Customizable Tee's sleeve.
- Posture: sub_82539688 maps record posture (+8216) 1 / 2 / 3 / other to cac_posture posture_stiff / posture_slouch / posture_buff
  / posture_normal and posts it to the CAS skater (message 32 with the body key). cac_posture names CAS_Stand_Stiff / _Slouch /
  _Buff: whole 501-frame waiting loops in the same cac_edit_<gender> bank (CAS_STAND_STIFF / _SLOUCH / _BUFF), each with its
  own held-board grip. Port: the set swaps the loop live (tools/cas/bake_cas_clip.py --clip CAS_STAND_<V> ->
  private/cas/cas_edit_<gender>_<stiff|slouch|buff>.clip). The earlier port layered the gesture files' POSTURE_*_POSE over
  CAS_STAND, which pulled the hand off the board (the user saw it with Hunched); those poses now apply over a gesture only (I).
- Camera: a new state's cac_camera cuts (the user: retail snaps between menus; the earlier 5% per frame blend was a guess).
- Female records show cac_viewer_female's CAS_STAND (pose + loop baked like the male's). The female heads carry a second
  material loop with one fixed material ("lambert1") and global_ethnicity_* morph targets: TU3 names neither a material for that
  loop nor any ethnicity morph (no such string in the image), so cas_build.py passes the fixed material and leaves those morphs
  at 0.

## Brand filters (menu 32) (V)

The FE ctor fills +6128 with AttribSysUtils::GetCollections(sponsor) 0x828DA0D8: the LEAF sponsor collections (a set difference
of keys minus parent keys), sorted by 64-bit collection key (96 brands; default / misc / truck / shoe / wheel / board drop out).
GetNumItems 0x825A7308 (menu 32: that list), GetItemText 0x825FF018 (menu 32: the sponsor's halId), OnMenuSelect 0x825FE4EC (the
brand filter object +5260 takes the sponsor key and the part-string index of its name, becomes the Filters choice, then
PopToScreenState(10)); the filter accepts parts whose ManufacturerID equals that name. GetSponsorLogoFileName 0x825FFA38
(menu 10, not the remove entry): the part's ManufacturerID ("no_brand" when empty) -> sub_82604070, the first brand of that
list whose name field equals it (case-sensitive) -> its logo path field (Hash_FF4850A86FD9E4C9,
"fe\source\images\sponsor_logos\<x>"), else "no_image". The host loads those RX2s (work/retail-ui/authored/source/images/
sponsor_logos, all 96 present) into two pooled UI slots. (I) Menus 31 / 32 are not reachable in
retail: no option has sub-menu 31, ReceiveInput has no key for it, and GetFilterText answers "#" (the filter tab stays hidden).

## The record in gameplay (V; trace in the side-session notes `cas-equipment-feed.md`)

- Records: 5 at 0x8309A800 + 23904 x slot; the CAS edits one in place (sub_825FAFF0 -> CASSimManager::Startup 0x82535D10);
  CACBackEnd::LoadData / SaveData 0x82519878 / 0x825199B8 persist them raw. A fresh record: CACRecord reset sub_82DDE700
  (stance 0, style 3, posture 0, male 1), then sub_82519538 / InitializePlayer 0x8253D470 set truck = wheel = 0.7.
- Character::PlayerLoaderImpl::ApplyPlayerAttributes 0x827D8450 is the only reader; it runs at game start, after
  Create-A-Skater exits (OnSimCharacterLoaded 0x827D8338) and on a difficulty change (sub_8260DE60). It copies into the
  player's Sk8::BE::PlayersBackEnd entry (global 0x83067068, 7 x 168 bytes from +16; the human player is index 0, I):
  truck (+8196) and wheel (+8200) unchanged to entry +144 / +148, stance as a regular flag (+8208 == 1) to +104, style raw
  to +108, male to +105, hat to +152.
- Physics: sub_82593640 (0x82593988 / 94) copies the entry's truck / wheel into AnimOut +10788 / +10792 and
  PhysicalPlayerHiLOD::ProcessAnimOut 0x82DB5BE0 into ProcessedPhysIn +2760 (truck tightness: SpeedWobble / steering tilt)
  / +2764 (wheel hardness: slide friction, straighten); an Actor with an AI controller (type != 4) uses 0.7 (0x821161AC).
  No clamp or remap on the way (the 0..1 clamp is the FE edit).
- Animation: Sk8::GetCACSettings 0x82590B50 (from Actor::Actor / Actor::Reload) -> SkaterAnim::Initialize 0x82B97E38:
  NaturalStance = (regular flag == 0), so record 1 = regular; for a custom skater style 0 = no style call, 1 Loose,
  2 Gonzo, 3 and above Aggressive (a pro takes its own name). Posture 1 / 2 / 3 -> 0 / 1 / 2 goes to SkaterAnim +15000
  (Initialize, and the live path sub_82B987A0 via the subobject at +14960, +40). Its consumer sub_82B984C8 (a virtual,
  vtable entry 0x8231E120) emits SetSQTById(min(+14992 + posture, +14996)) + AddSQT only while the byte at +15004 is set,
  and that byte is written only by the constructor 82B973C8 (0) and sub_82B984C8 itself (0): a scan of every D-form store
  at 14992..15004, of addi forming those addresses and of 64-bit stores finds no other writer, so the posture pose never
  applies in gameplay (V by scan; posture shows only on the CAS skater, message 32). The four gestures go to SkaterAnim
  +15228..+15240 (subobject +268..+280); their readers are a x33 field hash (82B98AA0) and a block copy (82BA9E20).
- Stance of a fresh record: the reset sub_82DDE700 stores 0 and nothing else writes record +8208 except the Edit Style
  toggle (ReceiveInput 0x825FD1C0..E8) and Unpack; GetStringValue 0x82600118 labels 0 ID_CAC_STANCE_GOOFY (0x822025A4) and
  1 ID_CAC_STANCE_REGULAR: a new TU3 record is goofy until edited.
- Port: main.cpp samples the session's record at spawn (each map load, so after Create-A-Skater and a reload): truck ->
  GraphSkater::set_truck_tightness (Processed2760), wheel -> Processed2764, and for a custom skater (not a pro from the
  picker) stance and style -> GraphSkater::set_customisation. HOST: only once a record has been saved (private/cas/
  record.txt); the port has no new-career flow, so without one the default skater keeps the old defaults. Record defaults
  follow a fresh TU3 record (goofy, style 3, truck = wheel = 0.7). Posture needs nothing in gameplay (above). Not ported:
  the live "Default" style call.

## Input timing, navigation, the exit popup (V; full trace in the side-session notes `cas-input-timing.md`)

- Tick: GameModule::Update 0x826D78B0 calls `FrontEndManager::Update(1666)` once per 60 Hz game tick, and
  StateManagerFrontEndBase::Update 0x82D0A158 calls every state's OnUpdate with the constant dT 16. Nothing in CaC's OnUpdate
  scales by time, so every held-input effect is a constant step per tick. Port: main.cpp runs `cas_analog` from a 1/60 s
  accumulator, and the `stick=` test hook counts ticks.
- Turn: LT / RT (byte / 255, no dead zone, used when >= 0.02) post cMsgPresCASCharacterRotate 0x9870ECF8. Its handler 0x8253B618
  adds `value * rate`, where the rate is cac_body `Hash_165367CDE7FF6727` (0.1 rad for every body). At full trigger that is
  6 rad/s. The port previously applied 0.05 per rendered frame.
- Adjust screens (menus 7 / 8 / 34..36): LB - RB times 0.01, L-stick Y times -0.1, R-stick X times -0.005, R-stick Y times
  0.005, once per tick, each gated on |v| > 0.01.
- Sticks: cXenonPadDevice::MapStateToButtons 0x8296D5F8 applies a radial dead zone,
  `s = m < 0.001 ? 0 : clamp((m - 0.25) * 1.4285715, 0, 1) / m`, to both sticks before any FE read. The port's version is
  PauseMenuHost::fe_stick.
- Navigation: input.cfg defines `AptUp = LStickU.repeat || DPadU.repeat` (likewise Down / Left / Right), each with its own pad
  record. cInputPad::Update 0x82966F30, once per tick, works as follows:
  - held is value > 0.5;
  - a change locks the record for 3 polls;
  - repeat pulses on the press poll, 24 polls later, then every 12.
  A / B / X / Y / shoulders / Start are pressed edges only. Port: PauseMenuHost::fe_directions, for every FE screen. HOST:
  the park editor's place mode keeps the stick for its cursor.
- Exit popup (Finish 0x82603290): an sPopupInfo with the constructor defaults (0x82D0B0B0), so mStyle 0 = popup/sk8popup.swf and
  mIsCancellable = 0. sk8popup's Refresh then adds no B Cancel button, only "A Select", and B does nothing. The port's
  ConfirmPopup::cancelable defaults to false. The body field is `wordWrap + multiline + autoSize 'center'` at width 500, so the
  sentence wraps onto two lines. The field is `createTextField('body', 1, 390, 100, 500, 1)`, and the movie spaces its picker
  by `maxscroll * bodyLineHeight`, so maxscroll counts wrapped lines against that 1 px height (retail's spacing fits two
  lines). Port (apt_script / apt_renderer):
  - script `wordWrap` and TextFormat `align` are instance state;
  - a wrapped autoSize field keeps its width;
  - maxscroll counts the wrapped lines.
  The movie's own dim ramps over 23 frames (intro). The user's side-by-side capture shows retail fully dimmed (141 -> 7) on the
  frame the port's ramp began. The port therefore runs the intro to IntroComplete within the popup's first update. I: the
  retail mechanism was not traced. Retail's final dim (about 7) is darker than the movie's 0xE5 alpha gives (about 14).
- APT instance names resolve without case: controls/highlight_category places `mArrowRight` and its script drives
  `mArrowright`. AptInstance::child falls back to a case-insensitive match, which brings back the Edit Style row arrows.
- A clip a script renamed is still found by its placement name (I, from retail). controls/image_renderer's Init sets
  `this.mRenderComponent._name` to its reserved image index each time it is initialised; Create-A-Skater's thumbnails run
  Destroy (DeleteThumbBrowser) and Init again on every visit. AptInstance keeps `placed_name_` as the last lookup fallback.
- Shadows in the set: each cac_camera's rendering collection (`Hash_241CC15BA939C1BA`: csm_cas_body by default, csm_cas_head /
  face / hat / ...). Details are in the side-session notes cas-set-rendering.md. The port loads them for location "cas"
  (retail_shadows.cpp) and switches on the camera (DebugViewer::set_shadow_collection).

## The skater from its parts (in place; 2026-11-01)

TU3 builds the CAS character from components (CharacterEntity::CreateCopyFromComponents 0x82C25AE0) and swaps parts on it
in place; the port did a Python rebuild (old project worker -> glTF -> tools/glb_to_skater.py, about 2 s) and then reloaded
the whole set with a new menu host. That reload was the freeze, it delayed and reordered the hover previews, and its
`open_cas` (crossbar toggled on, then `open_screen` making it play its leave) was the "test menu" flash.

The port now works as follows:
- **Reading the parts:** `assets/cas_parts.hpp` reads the part data straight from the game's
  `data/content/createacharacter.big`:
  - the cas_db recipe XML (`cas_db.cpp`: `<comp>/<mod>/<lod idx=0 arenaid>/<matinst>/<matvar>`, `<mat type>/<sp chn>`);
  - each part model's RX2 (`cas_part_geometry.cpp`: skin, bones, dense morph targets);
  - each material's texture RX2s, plus the per-part native bank (`cas_part_material.cpp`).
- **Assembling:** `tools/deck_viewer/cas_live_skater.hpp` caches parts, textures and banks for the process and assembles on
  a worker thread.
- **Showing:** `DebugViewer::replace_character` swaps the skater in the running scene (`DebugViewerOptions::live_character`):
  - It re-uploaded the set, board and skater with the pipelines reused. Since 2026-12-11 it replaces the skater's part of the
    upload alone and uploads only the textures that changed ("Item switch frame" below).
  - The new skin is renumbered onto the live joint table by name.
  - Joints the host has not posed ride on their parent.
- **Morphs:** a morph-only change sets the new positions at once (`set_character_positions`).
- **Gender switch:** this still reloads the set, because the set's animation and posture loops are per gender.
- **Opening:** `open_cas` opens Edit Skater with no crossbar (`PauseFrontEnd::open_screen_alone`).
- **Finish:** writes the player's skater from the same assembly (`save_skater_model` / `save_material_maps`).
- **No fallback (2026-11-11):** the Python build (`tools/cas/cas_build.py` through the old recomp project's venv) is no longer
  run. It only ran when the live builder was not ready, i.e. without createacharacter.big / db.big / shaders_final.big, which
  the Python build needed as well. Without the live builder Edit Skater now keeps the skater it entered with, releases its input
  and logs `CAS revision N not built`; Finish logs `CAS final build failed (no live builder ...)`.

## Runtime data (2026-11-11, branch cas-retail-direct)

Edit Skater and the Free Play skater picker read every input from the game's own files at run time. Nothing is converted
first. The table lists what replaced each converted file, the reader, and how it was checked against the file it replaces.

| Input | Read from (retail) | Reader | Replaces (converted, no longer read) | Check |
| --- | --- | --- | --- | --- |
| Attrib collections: the 18 classes of cas_export.py `CLASSES` (cac_* tables, sponsor, camera_shots) | `data/big/db.big` skaterschema + skatercollections vault, both summary reports for names | `assets/src/cas_attrib.cpp` `AttribDb::load(AttribDatabase)` | `private/menu/cas/attrib.txt` (cas_export.py from `private/mission-data/collections.jsonl`) | `skate3_cas_retail_tests`: 612 collections in vault order, all 612 named, 13,496 fields with identical text; 33 ms |
| Part database | `data/content/createacharacter.big` + DLC packs | `cas_sources.cpp` (unchanged); since 2026-11-11 the part table from the chosen `.recipe` (`PartDb::load_recipe`, research/CAS_PART_TABLE.md) | `private/menu/cas/parts.txt` fallback dropped: `ensure_loaded` fails without the cas_db | `memcard_save_tests` CasSession checks now run on the cas_db; `cas_dlc_tests` compares the `.recipe` table with the `.xml` rows |
| The set (DIST_CreateSakter) | `data/big/miscload.big` `data/content/world/models/DIST_CreateSakter.rx2` + `_Textures.rx2` | `assets/src/cas_set.cpp` `load_cas_set` (the water / sky-scenery reader `load_world_model_map`) | `private/cas/CreateSkater.skate` (pack_createskater.py) | `skate3_cas_retail_tests`: 7 materials (retail blocks, bindings, parameters), 17 textures (every texel of the RGBA decode), 170 vertices bit-identical, 309 indices; 13 ms |
| Waiting loop CAS_STAND, posture loops CAS_STAND_STIFF / _SLOUCH / _BUFF | `data/anim/cac_edit_<gender>.abin` (loose on the disc), else the same retail file under `--anim-assets` `private/stock/data/anim` | `tools/deck_viewer/cas_bank.hpp` `CasBank::clip` (skate3_anim_data `AnimationFrames`, new `PartCoverage::leading`) | `private/cas/cas_edit_<gender>[_<posture>].clip` (bake_cas_clip.py) | `skate3_cas_bank_tests`: 8 loops x 33,132 SQTs bit-identical, parents and bone names equal |
| Gestures | `miscload.big` `data/anim/gesture/cac_<gender>_<gesture>.abin` | `CasBank::clip` (the file's one clip, bound to CAC_MALE / CAC_FEMALE) | `private/menu/cas/gestures/*.clip` (+ the extracted `.abin`; bake_gestures.py) | 90 files, 88 with a clip (the two axe files have none, as before), 374,682 SQTs bit-identical |
| Posture poses (layered on a gesture) | `miscload.big` `cac_<gender>_wave.abin` POSTURE_STIFF_POSE / _SLOUCH_ / _BUFF_ | `CasBank::pose` | `private/menu/cas/gestures/posture_<gender>.casp` | 2 x 198 SQTs bit-identical |

Labels:
- RECOVERED: the data layouts (vault records, RX2 model / texture records, ABIN parts).
- HOST, kept for parity with the converted files (not TU3 behaviour):
  - Attrib value text. Numbers are Python repr, vectors comma joined, refs `class:KEY:name`. The readers parse this text, so
    it is rebuilt by cas_export.py's rules.
  - The set's placement. It moves from (-3.5, 200, -7) to the origin and turns 90 degrees about +Y.
  - The set's render-only collision (its visible triangles) and the converter's texture / material names.
  - Clip bones: the bakers' first 66 bones, with identity for bone 0 and for bones a clip does not animate.
- INFERRED: `PartCoverage::leading`. The CAS banks' clips have 16 parts against the hierarchy's 17. Hierarchy part 10 (12
  bones from bone 70) has no clip part, so clip parts 10..15 do not line up positionally. Decoding stops at the first part that
  does not line up. Bones 0..69 come from parts 0..8, as the reference decoder's positional placement gave them. TU3's
  part-id matching for the later parts is not traced (nothing reads those bones).

Choices:
- **Set frames.** The set keeps the packer's face-averaged normals and zero frames (`CasSetOptions::retail_frames = false`)
  so it looks as before. The packer decoded no RX2 frames, and the set never had a `.s3frames` sidecar. With `true` the
  environment.default / .decal / environmentsimple meshes take the RX2 frames a district reads. That is closer to TU3 but
  changes the set's shading: check it against retail footage before switching.
- **Set textures.** These are the stored originals (format and mips), like the world districts. With `--no-world-textures`
  they are the RGBA decode the packed file held. The captures below compare both.

Captures (2026-11-11). Setup:
- Two scratch copies of the playtest's `_internal` (the playtest itself untouched) under the session scratchpad, outside the
  repo tree, so no "skate 3 data" folder up the tree is found.
- "before" keeps the converted files and runs main's build (build-main, 8878408).
- "after" has `private/cas/{CreateSkater.skate, CreateSkater.source.json, *.clip, *.sqt}`, `private/menu/cas/{attrib.txt,
  parts.txt, gestures/}` removed (the playtest has no collections.jsonl) and runs this branch.
- Both use a copy of the playtest save, `--hidden --no-controller --mute-audio --menu-screen MyCareerTeam`, scripted
  `--menu-input`, and `--screenshot` (fixed 1/60 s scene steps).

Results (1600x900):

| Screen | Default (stored set textures) | `--no-world-textures` (RGBA, as packed) |
| --- | --- | --- |
| Edit Skater main (set, saved skater, held board, waiting loop) | 61.0% of pixels differ, max 57: the set's wall / floor texels (BCn decode + mips) and what shows through the translucent menu (panel: 1,055 px, max 3) | 0 of 1,440,000 differ |
| Body Mods > Body Shape (Size morph row) | 60.8%, max 57, the set | 0 differ |
| Merchandise > T-Shirts (part list, brand panel, hover preview built in place: revision 1) | 56.9%, max 7, the set | 0 differ |

- The "after" logs show CAS_ATTRIB (612 from `private\game-data\big/db.big`), CAS_SET (miscload.big, 0 unresolved slots),
  CAS_ANIM (the stock copy of cac_edit_male.abin) and `CAS showing revision N in place`.
- Every run shut down clean with 0 validation messages.
- Not covered: a morph value change. The scripted `pad=right/N` hold does not reach the morph rows, which read the left stick
  X or the held D-pad. The morph table itself is field-identical by test.

Game data lookup:
- The set and gestures come from `--game-data`'s miscload.big, else `assets::find_cas_game_file`.
- `find_cas_game_file` searches, in order: the folder of `--game-data`; the folder of the createacharacter.big in use;
  `private/game-data`, `../game_data[/data]` and `../data`; then `skate 3 data/game/data` up from the working folder.
- The playtest's `private/game-data` has no `anim/` folder, so it finds `cac_edit_<gender>.abin` in the installation's stock
  folder (`--anim-assets`). That copy is the same retail file, SHA-256 `9a0e7d01...` for the male bank (see
  CREATE_A_CHARACTER_POSES_AND_FINGER_ANIMATION.md).

Not changed here:
- The item thumbnails (`private/menu/cas/thumbs`, from fedynamic.big by cas_export.py). The cas-skater-photo session may move
  them.
- `private/cas/profile.txt` (cas_setup.py's default skater). It is used only when neither the save nor record.txt has a
  skater. CACRecord::Init's own defaults are not recovered.
- The offline scripts (cas_export.py, pack_createskater.py, bake_*.py, cas_build.py) remain in tools/cas. The runtime no
  longer needs their outputs.

## Undershirts (HOST, 2026-11-29; user: "the outtorsos in skate 3 that select a white undershirt that actually uses the same UVs as the normal shirts have a button that when clicked takes you to the normal tshirt select menu so you can pick the undershirt")

Labels: R recovered from the game's data (tests: cas_dlc_tests), V seen in the game (hidden runs), H host policy.

- R: the tops with an undershirt are the ones with `InnerCutTypeRequired`: the open jackets, zip hoodies and open shirts. 18 models in
  the cumulative DLC database (157 shop parts, 154 in the base game's): male "under open long sleeve" (12: flannel / flight / leather /
  track / vato jacket open, hoodie_zipup(_logoable)_male_open, shirt_ls_buttonup_male_open and _top_button_only,
  shortsleeve_buttonup_shirt_open_male, windbreaker_open / colourizable_open_male; 105 parts) and female "under shortsleeve" (6: flannel
  / leather / track / vato jacket open, hoodie_zipup(_logoable)_open_female; 52 parts). Every other top asks for none.
- R: the Assembler gives them the retail InnerTorso part of that cut (CASAssembler::Correct, `inner_required`; research/SAVE_RECIPE_REGEN.md
  4.4). The InnerTorso slot holds exactly two parts: male `shortsleeve_tshirt_medium_hem_inner_male` (model ae9ed937cdae2b01, material
  1e2a03e38817 "blinn91") and female `shortsleeve_tshirt_medium_inner_female` (99682ac8c94c94ac / 237903e38817), both `cac_cloth` with
  diffuse 19f703e38818 (the white), decal2 bc103e38818 and the model's own normal; 412 / 321 vertices, shader variant `cloth` (not
  `cloth_ropa`), with the per-vertex ROPA data present. The port never let a player pick one: the record's inner torso was only ever
  the default, derived each build.
- R/V: a T-shirt's picture fits that mesh. The T-shirts (`TopType` tshirt / ls_tshirt: 916 parts, 910 once the 6 colour-mask blanks
  (IsColourizable: the Customizable Tees) are left out = 478 different pictures; a wear style shares its material with the shirt) use the
  same channel set (diffuse, decal2, normal), and the mesh takes the picture as it is: the Trefoil Tee's logo and hem tag sit at the same
  place under a jacket as on the tee worn (side by side captures, male and female), the Example PBR Tee (a pack tee) too.
- H: an undershirt is one more InnerTorso part, the retail inner model with the T-shirt's material (`PartDb::add_undershirt_parts`, 478
  parts with the DLC data, 426 base, one per picture; called once after the last part is in, so a pack's tee gets one). The grid never
  lists an InnerTorso part, so nothing else sees them; the record, the profile save (SKATER.P ids), the readable record and the recipe
  builder carry it as any part (the recipe's InnerTorso list names it; TU3 itself would render it as it does any material). A top that
  needs no inner torso hides the record's inner torso and the choice stays for the next open jacket (`Assembler::correct` only
  derives, never overwrites, `Record::installed`). The inner torso is never cloth: `cas_live_skater.hpp` clears the ROPA flag for the
  InnerTorso slot (a `cac_cloth_ropa` T-shirt material would otherwise make the inner mesh cloth).
- H (UI): Edit Clothing (menu 30) gets the row **Undershirt** (option 120, `#Undershirt`) when the WORN style of the top needs one (the
  closed style of a jacket has no row; stepping the wear style row to the open one adds it). A opens the T-Shirts list (the normal
  grid, filter `f_tshirts`, its Filters / search) titled Undershirt: first entry the plain white undershirt (the list's remove entry
  slot, a round arrow; it puts the retail one back), then the T-shirt worn under the top (check mark, the highlight starts on it), then
  the rest. Highlighting an entry previews it under the top after 500 ms (`undershirt_preview`); A wears it and returns to Edit Clothing
  of the top (`CreateSkaterScreen::choose_undershirt`, `pop`: the top's own list gets its filter, title and highlight back); B backs
  out without a change. The colour-mask blanks are not offered (no colour row for them under the top).
- H (2026-11-29, user: "we are still missing the buttons on normal shirts n shi to take them off"): CASAssembler::IsNullablePartSlot
  0x82541008 has no OuterTorso, so TU3's top lists have no remove entry. The port's five top lists now do (create_skater.cpp,
  `nullable` in the part list): it takes the top off as `remove(outer_torso)` does for the tattoo flow's shirt toggle (the bare
  torso: the first IsSkinned OuterTorso of the gender in the arm's skin tone / body; Customizations isTopless; the shirt's graphic goes
  with the top; an open jacket's undershirt hides with it). Highlighting the entry previews the bare torso, and a top list opens on the
  worn top (not on the entry before it). The Pants list has it too (user: "pants do shoes dont"): R the part table has no Underwear part
  and the Leg parts (140: skin legs by length and skin tone) are only drawn under a pair of pants that names one (`LegModelRequired`;
  most pants have none and cover the legs), so removing the pants outright would leave no lower body; the entry puts on the white
  retro shorts (a0e50e9ccc8ba75b / 00000c7f03e38817 male, ddc34edd2879190d / 000023ad03e38817 female), which is what TU3 shows for the
  lower-body tattoo view (sub_825FB8C8, `toggle_pants`). Shoes have none.
- Fixed 2026-12-25: that view lost the colour picked for the pants, for good. The shorts start in their own colours (HOST, `wear` clears the
  colour of an item tinted whole, since 7cb391f3), and only the pants themselves were kept; `FeState::saved_pants_colour` keeps the colour
  too. Every way out goes through `toggle_pants` (B, A, X, pulled out, a screen opened anew: ink_menu). The top's colour was never lost.
- Not done: tinting the undershirt (the Colour rows still tint the top only); a long-sleeve T-shirt's picture lands on the short-sleeve
  mesh, so its sleeve part is not shown (the sleeves under a long-sleeve jacket are covered anyway).

## Multi-select rings and necklaces (HOST, 2026-11-29; user: "make so things like rings and necklaces can be multiselected and clicking a selected one just turns it off")

- R: the record holds one part per slot (`installed[slot]`, one id in SKATER.P), so TU3 wears one ring (Accessory) and one necklace
  (Jewellery) at a time. The piercing slot has no part in the shipped table and Edit Skater has no way to its menu: left out.
- H: `cac::multi_slot` (Accessory, Jewellery). `Record::extras[slot]` holds the others; `worn(slot)` = installed then extras,
  `set_worn` takes the first for installed (turning the first off promotes the next). SKATER.P keeps the first only; the readable record
  (`Record::save` / `load`, `extra<TAB>Slot<TAB>model<TAB>material` lines) keeps the rest, and `CasSession::ensure_loaded` applies them to a
  record read from the save only while record.txt's first part of that slot is the save's (another save's record.txt adds nothing).
  The teammates' records carry the first only. Skater setups (saved looks) carry the rest as a host text beside the CAC record
  (research/SKATER_SETUPS.md; added after the user found a swapped-in setup lost its stacked items; the stacked tattoos too).
- H: the built skater: `record_profile_text` writes one `select` line per part, the others under a part name of their own,
  `extra_slot_name(slot, k)` = "Accessory_1", "Jewellery_2" ...; each also gets the slot's `tint` line (one colour for all the rings / all
  the necklaces: colour slots 18 / 19). `CasLiveSkater` keeps a part's geometry per model and slot name (its material is named after the
  slot). Online looks take the lines as they are (names allow `_`). `corrected_record` drops the extras of a slot Correct emptied (a top with
  IsNecklaceRemoved takes every necklace off). `CasSession::built` wears a previewed ring / necklace with the others.
- H (UI): the Rings and Necklaces lists stay open and in order ("What is on comes first" below): A turns the highlighted item on (check mark) or off, the
  Remove Item entry takes off every one, the skater previews a highlighted item that is not worn (not the one just turned off), X opens
  Edit Clothing (the colour rows of the slot) and A there returns to the list with its camera / body; the button strip shows
  X Colour / A Toggle / B Back (`update_logo_footer`, as Custom Logos' X / Y).
- Checked: cas_dlc_tests (three rings / two necklaces in the built text, first off promotes the next, a top that takes the necklace off takes
  them all, a previewed ring joins the others, Finish + reload keeps them, another save's record.txt adds none); hidden runs: two rings and
  two necklaces on the hand / chest, one off with no preview of it, Remove Item, X then A back to the list.
- Not done: a colour per ring (one colour for the slot); piercings.

## Items from Skate 2 and Skate 1, and the Y filter (HOST, 2026-11-30; user: "make it implement all of the skate 2 and skate 1 make a filter popup that uses the same like bg that the settings page does that lets you toggle off types so you can just show skate 3/2/1 or only custom cosmetics make the filter show up when pressing Y on the controller")

Code: `assets/include/skate3/assets/foreign_cosmetics.hpp` + `assets/src/foreign_cosmetics.cpp`, `cosmetic_source.hpp`, `PartDb::add_foreign_parts` and
`CasSession::set_source` (create_skater.cpp), `CasLiveSkater::material` (tools/deck_viewer/cas_live_skater.hpp), the host's
`register_cas_filter_screen` (viewer/examples/pause_menu_host.hpp). Test: `skate3_foreign_cosmetics_tests`. Nothing is converted or copied: the
other game's `createacharacter.big` is read in place (an extracted folder or the disc image, the same inputs as the worlds: config.ini
`skate2_data` / `skate1_data`, env SKATE2_DATA / SKATE1_DATA).

- R (the bytes): **Skate 2's `data/content/createacharacter.big`** (BIGF, `Skate2Big`) holds the SAME database as Skate 3's:
  `data/content/recipe/createacharacter/cas_db_000.xml` (schema 6.0, `<ud n="cas">` attributes with Skate 3's names and values), part meshes
  `model/cas_db/<Slot>/0x<arena>.rx2`, textures `texture/0x<id>.rx2`, and the pictures of the lists in `data/fe/cas.big` under the names Skate 3's
  fedynamic.big uses (`data/fe/cas/<gender>/<slot>/<model>_<variant>.rx2`). 430 models, 3234 materials. The part meshes are the same RW4
  (`read_cas_part_geometry` reads them as they are; every joint of the sampled clothes is in Skate 3's skeleton, only the board parts' wheel / truck
  joints are not), the textures decode with `decode_cas_texture`, the shader variants are `cloth` / `default_cloth` / `default_skin` / `hair`
  (CasLiveSkater adds the flat stand-ins for the maps Skate 2's cloth lacks, as `skate2_skater.hpp` does for a Skate 2 player's parts).
- R: **Skate 1's** (the disc image) is `data/content/recipe/createacharacter/big_cac.{xml,recipe,parts,strings}`, schema 5.5: `<ud n="FE">`
  attributes (StyleGroup, IsInner, InnerModel, female, skinModel1, hatType, pantType; materials assetCost, sponsorshipID, lockGroup ...), part meshes
  `model/big_cac/<Component>/` (its component for wrist items is "Wristband"), 188 models, material classes of its own (`normalMapSpecClothROPAClass`
  ...), no thumbnails. Its strings are `data/big/english.big` LANGUAGE_English_Global.BIN (added as the last text fallback).
- H: the merge. `parse_cas_db` also reads `<FE.Name value=...>` (kept as "FE.Name"); `merge_foreign_cas` offers only the clothes and wearables (Skate 2:
  accessories, shoes, glasses, hair, hats, necklaces, tops, pants, socks, wrist items, board parts; Skate 1: tops, pants, hats, shoes, glasses, wrist
  bands, belts, board parts); never the body skins in a list (Arm, Leg, Rostral, Organ, bare torsos: merged for the body base only, below; Misc and InnerTorso
  not at all): Skate 3's own body is worn under another game's clothes unless the Body row picks another (the Assembler picks arms and legs by their type
  strings, so a Skate 3 body fits). A model's hashed id is the hash of its name, so a
  model both games have is the SAME id: the merged models carry the source's marker in their top 16 bits (`foreign_model_id`: 0x5332 Skate 2,
  0x5331 Skate 1) and a saved skater names the marked id (a save whose game is no longer set up wears the slot's default part). A material or texture
  id Skate 3 already holds is not replaced (that variant is left out, logged `FOREIGN_CAS ... ids Skate 3 holds`: 0 for both games). Skate 1's
  attributes become Skate 3's (`skate1_top_type` by the model's name, `skate1_arm_type` from skinModel1: wrist / bicept / shoulder, `skate1_leg_type`:
  thigh down under shorts, an open long-sleeved top asks for the undershirt; male cuts, shoes / hats / glasses / wrist items / board parts for anyone).
  PROVISIONAL: those name rules; a Skate 1 top's arm and leg types were not checked against a picture of Skate 1.
- R / H (Skate 1's worn decks; 2026-12-21, user: "make sure there arent dirty and clean copies of the same board in the skate 1 board tab just show
  the dirty in game and clean in edit skater"): big_cac.xml has 75 deck pairs on `skateboard_trim_LOD` (all its FE.inGameMatVar entries are decks):
  the shop's clean `board_<x>c_material` (assetCost 75, a lockGroup) names the scuffed `board_<x>_material` (cost 0) in `FE.inGameMatVar`; the other
  decks (`board_haptard_01`, `hero_skater_board`, some pro decks) have no twin. Skate 3's own decks pair the same way (its part table: 162 `_d` decks
  IsUsedInGame 1, each pair naming the other as AlternateMaterialName; Skate 2's data marks its 107 `_d` decks IsUsedInGame itself, so its list
  had no copies). `pair_skate1_twins` puts the pairs in
  those words, so a list shows the clean one only, Correct (GetInGamePart 0x82DDBAD0) wears the scuffed one going into the game (rides, replays,
  online: the sent profile text is the in-game one), and a save from an older build that picked a scuffed copy loads as its clean twin
  (`display_twins`, GetDisplayOnlyPart 0x82DDC350; going into the game takes the scuffed one again). Before this every pair was listed twice.
- H: the part rows (`PartDb::add_foreign_parts`, one per LOD 0 variant like `load(CasDb)`): `Part::source` (skate3 / skate2 / skate1 / custom, a pack's
  item is recognised by its marked ids in `PartDb::add`); never IsDefault (a slot's default part is Skate 3's), never locked or DLC, the compiled
  spellings (on -> 1, off / no -> 0), a wear-style group of their own game (`s2:` / `s1:` before StyleSubcategory, a hat's picture; Skate 1: its
  tops and pants by the picture's name, as each cut has a material and texture of its own: the loose, tight and long tee of one
  picture are one entry with three wear styles; user 2026-12-19), Skate 2 hairs' style `s2:` (a hair's
  hat variant is found among its own game's). A skinned (bare torso) variant is left out. Skate 1's tees get no undershirt part (their UVs are their own).
- H: the lists show Skate 3, Skate 2, Skate 1 items in that order, custom packs first (`sort_parts`). Names: `ID_CAC_PART_<MODEL>_<VARIANT>` through the
  text fallbacks (Skate 2's `_skate2ng.BIN` was already one), else the model and picture in words (`foreign_item_name`). Pictures: the movie asks for
  `fe\cas\skate2\<material id>\<gender>\<slot>\<name>`, the host's pool answers with `load_foreign_cosmetic_thumbnail` (Skate 2's own picture, else the
  item's diffuse map fitted into the square, which is what Skate 1 has).
- H (badges; user 2026-12-01: "generate a icon to put skate 1 and skate 2's items so there are easy to differentiate like U can with custom one"): a Skate 2 / Skate 1 item's
  tile is in the "dlc" state (`part_status`, after the worn tick) and `CreateSkaterScreen::shape_override` types "S2" / "S1" (`CreateSkaterScreen::game_item_badges`) in the
  movie's own bitmap font (Futura Std Medium, the glyph quads of its atlas, the S3CE badge's light blue, fitted to the DLC glyph's box; user 2026-12-01: "if you just gonna
  type S1 or S2 just use skate 3s normal font") where the DLC glyph is, as the custom items' S3CE mark is (the picture's name, `fe\cas\skate2\...` / `skate1`, says which).
- H (the filter): `CasSession::shown` (the four sources, `has` = the ones with items), changed by `set_source` (the last source with items stays on) and
  saved as config.ini `cosmetics_sources` (`skate3,skate2,skate1,custom`; written by `playtest_config::save_setting` on a change, read at start).
  `update_parts_list` skips a part of a source that is off, but only in a list that holds items of more than one source (`list_sources_`): a list of
  Skate 3's items only (Body Mods' faces, tattoos, skin) is never emptied, and has no Y. A saved filter that shows no source with items (the games
  were set up then, not now) is dropped at load: every source is shown. The open list is built again at once. Y (`FeInput::legend`) on a part list calls
  `CreateSkaterScreen::open_filter`; the host sets `OptionsScreen::open_on = "core:cas/filter"` and pushes Game Settings over Edit Skater
  (`PauseFrontEnd::push_overlay`, the Replay Editor's Render Video pattern): the retail options/options movie with its background and widgets, one
  selector row per source (On / Off / Not found; left / right or A toggles, `HostSettingRow::select_toggles`), B closes it. The part lists' button
  strip shows `Y Filter` (`update_logo_footer`) when the list holds items of more than one source.
- H (Skate 1's meshes): `read_cas_part_geometry` has a Skate 1 branch for parts with no 0x00EB0023 mesh descriptor: its mesh object is `pegasus::tRMeshData`
  (type 0x00EB0000: vertex declaration / index / vertex buffer descriptor ids at +0x20 / +0x28 / +0x2C, every id literal, the vertex count from the buffer's
  bytes, the bone palette a 0x200EB descriptor at +0x38 whose raw bytes (the section before it) are u16 model bone indices, length at +0x40). RECOVERED (all 562
  Skate 1 part files, side-session notes `ce-cosmetics-filter-skate1-mesh.md`, `s1part.py`): the vertex declaration (stride 32: SHORT4N position with the same
  +0.8 m bias, NORMAL, TEXCOORD0, BINORMAL, TANGENT, UBYTE4 indices and weights) and the model data section are Skate 3's, so the existing decoders read them.
  Skate 1's blend shapes (bm1 / bm3 / bm7 / bm9, per-vertex factors on the heads) are left out; its tops take fat / thin targets from Skate 3's undershirt and its
  pants / belts from Skate 3's jeans (`transfer_morphs`: each vertex follows the closest point of the Skate 3 part, barycentric), so the body-shape slider moves
  them (Skate 3's hair and hats have no morph targets, so neither do Skate 1's). A Skate 1 material names an
  Attribulator class (`model_normalspeccloth`) instead of `character.<variant>`: PROVISIONAL cloth for clothes and shoes, default_skin for the board parts.
- H (shading of a foreign part, `CasLiveSkater::material`): the flat stand-ins for the maps Skate 3's effect samples and the other game's material lacks (Skate 2's
  cloth has no specular); a variant Skate 3's effects do not name: the diffuse map as the base colour; never cloth (no r2b data).
- H (Skate 1's look; user 2026-12-01: "skate 1s rendering is shiny and skate 1s hairs shadows look off"). Skate 1's shader source
  (`Native build\skate 1 codebase\Skate 1 Shaders\Source\xbox2`: `charactercloth.psh`, `hairnormalspec.psh`, `character_defines.h`; the Skate1Recompiled repo
  has no shaders) against Skate 3's `map.frag`: Skate 1's normal maps are plain RGB with alpha 255, Skate 3 reads them as `.ag` (DXT5nm) -> `skate1_normal_to_skate3`
  repacks them (most of the shine was this); Skate 1's cloth gloss is its specular map's one channel (two Blinn lobes), Skate 3's the diffuse alpha squared, and
  Skate 1's diffuse alpha is 255 -> `skate1_gloss_to_diffuse_alpha` puts the specular map there (34 when a part has none). Hair: Skate 1 blends its strand cards
  (out alpha = the diffuse alpha, its "transparency" map is the same texture); Skate 3 masks them with an alpha map: the cut x2.5 as the mask, the colour turned
  grey (the Color row tints it, user: "just modify the texture at runtime so its desaturated"), and the cut is in the masked list, so a card's shadow is cut out
  (they cast solid shadows before).
- H (fit). `fit_skate1_headwear`: Skate 3's skull is taller and wider than Skate 1's (top y 1.758 vs 1.744, x +-0.084 vs +-0.077), so Skate 1 hair (and, until
  2026-12-25, hats: "Skate 1's hats on Skate 3's head" below) is widened x1.09 and stretched up from the brow (y 1.60) to Skate 3's crown. A Skate 2 / Skate 1 top is fitted over Skate 3's body (`fit_garment`; a first
  version, one push 6 mm outside the undershirt at its fattest after the user's "pad through shape key ... at the fattest", made a normal skater's tops
  balloon: "the shapekeys expand thing it doesnt work it looks goofy asf find a better way", and the arms were not part of the body: "clipping on the
  arms"). The body is Skate 3's undershirt, the arms the top's ArmModelRequired asks for and a pair of its jeans; the top is kept 3 mm outside them at the
  base shape, at Body Shape's fat end and at its thin end, each on its own (body and top each at that end's targets): the base is the top's shape, each end's
  extra move a target of that end (`fat_fit` / `thin_fit`), so between them it follows the body as it swells (a top without targets Skate 3 drives,
  Skate 1's, takes the body's first: `fat_from_body`). Each point moves along the top's own normal, welded (a seam's copies as one), with a spread that
  fades within a few rings (a longer one swelled whole panels); faces looking away from the body (a collar's inside) are not pushed (user: "The jackets are
  not clean tf it's jagged asf" about a per-point version); the body's pieces (torso, each arm) take the winding sense most of their area agrees with, and
  each point moves as far as the piece that asks most needs (by the nearest piece alone, a sleeve point by the armpit sat outside the torso while inside
  the arm). Then `transfer_skin_weights`: a sleeve point (its own weights mostly on arm joints, or an arm nearer than the torso: a Skate 1 sleeve's hem at
  the back is weighted to its torso joints) takes the arms' skin weights within 6 cm, fading to its own at 12 cm; any other point the undershirt's within
  3 / 7 cm (barycentric, by joint name), so a sleeve bends with the arm under it. The arm under the top is
  then trimmed (`trim_custom_cosmetic_covered`, the Custom Cosmetics meshes' rule, with 5 cm of cover for these tops): a Skate 1 loose tee's sleeve,
  outside the arm in the bind pose (foreign_cosmetics_tests "INFO ARM": 4 arm points out by at most 3.5 mm once fitted), still let the top of the arm
  through at its back in the hanging pose (`SKATE3_CAS_SKIP_SLOT=Arm`, a HOST diagnostic, showed the sleeve whole without the arm: the mesh has no hole,
  "INFO OPEN": neck, hem, two sleeve ends; its winding is consistent, "INFO WINDING"). A sliver of arm still showed at the back of that tee's sleeve
  hem in the Edit Skater pose (user: "Fix the sliver"; unchanged by sleeve points nearer the arm taking its weights): the push looks from the top's
  points, and every point of that sleeve was outside the arm while the arm's own points poked out between them, through the middle of the sleeve's
  long hem faces. So `pushed_outside` also looks from the body's side: after the spread, each body point (welded, its faces' normals averaged) finds
  the nearest face of the top as moved; when the body faces the same way there (normals within ~73 degrees) and its closest spot is inside the face
  (each corner's share at least 2 %: the forearm below a hem or the neck above a collar is past the face's edge, not under it) but less than the
  margin inside it, that face's corners need the shortfall more (at most 2 cm a pass, 3 cm in all); two passes, the spread again after each
  (foreign_cosmetics_tests: a body point poking 1 cm out under the middle of a face whose corners all sit 3 mm out: the face ends 3 mm over it). Checked
  2026-12-01 night (hidden runs, scratchpad fit_after8): no arm at that sleeve's hem from either side, the seven tops as before (no ballooning), the
  Skate 2 tee's back hem clean. Before the fit, a Skate 2 top on Skate 3's body is brought from Skate 2's body onto Skate 3's
  (`retarget_garment`; user 2026-12-01: "females tshirts sit like high asf she look like she got shoulder pads"). The games' skeletons bind
  the same (foreign_cosmetics_tests "INFO BODY": every shared joint within 5 mm, both genders), but Skate 2's women are broader in the
  shoulder: its bare torso `arms_female_wholetorso_female` (2883 points; Skate 3's of that name 3371) reaches 0.243 out above y 1.40 to
  Skate 3's 0.220, and its women's tees sit about 2 cm higher at |x| 12 cm and 2 cm wider (shortsleeve_tshirt_female 1.497 / 0.269 to
  Skate 3's 1.474 / 0.244); the men's match (the soccer jersey 1.490 / 1.491). Pushed only outward, a women's top kept Skate 2's
  shoulders. The two bare torsos share no point order, so they are matched by surface: each point of Skate 2's moves to the nearest spot
  of Skate 3's facing the same way (within 6 cm), smoothed over its neighbours; each point of the top moves as the spot of Skate 2's body
  under it does, in full within 10 cm, fading out at 25 cm. HOST diagnostic `SKATE3_NO_RETARGET=1`: without it. Then (user: "why are
  her shoulders pointy bro") the fit itself raised the top of a women's shoulder 1-1.3 cm into a point: with HOST diagnostics
  `SKATE3_NO_FIT=1` / `SKATE3_NO_REWEIGHT=1` the raw and reshaped tees are round and only the fit makes the point; ray-down cross-sections
  across the shoulder (foreign_cosmetics_tests "INFO SECTION", |x| 0.06 .. 0.15 per cm of z) show Skate 3's female undershirt
  (shortsleeve_tshirt_medium_inner_female) there is only a front panel whose top rim is at y 1.485, z 0: every point of the top behind
  that rim, within reach, took the rim triangle's half-space for "inside" and was pushed the most a pass allows (2 cm). Now a piece whose
  nearest spot to a point is on its rim (an edge no other triangle shares, or a corner on one) does not push it (`on_open_edge`); the
  fitted shoulder line equals the reshaped one ("INFO FITSTEP"), and "INFO ARM" moved by one point on two tops (both fewer). This covers Skate 3's neck flap, the pale patches at the collar,
  the jeans' back pockets through a Skate 2 tee's hem. Skate 1 tops ask for no undershirt (user: "just turn off the undershirt it doesnt need it").
  `add_scalp_layer` (OFF by default; HOST diagnostic `SKATE3_SKATE1_SCALP=1`): Skate 1 drew sparse strand cards over a hairline painted on its heads;
  Skate 3's head has none, so a band of forehead shows under a Skate 1 cut (not under a hat since 2026-12-24: "No bare skin in a cap's opening"
  below). NOT SOLVED: every version below drew as dark fragments or slivers across
  the forehead in the game (hidden-run close-ups, 2026-12-01), worse than the band, so the band stays. The layer is made per hair model from the bare
  `head_mesh`; the head the skater wears (its face sliders, the head variant) is not that, and the layer sits in the strands' shadow. Next: make it
  when the skater is put together (`CasLiveSkater::build`), from the head worn, morphed. The last version:
  the layer is Skate 3's own scalp under the hair, following the head's morph targets by name: each head triangle above the ears whose outward ray meets a strand card within 8 cm (Skate 1's
  fringes stand 3-6 cm off the head), or with a hair point within 2 cm, copied 2.5 mm out along the head's normals, skinned as the nearest hair point,
  both UV sets on one texel of solid strands in the cut's own map (`skate1_scalp_uv`: the middle of its largest opaque patch, the grey nearest the
  strands' mean; Skate 3's hair programs read the cut-out through TEXCOORD_1, so the second UVs must move too): the layer Skate 1 had painted (user
  picked it: "1 if it's closer to the game"). Earlier versions: a corner of the map painted solid (the cards that use that corner showed as dark
  squares around an afro); the cards lying on the head copied onto it (the front, where the cards stand off the head, stayed bare). A Skate 1 belt sits at Skate 1's waist (it is laid on the
  trousers worn since 2026-12-25: "Waists" below).
- H (pictures of Skate 1's items; user 2026-12-01: "render the icons for the skate 1 items using the existing render thing for cosmetics, make sure the graphics
  overhaul is off", then "I'm ok with packing these icons directly into the exe ... we're not distributeding actual skate 1 IP just a image of what it looks like
  in-game, so ye put it in the repo"). Skate 1's disc has no pictures for its clothes. Its tops, pants, hats, glasses, shoes and decks (1,620 pictures) were
  taken with the game's cosmetic picture tool (`--cosmetic-thumbnail` + `--cosmetic-thumbnail-retail <names>`, Graphics Overhaul off, the frame cap off: a hidden
  window counts as background, 30 fps) and kept as 128 px PNGs in `assets/art/skate1_cas_icons` (`tools/render_skate1_icons.py` takes them again). The exe
  packs them as `RCDATA` resources `S1_<model>_<variant>` (`tools/deck_viewer/CMakeLists.txt`), and `load_foreign_cosmetic_thumbnail` shows the one named by
  the picture path's tail (`decode_image_resource`, WIC from memory) before falling back to the diffuse map. Wrist items, trucks and wheels keep the
  diffuse-map picture (the tool frames them on nothing useful). The belts have pictures since 2026-12-28 ("Several belts at once" below).
- H (items Skate 3 has no list for; user 2026-12-01: "if a skate 1/2 thing isn't in skate 3 like I think skate 1 has belts put a new category together where U
  think it makes sense like belts in accessories"): Skate 1's belts (6 models) are offered in a new **Belts** list in the Accessories menu (after Rings): Skate 3's
  part table has the Belt slot (PARTSLOT 19) and no menu for it, so the list is a HOST option (kOptions 121 "#Belts", filter `f_belts`, the legs' camera), the slot
  nullable (a Remove Item entry), recolourable (colour slot 21, `belt_colour_slot`: the colour rows, hex tint) and saved with the skater (SKATER.P holds the slot).
  Everything else Skate 2 / Skate 1 have maps onto an existing Skate 3 list; their hair and body skins are the ones not offered. Checked in a hidden run: the list
  (title, the six belts by their texture, Remove Item, Y Filter) and a belt built into the skater (CAS_PARTS built 9 parts); a Skate 1 belt sits at Skate 1's waist
  (Skate 3's thicker jeans hid parts of it until "Waists" below).
- H (men's legs): Skate 3's male legs are "knee" / "thigh" and the "... down" ones the women's; a man's short pants of Skate 2 / Skate 1 name the male ones
  (`add_foreign_parts`), else the legs vanish below the shorts.
- Checked (hidden runs, `--hidden --mute-audio`, scratch profile): the Y popup (rows, A / left-right, live lists, last source stays on), Skate 2 tee, cap, shoes,
  glasses, deck, Skate 1 tee, shorts, wrist watch; a Skate 2 cap saved with Finish and read back from SKATER.P; Edit Clothing (colour rows, hex tint) on a foreign
  item; Skate 2 necklace list (pictures, names, multi-select strip with Y Filter). `skate3_foreign_cosmetics_tests`: every merged part file and texture is in the
  archive, a part of every slot reads, Skate 1's and Skate 2's joints are in Skate 3's skeleton (board parts: their own).
- H (cached builds): a skater built with a Skate 2 / Skate 1 item is stamped (`<skater>.cosmetics.txt`, `custom_cosmetics_build_stamp`: the item's id and
  `foreign_cosmetics_build_version`), so the caches (the saved skater, setups, teammates, demos) are built again when the rules above change; a build with no
  stamp whose profile names a foreign item was made before the stamp and is built again too.
- H (the body base; user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3"): Body Mods > Body Shape has a
  first row **Body** (HOST option 122, a selector: Skate 3 / Skate 2 / Skate 1, the games set up that have a body of the skater's gender; Skate 1 has no
  women). The body's game is its head's (`CasSession::body`, saved with the skater as its head: SKATER.P, setups and the online profile carry it). The other
  games' body skins are merged but never listed (`ForeignMergeStats::body`): Skate 2's arms, legs, heads, eyes, bare torsos (Skate 3's words already, its
  male legs renamed knee / thigh as Skate 3's); Skate 1's arms (shoulder / bicep / wrist cut), legs (thigh, calf), its one head (1160 baked faces: eight
  tones, eight beards, four beard and five hair colours) and its bare torso (with the shoulder-down arms). Skate 1's words (`normalise_skate1`): SkinTone
  `s1:tone<N>`; its beards are Skate 3's eight facial hair styles (RECOVERED, Skate 1 source CACBeardSelectorInfo: Stubble, SoulPatch, Magnum, Handlebar,
  Goatee, Full, BillyGoat, None = stubble, soul patch, stache, handle bar, goatee, full beard, billy goat, clean shaven); hair colour 0 blonde, 1 / 2 brown,
  3 black (RECOVERED: the colour words of its cachair_ materials of each hairColor; PROVISIONAL that the beard colours run the same way); one brow style.
  `set_body` puts on that game's head nearest the one worn (`body_head`: the tone, the hairline the hair asks for in the hair colour, the beard and its
  colour, the brows; `Assembler::closest_rostral` scores them where no head matches every field). Every body pick of the Assembler stays in the head's game
  (`Assembler::body`: heads, arms for the top, legs for the pants, eyes, a bare torso); without it a Skate 2 head of the same words could be "the last head
  that matches" a Skate 3 skater's. Skate 1: the tone comes from the skin colour (`skate1_tone`: its place between the lightest and darkest skin preset,
  0 cauc_light .. 7 african_dark), no eyes part (its head carries them: Skate 1's record has 14 slots and no eyes), arms / legs of any body type and no
  socked legs (the socks come off). The built skater (`CasLiveSkater`): a Skate 1 part is bound with Skate 3's joints (`skate3_binds`: its own inverse
  binds turn the arm twist joints up to 180 degrees apart, foreign_cosmetics_tests "INFO BIND"; the parts compose in slot order and a Skate 1 body's arms
  come first). Skate 1's skins keep the cloth program its parts take (Skate 3's `skin` / `face` programs drew them near white) and are tinted with the
  skin colour's hue at one brightness (luminance 0.72; RECOVERED: Skate 1's characterskin.psh multiplies its pale maps by a `diffuse_tint`; the tone map
  gives the lightness, so a dark tone is not darkened twice). They take Skate 3's targets of the same cut (`transfer_all_morphs`: the face sliders from
  head_mesh, Body Shape from the arms / legs / undershirt), and the shape those make at the sliders' defaults is taken back out of the base (Skate 3's
  neutral face is made of its targets part-way in; added onto Skate 1's head it pulled the face). Skate 3's and Skate 2's hair and hats are brought down
  to a Skate 1 skull (`fit_headwear_to_skate1`); tops are not fitted on a Skate 1 body (its chest is flatter). Online / Swap Skater: a
  player without that game sees the nearest Skate 3 head (`without_sources`: `body_head`; the arms, legs and eyes follow it in Correct; a skater built
  with Skate 1's body has no eyes part, so Skate 3's in the record's eye colour are put back: `eyes_in_colour`, also when `set_body` leaves Skate 1's), a
  Skate 2 game is sent a Skate 2 body as itself and a Skate 1 body as Skate 3's.
- Not done / known: a saved skater whose game is gone wears the slot's default part (code in `CasSession::ensure_loaded`, not run in the game: Skate 2 is
  also found beside the game's folders); for a body of that game the default head (its face choices are in the other game's parts).

## Marquee items (HOST, 2026-12-02; user: "your gonna add all of marquee from skate 3 too ... this will include rendering the photos for these ... we will be adding the custom shi like the cigerettes and backpacks")

Every marquee character's clothes and props (the pros, Cuz, Seb, Mike, Sammy, Coach Frank, the ai_skater challenge characters ...) are Edit Skater
items of a fifth source, **Marquee** (`CosmeticSource::marquee` = 4, key `marquee`, the Y filter's fifth row, badge "MQ", the DLC status row). Code:
`open_marquee_cas` / `marquee_item_name` (assets/src/foreign_cosmetics.cpp), `CasLiveSkater::marquee_rebind` (tools/deck_viewer/cas_live_skater.hpp),
the Props row (create_skater.cpp option 123). Test: `skate3_foreign_cosmetics_tests` (synthetic marker / name checks; the data test's marquee block).

- R (the bytes): Skate 3's own `data/content/marquee.big`, read in place: the recipes `data/content/recipe/marquee/<name>.xml` (the cas_db schema, no `<ud>`
  attributes), the parts `data/content/marquee/model/<recipe>/<slot>/0x<arena>.rx2`, the textures `data/content/marquee/texture/0x<id>.rx2` (some in
  createacharacter.big). A `<pro>_prop` recipe repeats his clothes and adds a prop. The characters' bodies bind within 1 cm of Skate 3's male
  (SKATE3_MARQUEE_SURVEY), their face rigs 2 - 5 cm apart. 3 ai_skater recipes are women (their Arm / Leg / Rostral names say "female").
- H (the merge): 303 items of 63 characters (104 repeats by slot + diffuse texture, and items whose material Skate 3 already lists, left out). Left out:
  the scene props `z_*`, `dem_bones*` (the skeleton character), `security_*`, and **z_legend** = Isaac Clarke, the Dead Space cheat character
  (cheat_codes.cpp kDeadSpaceToo): its "backpack" (InnerTorso) is his suit's spine, its "backpack1" a flat teal quad over the face. Slots: Torso /
  OuterTorso -> OuterTorso (TopType from the name: hoody, jacket, sweater, buttonshirt, ls_tshirt, tshirt; ArmModelRequired = Skate 3's arm cut nearest
  the character's own arms' top), Pants (LegModelRequired: the nearest leg cut, the men's knee / thigh), Feet, Hat (HatType new era; a headband takes
  full hair), Hair (HairModelType full, its Style row named by the item), Glasses, WristItem, SkateBoard as they are; the marquee Jewellery (rings) ->
  Accessory (Skate 3's rings), Accessory -> Jewellery for the pendant, else Equipment (the props), Equipment -> Equipment. Gender: garments, hats and hair
  the character's; shoes and boards for both. Item names `#<Character> <Part>` (`marquee_item_name`: "Dan Drehobl Cigarette", "Mike Backpack",
  "Skater 03 Shirt"). Model ids carry the marker 0x534D ("SM") in the top 16 bits; online the source bit is 4 (a Skate 2 game has no marquee.big:
  `online_sources_text` / mask 6 for the Skate 2 look).
- H (**Props**, option 123, Accessories menu): the Equipment slot (multi-select like rings and necklaces): Andrew Reynolds Cell Phone, Attiba Jefferson DSLR
  Camera, Cuz Pop Can, Dan Drehobl Cigarette, Dennis Busenitz Coffee Cup, Giovanni Reda Video Camera, Josh Kalis Water Bottle, Lizard King Pen, Mike
  Backpack, Mike Crowbar, Sammy Piercing, Sammy Bolt Cutter, Seb Bullhorn, Shingo Accessory.
- H (on Skate 3's skeleton; user 2026-12-02: "The cigarette offset will need moving btw"): `marquee_rebind` moves every marquee part from its
  character's skeleton onto Skate 3's of the skater's gender (each point by its joints' bind moves blended by its weights, the authored T / B frame turned
  with it, then Skate 3's inverse binds). Drehobl's cigarette rides his lip joints (LEFTLOWERLIP / LOWERLIP / LEFTMOUTH, 1 - 2 cm in front of Skate 3's):
  it now sits at the corner of the skater's lips; and the skater's joint table takes a joint's bind from the first part (Equipment before Rostral), so a
  prop with his face binds bent the head's lips toward his.
- H (**the cigarette's smoke**, 2026-12-06; user: "make the cigerette model thats used in props always have a small smoke effect on it, use
  a billboard card looping texture so its performant, just find one on the internet"): one camera-facing card a frame at the cigarette's
  lit end, upright (the smoke rises), turned to the camera about the vertical, 20 x 50 cm, playing a looping flipbook at 24 fps through
  the retail particle pass (alpha blended, depth tested). The art: Unity Labs' CC0 "CandleSmoke01" flipbook (20 x 4 frames, a thin
  rising column that loops cleanly: frame 79 -> 0 differs no more than neighbours), `assets/art/fx/cigarette_smoke.png` (credits
  `assets/art/fx/README.md`), built into the exe (`fx_art_file`); lightened toward white and its alpha x 2.5 at load (the file is a sheer
  mid grey, alpha median 12 / 255: unchanged it vanished at play distance). The end: `DebugViewer::character_lip_prop_tip` finds, once
  per character model, the part whose every vertex rides a lip / mouth joint most (the uploaded model's material ids, not names: a CAS
  part's material is "Retail_<slot>"), its point farthest from those joints' bind positions (6.3 cm from LeftLowerLip on Skate 3's
  male), and returns it through the joint's current pose. Only the drawn player skater (not Call Skater / online puppets / Free Play
  pros: the `_prop` recipes' built model puts the cigarette on RIGHT_PROP, the hand). Main.cpp `cigarette_smoke`; diagnostic
  `SKATE3_LIP_PROP_TRACE=1` lists each part's lip share. Hidden check: the test folder's record.txt with `part Equipment
  534d024e704b62be 2c7f38170017301a` (the cigarette: marquee model / material), `--saved-skater`.
  Later the same day (user: "the smoke is too much need to be half as big also can we make it so the smoke being on a option in edit
  skater"): the card is 10 x 25 cm (half), and Edit Clothing of the Props cigarette (X on it in the Props list; `cac::is_smoking_prop`:
  Equipment model 534d024e704b62be) ends with a **Smoke** row (On / Off; left / right switch it, A confirms Edit Clothing like its other rows and leaves it as it is;
  option 130; it was 125 until Drifty's hair colour took 125). The choice is
  `cac::Record::smoke` (default On): record.txt has `smoke 0` only when it is off; the host text a Swap Skater setup carries keeps the
  line (host_overlay_text / apply_host_overlay), the profile save has no field for it. main.cpp draws the card only while
  `PauseMenuHost::cas_session().record.smoke`. Checked: cas_dlc_tests (a setup's Smoke Off swaps in and stays in record.txt, one
  without the line smokes); hidden runs in a throwaway packed folder with the cigarette in record.txt: "CIGARETTE_SMOKE card at ..."
  with the default, no card with `smoke 0`. Not run: the Edit Clothing row itself in a hidden Edit Skater session.
- H (**the Deerman's balaclava**, 2026-12-07; user: "deer man of the dark woods hair crashes/softlocks the game i suspect its cause its
  actually a mask so move it to props and fix its crashing"): the Deerman's marquee "Hair" component is a black knit balaclava
  (deerman_of_darkwoods__balaclarva, marquee_cloth, model 534da03d31ca7ca4 / material 2c7f381700090c82). R (the log): "CAS save failed:
  CAS part Hair: Retail_Hair requires TEXCOORD_1": it has no secondary UVs, which read_cas_part_geometry demands of a Hair part, so the
  saved skater fell back to the default one and Edit Skater's preview never finished building. Fixes:
  - foreign_cosmetics.cpp open_marquee_cas: a Hair component named *balac* / *mask* is a prop (Equipment, the Props list) with a
    MarqueeHead; an old record's Hair line for it now wears it as the prop (the part's slot decides).
  - cas_live_skater.hpp: a non-Skate 3 part reads its geometry with hair_uv2 off (zero secondary UVs, as Free Play's marquee build
    does): no foreign / marquee hair fails a skater again (the other 35 marquee haircuts all have the stream: foreign_cosmetics_tests).
  - Part::head_mask (an Equipment model with a MarqueeHead) -> corrected_record leaves the hair off while it is worn (the record keeps
    it: taking the mask off brings it back).
  - Fit: the Deerman's own "head" (his Rostral) is only the face under the mask (12 x 12 cm, the front alone: foreign_cosmetics_tests
    INFO MARQUEE MASK), so the hat fit from it stretched the mask x1.36 wide / x2.03 deep; and moved point by point by its face joints
    (the cigarette's way) it sat a few centimetres high, the eye holes over the brows. Now marquee_rebind(rigid_head) puts every point
    on the Head joint, moved by that joint's bind move alone, and the fit runs from Skate 3's own head (no reshaping, only the push-out
    where the skater's head would come through).
  Checked (throwaway packed folder, the clone's record.txt + the mask): the skater builds, the Free Play picker's front view shows the
  mask as on the Deerman (eye / mouth holes on the eyes / mouth, no hair); an old record with the mask on its Hair line builds with
  it as the prop. Edit Skater (hidden run: Merchandise > Accessories > Props, the grid's fifth entry, A): "Deerman Balaclava" ticks on,
  the skater wears it with no hair, no hang. Its picture (user: "have u rendered a thumb for it too"): it had none (its render had
  failed with the skater build), so the grid showed its plain texture; rendered alone like the other props (tools/render_skate1_icons.py
  --set marquee --names deerman_of_darkwoods__balaclarva_deermanbalaclarvamat --only-slots Equipment,Accessory,Jewellery,WristItem,
  Glasses) into assets/art/marquee_cas_icons (MQ_ resource). Its name reads "Balaclava" (marquee.big spells it "balaclarva").
- R / I (the hand props): the phone, cameras, can, cup, bottle, pen, crowbar, bolt cutter and horn are skinned to the skater rig's root prop joint
  RIGHT_PROP (bound at the origin; MarqueeSkeletonPres.abin lists LEFT_PROP / RIGHT_PROP, no clips). Skate 3's skater has no such joint (they sat on
  the floor: "nothing drawn"). They ride the right hand with the grip TU3's own clips give that joint in the hand's frame: `skate3_clip_bank_list
  PedestrianSkeletonPres.abin --hold PEDESTRIAN_RIG_TPOSE RIGHTHAND RIGHTHANDPROP <clip>` (first frame, the prop channel as a model-space placement
  as the sign-up characters do, CHALLENGE_SIGNUP_CHARACTERS.md 4): the cameras PHOT_STAND_IDLE_N_0_CYC's (10.3 cm along the hand), the rest
  IP_WNDR_STNDWHORN_IDLE1_0_CYC's (Seb's horn, 7.8 cm). The pedestrians' own NPC_CARRY_* clips carry the channel hand-relative instead (7.5 cm along
  the hand, no turn: the "chain" row). INFERRED that one grip suits the other props; pictured, they sit in the hand.
- R / H (the decks): a marquee board is ONE mesh (deck, trucks, wheels) on one atlas (grip band, graphic band, ply, then trucks and
  wheels; shader marquee_skin_skateboard, like Skate 3's own "skateboard" deck). Every skater rides the stock board's mesh (the default
  recipe's deck, trucks and wheels) and Edit Skater only gives it the picked deck's maps (debug_viewer rebuild_live_upload), so the atlas
  read with Skate 3's deck UVs (top half grip, bottom half graphic, a ply strip at the right) was a jumble of grip, graphic and baseplate.
  `assets::marquee_deck_texture` lays the atlas out as Skate 3's deck map: each texel of Skate 3's deck "skateboard" takes the atlas at
  the same spot of the marquee deck (its points on SKATEBOARD_ROOT; s along, t across, each deck's own bounds), the grip from the top
  lying face there, the underside from the next one down (the decks are not wound one way, and a marquee deck carries its baseplates
  under it), the edge from the nearest standing face, always at the same end ("Skate 1's boards were upside down" below: until 2027-01-01
  a deck whose underside's u runs the other way than Skate 3's was read turned 180 degrees, which was wrong). The normal map is Skate 3's
  deck's. The trucks and wheels stay the ones picked. The data test's INFO MARQUEE BOARD, SKATE3_MARQUEE_BOARD_DUMP=<folder> writes atlases
  and laid maps as PPM.
- H (pictures): Skate 3 has none for them. 128 px PNGs in `assets/art/marquee_cas_icons` (resources `MQ_<name>`, tools/deck_viewer/CMakeLists.txt),
  rendered by the game's own picture tool: `tools/render_skate1_icons.py --set marquee` with the names the data test writes
  (SKATE3_MARQUEE_PICTURES=<prefix>: `_worn` tops / pants / shoes / hats on the skater, `_alone` props / rings / wrist items / the pendant / glasses with
  `--only-slots Equipment,Accessory,Jewellery,WristItem,Glasses` (SKATE3_CAS_ONLY_SLOTS), `_boards`). Hair has none (its Style row names it).
  An item drawn alone is grown about its middle to some 35 cm across (at most x12; `CasLiveSkater::grown_for_picture`): in the standing
  shot a ring is ~10 pixels, blown up to the picture a blur; its middle is that of the points on its main joint, and a piece far from it
  (Big Black's ring's 14 points on the head) is left out. The decks' pictures show the laid-out map on the stock board.
  `--cosmetic-thumbnail-retail` is replaced, not appended, when the set reloads (a woman's item switches the gender and the command line is read again:
  appending made two board names run for 2 hours). The women's items are rendered as their own run with `--prime` (the run starts as
  a man; the first woman's item switches the gender and its picture showed the man in his tank top: that first picture is thrown
  away); the picture tool also restarts its settling wait 3 s after a gender reload (`CosmeticPreview::reloaded_at`).
- H (hats and hair on Skate 3's head; user 2026-12-02: "stuff doesn't fit especially like hats"; then of the trucker, the flat cap and
  the fedora "these three look wrong"): each marquee hat / cut was made over its own character's head (every pro has his own head mesh;
  the item's `MarqueeHead` attribute names its recipe's Rostral part). As made, eight caps sat 7 - 17 mm inside Skate 3's head at the
  crown (data test INFO MARQUEE HATS) and the skater's forehead came through the front of others. `assets::fit_marquee_headwear`
  (cas_live_skater.hpp, Hat and Hair, on a Skate 3 body): the part moves as one piece by how the skulls' top 12 cm differ (width,
  depth, crown height), then where it covers the skull (its points over the top 10 cm, above the ears, within 3 cm) it is pushed out
  until 5 mm clear (Skate 3's tightest cap leaves 5 mm over the crown for the hat hair, its caps 5 - 16 mm), each short point's push
  spread over the part by a 3 cm bell so the brims stay straight; against `skate3_head_worn` (head_mesh / female_thin_head with the face
  targets at the sliders' defaults). Tried and dropped: point-by-point retarget_garment + push_outside (the brims bent and crumpled),
  growing the whole hat about the skull (the trucker, flat cap and fedora stood tall and wide; growth was also driven by the ears).
  SKATE3_NO_HEAD_FIT=1: without it. Then (user's list of eight, 2026-12-02: Attiba "clipping", the LOW CARD trucker "too big", Reda's
  flat cap "too large") the part first moves as one piece (never grown, 1 cm at most) toward where its short points want to be, the
  clearance is 5 mm over the crown easing to 2 mm at the band (Skate 3's caps hug the forehead), and a part standing off the skull more
  than Skate 3's caps do (their median 1.5 cm over the top 10 cm, 1.0 - 1.9: data test INFO MARQUEE HATS; the trucker 2.3) is shrunk
  evenly to 1.5 cm and settled again.
- H (tops of several layers, the same list: "clipping top of the chest", "small clipping of undershirt", Navarette's and Gallant's
  "doesnt need undershirt"): no Skate 3 undershirt is drawn under a marquee top (it asks for none); the white is the character's own
  tee inside the same mesh. fit_garment pushed every point to one 3 mm shell over the body and the tee and the jacket's lining came to
  lie on one another (Navarette's lining showed through his tee as a grey print). `assets::fit_garment_layered`: the fit made on a copy,
  each point then moved by the moves near it (2 cm bell), so a layer over a pushed one goes out with it; in the hem's lowest 8 cm each
  point takes at least its own push (averaged there, the jeans came through Lizard King's raglan hem). `assets::drop_hidden_layers`
  (before the fit): the map's islands (Gallant's tee is sewn to the hoodie by position, its own island in the map), each one's points
  looked at straight out from the body: an island 85 % under others and not at the hem (the inside of a hem's fold is hidden too:
  taken, the hem went see-through), or a band of an under layer hanging out below the main layer's hem (at most 12 cm tall, 1 cm or
  more lower, inside it: Gallant's and Mark Appleyard's white strips) loses its triangles; open jackets keep their tees. The head's
  neck flap is trimmed where a marquee top covers it (specks of it came through the collars). SKATE3_LAYER_DEBUG=1: the islands.
- H (shorts, "shorts knees clip"): Jason Dill's shorts have no hole (data test INFO MARQUEE OPEN: open edges only at the waist); they
  bent at the knee as his own legs did and Skate 3's knee came through. Men's marquee pants that ask for a leg cut are kept outside
  Skate 3's legs of that cut (fit_garment_layered) and take the legs' skin weights near them (transfer_skin_weights), as Skate 2 / 1
  sleeves take the arms'. (Cut away under the shorts instead, the shorts showed holes where they had turned inside out.)
- I (loose garments): `assets::measure_garment_excess` (data test INFO MARQUEE LOOSE): a garment's outline over the body's middle
  against Skate 3's bare torso ("wholetorso"; the first InnerTorso is only a front panel) or a pair of its jeans: Skate 3's men's tops
  2.4 cm past it on median (loosest 6.1), its pants 1.7 (3.0); Big Black's tee 12.4 and jeans 10.5 (made for his body), a few pants
  3.1 - 3.8. A narrowing toward Skate 3's loosest was tried and taken out (his tee kept its width, his jeans came out pinched, pockets of
  the near ones squeezed); whether to bring his clothes to a normal fit is the user's call.
- R + P (Mike's backpack; user 2026-12-02: "a bug from retail with this backpack but fix it in ours", "how it looks shiny", "do the
  strap too"): R: its part file runs "default_skin" and its cas_db material is Mike's arm material (shader marquee_skin_light, an
  environment map, a 16 x 16 specular, a diffuse atlas shared with his arms, alpha 255): the skin program on a nylon bag, shiny in the
  original game too; every other cloth prop runs "default_cloth" (data test INFO MARQUEE VARIANT / MATERIAL). P: drawn with
  "default_cloth", no environment map, its gloss (the diffuse alpha) Skate 3's cloth average 34, and its normal map repacked: it is an
  RGB one (mean 128 127 251, alpha 255) and the cloth program reads Skate 3's packing (y in green, x in alpha), so drawn as it was every
  normal leant one way (user: "it still looks off rendered ... like normals"); repacked as Skate 1's maps are (skate1_normal_to_skate3). R: its strap (one loop round the left
  shoulder, the pieces weighted to LEFTSHOULDER) stood a median 6.8 cm off Skate 3's male undershirt, the bag 6 cm behind its back (INFO
  MARQUEE ISLAND): made round Mike's own top. P: `assets::fit_marquee_backpack` when the skater is put together (cas_live_skater build():
  the top worn, the undershirt under an open one, the arms; by bag + those parts): the bag and the tools in it moved as one to 12 mm off
  the back, the strap wrapped to 6 mm off what is worn (its inner face, moves smoothed over 2.5 cm, faded near the bag), its points
  reweighted to the body under them, the bag given the top's body-shape targets. On a woman in a tee the strap went from 34 to 13 mm off
  on median, the bag from 22 to 12 mm; posed (the picture pose, exported), the strap's points stand 1 - 2.5 cm off the tee and arm
  vertices. HOST diagnostics SKATE3_NO_BACKPACK_FIT=1, SKATE3_PREVIEW_GENDER=male|female.
- H (**Several belts at once**, user 2026-12-28: "make it so you can wear multiple belts cause otherwise you cant wear the chains alongside otherstuff also add
  proper thumbnails for them"): Belts is a multi-select list too (`multi_slot`). A pack's wallet chain is a Belt part, so it took the belt's place before. In the order put on,
  each stiff belt is laid on the trousers (`belt_on`), pressed under the top (`press_under`, 3 mm further in for each belt over it: pressed to one outline the first showed
  through the second), then put outside the one before it (`fit_garment_layered`, 4 cm wide: at its default the buckle crumpled; before the press, a buckle came
  through under a tight tee); a chain
  (cloth or over_clothes) is draped over the clothes and the belts. All worn belts share colour slot 21, as rings share theirs: a belt's colour colours the chain with it.
  Two stiff belts sit at the same height, so the last one hides the one under it. A strap end or buckle of the first can still show in a small spot.
  Three get thick enough to come through a tight tee.
  Pictures: a bare stomach (user: "render with the stomach out"), the arms up out of the way, blue jeans (`+0xd92b14a037b78985:0x2c7f38170017358e@10/0`; black belts are lost on the
  default dark ones), frame .385 to .525 of the skater's height (`cosmetic_thumbnail_band`). A pack's
  chain: `@90/0` and `--cosmetic-thumbnail-frame .375,.575,1`, the women's on dark jeans (`+0xb6cd59496b0a17ed:0x2c7f381700460000`; on light ones it is hard to see).
- P (user 2026-12-02: "make wrist items available for multiselect"): Wrist Items is a multi-select list too (multi_slot), as rings,
  necklaces and props: a wristband on each wrist, a watch with them.
- P (item codes, user 2026-12-02): with the launcher's developer mode the game gets `--developer-mode`; over an item list Edit Skater
  shows a Ctrl+C keycap at the top left and Ctrl+C copies the highlighted item's code (not the worn one): `0x<model>:0x<variant>`, what a
  custom cosmetics pack's `model` and the Cosmetic Builder's Model box take (research/modding/CUSTOM_COSMETICS.md "Marquee props and item
  codes"); the aliases `cigarette` and `backpack` name the two props.
- Not done / known: marquee hair has no hat-hair twin (it is pressed in under the hat instead: "A marquee cut under a hat" below); LEFT_PROP has no item; a man's prop on a woman sits in her hand by her bind
  (not pictured); the props do not animate (no TU3 clip holds them on the riding skater).

## Skate 1's shirts: torn collars, bulges at the waist (HOST, 2026-12-25; user, with a picture: "can u fix the collar on the skate 1 shirts asap", "at the waist on a lot of the skate1 shirts it kinda bulges out under the arms")
The picture's shirt: `shirt_buttonup_slvl_fc`, `volcom_lb02`: light blue, brown stripes. Edit Skater's orange light makes it cream; the "blue" patches are its own colour in shadow.
- Proof that our fit did it, not the asset: with `SKATE3_NO_FIT=1` the collar is whole and sharp (Skate 1's mesh, map and UVs are fine; no cut-out), with
  `SKATE3_NO_REWEIGHT=1` it stays torn. All Skate 1 tops and most of Skate 2's had it.
- Collars. Cause: `fit_garment` pushes each point along its OWN normal and spreads the amount, not the direction. A collar is folded: its
  outside, edge and underside went different ways, and the shirt came up through the leaf. Fix: `fit_garment_collar`, from the chest up (y 1.20, in
  full at 1.32) each point moves by the average move within about 2 cm (as `fit_garment_layered` does for marquee tops), at the base shape and
  at both ends of Body Shape. Tried and left out: pushing again what still came short (wrinkles), leaving moves the other way out of the
  average (tears at the cut-off).
- What a Skate 1 top is fitted over is now what is there (`CasLiveSkater::skate1_top_body`): the head's own neck and chest skin, the arms, and the hips of
  every pair of Skate 3's trousers. Before, Skate 3's undershirt, which no Skate 1 top is worn over: below the chest a loose tee, its hem 206 mm out
  each side where trousers are 174 to 192, so the long button-up's hem went from 183 to 206 mm, the polo's from 197 to 218: the bulge. Now 187 and
  198. One pair of jeans alone let others through the back.
- The bulge's other cause, worse, on a heavy or thin Body Shape: a Skate 1 top has no targets of its own and took those of the nearest body point, chest,
  arm or trousers, which swell by very different amounts: ledges at the waist under the arms. Now all from Skate 3's long-sleeve tee.
- What is left of the neck's skin in front of the cloth is put behind it (`tuck_neck_flap`), also at both ends of Body Shape: on a heavy skater 45 to 110 cm2 of
  it lay over the back of every shirt. Not cut away as under marquee tops: one looked through between the neck and the collar (three fresh checkers
  found that), and a triangle with a corner in the opening stayed as a sliver.
- Bent, it takes that tee's skin weights too, not the undershirt's: in a crouch the back of its hem swung up with the thighs, stood out like a skirt and the
  jeans came through it (seen in a filmed ride; 14 tops in a deep crouch, trousers in front of the shirt: 909 cm2 before, 51 now; Skate 3's own 1 to 26 each).
- A joint a top takes from the tee must keep its name AS SPELLED (the game poses joints by it): in capitals five tops brought LEFTUPLEG / RIGHTUPLEG, hidden in a
  full outfit, where another part brings the right name first. `transfer_skin_weights` keeps it now, the same lines as on the waists' branch (412089cc).
- Numbers (ctest `collar_fit`, tools/deck_viewer/collar_fit_tests.cpp, 20 tops; it needs SKATE1_DATA, else skipped), worst top before -> after: cloth
  of the collar and chest folded over 57 -> 0.2 cm2, hem wider than its own or the trousers' 20 -> 2.5 mm, ledges on a heavy skater 102 -> 11 cm2, back hem
  tied to the thighs 23 -> 8 %. All 20 failed before. Standing, trousers in front of a shirt, 13 tops by 13 pairs of Skate 3's: 100 -> 2 cm2 in all.
- With "Waists" below (merged 2026-12-25): under Skate 1's 20 tops no pair of Skate 1's, Skate 2's or Skate 3's own trousers comes through (waist_fit --tops "S1 ", 2940
  outfits). It still says FAILED for 32 of 84 pairs, 33 with main's shirts: gaps under the two short leather jackets and the tank, and their open necks from above. Skate 3's
  marquee skaters' wide trousers did come through (6730 cm2 over their outfits on main, 8463 with the narrower hems): under a Skate 1 top they are pressed in
  as Skate 2's / Skate 1's are (`press_under`), 391. Not Big Black's (`measure_garment_excess` 10 cm): pressed, they bulged.
- PROVISIONAL: the heights, the 2 cm and the test's limits, by eye and by those numbers.
- Skate 2's tops take the collar step and the tuck (same fault, same functions), not the rest: they have targets of their own and some are worn over the
  undershirt. Skate 3 tops of the other gender (Both Genders) keep `fit_garment`.
- Saved skaters in Skate 1 / Skate 2 clothes are built once again (the "shirts" number in the stamp, custom_cosmetics.cpp; 2 since the sleeves below).
- Open: in a deep crouch a 3 cm notch in the middle of the back hem of the long button-up and the sweater (Skate 3's tee is tied half to each thigh there); a fleck of skin at the back neckline of `tshirt_loose_slvl_nko` and a small notch behind the track jacket's stand-up collar (their edge ends inside Skate 3's
  thicker neck). Older: open jackets and the short-sleeve button-ups show the background at the bottom of a deep V, the tank top behind the neck: Skate 3's
  head has no skin that low, and nothing is worn under them.

## Skate 1's long sleeves bulged at the forearm (HOST, 2026-12-29; user, with a picture: "fix these arms look ass whats with the big bulge")
The picture's shirt: `tshirt_loose_slvl_nko`, the Alien Workshop owl. All 11 long-sleeve tops of Skate 1's Create-A-Skater had it, on a man and a woman.
- Cause 1, the balloon: Skate 1's forearm is thicker than Skate 3's (round it, as a radius, 15 / 25 / 35 % of the way to the wrist: 47 / 46 / 44 mm against 42 / 40 / 38; equal
  at the wrist, 26 to 27). A sleeve made over it was never taken in, so it stood 3 to 8 mm further off Skate 3's arm than off its own, over a tight cuff. Skate 2's tops
  go through `retarget_garment`; Skate 1's never did. Now `take_in_sleeves` does it for the sleeves alone: none above the middle of the upper arm, in full from the elbow, none at
  the cuff (moved there too, a heavy woman's palm came through it).
- Cause 2, the dent below the elbow: under a long sleeve only the hand is worn, and the lower half of the sleeve took the skin weights of that piece's top edge (4 to 8 %
  of it went with the hand, the rest with the end of the forearm; Skate 3's sleeves and arm spread the roll over ForeArmTwist and ForeArmTwist1). Now a long sleeve takes
  Skate 3's long-sleeve tee's weights all the way (`CasLiveSkater::geometry`). Tried and left out: the tee's sleeves cut out as an arm part (a fold at the armpit), the hand's weights
  blended in at the cuff (skin came through the loosest hoodie's again).
- What is Skate 1's own: the sleeve is a loose one with an elastic cuff, the right one looser than the left. Taken in, the owl tee's forearm is within 1 to 5 mm of Skate 3's long
  tee in the game's own stances, and exactly as far off the arm as Skate 1 made it (-0.05 mm; it was 4.5).
- Skate 2's long sleeves do not have it: bent, their cloth stretches as Skate 2 made it (each against its own mesh in eight stances).
- Skate 1's pros too (same day; user's picture of Eric's shirt, its cuffs wide): the ten long-sleeve tops among their clothes stood 5 to 7 mm too far off as well, the forearms of
  Busenitz's and Rattray's hoodies folded open when the hand bent, and on a heavy skater every one was torn at the elbow (85 to 370 cm2 turned over: each point swelled as the nearest of
  undershirt and arm piece). `sleeves_as`: only what hangs on the arms (its own weights, `weight_on_arms`) takes the tee's weights and its fat / thin shapes; the body stays as it
  was, and the cuff keeps the shape of the hand under it. Tried and left out: the tee for the whole top (its hem swung up with the thighs; heavy, Eric's and Freeway's collars came
  off the neck), the arms from the shoulder down (holes at the armpits), the tee's shapes to the end of the cuff (a heavy woman's hand through Gonzales's, 19 cm2), a second push outside
  the hand (Boulala's shirt cuff mixed with his blazer's). Skate 2's pros do not have it (`retarget_garment`).
- Eric's and Freeway's wide cuffs are Skate 1's own: unbuttoned, 24 to 26 mm off the wrist in its file, open up the forearm.
- Numbers (ctest `collar_fit`, three more, the pros' ten by these only): sleeve further off the forearm than made 7.8 -> 1.9 mm (the same points on both: the games' elbows are 3 cm
  apart), forearm cloth that goes with the hand 9.6 -> 0.5 %, sleeve torn on a heavy skater 371 -> 6.5 cm2; all 21 failed before.
  Skin through the cuff, eight stances, three body shapes, both genders: level or better (loosest hoodie 12 -> 0 cm2; the most that is left 10, a heavy woman's palm by the track jacket's cuff, 9 before).
  The pros': Rattray's hoodie 15 -> 1, Busenitz's 12 -> 0; five of the 60 rise by about 1 cm2; Boulala's tight shirt cuff keeps its slivers (13 cm2, 12.5 before).
- Open: the pros' tops still have a ledge round the waist on a heavy skater (as before; the shop tops lost theirs by the tee's shapes, theirs would lose the collar: Eric's and Freeway's came off the back of the neck).
- How the stances were made without the game: the bone matrices of its own clips (cac_edit_male.abin CAS_STAND*, OnBoard / OffBoard.abin), the twist joints by the recovered formula
  (HAND_ANIMATION.md), a small drawing script. Left as rest-pose joints, the twists wreck even Skate 3's own arm: draw that first.
- PROVISIONAL: the fades (50 to 100 % of the upper arm, 70 to 95 % of the forearm) and the test's limits.

## The undershirt came through Skate 1's / Skate 2's tops; the Eric Shirt worn open (HOST, 2026-12-29; user, with two pictures: "fix this and make it openable pls")
The pictures' shirt: `ip_eric__shirt`, the shirt of Skate 1's skater Eric (one mesh, 1138 points: it is not split by the bone limit as his trousers are). The black and red picture
that came through is not his: it is Skate 3's undershirt with the T-shirt picked for it (Undershirt row). `kOpenTops` puts it under five of Skate 1's pros' tops, whose own tee
was part of the outfit; ten of Skate 2's men's tops ask for it themselves.
- Cause 1, the chest: `fit_garment_layered` moves each point by the mean of the moves round it, so beside a collar's folds the shirt ends a few mm short of clear of the undershirt.
  Pushing it again crumples the collar (tried, left out). So the undershirt gives way: `tuck_undershirt` puts what is out through the top, or closer behind it than 6 mm, behind it, 12 mm
  at most (without that end it followed the collar's deeper folds into the neck), at the middle and both ends of Body Shape; then the neck's skin behind both (`tuck_neck_flap`).
- Cause 2, the hem: the undershirt is a loose tee that hangs lower and wider than the shirt. Under a top closed all round (Eric's, Fabio's jersey) only what shows at the neck is kept
  (`trim_undershirt`). An open top's stays whole and hangs out below, as under Skate 3's own open shirts.
- Cause 3, Body Shape: a Skate 1 pro's top took its shapes from the nearest of undershirt, arm and trousers (ledges at the waist and back), Skate 2's open tops swell less than Skate 3's
  undershirt (the belly stood 5 cm out through their fronts). Both take Skate 3's long tee's now, as Skate 1's shop tops did (a Skate 2 top's thin end stays its own).
  Not a pro's collar (`collar_as`): by the tee's, Eric's and Freeway's came off the back of a heavy neck (found by the sleeves' session); it keeps the undershirt's. The neck's skin goes behind a pro's top at both ends
  too (`tuck_neck_flap`, as the shop tops': it lay over the backs of Boulala's blazer, Freeway's jacket and three more).
- Bent, a Skate 1 pro's top over an undershirt takes the long tee's skin weights too: the undershirt's hem goes with the thighs, and the jeans came through the back. The
  undershirt under it takes them as well, so both bend alike (by its own it came through Alex Chalmers' jacket on a heavy skater in a crouch, 72 cm2).
- **Worn open:** a second wear style, `ip_eric__shirt_open` (`add_open_shirts`, `kOpenShirts`): Skate 3's own open shirt (`shirt_ls_buttonup_male_open`: its mesh, cloth, body shapes, the undershirt it
  asks for) in Eric's pictures. The two games' maps are laid out alike, so nothing is remade: button line, chest logo, hem print, collar and sleeves land in place. No fit runs on it (`skate3_mesh`).
  Its cuffs are Skate 3's buttoned ones, Eric's own are open. Left out: cutting Skate 1's mesh at its button line (it has a clean one): its cloth effect holds the front together.
- Not for Skate 1's other 23 button shirts: tried on all, their maps are laid out a little differently (the collar's shadow on the shoulders, the short ones' prints on the wrong side). They
  need their pictures laid out anew first. Skate 2's have open styles of their own.
- A saved SKATER.P keeps the open style by its id; a player without Skate 1's files, or an older build, sees the slot's default, as for any item of that game.
- Numbers, cm2 of undershirt through the top, the worst of 36 views, five stances and three body shapes, before -> after: Eric 53 -> 1, Fabio 57 -> 2, Alex Chalmers 111 -> 31 (heavy; standing 48 -> 1),
  Jerry Hsu 10 -> 1.5, Seb 10 -> 9, Skate 2's ten: heavy, each one's worst, 98 .. 466 -> 13 .. 44, else as before or less. Skate 3's own open jackets read up to 47
  standing (linings seen edge on) and 122 heavy. Trousers through Eric's back, sitting: 134 -> 0, heavy 35.
- Every top of the game built with the old and the new code: Skate 3's 103 and its marquee characters' 53 are the same to the bit; changed are Skate 2's ten and Skate 1's pros' tops, no other.
- ctest `undershirt_fit` (tools/deck_viewer/undershirt_fit_tests.cpp; needs SKATE1_DATA): 13 failures with the old code.
- PROVISIONAL: 6 mm, 12 mm, the 5 cm kept round the neck, the test's limits.
- Open: a woman in a man's open top gets no undershirt (as before, and in Skate 3's own men's ones); on the heaviest skater neck skin still lies over the back of Skate 1's
  pros' plain T-shirts, as before (it is further out than `tuck_neck_flap` reaches).

## Marquee items of Skate 2 and Skate 1 (HOST, 2026-12-24; user: "with the skate 2 skate 2 dlc and the skate 1 stuff could u also port there marquee items into the game pls")
What is in the files, the counts and the per-character names: `research/MARQUEE_SKATE2_SKATE1.md`. The Skate 2 DLC packs hold no
characters or models. Built on the Skate 3 marquee code (`open_marquee_cas(..., source, game_big)`), from each game's own
`data/content/marquee.big`:
- Ids carry that game's marker (0x5332 / 0x5331), mixed with a hash of the recipe and part, so a player without the game's files, an
  older build and the Skate 2 port all take them as that game's items and show the slot's default (`default_unloaded_foreign`;
  online to the port: `record_text_without(..., 6 | 8)`). Their files are read under `data/s2mq/` / `data/s1mq/` so nothing collides
  with Skate 3's names. `Part::marquee` marks them; the Y filter shows them only with the game's row and the Marquee row on.
- Skate 1's "Leg" is a whole outfit welded together: `cut_marquee_piece` takes the pants, shoes and cap out by connected pieces.
  Its haircuts with a welded cap are split by mesh. A further material of an outfit is a shoe-only picture (Chris Cole's black and
  white pair): left out, it painted shoes over the pants.
- Cloth: the same ROPA effects, from the game's `data/big/ropa2.big` (Skate 2's key is the model header's id; a Skate 1 part file has
  no header: the first 8-aligned value in its first 4 KB that names an effect). Only parts whose own material was cloth. Found for
  12 of 12 Skate 2 cloth parts and 28 of 29 Skate 1 ones.
- Tops are fitted with their layers moving together, as Skate 3's marquee tops, except Skate 2's three one-layer tees
  (`ai_skater_03/04/05__shirt`): that way's averaging left the back of the jeans through them.
- Left out by a fixed list (`marquee_repeats.hpp`, with the reason in the log): items found wrong when every one was photographed
  from the front, side and back. Mostly Skate 1's haircuts: Skate 1 painted them on the pro's own head, so the mesh alone is bald or
  see-through.
- Menu pictures: `assets/art/marquee_cas_icons/s2_*.png`, `s1_*.png` (`tools/render_skate1_icons.py --set marquee`).
- Worn on Skate 3's skater (2026-12-24, every item photographed and looked at by several reviewers), all for these two games' items only:
  - Hair: those games painted hair on each pro's scalp. The strands are lifted off the scalp worn (`lift_hair_off_scalp`) and a scalp in the
    cut's own hair put under them (`add_scalp_layer`, `hair_scalp_patch`), when the skater is put together. SKATE3_NO_SCALP=1: without.
  - Hats: any hair under them is pressed in (`fit_hair_under_hat`; Skate 3's own hat hair came through the back of their bands).
  - Trousers: a waist lower than Skate 3's is brought up to it (`raise_waist`: 4 - 11 cm on ten pairs), the back of the hem kept outside the
    shoes worn (`hem_over_shoes`).
  - Tops open over nothing (`kOpenTops`) are worn over Skate 3's undershirt. A short sleeve gets the bicep arms even when its character's own
    arm part is his hands only (Skate 2's Danny Way).
  - Skate 1's boards: their specular and detail maps are laid out for Skate 3's deck like the picture (left as they were, the atlas's trucks
    and wheels shone through the graphic).
- The cloth effects are read on the worker that builds the skater, outside the lock the frame takes; the four archives are opened without
  reading every entry (`BigArchive(path, false)`).
- Without that game's files: a demo's skater wears the slots' default items (`CasSession::profile_text_here`), Quick Change leaves the item in
  the save (`record_to_save`), a stacked ring / prop whose first one is missing moves up. Online: the undershirt's material counts too, and a
  marquee haircut's stand-in is sent with its colour (behind the "without" lines, so an older build colours it).
- SKATE3_MARQUEE_LEFT_OUT=1 lists the items left out too; SKATE3_PREVIEW_BODY=skate2|skate1 photographs on that body.
- Not done: Skate 3's own marquee haircuts show the scalp the same way (Chris Cole, Coach Frank); Skate 3's own marquee clothes still do not move (their cloth effects are in `miscload.big`; the flag is off for source
  marquee); the Skate 1 haircuts left out could come back with a painted-scalp layer (`add_scalp_layer`, not solved).

## Waists: Skate 2's and Skate 1's trousers on the skater (HOST, 2026-12-25; user: "make sure all the skate 1 and 2 pants dont do that thing where they like clip on the skaters waist and u can see where the bottom of the torso is", "make sure the belts also move so that they fit on the skate 1 jeans", "i dont want the pants to spike out by the waist")

- The fault, measured on all 94 pairs (`tools/deck_viewer/waist_fit_tests.cpp`): Skate 3's trousers have a tall waistband (y 1.03 m, a boxers' band) its bare torso
  ends inside. Skate 2's are as high but up to 1 cm INSIDE that torso, whose lower edge hung over them; Skate 1's end 2 - 3 cm lower at the
  sides, so one looked into the body (no back faces are drawn). On Skate 1's own body they fit. Under a top the fault was wide trousers coming out through it.
- The steps (assets/src/foreign_cosmetics.cpp from "==== waists ====" on). Every distance in them is PROVISIONAL: by eye and by the tool, none is the games'.
  What of the body meets the trousers is a bare torso, or the belly that comes with the arms under a short top (`has_belly`), or, under a pack's crop top (`covers_waist` false), the bare torso the game puts under it (`Request::skins`).
  - On skin: `waist_weights` as_waistband (their waistband bends as Skate 3's waistband; taken at the same height they bent as its lap and sank in at the
    fly), `widen_waist` (only where the body stands over 2 mm out of the waistband's upper 3 cm; squeezed in instead, the belly looked pinched; widened
    by any more than that the hips came out boxy), `tuck_torso` (the skin's lower edge split finer, lengthened
    10 cm, kept inside them, by them over the first centimetre and further in the further down: straight in from their edge, one looked past the belly into them from
    above; ALL of it below their edge on their weights: left partly on the spine it came out at the fly in every crouch; above it less and less over 4.5 cm:
    over 15 cm the belly caved in over the waistband in a crouch, Skate 3's own hangs over it), `line_waist` (an
    inside, and a floor of their own cloth 8 cm down: a floor of skin showed as a shelf and as hairlines through the seat).
    The added skin repeats the picture of the belly's last 12 mm to and fro; its second picture, the tattoos', goes straight on (mirrored, a tattoo over the
    belly's edge came again upside down; that part of the chart is empty for 28 mm).
  - Under a top: `waist_weights` (as Skate 3's jeans at that height, whose shirts are made for it), `press_under`: 5 mm inside the top; from 8 cm over its hem up no
    wider than Skate 3's jeans; nowhere narrower than those or than the leg in them (a shirt drawn in at its hem crushed them to a tube, thighs came through
    shorts); below the hem 2 in 10 wider at most, down to the knees. `close_hem`: a hem open over 36 degrees or more above the waist (Coach Frank's
    polo, a beater) goes on down into them with a strip of its cloth; less than that is an open jacket's front edge, not when an undershirt is worn.
  - `belt_on`: up or down and tilted as ONE flat ring to the trousers' own waistband (boxers that are a piece of the mesh of their own left out; Cardiel's are not:
    never up), outside the cloth that is over 3 cm wide there (loops are less), in where it hung free, bending with them. Within 1 cm it stays as made.
  - Plain shorts, women's too, are kept outside Skate 3's legs (`fit_garment_layered`, `most`: a single far push stood out as a wing between the legs), Skate 1's
    with 1 cm of room more (`swollen`), each leg bending with its own thigh (`leg_weights`); men's on Skate 2's / Skate 1's body outside that body's legs.
  - A pack's trousers with their own mesh are left as their maker shaped them (only the belly is tucked in); its stiff belts go with the others, its
    chains (cloth, or `over_clothes`) do not.
  - Trousers without body-shape targets (Skate 2's pros') take Skate 3's jeans': on a fat skater the belly hung over them like a hat.
  All at the base shape and at both ends of Body Shape. They run when the skater is put together (`CasLiveSkater::build`, on the worker, kept for the last outfits);
  Skate 3's trousers with Skate 3's clothes on Skate 3's body go through none of them. Saved skaters in such clothes are built once again
  (`foreign_cosmetics_build_version` 7).
- A joint one part takes from another (`transfer_skin_weights`) must keep its name AS SPELLED: the game poses joints by the exact name. In capitals, a belt (first
  in the skater's order) left the trousers' thighs in the bind pose; the tool, which compared without case, could not see it.
- The tool: it builds each outfit as the game does and draws its waist by itself from 60 sides; `hole` = cm2 seen through, `poke` = cm2 of one thing through another,
  `spike` = mm the outline bulges under a hem; the worst of Skate 3's own trousers under the same top, view by view, is the measure. ctest `waist_fit` (needs
  SKATE1_DATA / SKATE2_DATA, else skipped; about 60 s on every core). `--sheet` draws outfits, `--lines` says what was done to each, `--save` writes them to
  ride (`--character FILE --script-input ... --demo-record`, then `--demo-play ... --render`), `--list` gives the codes for real pictures:
  `--cosmetic-thumbnail-retail "<code>+<code or bare>@<turn>/<height>/<clip or crouch>"` (SKATE3_HIDDEN_UNCAPPED=1 is ten times faster; not for simulated tops, they
  have not settled). What it does NOT see: leg skin through shorts, trousers crushed too narrow, stretched pictures, names. Pictures decide.
- How it was checked (2026-12-25): every pair photographed before and after, 28 pictures each (bare, crouched, tees, belt, its own game's body), looked at by 16 + 3
  helpers who had built none of it; the first round found every item marked above as wrong, which the numbers had passed.
  Round 2 (8 + 1 others): squashed or widened waistbands, boxy hips, smeared skin on Skate 1's / Skate 2's bodies, thighs through shorts, fixed. Four code reviewers after that:
  the tattoos, pack crop tops, trousers and belts, shorts on the other bodies. The last pass over all pairs was by the one who built it (the user stopped the
  helpers), every pair in 28 pictures, before and after: 0 of 94 open in the tool and in the pictures.
- Known and left: a coin-sized spot of skin at the knee of Skate 1's cargo shorts in the deepest crouch; two belts where a pair has one of its own; the hems of Skate 2's pros'
  cargo shorts (Cuz) come out pointed at the knee in a crouch; a dark crease on the women's retro shorts in it.
- Skate 1's body (user, same day: "Clean it up"): its torso ends up to 6 cm over six of its pros' low jeans (Alex Chalmers, Pat Duffy, PJ Ladd, Rhyan Gallant, Rob Dyrdek, Terry
  Kennedy); `raise_waist` was left out there and the lengthened skin showed streaks: it runs on every body now. Skate 3's OWN trousers got the tucked belly there but no inside
  (`line_waist`), a thin gap at the sides on all 65 pairs: they get it now. Every pro's pair photographed on that body, before and after, five views.
- Open: Skate 2's open women's jackets and MQ3 ai_skater_03's shirt are see-through at the chest with ANY trousers. For the jackets the cause is known: they ask for the
  undershirt "under open long sleeve", which only the men have; the women's is "under shortsleeve" (InnerCutType), so none is worn.
  Skate 1's leather and denim tops and its short-sleeve button-ups show the background low in the open neck too (seen by the shirt collars' session, 2026-12-25).

## A marquee cut under a hat (HOST, 2026-12-21; user: "is it possible to use the same deforming target the backpack uses to stick the mesh
to the body to get like the skate 1/2 MQ hair to always go under the hat", then "build it")

- Before: a marquee cut has no hat cut (HairModelType full, its own HairStyle), so under a hat that asks for hat hair Correct's
  GetHairModelByStyle fell back to the first hair part: the skater lost the cut. Skate 2's cuts have their own hat cuts and Skate 1's
  pairs (cachair_ / cachathair_) likewise; unchanged.
- Now (create_skater.cpp CorrectHair) a marquee cut stays under such a hat, and the live skater presses it in under the hat as worn
  (cas_live_skater.hpp after the backpack fit; `assets::fit_hair_under_hat`, by hair + hat + head; SKATE3_NO_HAT_HAIR_FIT=1: as it
  is). Not the backpack's way (that wraps a strap along the body's normals and takes the body's weights and targets): the hair already
  rides the head's joints and targets, so only its shape changes. Directions from the skull's middle (9 cm under its crown) in 5 degree
  bins; in each the hat's inside radius (its triangles sampled every 1.5 mm, the nearest; a snapback's opening filled from the crown
  above and the strap below) and the skull's outside. Where the hat covers, the hair between the skull (2 mm off) and its furthest point
  is squeezed along the direction into the room under the hat less 4 mm, so its layers keep their order. (`edge` 3, until 2026-12-25:) Over the hat's lowest three
  bins (15 degrees: its band) the squeeze fades in from none at the edge, and under the band the cut is as it is (user, of a fringe
  pressed flat under a beanie's band with skin bare under it: "by the edge smooth it through it doesn't matter if it clips a little
  just along as it's clipping on the underside"; an ease UNDER the band, tried first, pulled the fringe up and left the skin bare).
  A point is never left past its own bin's room over the band (a fedora's pinched crown, a helmet's vents: specks came through).
  Headbands (RequiresHairModelType full) are untouched; hats that ask for no hair (none: Skate 3's folded and bobble beanies among
  them) still take the cut off, as retail does for its own cuts. SKATE3_HAT_HAIR_EDGE=<bins>: another fade (HOST diagnostic).
- Checked: foreign_cosmetics_tests (a ball head, a cap with an opening, a 13 cm hair shell: 3104 points outside the cap before, 485
  after, all in the band's fade; over the band and in the opening at 9.6 cm; nothing under the band moved). Pictures (the cosmetic picture tool with the new HOST
  diagnostics SKATE3_PREVIEW_HAT=<picture name> and SKATE3_PREVIEW_LIST=1): the 33 men's and 2 women's marquee cuts under Skate 3's
  fitted cap, backward cap, New Era, beanies, bucket hat, helmet, fedora, five panel, castro cap, a Skate 2 cap and three marquee hats,
  front and back (session notes). The picture tool now waits for a shader set to finish compiling before it takes a picture (user:
  "its cause the shader aint compiled"): before, a first run drew the hair flat and faint.

### No bare skin in a cap's opening (HOST, 2026-12-24; user, a picture of Skate 3's trucker cap over Skate 1's messy shaggy from behind:
"make it not have bold spot")

- Two causes. Skate 1's hat cuts end below the top of a snapback's opening (its own caps sit lower) and ask for a head without the painted
  scalp. The pros' cuts were pulled into the skull there: the cap's lining crosses the opening up to 2.5 cm inside the head, and the fit took it
  for the hat's inside.
- The opening (`fit_hair_under_hat`): the bins of a column between the hat's strap and its crown with none of the hat outside the head, 50 degrees
  either side of straight back and up to 40 degrees over level. That is a turned cap's too, and not a helmet's gaps at the ears, the forehead in
  a cap worn backwards or a dent in a felt hat's crown.
- A pro's cut: within three bins of the opening it keeps 2 mm off the skull, under the crown's outside less 3 mm. Elsewhere the fit is as it was.
- Skate 1's hat cut (`hat_cut`) is not pressed (since 2026-12-25 only where a cut has no whole twin: "The hair behind a hat"): in each column of the opening its top four bins (20 degrees) are drawn up along the skull until
  its edge is two bins past the opening's, as far off the skull as it was but 3 mm inside the crown. The columns next to the opening go with it and
  fade out over three more. Under a hat without an opening nothing moves.
- The painted scalp (create_skater.cpp CorrectRostral): under a hat that asks for hat hair a Skate 1 or a pro's cut takes the head with the hairline
  shadow in the hair's colour, as 18 of Skate 3's 22 men's hat cuts do. Only for the skater as built: the record keeps its own head, so with the hat
  off it is as before.
- `foreign_cosmetics_build_version` 6: a saved skater, setup or teammate wearing another game's item is built once more.
- Known: on some pros' caps (Koston, Kalis, Marc Johnson, Ryan Smith), Skate 1's billed beanie and the corners of its adjustable cap the head itself
  pokes through the cloth. Those spots are now hair-coloured instead of skin, not gone.

### Skate 1's hats on Skate 3's head (HOST, 2026-12-25; user: "The skate one hats don't sit properly on the head, and the hair clips through, the hat clips through. They need to be fixed and sit properly on the head.")

- Three causes, for all eight models (99 hats) alike:
  - They stood too high. Skate 1's hats leave about 3 cm over its own skull; stretched with the hair (`fit_skate1_headwear`) they kept all of it. Its
    skull ends 1.4 cm lower than Skate 3's, so unstretched they leave 1.5 - 2.5 cm, as Skate 3's own caps do (1.0 - 3.0).
  - Skate 3's skull is fuller behind (at y 1.72 it ends at z -8.3 cm, Skate 1's at -6.4): its back came out through the caps' corners and the beanie.
  - Hair was pressed in under the marquee hats only. Skate 3's hat hair is cut for its own caps, which reach 3 cm further down behind.
- Now `fit_skate1_hat` (cas_live_skater.hpp geometry(); not the pros' hats, which are fitted from their own heads): widened x1.09, moved as one piece (1 cm at
  most) and pushed out until 5 mm clear (`fit_marquee_headwear` from Skate 3's head onto itself), then its faces kept clear of the skull too
  (`push_outside`: the caps are so coarse that the skull came through between points that were clear; over the ears only, else the helmet's rim and the flat
  cap bent round them). And any hair under any Skate 1 hat is pressed in (`fit_hair_under_hat`); Skate 1's own hat cuts are drawn up over
  the opening first, as before, and then pressed.
- P: the 5 mm (the marquee hats' room) and the x1.09 (the hair's). On Skate 1's own body its hats stay as made, only the hair under them is pressed.
- Tried and left out: fitting them from Skate 1's head as the pros' hats are (`fit_marquee_headwear`, crowns met): they stood 1.4 cm higher still, a bare strip
  over the ears.
- Measured with the game's own builder (`CasLiveSkater`), drawn from 25 sides by a small z-buffer, hair cut out by its map: the worst view's cm2
  of skull and of hair in front of the hat's outside, before -> after.
  | hat | cm over the crown | skull through | Skate 1 hair through, 10 cuts, the worst | Skate 3 hair through, 18 cuts, the worst |
  |---|---|---|---|---|
  | cap_adjustable_LOD | 4.1 -> 2.4 | 18.0 -> 0.1 | 15.3 -> 1.3 | 11.8 -> 0.4 |
  | cap_newera_LOD | 3.2 -> 1.7 | 15.6 -> 0.0 | 6.5 -> 2.1 | 3.7 -> 0.0 |
  | hat_military_LOD | 3.9 -> 2.2 | 0.0 -> 0.0 | 1.0 -> 0.8 | 0.0 -> 0.0 |
  | hat_fedora_LOD | 3.9 -> 2.3 | 0.0 -> 0.0 | 0.1 -> 0.0 | 0.0 -> 0.0 |
  | hats_beanie_billed | 1.5 -> 1.3 | 67.5 -> 0.0 | 133.5 -> 3.6 | 73.5 -> 1.7 |
  | hats_bucker | 5.5 -> 3.6 | 0.0 -> 0.0 | 0.0 -> 0.0 | 0.0 -> 0.0 |
  | hats_diver | 1.0 -> 0.7 | 0.0 -> 0.0 | 2.8 -> 0.0 | 0.0 -> 0.0 |
  | helmet_generic | 4.8 -> 3.0 | 0.0 -> 0.0 | 18.6 -> 5.4 | 4.1 -> 2.5 |
- `foreign_cosmetics_build_version` 10: a saved skater in another game's items is built once more.

### The hair behind a hat (HOST, 2026-12-25; user: "the hats sit on the head better but its still messing up the hair in the back on the head", with the new skater's own hair under every Skate 1 hat; "some of the MQ2 hats also dont sit well and mess up the hair")

- The bare strip. Skate 3's hat cuts have nothing over y 1.70 and nothing at the front (z over 4 - 10 cm): its own caps cover the rest, down to y 1.64 behind.
  Skate 1's end at 1.67, the marquee ones are tilted: the cut's upper edge and the scalp over it showed as a dark line round the back. Now, under such a
  hat, the live skater takes the whole cut of the same style, game, gender and colour and presses that in (cas_live_skater.hpp; the record and Correct
  keep the hat cut, so nothing changes online). Skate 1's cuts are done so under every hat: their hat cuts stood up to 35 cm2 out over Skate 3's bands.
- The press (`fit_hair_under_hat`). Its directions went out from the skull's middle at any height: a lock hanging 10 cm behind the neck lay "over" the
  beanie's back and was pulled in under it (thin strips, bare neck). Under the middle they are level now, bins of 9 mm: what hangs under a hat's edge is
  under it, and every point keeps its height. With `edge` 0, what the skater is built with, the hair is pressed all the way to the hat's edge and comes out
  to its own shape over the four bins under it; before, a fringe of it stood out over the band. And a hat's lining or inner brim that runs into the
  head no longer takes the hair in with it (that was done round a cap's opening only).
- The back of the head. `fit_marquee_headwear` keeps a hat's points clear of the skull's top 10 cm; caps reach 12 - 20 cm down behind, and there the scalp came
  through (Skate 2's Gallant, Dyrdek; Skate 1's Ladd, Rattray, Gallant; Skate 3's Koston, Kalis, Marc Johnson, worst 31 cm2). `hat_off_skull` keeps the faces 5 mm out
  over the ears and down the back. Not for the headband (it is worn over the hair and tore) and, for Skate 1's own eight hats, over the ears only: they end above
  the nape and their rims bent. Skate 3's pros themselves are built elsewhere (marquee_skater.hpp): unchanged.
- A marquee cut is no longer lifted off the scalp once it is pressed in under a hat (`lift_hair_off_scalp`): it came out through a tight cap's crown again.
- P: the 3.5 cm, the 9 mm, where the back of the head begins (4 cm behind the skull's middle).

## The Hair colour on a marquee cut (HOST, 2026-12-21; user: "make it so the hair on marquee can be recoloured")

- Before: a marquee cut's material is the game's plain hair program (marquee_hair -> default_hair, 35 cuts; six of them its ROPA twin).
  It has no i_modulateColor, the input Skate 3's CAS hair (cac_hair) takes its colour through, so the Hair colour, its sliders and its
  code changed the brows and the beard and never the cut.
- Now a marquee cut counts as an item tinted whole (create_skater.cpp whole_tint_part): a colour picked for it goes out as
  `tint Hair <base> <highlight> whole` (bank word 14, times the whole diffuse; a preset picked is kept as its hex, as for those items).
  The pros' maps hold their own hair colour, most of them nearly black (95th percentile of the brightness 22 .. 105 of 255, Big
  Black's 220), so while a colour is picked CasLiveSkater greys the map with its light strands at 200
  (`assets::marquee_hair_to_grey`): any cut takes any colour. The first colour rebuilds the skater (the map changes), later ones are
  patched in place, as before.
- A preset's NAME in the record (every skater from before, the game's default) is not a picked colour: the cut keeps the pro's own.
  In the colour row its own colours are the place left of the first swatch (no swatch highlighted): left from the first swatch brings
  them back. A skater whose hair colour was already a hex one (sliders, a code) shows it on the cut now.
- Seen as picked (2026-12-23): between 41535ed0 and this fix a colour picked for a cut was stored squared, as the game's own hair program needs
  it. The cut takes it before the picture is squared, so it came out much too dark and too red. `cac::takes_program_tint` asks the worn hair
  (research/modding/CUSTOM_COSMETICS.md "Recolouring and hex colours").

## A top off: the bare torso of the skater's gender (HOST, 2026-12-03; user: "taking your shirt off when female puts the male arms on")

- R (data test cas_dlc "topless"): the bare torsos (`arms_female_wholetorso_female`, `male_arms_wholetorso_male`, IsSkinned) are whole-torso
  meshes with the arms; they name no ArmModelRequired, so Correct gives no arms part with one (a woman's or a man's). RemovePart's stand-in
  (CreateSkaterScreen::bare_torso_part, CasSession::bare_torso, the custom tops' skin line) took the first bare torso of the gender of the
  ARMS part in the record.
- P: they take the skater's gender (record.male); Correct also swaps a bare torso of the other gender (a record saved so) for the skater's
  own. Checked: a woman's tee off, a jacket over an undershirt off, the Skate 2 body, a man's arms left in her record, a man's bare torso in
  her record, going into the game: all her own whole torso. NOT reproduced: the male arms the user saw (default Remove Item, the ce_women
  Crop style then Remove Item, the tattoo flow all gave her own); asked the user for the steps.

## Several tattoos, Custom Tattoos, no scale limit (HOST, 2026-12-03; user: "allow multi tattoo, like I can with cosmetics, also allow a person while on tattoo editor to just be able to drag a png in and it then be a tattoo you can use that shows up in the list, remove the scale limit too that skate 3 has")

- Record: retail keeps ONE tattoo per zone (stamp key 3 / 4, `locations` / `placements` [1] / [2]; SKATER.P holds only that). The port
  keeps that one as the zone's own (the one the adjust screen moves live through FrameParams::cas_graphics) and the others in
  `Record::tattoos` {zone, location, placement, path, material} (zones 5 / 6, face and hands: next section), saved as record.txt `tattoo` lines (kept on load while the txt's
  stamp of that zone is the save's). Swap Skater setups carry them in their host text (SKATER_SETUPS.md).
- Flow: the region menu no longer asks ID_CAC_*_TATTOO_CHANGE_CONFIRMATION and no longer moves the zone's tattoo there: the region is
  remembered (FeState::tattoo_location). The tattoo list toggles like the ring lists: A on one not worn at that region puts it on (the
  zone's own joins the others; the new one takes the zone's slot) and opens its adjust screen; A on one worn there takes it off (a
  zone whose own went takes the last of its others back into the slot); the remove entry takes off every tattoo at the region; X
  (Adjust) brings a worn one back into the slot and opens its adjust screen. The tattoo grid's tiles have no status icon (the movie
  asks CAC_GetInfoPanelType for the highlighted entry only), so a worn one is not ticked. A in the adjust screen returns to the list;
  Tattoo Categories now has B Back (retail: none, a tattoo had to be picked or removed to leave), which puts the shirt / pants back.
- Custom Tattoos: the last tattoo category (option 124) lists the player's pictures (the Custom Logos folder, `custom-graphics/`; a GIF or MP4
  plays as a zone's own tattoo). A PNG / JPG dropped on the window while the tattoo screens are open is imported as for Custom Logos and the Custom Tattoos
  list opens on it ("Added X to Custom Tattoos."). Test aid: `--menu-input "F:drop=<file>"`.
- Scale: the tattoo adjust screens skip retail's max-15 scale and the StampUVConstraint fit (Custom Logos' Unlimited path).
- Drawing: the profile text gives the zone's other tattoos as stamp lines of the same part BEFORE the zone's own (a reader takes the
  last line of a part as its stamp and earlier lines of the same tattoo zone as others; an older build, online, keeps the zone's own).
  CasLiveSkater bakes the others into the part's tattoo chart (assets::cas_tattoo_chart, the second-UV square, map kind 16 -> bank
  word 15): cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a), so the chart is the others' ink multiplier (white = none)
  and map.frag's i_decal fetch (s3_decal_grad / _lod, bridged by tools/generate_character_shader.py) returns the stamp's multiplier
  times the chart's. The player's own pictures among them also get the colour fix the zone's own picture gets (word 13 path): their
  colours over one another (map kind 17 -> bank word 19), laid over the lit result at its brightness.

## Face and hand tattoos (HOST, 2026-12-25; user: "add face and hand tattooos pls")

Retail has none: its stamp zones are shirt, upper, lower, board and hat. Code: assets/cas_surface_tattoo.{hpp,cpp} (places, painter),
create_skater.cpp (menus, record, profile text), cas_live_skater.hpp (parts, live moving), main.cpp `cas_ink_camera`, map.frag.

**Why not the stamps' path (MEASURED on the meshes of Skate 3, 2 and 1).** A stamp is placed on the second UV:
- Hands: every hand vertex of Skate 3's wrist-down arms has UV1 = (0, 1); the other arms and the bare torsos have 4 to 28 hand vertices
  elsewhere. Skate 2's wrist-down arms and all of Skate 1's have no UV1.
- Heads: Skate 3's woman mirrored and mostly without area, Skate 2's no better; Skate 3's man mostly UV0 again, with triangles across charts.
- cac_face's i_decal is the live facial hair and s3_with_tattoos forces alpha 1: the body's tattoo chart on a head would hide the face.

The diffuse chart (UV0) can be painted: left and right are apart and not mirrored on every head and hand; the largest island of a head (face
and neck) overlaps nothing (0 texels of a 1024 grid, five heads). But a placement cannot be kept in UV0:
- It differs per gender, body and sleeve cut. The back of the left hand: (.677, .365) on the man's wrist-down arm, (.677, .903) on his bare
  torso, (.745, .091) on Skate 2's man, (.899, .390) on Skate 1's.
- It is stretched: median 1.3 to 1.75 on faces (Skate 1's right cheek 3.2), 2 to 3.5 on hands (up to 6.5), and turned by up to 31 degrees on
  faces, 180 on Skate 3's hands.
- Hands are small in it: 3.8 to 7.6 texels a cm (a head 10.7); 5 cm of hand on a bare torso is 24 rows of 1024.

**Places** (`Record::Tattoo` zone / location; bind pose, metres, y up, face +z, the skater's left = +x). The left one of a pair; the right one is
its mirror image, its left and right limits too:

| zone | location | spot | faces | width | limits: left, right, up, down |
|---|---|---|---|---|---|
| 5 face | 0 Forehead | 0, 1.690, .1 | 0, .34, .94 | 4.5 cm | 6.5, 6.5, 4.5, 4 cm |
| 5 | 1 / 2 Left / Right cheek | .0472, 1.6017, .0762 | .73, -.19, .66 | 3.5 cm | 4.5, 5, 4.5, 5 |
| 5 | 3 / 4 Under left / right eye | .0325, 1.6262, .0890 | .30, .13, .945 | 2 cm | 3, 4.5, .5, 4.5 |
| 6 hand | 0 / 1 Left / Right hand | .5625, 1.033, .108 | .53, .83, -.17 | 5 cm | 5.5, 3.6, 4.8, 7.5 |
| 6 | 2 / 3 Left / Right knuckles | .5901, 1.0172, .1181 | .73, .665, -.147 | 5 cm | 4.2, 4.2, 4.2, 4.5 |

One spot serves every mesh: the nearest skin facing its way is taken, none past 2 cm (on the game's own heads and arms the test holds it to
12 mm). Up is +y on a face and towards the wrist on a hand, as the arm tattoos' top is towards the shoulder.

**Placement** {rotate, scale, x, y}: radians; width = 10 cm / scale (larger = smaller, as every stamp's), height by the sheet's shape;
x / y = metres walked along the skin from the spot, to the tattoo's right and up as seen from outside. `checked_ink_placement` (record, menu,
reader and painter) holds it: finite, scale .5 to 25 (20 cm to 4 mm), (x, y) inside the ellipse of the four limits. These are where a push that
way first comes to something (hairline, ear, lashes, thumb, sleeve, the middle of a finger's back) on the five heads and every sleeve cut. At most
16 a skater (`cas_ink_most`).

**Painting** (`cas_ink_chart`). Where a tattoo is is told by the unshaped skin, its size and form are measured on the skater's own shape (face
sliders, Body Shape): the same skin whatever the shape, and a circle stays round on a wide face.
- The spot is walked by (x, y) in 3 mm steps. On a hand over joined skin, never across to another finger; past the knuckles it goes over to the
  nearest finger's line and along the middle of its back (fingers by the part's skeleton), and it stops where the skin turns 66 degrees from the
  back. On a face it goes over the gap of the lips or an eye.
- On a face the spot looks the way of the skin smoothed over 20 mm, so a lip or an eyelid does not tip it into the fold; none stands inside the
  mouth or a nostril (skin that looks at other skin within 3 cm).
- The picture lies across the mean way of the skin under it (one point's, on a brow or a knuckle, would lean it), and a point's offset there is
  lengthened to the arc along the way the skin bends: exact on planes, spheres and cylinders, so it wraps instead of stretching.
- Inked: skin within 75 degrees of that way (fading out from 65). On a hand also joined to the spot by a way at most 1.25 x the straight one
  + 4 mm, and within 75 degrees of the back's (from 60): no ink on the palm. A tattoo that has come onto a finger is that finger's alone.
- Heads: only the largest UV0 island (no eyeballs, teeth, mouth, ears), and none on lids and lashes: an ellipse round each eye's opening seen
  from the front, 5 mm past it at the sides, 6.5 above, 3 below, and 2 mm more until the ink is whole. Skate 1's lids go on behind the
  eyeball: that fan is left out.
- Joined by position, not UV: a picture crosses a UV seam whole. A player's picture is used at most 512 a side (`cas_ink_sheet`).

**Chart.** One window of UV0 a part round everything inked, as fine as its sharpest picture needs: 35 to 100 texels a cm of skin on both axes,
at most 768 K texels and 2048 a side (coarser past that). Its margin repeats the edge texels (4 to 8, for the mips), then 8 clear ones. `ink` =
multiplier, white = none; `colour` = the player's own pictures, straight alpha, as CasTattooChart.
No ink on the beard and brows the game paints into the head's map (`FaceHairBuilder::apply`'s `painted`: a black haired head against the bare
one; Skate 1's brows by a box on its map, PROVISIONAL, by eye; a beard's edge softened over about 4 mm). The live facial hair is drawn over the
ink by cac_face, so only `colour` keeps off it.

| map kind | bank word | |
|---|---|---|
| 18 | 26 | ink chart (0 = none) |
| 19 | 27 | colour chart (0 = none) |
| | 28 .. 31 | the window, floats: chart = (uv0 - w28..29) x w30..31 |

A part without them has no chart and the bank it had: 1,034 materials (maps, banks, attached textures) and 184 facial hair cases of Skate 3's
and Skate 1's hash the same before and at 196b762b (with Skate 2's, 1,523 and 248, at 219841ff). Of 407 pictures of skaters without them (at
355a5536) 373 are the old build's within 2 of 255; the other 34 differ in under .03 % of their pixels, nearly all long sleeves, as two runs of
one build do.

**Shader** (map.frag, native characters). `s3_skin_ink` reads either chart at the pixel's place in the window, nothing outside it, where it is
wanted: its result kept across the program switch slowed every skater down (up to 1.7 x a pixel's time with lamps and sun on).
- Before the program: the ink's square root goes into the diffuse's tint (s3_host_diffuse_tint), as every program squares its diffuse. So it
  needs no i_decal (Skate 1's cac_cloth skin has none) and no generator change.
- The skin's shine (HOST, a look choice; arm tattoos keep the game's): the programs add gloss^2 x highlight after the ink, which on a dark, sunlit
  face turned black ink grey (57 % of the ink's light on the darkest tint tried, 14 % on a light one). The highlight's colour row (m_params,
  s3_native_lamp_registers) is taken x 1 - .6 (1 - the ink's brightest channel): 39 % less over the game's black (90 of 255), 60 % over a
  picture's full black.
- That row and the sun colour's (the Overhaul's Sun Temperature) are asked for in s3_native_constant only at the registers they can be (6, 7, 10, 11, 15, 16,
  17): the number is a literal in the programs, so all the other rows' tests are gone. MEASURED against f89f7352 without ink (RTX 3070, full-screen
  layers, fastest of many): skin and clothes 7 to 37 % faster in the slim sets, 2 to 8 % in the whole pipelines, hair 5 to 10 % slower
  (.04 ms for a screen full of hair: the driver's register allocation). 1,408 off-screen pairs over 11 sets: no pixel differs without ink
  from f89f7352, nor with ink from the version before the gate; SPIR-V: no implicit read or derivative inside the switch, 3 new reads, all
  with explicit gradients, spirv-val clean. Not run on an RTX 50, AMD or Intel card.
- After the program: `colour` over the result at its brightness, as word 19's.
- Subsurface Skin squares the raw albedo: its colour is multiplied by the same ink.
- The charts' gradients are the diffuse's, taken outside the program switch (a fetch finding its own mip in there loses an RTX 50).

**Profile text** (wire, online, demos, replays), after every other stamp line, nothing when there are none:
`stamp|stamp_png TattooFace|TattooHand <material> <rotate> <scale> <x> <y> <location> [<picture> <revision>]`
- The slots belong to no part, so an older build accepts and ignores the lines. RUN: v.0.4.1's, v.0.5.0's and v.0.5.1's own text check, parser
  and puppet builder with 1 and 16 lines: the same skater. The last number is the LOCATION, one digit.
- A new line kind makes old builds refuse the whole look; a new zone digit on `Arm` / `Rostral` passes their check, then changes the arm (run
  as a control).
- 16 lines are 1.2 KB, with own pictures 2.3 to 3.9 KB, of the 16,384 a look may have. A look too long with them goes out without them
  (`online_local_look`), not as the stock skater.
- Own pictures go to others as any `stamp_png` line's, in the lines' order up to 24 items / 32 MiB, so the clothes' and the board's first. A
  GIF or MP4 worn on the face or hands only goes as a still in full size (`WornPicture::still`). A Skate 2 player's game gets none.

**Record.** Only `Record::tattoos`, record.txt's `tattoo` lines: never `stamps` / `locations` / `placements`, so SKATER.P is unchanged.
apply_host_overlay always applies them (the save has no own one to match), in the text's order: Swap Skater knows a kept skater by that text, and
another order kept him twice. Its setups carry them; teammates (cac_slot 1 to 4) have no host lines, so they do not get the two rows.
Playing in an older build loses nothing, Finish there drops them.

**Edit Skater.** Body Mods options 136 / 137 -> menus 42 (138..142) / 43 (143..146) -> the body tattoos' categories and list -> adjust menu 44.
- Per tick: LB / RB .01 rad, left stick size x e^.016, right stick .6 mm. Y = upright on the spot in its default size. A and B go
  back to the list (B says Back: the tattoo stays on, the next pick is another one).
- Clothes: a face place takes off hat, glasses and a mask over the whole head (a prop); a hand place the top (a long sleeve covers the wrist;
  `toggle_shirt`, as for the arms) and the pack wrist items with a mesh of their own (gloves: the hand is cut away under them; the game's
  watches stay). X puts all of it on or off together; `dress_again` puts it back at every way out.
- Camera (`cas_ink_camera`): no cac_camera is near enough, so the host looks straight at the place: 38 cm from a face, 40 from a hand, the head
  camera's lens, right of the menu's panel. The skater is turned so the place faces the set's cameras; the camera follows the bone .15 s
  behind, so the loop's sway does not shake it. LT / RT turn him under it, at a right-hand place
  only .9 rad to one side (from 1.1 on the leg beside the hand comes before the camera) and 3 to the other. The board, held in the right hand,
  is not drawn for the hands.
- Deleting a picture in Custom Logos takes off every tattoo of it, on the body too (before: only a zone's own one).

**Moving one** changes charts only: at most every 2nd tick the worker paints the moved part again, mips included (`CasLiveSkater::repainted`), and
`patch_character_maps` swaps kinds 18 / 19 and words 28..31 in one frame without a wait for the GPU (`stream_together`: once up to 16 MB instead of
2 a frame; more than 15, or behind other textures in the queue, waits). The face and body sliders move the skin at once and the ink is painted
after them the same way. A first or last tattoo of a zone, or its first or last own picture, is a whole build.

**Parts.** Rostral takes the face's; Arm, OuterTorso and the skin under a shaped top (`...Skin`) the hands', if cas_db says IsSkinned. Never
a marquee character's or a pack's part.

**Limits.** GIFs / MP4s show their first frame (painted). Performance Mode's plain path draws no tattoos, these included. None on a pack
character (Body Mods > Characters).

**Traps.**
- World materials use bank words 26 to 29 for other things (WORLD_MATERIALS.md, UV scroll): these are ink only for a native character.
- An older build cannot read a .native.s3matx with kinds 18 / 19 (it throws), yet calls the file current. A cached skater needs a name an older
  build does not make: the saved skater and setups go by their text (theirs has no such lines), a demo's is `demo-ink-<id>`.
- A stamp line that names a real part is that part's stamp: TattooFace / TattooHand are caught before the stamp branch.
- The material cache key has the part's model and shape, since the paint depends on both.
- A built skater is kept by its look's text, which has no painter version: after a change to the painter delete `local/cache/skaters/demo-*`,
  `local/skater-setup-models` and `private/cas/custom.*`, or tests show the old ink.
- A new row in s3_native_lamp_registers has to go into s3_native_constant's list of registers too.

Tests: cas_surface_tattoo (the painter on made-up meshes and the game's heads and arms, the bank), ink_menu (the screens button by button) and
ink_live (moved in place = a whole build, on Skate 3's parts), both with the game files, and checks in custom_cosmetics, cas_dlc_tests (setups),
online_net (the exact lines) and online_play_pose (a GIF as a still).

Seen in hidden runs (build 355a5536, the painter before the finer charts, the shaped face and the shine):
- Two clients on a local server: the other player sees them, and a change made during the session; the build before this (f89f7352) shows the
  normal skater. Not v.0.5.1's own exe, no real network.
- Finish, restart, card photo, Swap Skater, Party Play (his turn and standing by), Replay Editor, demos and saved replays in both editors,
  `--demo-play`, `--demo-verify` (exit 0). Demos and replays do not carry own pictures, as before.
- Riding, him and her: day and night, Overhaul off and on, a Skate 2 map, pushes, grabs, bails: no flicker. Performance Mode draws none,
  cleanly. The port does not animate the face, so no expressions.
- The final painter and shader (build 7e725a28): him and her, four skins with the arm beside them, small / large face, the three bodies, sleeves,
  watch, beard, moustache, glasses, cap, a small one on a finger, Overhaul off / on. Black ink in the sun on the darkest skin: .44 of the skin's
  brightness on the forehead (.60 before the shine was dimmed), .35 on the arm. Without tattoos him, her and Skate 1 are f89f7352's to the pixel.
- Not seen: gloves (ink_menu only), riding / saving / online on that last build, a real controller.

Open: a 1.4 cm tattoo on a Skate 1 finger is a smudge (sharp on Skate 3). A 12 cm one moved across the nose leaves a scrap of colour at the eye's
inner corner. Square own pictures in their default size overlap between the back and the knuckles of one hand.

Open, older than this: The Skate 1 body shows no upper / lower body tattoos (its skin runs cac_cloth,
no i_decal). A demo whose picture was missing stays without it until its cached skater (`local/cache/skaters`) is deleted. Many own pictures
online arrive slowly, or not all.

## Eyebrow colour and more facial hair (HOST, 2026-12-07; user: "make it so eyebrows have there own colour picker for and make more extensive facial hair types port the ones from skate 1 and 2 and also add goatees")

How the games do it (RECOVERED from the three cas_db files and their textures): there is no beard or brow part. Each head (Rostral)
material is one 512 x 512 diffuse map per skin tone x FacialHairStyle x colour x EyebrowStyle x colour. All three games have the same eight
facial hair words (clean shaven, stubble, soul patch, stache, handle bar, goatee, full beard, billy goat) with different drawings.

- **Getting the hair** (assets/src/face_hair.cpp): a black bearded light head against the clean shaven one gives the hair's coverage.
  Skate 2's face layout is Skate 3's; Skate 1's is brought over by a thin plate spline through 19 face landmarks (PROVISIONAL, by eye).
  Everything is read from the player's own games at run time; nothing is converted or shipped.
- **Styles**: 10 new ones cut from Skate 3's own beard with outlines (7 goatees, a chin strap, two chops), 7 from Skate 2, 7 from Skate 1.
  A game's seven are listed only when that game is set up. Men on the Skate 3 body only; worn on the clean shaven head.
- **Pencil Stache Goatee** (2026-12-11, user: "make this beard" with a reference photo): an 11th cut style, `new_pencil_goatee`: a pencil
  moustache thinning and dipping at the corners, a small soul patch with a gap, a rounded band along the chin's lower curve and a little
  under it. Head map rows (seen in game): the chin's front is ~295..335, below ~345 is under the chin. No thumbnail (the row is text).
- **Brows**: with a colour picked, the painted brows are taken out (men: Skate 3's browless heads; women have none, so the six styles are
  compared and each column filled from the skin around it) and the same brow style is drawn again in the colour.
- **Drawing**: through i_decal of TU3's face program cac_face_defaultPS (RECOVERED, listing 12 / 20 / 22 / 23: mix(diffuse^2 x skin colour,
  decal.rgb, decal.a x i_params.z), on the diffuse UVs), which nothing else binds on a face. It comes after the skin colour, so a colour does not change with the skin. Brightness of a colour: kShine (PROVISIONAL).
- **Menu**: Brow gets the hair presets (option 125) and the Colour sliders. With nothing picked the brows are retail's, following the hair
  colour. The sliders commit every 12 ticks there (each step rebuilds the head).
- **Beard colour** (2026-12-10, user: "the eyebrow and beard thing are meant to be seperate from the hair in color they currently are not";
  before, beards always took the hair colour): Facial Hair gets the hair presets (option 132), the Colour sliders and the Colour Code on
  Skate 3's heads (men). A new style takes it as its colour. One of the game's eight (a head painted with it) is drawn as the brows are:
  the same head clean shaven under it (the maps agree texel for texel outside the hair: skate3_foreign_cosmetics_tests checks that every
  bearded head has that twin), the style's hair (`art`, Skate 3's black beard against the clean shaven head) drawn again in the colour;
  the head keeps its own normal and specular maps (the beard's). With nothing picked the beard follows the hair, as in TU3.
- **Hair colour leaves them alone** (same request): picking a hair colour in Edit Skater (the colour row, the sliders, a typed code) first
  gives brows and a beard that still follow the hair the hair's colour so far as their own (`CasSession::keep_face_colours`), so they look
  the same afterwards. Skate 3's heads only. A face preset (Presets) still sets the hair with brows / beard that follow it.
- **Record**: colour slot 22 = the brow colour, 23 = the style's id, 26 = the beard colour; saved, undone and kept in saved setups as the
  other host colours are.
- **Profile text / online**: `tint FaceBrow`, `tint FaceHair_<style id>` (in the beard colour) and `tint FaceBeard` (the game's beard in
  its own colour) lines. Tints of slots no part has pass every build's checked_profile_text, so an older build shows the skater without
  them (INFERRED from that code, not seen with two games): there a game beard is in the hair colour.
- Check: skate3_foreign_cosmetics_tests (`SKATE3_FACE_HAIR_SHEET=<out.pam>` draws every style on a light and a dark head).

## Griptape colour and graphic (HOST, 2026-12-07; user: "a colour picker exclusively for the griptape and also a graphics picker", then "i just want the same stuff from the clothing graphics dropper including drop in pngs")

Edit Skater > Merchandise > Skateboards > Griptape (menu 38, options 126..129): the colour row, the Colour sliders and code (116..119), Add
Graphic, Remove Graphic. The skater is turned round and the camera moved .48 m sideways (`CasSession::camera_pan`): the board is held with
its underside to the front.

- **Where it is drawn** (assets/src/griptape.cpp): every skater rides Skate 3's deck mesh with the picked deck's map on it, so one set of
  texels (`deck_grip_texels`, from that mesh's faces) is the grip of every deck. The deck's diffuse map (kind 5; a PBR pack deck's base
  colour, kind 12) is enlarged to at least 1024 a side and painted on the CPU: the colour, the picture over it, the eight bolt heads over
  both. The map's alpha (gloss) is kept. The rim's up-facing bevel reads the ply strips (u > .905) and is left out.
- **The tape's own shading** (2026-12-10, user: "colored griptape has no scratches"): the colour and the picture take the deck's own grip
  texel's lightness against the grip's median (`tape_median`, every second texel of the grip): darker scales the colour down (grain,
  dirt), lighter moves it towards white by (t - median) / (255 - median) (a scuff shows pale on any colour; scaling up would clip a light
  tape and only brighten a red one). Skate 3's decks carry grain and some carry worn patches round the trucks; before, a colour replaced
  them with an even made-up grain. A red grip's average stays the pick's (204,25,25 -> 194,27,27 between the trucks).
- **A deck with its own colour** (the whole-item tint, bank word 14): baked into the painted map, the word left off. A grip with a colour of
  its own does not take the deck's. No grip look: nothing of this runs and the board is as before.
- **Graphics**: the clothes' own lists (Graphic Categories > Brand / Team / Custom Logos, with file drop, X Delete and Y Unlimited), known to be
  for the grip by menu 38 in the menu stack. Then menu 39, Graphic Adjust with the clothes' controls. Videos are refused. The size is free.
- **Record**: colour slot 24 = "#RRGGBB" (empty: the deck's own grip), 25 = `<material id or local-png:file>|turn|size|along|across`.
- **Live changes**: while a grip look is on, every change streams the painted map in place (`MaterialMapPatch::image`); the first one and the last one
  gone rebuild the board.
- **Profile text / online**: `tint GripColour`, `tint GripGraphic_<material id>` (placement in its numbers); these pass every build's
  checked_profile_text. The player's own picture is a `stamp_png` line, which is never sent: others see the grip without it.
- Check: skate3_griptape_tests (`SKATE3_GRIP_SHEET=<out.pam>`: plain and painted deck maps).

## Port

`assets/include/skate3/assets/create_skater.hpp`, `assets/src/create_skater.cpp`: PartDb, AttribDb, Record, CasSession and
CreateSkaterScreen (the FE state). HOST policy: every progression unlock is unlocked (there is no career save), so promo /
special packs stay hidden and the rest is available. The skater is assembled in place ("The skater from its parts" above).

## The held board's trucks (HOST, 2026-12-07; user: "truck falls to the side in edit skater it shouldnt")

- The skater sets (Edit Skater, Swap Skater, the Free Play / Call Skater pickers) draw the board in the hand from the board's
  physics bodies as they were when the set loaded (main.cpp `scene_board_rest`), turned onto the hand. board_skin_poses leans each
  truck by its axle (the two wheel bodies) against the deck; wheels that had not settled level leaned a truck for the whole visit,
  most with Loose trucks (the rig's lean gain). A held board has no ground to lean on: `DebugViewer::set_board_at_rest(true)` in the
  sets makes board_skin_poses draw the trucks as built (no lean, no compression). Riding is unchanged.
- Checked: Edit Skater with the "My version" profile (Loose trucks): the old build's lower truck leaned to the side, the new build's
  trucks are square to the deck; rendering_tests "A board at rest keeps its trucks as built"; ctest 247/247.

## Skate 2's trucker at Option 3 (HOST, 2026-12-08; user: "option 3 on some hats broken", "its male option 3 black hat")

- The Style row of a hat lists its wear-style group in Edit Skater's part order (the .recipe rows, then the other games'). Skate 2's
  truckers (eleven pictures, men's) run normal, 45 left, **45 right**, backward, pulled down: Option 3 is `trucker_cap_45right_male`.
  That one model is skinned to Skate 2's whole head rig, 53 joints (HeadEnd 381 points, Face 108, the rest on its eye, brow and hair
  joints), where every other Skate 2 cap (and its trucker's other four styles) hangs on Head alone. On Skate 3's head those joints do
  not stand where Skate 2's did: the cap was pulled up out of shape, the head showing through.
- Fix (`assets::hat_rigid_on_head`, cas_live_skater.hpp): every point of a Skate 2 Hat part goes onto its Head joint with its whole
  weight, keeping the bind-pose shape. Only that model changes (log: "572 points moved onto Head").
- Survey: `SKATE3_HAT_STYLES=1 skate3_foreign_cosmetics_tests <game data> <Skate 2 data>` lists every hat's Style options in Edit
  Skater's order with the hair cut each asks for; `SKATE3_HAT_MESHES=name,...` dumps those meshes (bounds, joints, heaviest joint per
  point). Skate 3's own Option 3s (its truckers' normal cap, New Era headphone, fitted caps) and Skate 2's New Era and fitted caps at
  45 degrees draw fine (pictures, and the user's skater turned round in Edit Skater).
- Also seen, not changed: the marquee pros' hair cuts have no "hat" cut, so under any hat their hair falls back to the first hair part
  (GetHairModelByStyle's fallback, as TU3).
- Checked: the picture tool on the Skate 2 trucker's five styles before / after (Option 3 stretched before, a cap at 45 degrees after;
  the others identical); foreign_cosmetics "hat_rigid_on_head".

## Edit Skater fixes of 2026-12-09 (branch `ce-bugs-dec09`)

User: "switching genderes resets trucks and wheels", "in edit skater pretty much all the time you can rotate the player, sometimes in
ours you cant", "in edit skater the preset colors gets stuck when selecting it seems to 3 at a time then get stuck".

- **Gender switch keeps the board (HOST).** TU3's switch (research/BUGFIX_NOV20.md 5) gives the other gender's InitializePlayer
  skater (GetDefaultPartID for every slot, the board too, truck / wheel 0.7) or the outfit stored in the closet. The board is not the
  skater's: `keep_board` (create_skater.cpp) puts back the deck, trucks and wheels (and their extras), colour slots 11 / 16 / 17, the
  griptape's colour and picture (24 / 25), the board graphic (stamp key 2, zone slot 3) and the truck / wheel feel, on both paths.
  Checked (hidden): Trucks set to Tight with red wheels, switched to female: the main menu still reads Tight, the red wheels stay.
- **The skater turns everywhere.** `CreateSkaterScreen::analog` applied LT / RT after three early returns: a Colour slider row
  (116..118), the mouse holding a slider, and `swapping()` (a part rebuild: every highlight in an item list). The turn now comes
  right after the ready / popup check. Not run with a pad: the scripted pad's triggers do not reach Edit Skater's analog input.
- **Preset colours no longer stick.** A preset picked for an item tinted whole is stored as its hex; `colour_index` matched a hex
  to the nearest preset by its UNCLAMPED colour, and a preset brighter than white in a channel (the clothing yellow, hex #FFFF4D)
  was nearer another preset (tan), so Right picked yellow again and again: red -> tan -> yellow, stuck (the logged steps:
  `1 -> 2 (was "#FFFF4D")`). Now the preset whose hex it is comes first, then the nearest on clamped colours; and with no swatch
  highlighted (an item tinted whole in its own colours, a slider colour) the first press goes to the nearest swatch, not one past
  it. Checked (hidden, the default tank top's Edit Clothing): red, tan, yellow, green ... black (all 10), the 11th press stays.
  Skin (7 presets) and hair (10) were never stuck: they stop at the row's end (clamped, as GetColourIndex's row is).

## Closet kept between runs (2026-12-10)

User: "switching genders now just sometimes resets the skater completely".

- Within one run the switch was right: a hidden run (the default male with a red cap, switched to female and back) gave the cap
  back. TU3 keeps the closet (CACRecord's two outfits, StoreCurrentOutfitInCloset 0x82DDF3A0 / SwitchToOutfit 0x82DDF428) IN THE
  SAVE, so the other gender's look comes back after a restart; the port kept CasSession::closet for the process only (the save's
  closet bytes are kept as read, not mapped) and Swap Skater cleared it. So the first switch of a run, or after a swap, gave
  InitializePlayer's new skater of that gender: the "sometimes".
- Now (HOST): save_record writes the player's other-gender outfit beside record_path (`closet-male.txt` / `closet-female.txt`,
  Record::save's own text format; the worn gender's file is removed, its outfit is the record) and ensure_loaded reads it back into
  the closet (CAS_CLOSET log line); a body part the file names that the run has not (a pack switched off) takes that gender's
  default part. swap_in removes the files with the in-memory closet. Teammate slots (cac_slot != 0) are left as they were.
- The save's own Closet bytes are still not mapped (a closet set by the retail game on the console is not read).
- Test: memcard_save_tests "closet".

### Still lost three ways (2026-12-14)

User: "it still fully resets your skater if you haven't been on the other gender for awhile and saved skaters still seems a bit
buggy". Read from the code (CasSession), not seen in a tester's files:

1. **Swap Skater dropped it.** `swap_in` emptied the closet and removed its files ("the last skater's other-gender outfit is not
   this one's"). Anyone who swaps a saved skater in lost the other gender's skater: the next switch was a new default one.
2. **Customize Teammate emptied it.** `switch_slot` clears the in-memory closet (a teammate has none) and, back at slot 0, left it
   empty; `save_closet` then REMOVED the other gender's file at the player's next Finish, because an empty entry meant "no outfit".
3. **The file was in the game's cache.** It was beside `record_path`, and a player's `record_path` is
   `gamedata\cache\files\private\cas\record.txt` (the game's working folder: record.txt there is only a readable mirror of the
   save). A cleared cache, or a new install folder with the save copied over, had no closet.

Now (HOST):
- `closet_file` is beside the profile save (`gamedata\profile\closet-male.txt` / `closet-female.txt`; beside record_path only
  with no profile). `load_closet` reads the new place, then the old one (an older build's file), into an EMPTY entry only; the
  next save writes the new place and removes the old file.
- `load_closet` runs in ensure_loaded, in switch_slot back at slot 0, at the top of swap_in, and before a gender switch looks
  at the other gender's entry.
- `save_closet` replaces the other gender's file when the session holds its outfit and never removes it otherwise (the worn
  gender's file still goes: its outfit is the record).
- `swap_in` keeps the closet. A swapped-in skater of the OTHER gender stores the one worn first (as a gender switch does), so
  switching back, or swapping back, returns it. The other gender's earlier closet outfit is replaced by the swapped-in skater:
  that one is the record now.
- Test: memcard_save_tests "closet: kept through an emptied closet, a swap, and swaps between genders" (needs `--cas <dir with
  parts.txt> --cas-db <cas_db xml>`, which ctest's run does not pass: run by hand with `skate 3 cpp\private\menu\cas` and
  `data/content/recipe/createacharacter/cas_db_xfd1ca62f_000.xml` taken out of createacharacter.big by skate3_big_extract).
- Not done: a saved setup does not carry its own other-gender outfit (the closet is the player's, one for all setups).

## Item switch frame (HOST, 2026-12-11; user: "switching items in edit skater in the current playtest, it like drops the fps by like 100")

**What it was (MEASURED).** Hidden runs of the dev build (CE main e6ccdaa2) on a copy of the user's profile and config.ini
(Career > Edit Skaters > Edit Skater > Hats, 2560x1440, uncapped, `SKATE3_FRAME_TIMES` + `--frame-timing`):
- Every item switch is ONE long frame, 33 to 58 ms. The frames before and after it are normal, and nothing stays slower: the
  idle rate after 20 switches was no lower than before them. The builder's work on its worker thread (CAS_PARTS, ~70 to 90 ms)
  does not slow the frames.
- The FPS counter averages over 0.5 s (DebugViewer `fps_frames`), so that one frame is what it shows. At ~1000 fps a 40 ms frame
  reads ~920, at ~450 fps ~420.
- The frame was `DebugViewer::replace_character`, ~37 to 40 ms on a quiet run:
  - ~25 ms: `rebuild_live_upload` built and uploaded the WHOLE set again (511 to 517 textures, 498+ of them from the texture
    cache; `upload_visual_map` waits for the GPU and remakes every list).
  - ~9 to 10 ms: `attach_material_maps` copied the skater's maps (24 decoded maps, ~62 MB, plus ~60 banks / strips).
  - ~2 ms: freeing the old copies.

**First try, slower.** Online's in-place model update (research/ONLINE.md "The join freeze": `keep_live_room`,
`VulkanRenderer::update_visual_model`) alone made a switch ~60 ms. Its texture serials mixed in a generation that moved on at
every swap, so all ~120 of the skater's textures were uploaded again (44 ms), where the whole upload had taken them from the
texture cache.

**Now:**
- `keep_live_room` also with `live_character` (Edit Skater, the Free Play picker / Swap Skater, Party Play turns), so a swap
  replaces the skater model's part of the upload.
- Texture serials by exact match (`live_texture_serials`). The last upload's board and character textures are kept with their
  serials (`live_model_textures` / `live_model_serials`). A new texture with the same name, size and pixels takes the kept one's
  serial, so the renderer keeps its image. Pixels are compared byte for byte, in parallel; a texture with a game original is
  matched by its original. Every other texture gets a serial never given before. A slot that `patch_character_maps` recoloured
  (hex colours, griptape) is never matched again: its image is no longer the kept pixels.
- `assets::take_material_maps` moves the character's maps into the model instead of copying them. The board's maps stay for
  `rebuild_live_upload`. Online keeps copying, because it keeps the maps (`live_character_maps`).
- The replaced textures are freed on a worker thread (`release_live_model_textures`).

**After (MEASURED, same build, back to back):**
- A switch uploads 3 to 33 textures and keeps 83 to 119. The uploads are the item's own maps, plus the banks whose texture ids
  moved because an item before them gained or lost maps.
- Both runs had heavy outside GPU load (OBS and another game: ~100 to 200 fps instead of ~400), so all times are high:
  - `replace_character` with the old route (`SKATE3_LIVE_UPLOAD=full`): 25 to 53 ms, average 42. That is already without the
    map copy, which both routes now skip.
  - With the new route: 17 to 34 ms, average 27. Of that: waiting for the busy GPU (`update_visual_model`'s
    `vkDeviceWaitIdle`) 5 to 12 ms, the item's texture uploads 3 to 14 ms, serials ~3 ms, lists ~1 ms, prepare 0.1 ms (was
    ~10).
- The final screenshot (same hat, New Era Raw Dog) is the same on both routes apart from the idle pose's timing.
- Log lines:
  - `LIVE_SWAP replace_character N ms: prepare P (maps attached A), upload U`
  - `LIVE_UPLOAD model updated in ...` with its steps
  - `LIVE_UPLOAD renderer (ms): ... (K textures kept, M uploaded: slots)`
- Test: rendering_tests `test_native_material_inputs` (take_material_maps builds attach_material_maps' model and moves only the
  matching maps).
- The other `live_character` scenes take the same route now (hidden runs, clean shutdowns, validation 0):
  - Swap Skater: the user's three saved skaters previewed in place, 22 to 36 ms a swap, each with his own clothes and deck
    (screenshots).
  - Party Play (`ots_univ_01_ol:mike_carroll,chris_cole`, 7 turns): every turn "model updated" with the pro's board. 50 to 78 ms
    a turn, 29 to 41 textures uploaded, 1099 kept (main.cpp's note put the old whole upload at ~0.6 s). Screenshots of turns 1 to
    3 show each pro in his own clothes.

**Not done / left:**
- Each fresh texture gets its own image and memory allocation (~0.25 ms each on a quiet GPU). The ~20 one-row banks re-uploaded
  when ids move could be written into their old images instead.
- The serials' full compare reads ~120 MB (~3 ms). Builder-side identities (the CasLiveSkater cache entries) would make it free.
- Not tried by hand in the game yet, and no hidden run reached the colour pickers (a recolour then a switch: the recoloured slot
  is uploaded again by design).

**Also seen (not the switch):** the shader-variant compile on entering the set. A cold pipeline cache (a new build, or the dev
worktrees' shared `local/cache` overwritten by another build) compiled masks 0x380139 / 0x380171 for ~50 s on 4 workers, the
base set drawing meanwhile. It happens once per cache, not per switch: no MAP_VARIANT line follows any switch.

## Moving pictures on the griptape (HOST, 2026-12-12; user: "the clothing gifs like tshirts move, however on your board both the bottom at the griptape still dont move when its a gif/video")

**Found (hidden runs, Customizable Board, a 4-frame test GIF in Custom Logos):**
- The deck's bottom graphic (Add Team Logo on the Customizable Board) already played. It is a stamp like a shirt's (i_decal, kind 9,
  named by the picture), and the renderer plays it (animated_decals: "CAS_GRAPHIC video playing"). Seen in Edit Skater (the deck
  changing colour between screenshots), after Finish and on a fresh start in the world.
- The griptape's picture did not play: grip_map paints it over the deck's map once (paint_griptape, a moving picture's first
  frame). The map is not the picture, so nothing could play it.

**Now:**
- `local_cas_graphics.hpp` adds painted videos: `CasVideoPainter` (source picture, its frame size, paint = the whole texture for one
  frame), registered by name (`cas-painted:` + key; the last 6 kept).
- `LocalCasVideo(painter)` plays the source and paints each frame on its own worker; painting a deck map takes ~2 ms
  (griptape_tests).
- The renderer plays a texture with a painted name as it plays a picture, and skips a frame of another size.
- `CasLiveSkater::grip_map` registers a painter when the grip's picture moves. The name is an FNV-1a hash of the look (material,
  map size, tints, the grip text and the picture's revision), so it is the same in every run.
- `apply_tint` keeps that name on the deck's map.
- A change to a moving grip, or to the deck's colour under it, rebuilds instead of patching in place (an image patch is a still
  over the slot).
- The material maps keep a painted map's name (S3MATX02, any kind), so the saved skater's grip plays wherever the skater is built
  in that run: the world after Finish, and a fresh start (the saved skater is rebuilt at start).
- Other players' grip GIFs ("net-png:") take the same path.

**Checked:**
- Hidden runs: the grip in Edit Skater (4 screenshots, 4 frames, shaded by the tape's grain).
- "video playing cas-painted:grip-a87ef9930eb8f2cb" after Finish and on a fresh start (the same name).
- griptape_tests: registry, name kept by the maps, painted frames from a streamed source.
- ctest 257/257.

**Not checked:**
- By hand; an MP4 on the grip (same player as a shirt's MP4).
- Online, another player's moving grip.
- The test GIF was 256 px. A long, large GIF costs ~2 ms of painting a frame on the video's worker.

**Held still while it moves (2026-12-12; user: "moving a gif drops fps significatly when the user interacts with a gif on the editor
freeze it for a set amount of time like a cooldown"):**
- Cause: the rule above made every Adjust Graphic step on a moving grip (kGripAdjustTicks = 2 ticks) a whole board rebuild plus a new
  painter / player. The deck bottom's own graphic is not affected: its placement is live in the shader (set_placement changed(false)).
- Now: CreateSkaterScreen::adjust_grip_graphic sets `FeState::grip_still` while the sticks move a moving grip picture, and analog()
  counts kGripStillTicks (36, 0.6 s) after they let go (A / B / Y on the screen ends it at once). The host copies it onto the request
  (`Request::grip_still`, never in the profile text); `plays_grip()` is then false, so grip_map paints the still (its cache key says
  which) and retinted() repaints it in place. One rebuild where play stops and one where it starts again.

## Board graphic limits (HOST, 2026-12-12; user: "scale ranges on board graphics the boundaries limit movement too much")

- adjust_stamp, zone 3 (the deck, not the Unlimited path): the fit test uses the stamp's border box shrunk to a quarter about its
  centre, so a graphic hangs off the deck's area by up to 3/8 of its size and grows to four times the size that fitted (TU3's rule:
  the whole border box inside the region's StampUVConstraint rectangle). The smallest size is placement[1] 40 (was 15), with a
  floor of 0.05 on the inverse scale. Shirts, hats and tattoos keep TU3's rule.

## Both Genders filter (HOST, 2026-12-16; user: "add an option in the clothing filters to show the opposite gender's items too")

- R: UpdatePartsList / GetParts drops the other gender's parts (`update_parts_list`: male skater -> no `Gender` female part, and the
  other way round). Retail's own Filters menu (gCACMenu 31, options 105..110) is never opened by any option in TU3's table; the clothing
  filter players use is the host's Y popup (`core:cas/filter`), so the switch is that popup's last row.
- R: both skeletons bind every joint at the same place (research/modding/CUSTOM_COSMETICS.md "rig JSON"), so a part of the other gender
  animates on the skater; only the surfaces differ. Retail picks the arms by the TOP's gender (GetArmPartForTorso) and the legs by the
  PANTS' gender (GetLegForPants), and the inner torso by the top's gender.
- H: `CasSession::FeState::both_genders` (off at every Edit Skater start). On, Merchandise lists (banner 0) skip the gender check; Body
  Mods never. Y opens the Filter on every Merchandise list (it needed two sources before).
- H: a Skate 3 top of the other gender (a garment: TopType set) takes the skater's own arms of the cut it asks for where that gender has
  them (`correct`, CorrectTorso), and the host fits it like a Skate 2 / Skate 1 top (`fit_garment` over the skater's gender's undershirt,
  those arms and jeans; `transfer_skin_weights`). Before the fit a woman's long-sleeve tee on a man showed his chest (the head's neck
  flap) through the collar; a man's tank on a woman gave her a man's arms.
- V (hidden runs, build/game Release of branch cas-both-genders): male T-Shirts 274 entries off, 322 on; "tank" 4 / 6. Female 237 / 322.
  Worn: stampable_longsleeve_tshirt_female on the man (male_arms_wristdown, no skin through), tanktop (White Tank) on the woman
  (arms_female_shoulderdown_female).
- Not checked: hats / glasses on the other head shape, the other gender's pants and shorts (they bring that gender's legs, retail's
  GetLegForPants), shoes, by hand with a pad, online (other players build the same parts from the profile text: unseen).

## Item scrolling: a list no longer waits for the skater (HOST, 2026-12-23; user: a list stood still on one item for a long time)

**What it was (MEASURED, the log of a normal game).** A selector row (Left / Right on a Style row) wears each item it passes, and a worn
item is a swap: TU3 takes every key until the new skater shows (FE+6144, `CasSession::swapping()`). The build waited for its files. 339
builds: median 28 ms, 90 % under 295 ms, but 22 over half a second, 11 of them in a row at 0.8 to 5.2 s, 24 s in all (Marquee items: each
reads its model, its character's head and three or four pictures from the disc image). The disk was busy with other programs at the
time: music segments of the same image took up to 1.3 s in the same stretch. For all of that the row took no key.

**First load of a pack item with its own mesh, by step** (quiet disk, 1024 x 1024 colour and normal, 512 x 512 roughness, 3,500 points,
cloth): .glb + geometry + cloth 96 ms, the three PNGs to maps 41 ms, put together 13 ms; on the game thread the upload of its 3 textures
14 ms. Without cloth the first step is 12 ms: nearly all of it was the packing of the cloth's distance links into octets, which looked
through every octet for every link.

**Now:**
- `CreateSkaterScreen::on_input` takes keys during a swap. The record has the pick at once, so the row, its text and the lists move on;
  the host builds the newest pick next (`CasLiveSkater::pending_`, as before for previews). The sliders, the adjust screens, a typed
  colour and deleting a logo still wait for the swap.
- A preview is no longer dropped while a swap is pending (TU3 drops it, but its list takes no key then), and the Y filter and the search
  work during one.
- Finish's Yes waits for the last pick (`finish_waits_`): the photo Finish takes is of the skater on show.
- A running build is given up for a newer request once it has taken 250 ms (`CasLiveSkater::outdated`, asked between two parts or
  pictures). What it read stays cached. A quicker one is always finished and shown, so the skater keeps changing while a direction is held.
- `morphed()` answers nothing while a build runs. Going back to the worn item before its neighbour's preview was in took the "same parts,
  only the shape" path, and the preview then landed on top and stayed.
- A build that fails as a whole releases the swap at once (it was the 10 s safety in main.cpp). A single unreadable part is left out with
  a log line, as before.
- `attach_custom_cosmetic_cloth` looks only at the octets that are not full. The same lanes in the same order (compared with a copy of
  both versions on a real mesh's 5,000 links and on random ones; the time in the game was not measured).

**After (MEASURED, hidden runs, 1280 x 720, capped at 60; 30 taps on Right 12 frames apart; before = the same code without the fix):**
| disk | code | presses | steps taken | skaters shown | one build, median / slowest 10 % / max |
|---|---|---|---|---|---|
| 200 ms more per file | before | 30 | 15 | 15 | 531 / 573 / 741 ms |
| 200 ms more per file | now | 30 | 30 | 1, the last (26 given up) | 837 ms (the last one) |
| normal | now | 30 | 30 | 30 | 51 / 204 / 374 ms |

The runs were not made back to back (other programs were running), so compare the steps, not the milliseconds. On the slow disk the presses came
faster than a skater could be built: the row and its name moved with every press, the skater changed when the presses stopped.

- Test: `item_scroll` (tests/rendering/item_scroll_tests.cpp): the real movie and the live builder, no window, a made-up slow disk.
  With TU3's key lock put back in `on_input` it fails at the first check (five quick presses, five steps).
- HOST diagnostic: `SKATE3_CAS_READ_DELAY_MS=<ms>` makes each part file take that much longer.

**Not done:** an item is not read ahead of time, so on a busy disk it still shows late (and quick presses pass items that never show); only
nothing waits for it any more. The swap itself
(13 to 25 ms on the game thread, "Item switch frame" above) is unchanged. The disc image is read through one handle, one read at a time.

## Item textures (HOST, 2026-12-23; user: "make it so i can drop any custom texture on any item just use the UV map for placement")

- `cac::item_texture_slot` (27, one of the host colour slots, so it is saved, undone and swapped as they are) lists item = picture
  (`item_texture.hpp`, 200 at most, several per item since 2026-12-26): `model:material=picture` over the whole UV square (as builds up to
  playtest 148180 wrote) or `model:material:turn,size,right,up=picture` placed. An entry holds for every wear style of the item (`same_item`) and for a T-shirt worn as an undershirt.
  It stays with the item through a gender switch (`keep_board`). It also holds for the part the game wears in the item's place
  (`same_textured_item`): the worn twin of a shoe or wheel (`game_twin`, going into the game) and a haircut's cut under a hat.
- Which item a drop goes on (`texture_target`): the list's highlighted one, on Remove Item the one worn there. A drag from Explorer moves no
  cursor in the game's window, so `CustomLogoDrop` keeps the drop's point as the menu's pointer for 0.25 s before the file is taken: the
  highlight goes to the thumbnail it was dropped on, as under the mouse.
- `record_profile_text` writes one line for each worn part: `stamp_png\tTexture_<slot>\t<material>\t<turn>\t<size>\t<right>\t<up>\t1\t<picture>\t<revision>`,
  or `<width>\t<height>\t0\t0\t0` in those five cells for one over the whole item. Every receiver takes only single numbers and one digit
  there (`online::checked_profile_text`) and drops the line otherwise. Older builds show the item plain for a placed one;
  playtest 148180 too, except one turned past a radian at size 1 or more, which it stretches over the whole item.
  A build that does not know it takes it for a stamp of a slot there is none of; its picture is sent online as every stamp_png line's is.
  The reader drops it when the slot's part has another material (a receiver without Skate 1 draws a substitute there). The list itself is
  not in the text (SKATE3_LOOK_TEXT).
- `CasLiveSkater::textured_material` paints the picture over the part's diffuse map (kind 5; a PBR pack item's base colour, kind 12). The
  sheet `load_local_cas_graphic` gives is fitted with a clear border, so the picture's own size tells where in it the picture lies.
- The cloth, hair and alpha programs square the map and multiply it by i_modulateColor1, and read its alpha as gloss (cloth): the alpha stays the
  item's, and the item's colour is painted into the map (its square root; a whole-item tint as it is) so it colours only what the
  picture leaves clear. The bank's first tone is then white (`bank_tint`).
- Hair (cac_hair): colour = (light * i_modulateColor1 + strand highlight * i_modulateColor2) * map squared, so the colour painted into the
  map would dim the highlight too, most of what dark hair shows: `bank_tint` divides the second tone by the first. `item_texture_frame`
  aims at 80 % of a cut's height; at half of it the front is the face and the nearest hair the back of the cut (so on 74 of 76 cuts).
- A GIF or MP4 plays as the moving grip does (`CasVideoPainter`, the last 16 kept). A moving deck texture goes on playing under a still
  grip; under a moving grip it is its first frame.
- On top of the item's texture, not instead of it (2026-12-24; user: "why does it just swap the texture ... move it around the exisiting
  texture"). A drop or a pick starts it on the item's front at half the item's size and opens Adjust Graphic at once (a list item not
  worn is put on first; no popup): right stick moves, left stick up / down sizes, LB / RB turn, A keeps, B Cancel (2026-12-28, below),
  Y Reset, X whole item / placed. Edit Clothing and Hair: Custom Texture, or Custom Textures + Remove Custom Textures; with more than nine rows
  Colour Code goes first, then the colour presets row.
- `item_texture_frame` finds the front middle on the UV map from the item's mesh (the surface seen from the front; a deck from below; one
  leg / one shoe) and which way right and up run there, so the sticks move the picture as seen; `place_item_texture` paints it (mip chain
  from `grip_picture`). The map is enlarged to 2048 (1024 for the board, for a moving picture and while the sticks move it,
  `FeState::grip_still`); a move repaints the shown map in place (`CasLiveSkater::retinted`), no rebuild.
- A move is one step a tick and paints the picture alone: `under` keeps the item's map without it (one per map size), and
  `patch_character_maps` knows where every part's base map is (`character_maps`; before 2026-12-24 the deck's only, so each step on any
  other item rebuilt the skater, user: "why does it stutter when moving it"). Intel UHD 770, 1280x720, a tee: a frame with a step
  35.6 -> 16.4 ms, one without 15.4; the painting itself about 0.6 ms (7 ms for the first step and for the sharp map after it).
- Limits: it lies on the UV map, so a seam cuts it and it goes on wherever the map goes on; one leg / one shoe gets it,
  both where they share the map.

## Other Physics (HOST, 2026-12-25; user: "make so in edit skater you have a other physics tab where you can set other options for skate 1 and 2")

Edit Skater's last row opens four sliders: Skate 2 Trucks, Skate 2 Wheels, Skate 1 Trucks, Skate 1 Wheels. The rows above them stay Skate 3's own.

- **Start values**: trucks 0.3 and wheels 0.7 in both games, as their new skater has them (Skate 3: 0.7 and 0.7). Sources: `research/PHYSICS_THREE_GAMES_MEASURED.md`,
  "Truck tightness".
- **Kept** in `Record::older` (Skate 2's trucks and wheels, then Skate 1's). SKATER.P has no field for them: `record.txt` keeps them as `skate2_truck`,
  `skate2_wheel`, `skate1_truck`, `skate1_wheel`, only the ones that differ from the start values, and a skater setup carries them in its host text.
- **Used** at spawn and by Quick Change through `Record::truck_of(set)` / `wheel_of(set)`: Quick Change's two rows show and change the values of the physics the map runs on.
  A demo's header holds the values that were ridden, so it plays the same after a change.
- The skaters the game steers have trucks 0.3 on the older sets (823866F4, 824155B8), 0.7 on Skate 3's.
- Stance, style, posture and gestures stay one choice for all three: they are the skater's animation, not the board.
- Test: `cas_dlc_tests` ("other physics").

## Several graphics on everything (HOST, 2026-12-26; user: "make it so you can put multi logo on everything like you can with tatoos")

- R: an item holds one graphic: a new pick replaces it (SetStampInformation), and SKATER.P has one stamp per key and one placement per zone.
- H: the graphic lists (Brand, Team, Custom Logos) work as the tattoo lists: A on / off, X Adjust, what is on first, A in Adjust Graphic goes
  back to the list. X in Custom Logos adjusts a picture that is on and deletes one that is off. 16 on an item at most, one picture once.
- The game's graphics on a top, deck or hat (stamp keys 1, 2, 0): the zone's own stamp is the last one put on or adjusted, the only one
  SKATER.P holds. The others are `Record::tattoos` of zones 0 / 3 / 4 ("tattoo" lines of the readable record), and the profile text writes them
  before the own one as stamp lines of the same part, so an older build online shows the own one alone. They stay in the record while the
  item cannot carry them (another hat, the top off for a tattoo) and come back with it. A shirt's location is only remembered when it is
  picked, as a tattoo's: what is on the shirt stays where it is.
- Drawing: the tattoos' chart (`cas_tattoo_chart`, bank words 15 / 19). A cloth, deck or hat program lays its graphic over the item
  (lerp(base, decal.rgb, decal.a)), it does not multiply as skin does, so there the chart is the others over one another, premultiplied
  with alpha, and `s3_with_tattoos` returns the own one over it. Bank word 13 bit 1 says so (`native_bank_cloth_graphics`; bit 0 stays "the
  own one is the player's picture"). The colour chart's correction is held back by the own one's cover (`s3_host_own_cover`).
- Item textures: several entries of one item in the list (slot 27), the last on top and the one the Adjust screen moves; a line each. The map
  below the top one is kept (`pictures_under_`), so a move still paints one picture. Rows: Custom Texture, or Custom Textures (the list) and
  Remove Custom Textures.
- Griptape: `grip_graphics_text`, the entries with "||" between; one entry is written as before. A line each, painted in order.
- Limits: of several moving pictures the top one plays and the rest show their first frame (one map plays one picture); a peer is sent 24
  pictures of a player at most.
- B in every Adjust Graphic screen, the tattoos' too (2026-12-28; user: "allow the user to backout of a logo adding on a item by pressing B
  when you do that cancels the thing they were placing"). R: B is Change Graphic, back to the list with the graphic still on. H: Cancel
  (ID_COMMON_CANCEL): the graphics as they were before the A, X or drop that opened the screen (`FeState::before_placing`), so a new one
  comes off again and one that was on goes back where it was. The clothes X takes off or puts on stay. A dropped picture goes back to the menu
  it was dropped on (several dropped at once: all of them go).
- The way out of a shirt's graphics (2026-12-29; user: "when putting graphics onto a shirt you always get stuck on the adding graphics menu and u cant
  exit it"). R: Shirt Graphic Location (33) has B type 0, no B: the player left through A in Adjust Graphic (Merchandise). H: since A goes back to
  the list, 33 > 12 > 13 / 14 / 37 > 34 only led back to 33, whatever was pressed, and Edit Skater saves at its Finish alone. 33 shows B Back
  now (type 2, as Tattoo Categories got when the tattoos' A changed), to Edit Clothing with the list's own camera. Every menu with B type 0
  left is one whose A leaves it (the value menus). A change to what A does on an adjust screen: check the menus under it.
  From the code alone so far: not built, not run (2026-12-29 15:55).

## What is on comes first (HOST, 2026-12-25; user: "make it so the edit skater selection thats picked always shows first if its multiselection like props show em all that are selected at the top")

- R: SetScreenState 0x82600AF8 moves the worn part to the front of its grid, then puts the remove entry before it, but only where the grid
  lists that very part. A grid lists one entry per wear-style group (PruneWearStyles), so a hat or top worn in another style stays where it
  is (skate 3 cpp keeps this). The host's multi-select grids (props, rings, necklaces, wrist items, piercings) and the grids of tattoos,
  graphics, Custom Logos and characters kept their order.
- H: `picked_first` in `set_screen_state`: what is on when a grid is opened leads it, after its remove entry, in the grid's own order; what is on
  is what its tick says (`same_item`), a tattoo at the place picked (`tattoo_worn`), the graphic on the item the grid was opened for.
  `FeState::Menu::first` holds them while the grid is open, so A on an entry does not move it from under the highlight; `push`, the Y filter
  and a change to the player's pictures sort the grid anew. What the Y filter or a search hides stays hidden.
- H: the tops and pants grids open on the item worn also when it is worn in another style (they opened on Remove, whose preview took it off).
- Checked: ctest `picked_first` (tests/rendering/picked_first_tests.cpp): props, rings, a top and a hat in another style, a brand graphic, a
  custom logo and a tattoo, pressed through on the real movie.

## Skate 1's boards were upside down (2027-01-01)

User: "the skate 1 boards are upside down".

- R / MEASURED (the three discs' deck parts): all three games have the same deck on the same rig, nose (`Truck_Front`) at +z. Skate 1's
  `skateboard_trim_LOD` has the 472 points of Skate 3's `skateboard` at the same places; 376 have the same UV too (grip, ply), the 96 of the
  underside do not: u = 0.8943 - Skate 3's, v = 1.502 - Skate 3's. So the graphic lies half a turn round on Skate 1's map: an upright picture's
  top is at the map's right, on Skate 3's at its left, and at the nose on both decks. Tangent and binormal there are the opposite too. All 158
  Skate 1 decks (worn and clean) use that one mesh; Skate 2's decks are laid out as Skate 3's (the same UVs).
- Cause: every skater rides Skate 3's deck mesh with the picked deck's maps, and nothing turned Skate 1's: its graphics were end for end in Edit
  Skater, on the street, online and in replays. `turn_skate1_deck` turns the graphic's part of each of its four maps to the texel (a bump's two
  directions with it), in `CasLiveSkater::material`, which all of those build from.
- The same mistake in `marquee_deck_texture`: it turned a pro's board when its atlas ran the other way than Skate 3's map, so as to match by the map
  and not by the board. Drawn from their own meshes, nose up, the upright pictures of all 145 pros' boards stand upright; the rule turned all 42 of Skate 1's
  and the 30 of Skate 2's and Skate 3's that are laid out as Skate 1's. Every spot is now read at the same spot of the board's own mesh.
- The picture tool (`cosmetic_thumbnail_image`) took decks tail top left; the game's own pictures have the nose there. Skate 1's menu pictures were right
  by two wrongs, 63 of Skate 2's and Skate 3's pros' boards stood on their head in the grid: the tool is turned, and those 63 PNGs by half a turn.
- Built skaters are made again (`foreign_cosmetics_build_version` 13). An HD pack finds a deck by the picture as Skate 1 has it
  (`hd_skate1_deck`: looked up turned back, and turned as the map is), so packs made before stay good.
- Tests: `puppet_board` compares each deck's built map with its own file at 138 spots of the underside, each on its own mesh; `foreign_cosmetics` and
  `hd_textures` without game data.
