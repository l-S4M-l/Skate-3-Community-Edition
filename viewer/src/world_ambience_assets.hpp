// RECOVERED aud_wp_ambiences fields, matching startup zone and TU3 reference export.
#pragma once
#include "audio_regions.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/skate1_world.hpp" // ==== old city ambience ==== the painter layer of Skate 1's and Skate 2's city
#include "skate3/assets/skate2_data.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <unordered_map>
namespace skate3::viewer::audio {
struct WorldAmbienceZone {
    std::uint64_t key{};
    std::int32_t bed{};
    std::string stem;
    float volume{}, fade_out{}, fade_in{};
};
// ==== old city ambience ==== `old_beds`: Skate 1's or Skate 2's ambienceresident.big, whose beds have names of their own ("NN_<name>.snr",
// NN the row's bed number); null = Skate 3's 23. Key 0 (a painted value that is no ambience) has no zone: silence.
inline std::unordered_map<std::uint64_t,WorldAmbienceZone> load_world_ambience_zones(
    const skate3::assets::AttribDatabase& db,const AudioRegions& regions,const skate3::assets::BigArchive* old_beds=nullptr) {
    // Reference audio_export.py uses the corrected bed 19 member, while preserving both owned sources.
    static constexpr std::array<const char*,23> stems{
        "01_dt_apt","02_dt_less_busy","03_dt_rez","04_dt_main","05_dt_parks","06_dt_open",
        "07_univ_mt_high","08_univ_mt_low","09_univ_campus","10_univ_housing","11_indu_shipyard",
        "12_indu_drydock","13_indu_quarry","14_reclaimed_a","15_indu_new_factory","16_spillway",
        "17_space_park","18_skate_school","19_reclaimed_b_fix","20_indu_old_factory",
        "21_interior_arena_amb","22_interior_tunnel_amb","23_Press_start_screen"};
    std::unordered_map<std::uint64_t,WorldAmbienceZone> result;
    for(const auto& tile:regions.tiles) for(const auto key:tile.keys) {
        if(key==0 || result.contains(key)) continue;
        const auto* row=db.find_collection(0x656AAE7BB40F6C7Full,key);
        if(!row) throw std::runtime_error("Missing retail ambience zone");
        auto value=[&](std::uint64_t field) {
            const auto resolved=db.resolve_field(*row,field);
            if(!resolved || !resolved->value) throw std::runtime_error("Missing retail ambience field");
            return resolved->value;
        };
        WorldAmbienceZone zone;
        zone.key=key; zone.bed=value(0x4042D2F96C4E4B8Cull)->as_int32();
        zone.volume=value(skate3::assets::attrib_hash64("volume"))->as_float();
        zone.fade_out=value(0x17C3EB9C543E1210ull)->as_float();
        zone.fade_in=value(0x2E2ABEBF53F107ECull)->as_float();
        if(old_beds) {
            const auto number=(zone.bed>=0&&zone.bed<10?"0":"")+std::to_string(zone.bed)+"_";
            for(const auto& entry:old_beds->entries())
                if(entry.path.starts_with(number)&&entry.path.ends_with(".snr")) {zone.stem=entry.path.substr(0,entry.path.size()-4);break;}
            if(zone.stem.empty()) throw std::runtime_error("No bed "+number+"*.snr in "+old_beds->path().string());
        } else if(zone.bed<1 || zone.bed>23) throw std::runtime_error("Unresolved retail ambience bed number");
        if(!std::isfinite(zone.volume) || !std::isfinite(zone.fade_in) || !std::isfinite(zone.fade_out) ||
           zone.volume<0 || zone.fade_in<0 || zone.fade_out<0)
            throw std::runtime_error("Invalid retail ambience tuning");
        if(!old_beds) zone.stem=stems[static_cast<std::size_t>(zone.bed-1)];
        result.emplace(key,std::move(zone));
    }
    return result;
}
// ==== old city ambience ==== (research/AUDIO_CORE_PORT.md "Skate 1's and Skate 2's city") RECOVERED from the two games' default.xex: they
// choose the bed as Skate 3 does. The painter's layer 15 gives a value at the place, the painter's palette its name, and the name's hash is a
// row of the game's own aud_wp_ambiences (bed, volume, fades). The palette is in the executable alone, so its ambience names are typed in here,
// as skate2_grade.cpp's colour regions are: Skate 1 0x820C4640 (values 0x52..0x6C, every row of its class), Skate 2 0x820882B0 (likewise).
struct OldAmbienceName { std::uint32_t value; std::string_view name; };
inline constexpr std::array<OldAmbienceName,27> kSkate1AmbienceNames{{
    {0x52,"art_gallery"},{0x53,"finance_downtown"},{0x54,"finance_downtown_alt"},{0x55,"finance_riverbay"},{0x56,"finance_riverbay_alt"},
    {0x57,"finance_waterfront"},{0x58,"finance_waterfront_alt"},{0x59,"oldtown_industrial"},{0x5A,"oldtown_industrial_alt"},
    {0x5B,"oldtown_waterfront"},{0x5C,"oldtown_waterfront_alt"},{0x5D,"outskirts_1"},{0x5E,"outskirts_1_alt"},{0x5F,"outskirts_2"},
    {0x60,"outskirts_2_alt"},{0x61,"suburbs_1"},{0x62,"suburbs_1_alt"},{0x63,"suburbs_2"},{0x64,"suburbs_2_alt"},{0x65,"urbres_main"},
    {0x66,"urbres_main_alt"},{0x67,"urbres_skids"},{0x68,"urbres_skids_alt"},{0x69,"warehouse_clean"},{0x6A,"warehouse_clean_alt"},
    {0x6B,"warehouse_ratty"},{0x6C,"warehouse_ratty_alt"}}};
inline constexpr std::array<OldAmbienceName,21> kSkate2AmbienceNames{{
    {0x52,"back_alley_pete"},{0x53,"soho"},{0x55,"dt_courtyard"},{0x56,"soho_alley"},{0x58,"dt_interiors"},{0x59,"spillway"},
    {0x5C,"svm_north"},{0x5E,"dt_matrix"},{0x5F,"svm_south"},{0x61,"dt_parks"},{0x62,"urban_res"},{0x64,"old_town"},{0x65,"wf_main"},
    {0x68,"wf_shore"},{0x6A,"projects_main"},{0x6B,"x_games"},{0xDE,"soho_classic"},{0xDF,"wf_main2"},{0xE2,"dt_main"},
    {0xE3,"projects_below"},{0xE6,"ot_courtyard"}}};
// The painted areas of one of those layers, each key the hash of the value's name in `names` (0 = not one of them).
inline AudioRegions old_city_regions(const skate3::assets::Skate1ColourLayer& painted,std::span<const OldAmbienceName> names) {
    AudioRegions out;
    for(const auto& tile:painted.tiles()) {
        AudioRegionTile t;t.box={tile.x,tile.z,tile.half_x,tile.half_z};t.nodes=tile.nodes;
        for(const auto value:tile.keys) {
            const auto found=std::ranges::find(names,value,&OldAmbienceName::value);
            t.keys.push_back(found==names.end()?0:skate3::assets::attrib_hash64(found->name));
        }
        out.tiles.push_back(std::move(t));
    }
    // A point on a shared edge belongs to the tile that begins there (GenTileId floors), in whatever order the decode threads gave them.
    std::ranges::sort(out.tiles,[](const auto& a,const auto& b){return a.box>b.box;});
    return out;
}
// The game's own attribute vault. Throws when it does not read.
inline std::shared_ptr<const skate3::assets::AttribDatabase> old_city_vault(const std::filesystem::path& data,bool skate1) {
    if(!skate1) return skate3::assets::skate2_vault(data);
    const auto read=[&](const char* name){
        skate3::io::ifstream f(data/"db"/name,std::ios::binary);
        if(!f) throw std::runtime_error(std::string("No Skate 1 db/")+name);
        return skate3::io::read_rest(f);};
    const auto vlt=read("skater.vlt"),bin=read("skater.bin");
    return std::make_shared<const skate3::assets::AttribDatabase>(skate3::assets::AttribDatabase::load(vlt,bin,vlt,bin));
}
struct OldCityAmbience { AudioRegions regions; std::unordered_map<std::uint64_t,WorldAmbienceZone> zones; };
// `painted`: the city's kOldCityAmbienceLayer tiles, from the read that loaded it (DebugViewer::old_city_ambience). `data`: that game's data
// folder (db/, audio/). Throws when its vault or beds do not read.
inline OldCityAmbience load_old_city_ambience(const skate3::assets::Skate1ColourLayer& painted,const std::filesystem::path& data,bool skate1) {
    OldCityAmbience out;
    out.regions=old_city_regions(painted,skate1?std::span<const OldAmbienceName>(kSkate1AmbienceNames):kSkate2AmbienceNames);
    const skate3::assets::BigArchive beds(data/"audio"/"ambienceresident.big");
    out.zones=load_world_ambience_zones(*old_city_vault(data,skate1),out.regions,&beds);
    return out;
}
}
