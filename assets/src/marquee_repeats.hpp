// ==== marquee items ==== Parts of Skate 2's and Skate 1's marquee characters that are the same picture on a mesh of the same size as an
// item Edit Skater already has (Skate 3's, its marquee characters', Skate 1's Create-a-Skater, or an earlier one of these), so not
// listed twice. "<recipe>__<part>" (Skate 1's outfit pieces: "<recipe>__pants" / "__shoes"). Made with foreign_cosmetics_tests
// SKATE3_MARQUEE_OTHERS (research/MARQUEE_SKATE2_SKATE1.md): a list, not measured at start, so every player derives the same items.
#pragma once
#include <string_view>
namespace skate3::assets {
// 140 items
constexpr std::string_view kSkate2Repeats[]{
    "ai_skater_02__hair", "ai_skater_05__skateboard", "ai_skater_06__curly_hair", "ai_skater_06__hoodie", "ai_skater_06__jeans",
    "ai_skater_06__shoes", "ai_skater_07__hair_ponytail", "ai_skater_07__hoodie_medium_hood_down", "ai_skater_07__osiris_libra",
    "ai_skater_07__skateboard", "ai_skater_07__yoga_pants", "ai_skater_08__denim_pants_medium1", "ai_skater_08__osiris_south_bronx1",
    "ai_skater_08__shortsleeve_tshirt_medium1", "ai_skater_08__skateboard", "ai_skater_08__spikebraid_hair", "ai_skater_09__cargo_pants",
    "ai_skater_09__new_era", "ai_skater_09__shoes_globe_tb", "ai_skater_09__shortsleeve_tshirt1", "ai_skater_09__skateboard",
    "alex_chalmers__hair_mesh", "alex_chalmers__shoes", "attiba_jefferson_prop__feet", "attiba_jefferson_prop__pants", "attiba_jefferson_prop__shirt",
    "attiba_jefferson_prop__skateboard", "big_black__black_ring", "big_black__hair_mesh", "big_black__hat_mesh", "big_black__pants",
    "big_black__shirt", "big_black__shoes", "big_black__skateboard", "chris_cole__ring", "chris_haslam__hat_mesh", "colin_mckay__hat_mesh",
    "colin_mckay__pants", "colin_mckay__shirt", "cuz__shoes", "cuz_can__hair_mesh", "cuz_can__pants", "cuz_can__popcan", "cuz_can__shirt",
    "cuz_can__shoes", "cuz_can__skateboard", "freeway__shoes", "giovanni_reda__hair_mesh", "giovanni_reda_prop__hair_mesh",
    "giovanni_reda_prop__hat_mesh", "giovanni_reda_prop__pants", "giovanni_reda_prop__shirt", "giovanni_reda_prop__shoes",
    "giovanni_reda_prop__skateboard", "jake_brown__hair_mesh", "jake_brown__hat_mesh", "jake_brown__jake_brown_pants",
    "jake_brown__jake_brown_pro_shoes", "jake_brown__jake_brown_tshirt", "jake_brown__skateboard", "jason_dill__pants", "jerry_hsu__hair",
    "jerry_hsu__pants", "jerry_hsu__shirt", "john_rattray__hair", "john_rattray__hat", "john_rattray__pants", "john_rattray__shirt",
    "lucas_puig__hair", "marc_johnson__hat", "marc_johnson__pants", "marc_johnson__shirt", "marc_johnson__shoes", "marc_johnson__skateboard",
    "mark_appleyard__hair_mesh", "mark_appleyard__hat_mesh", "mark_appleyard__mark_appleyard_tshirt", "mark_appleyard__pants",
    "michael_burnette__hair_mesh", "michael_burnette_prop__camera", "michael_burnette_prop__hair_mesh", "michael_burnette_prop__pants",
    "michael_burnette_prop__shirt", "michael_burnette_prop__shoes", "michael_burnette_prop__skateboard", "mike__bag_mike", "mike__hair",
    "mike__hoodie", "mike__pants", "mike__shoes", "mike__skateboard", "mike_carroll__hair", "mike_prop__bag_mike", "mike_prop__crowbar",
    "mike_prop__hair", "mike_prop__hoodie", "mike_prop__pants", "mike_prop__shoes", "mike_prop__skateboard", "pat_duffy__cap_mesh",
    "pat_duffy__hair_mesh", "pat_duffy__pat_duffy_pants", "pat_duffy__pat_duffy_shirt", "pat_duffy__shoes", "pj_ladd__hair", "pj_ladd__hat",
    "pj_ladd__pants", "pj_ladd__shirt", "ray_barbee__hair", "ray_barbee__pants", "ray_barbee__shirt", "ray_barbee__shoes", "ryan_gallant__shirt",
    "ryan_smith__hat_mesh", "ryan_smith__pants", "ryan_smith__shirt", "sammy__hair_sammy", "sammy__piercing_sammy", "sammy__sammy_pants",
    "sammy__shirt", "sammy__shoes", "sammy__skateboard", "sammy_prop__bolt_cutter", "sammy_prop__hair_sammy", "sammy_prop__piercing_sammy",
    "sammy_prop__sammy_pants", "sammy_prop__shirt", "sammy_prop__shoes", "sammy_prop__skateboard", "seb_prop__bull_horn", "seb_prop__seb_jeans",
    "seb_prop__seb_shoes", "seb_prop__seb_sweater", "seb_prop__skateboard", "slappy_prop__hat", "slappy_prop__pants", "slappy_prop__shirt",
    "slappy_prop__shoes", "slappy_prop__skateboard", "terry_kennedy__terry_kennedy_pendant",
};
// 19 items
constexpr std::string_view kSkate1Repeats[]{
    "a_hero_skater__hero_loose02_slvs_nko_lod", "chris_cole__tshirt_loose02_slvs_nko_ccole_lod", "danny_way__tshirt_loose_slvs_nko_dannyway_lod",
    "ip_joel__tshirt_long_slvs_ip_joel_lod", "ip_mike1__hoodie_down_pky_zpx_mike_lod", "ip_slappy__slappy_skateboard_lod",
    "ip_slappy__ss_button_ip_slappy_lod", "jerry_hsu__shoes", "john_rattray__john_rattray_skateboard_lod",
    "photographer_mike__hoodie_down_pky_zpx_mike_lod", "photographer_mike__pants", "pj_ladd__tshirt_long_slvs_nko_pj_lod",
    "rhyan_gallant__tshirt_long_ryangallant_lod", "rob_dyrdek__tshirt_long_robdrydek_lod", "terry_kennedy__tshirt_terryk_slvs_nko_lod",
    "tutorial_skater__hero_loose02_slvs_nko_lod", "tutorial_skater__pants", "tutorial_skater__tutorial_skater_skateboard_lod",
    "tutorial_skater__tutorial_skater_skull_lod",
};
// Left out because they look wrong on another skater (user 2026-12-24: every item photographed from the front, side and back)
struct LeftOut {
    std::string_view item, why;
};
constexpr LeftOut kSkate2LeftOut[]{
    {"chris_haslam__hair_mesh", "only a beard"},
    {"darren_navarette__hair", "made to sit under a hat: bald on top without it"},
    {"eric_koston__eric_koston_tshirt", "only the collar of the tee under his shirt"},
    {"john_cardiel__hair_mesh", "made to sit under a hat: bald on top without it"},
    {"tutorial_male__hair_hat", "made to sit under a hat: bald on top without it"},
};
// (Skate 1 painted most of its pros' hair on their own heads: the hair mesh alone is a fringe, or a see-through cap)
constexpr LeftOut kSkate1LeftOut[]{
    {"alex_chalmers__hair", "see-through without its own head"},
    {"ali_boulala__hair", "made to sit under a hat: bald on top without it"},
    {"ambient_skater_12__hair", "a bare forehead"},
    {"chris_cole__hair", "bald without its own head"},
    {"chris_haslam__hair", "eyebrows and a beard drawn over the face"},
    {"danny_way__hair", "see-through without its own head"},
    {"dennis_busenitz__hair", "bald without its own head"},
    {"ip_eric__hair", "see-through without its own head"},
    {"ip_fabio__hair", "see-through edges"},
    {"ip_joel__hair", "bald without its own head"},
    {"ip_mike1__hair", "bald without its own head"},
    {"ip_shingo__hair", "bald without its own head"},
    {"jason_dill__hair", "bald without its own head"},
    {"jerry_hsu__hair", "bald without its own head"},
    {"john_rattray__hair", "bald without its own head"},
    {"mark_gonzales__hair", "bald without its own head"},
    {"mike_carroll__hair", "bald without its own head"},
    {"pat_duffy__hair", "bald without its own head"},
    {"paul_rodriguez__hair", "bald without its own head"},
    {"tutorial_skater__hair", "bald without its own head"},
    {"ip_sammy__pants", "its waist comes through every top"},
};
} // namespace skate3::assets
