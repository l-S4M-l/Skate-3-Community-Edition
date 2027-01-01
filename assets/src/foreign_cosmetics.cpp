// SPDX-License-Identifier: GPL-3.0-only
// ==== foreign cosmetics ==== Skate 2's and Skate 1's Create-A-Skater items, read from the player's own game (foreign_cosmetics.hpp).
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/griptape.hpp"
#include "marquee_repeats.hpp"

#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <iostream>
#include <set>
#include <stdexcept>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace skate3::assets {
namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
bool has(std::string_view text, std::string_view word) { return lower(text).find(word) != std::string::npos; }

// The slots Edit Skater offers from each game (the component names of its cas_db). The body skins (Arm, Leg, Rostral, Organ, Misc,
// InnerTorso) are not: the Assembler matches arms and legs to a top / pants by their model type strings and Skate 3's own body fits
// every garment (neither game has facial hair parts: Skate 3's beards stay). Skate 1's Belt is offered: Skate 3's part table has the slot
// and no list, so Edit Skater gets a Belts list in Accessories (user 2026-12-01). Skate 1's Hair (user 2026-12-01: "have you done the hair
// and shi skate 1/2"): its pairs are put in Skate 3's words (normalise_skate1).
bool offered(CosmeticSource source, std::string_view comp) {
    static constexpr std::array<std::string_view, 13> skate2{"Accessory", "Feet",       "Glasses",    "Hair",       "Hat",       "Jewellery", "OuterTorso",
                                                             "Pants",     "Sock",       "WristItem",  "SkateBoard", "SkateTruck", "SkateWheel"};
    static constexpr std::array<std::string_view, 11> skate1{"OuterTorso", "Pants",      "Hat",        "Feet",      "Glasses", "Wristband",
                                                             "Belt",       "SkateBoard", "SkateTruck", "SkateWheel", "Hair"};
    if (source == CosmeticSource::skate2) return std::find(skate2.begin(), skate2.end(), comp) != skate2.end();
    return std::find(skate1.begin(), skate1.end(), comp) != skate1.end();
}
// ==== body base ==== (HOST, user 2026-12-01: "allow in the body mods section to pick which body base you want skate 1 2 or 3") the body
// skins of each game, merged too but never listed: Edit Skater's Body Shape > Body row swaps the skater's head, arms, legs, eyes and bare
// torso for that game's (create_skater.hpp CasSession::set_body). Skate 2's use Skate 3's words; Skate 1's are put in them
// (normalise_skate1). Skate 1 has no eyes part (its heads carry their own) and no women.
bool body_component(CosmeticSource source, std::string_view comp) {
    if (source == CosmeticSource::skate2) return comp == "Arm" || comp == "Leg" || comp == "Rostral" || comp == "Organ";
    return comp == "Arm" || comp == "Leg" || comp == "Rostral";
}

std::string texture_path(std::uint64_t id) { return cas_texture_path(id); }

} // namespace

// ------------------------------------------------------------------ Skate 1's words
std::string skate1_top_type(std::string_view model_name) {
    const auto n = lower(model_name);
    if (n.find("hood") != std::string::npos) return "hoody";
    if (n.find("jacket") != std::string::npos || n.find("windbreaker") != std::string::npos) return "jacket";
    if (n.find("sweater") != std::string::npos) return "sweater";
    if (n.find("button") != std::string::npos) return "buttonshirt";
    if (n.find("slvl") != std::string::npos || n.find("_long_") != std::string::npos) return "ls_tshirt";
    return "tshirt"; // tshirt_*, collared, beater tank tops
}
std::string skate1_arm_type(std::string_view skin_model) {
    const auto n = lower(skin_model);
    if (n.find("wrist") != std::string::npos) return "wrist";
    if (n.find("bicep") != std::string::npos) return "bicept";
    if (n.find("forearm") != std::string::npos) return "forearm";
    if (n.find("shoulder") != std::string::npos) return "shoulder";
    return {};
}
std::string skate1_leg_type(std::string_view skin_model, int pant_type) {
    (void)pant_type;
    const auto n = lower(skin_model);
    if (n.find("thigh") != std::string::npos) return "thigh down"; // the leg shown under shorts (Skate 1: male_thigh_LOD)
    if (n.find("calf") != std::string::npos) return "knee down";
    return {};                                                    // long pants: no leg skin
}

namespace {

// The slot's component name as Edit Skater calls it, and the folder its part files are in.
void normalise_skate1(CasDbModel& m, const std::string& comp) {
    m.path_dir = "big_cac/" + comp;
    if (comp == "Wristband") m.slot = "WristItem";
    const auto fe = [&](const char* key) { return m.attribute(std::string("FE.") + key); };
    auto& a = m.attributes;
    const bool female = fe("female") == "1";
    const bool garment = m.slot == "OuterTorso" || m.slot == "Pants";
    a["Gender"] = female ? "female" : garment ? "male" : ""; // Skate 1's clothes are male cuts; shoes, hats, glasses, wrist items and board parts fit anyone
    if (m.slot == "OuterTorso") {
        a["TopType"] = skate1_top_type(m.name);
        auto arm = skate1_arm_type(fe("skinModel1"));
        if (arm.empty()) arm = "bicept";
        a["ArmModelRequired"] = arm;
        // No undershirt (user 2026-12-01: "just turn off the undershirt it doesnt need it"): Skate 3's InnerTorso under a Skate 1 shirt
        // showed through it (Skate 1's chest is flatter, its rest skeleton not Skate 3's); Skate 1's own FE.InnerModel is not asked for
    }
    if (m.slot == "Pants") {
        const auto leg = skate1_leg_type(fe("skinModel1"), std::atoi(fe("pantType").c_str()));
        if (!leg.empty()) a["LegModelRequired"] = leg;
    }
    if (m.slot == "Hat") {
        a["RequiresHairModelType"] = "hat";
        if (fe("hatType") == "1") a["HatType"] = "helmet";
    }
    // ==== body base ==== Skate 1's body skins in Skate 3's words (its skaters are men): arms from the shoulder / bicep / wrist down
    // (Skate 3's ArmModelType shoulder / bicept / wrist; the wrist cut wears no wrist item, as Skate 3's), legs from the thigh / calf
    // down (Skate 3's male "thigh" / "knee"; the underwear and full legs have no Skate 3 use), the head, the bare torso (skinned; its arms
    // are the shoulder cut's). Each tone is a material (normalise_skate1(CasDbMaterial&): SkinTone "s1:tone<N>").
    if (comp == "Arm") {
        const auto n = lower(m.name);
        a["Gender"] = "male";
        a["ArmModelType"] = n.find("shoulder") != std::string::npos ? "shoulder" : n.find("bicep") != std::string::npos ? "bicept"
                          : n.find("wrist") != std::string::npos    ? "wrist"
                                                                     : "";
        if (a["ArmModelType"] == "wrist") a["SupportsWristItem"] = "no";
        a["IsSkinned"] = "True";
    }
    if (comp == "Leg") {
        const auto n = lower(m.name);
        a["Gender"] = "male";
        a["LegModelType"] = n.find("thigh") != std::string::npos ? "thigh" : n.find("calf") != std::string::npos ? "knee" : "";
        a["IsSkinned"] = "True";
    }
    if (comp == "Rostral") a["Gender"] = "male";
    if (m.slot == "OuterTorso" && lower(m.name).find("full_torso") != std::string::npos) {
        a["Gender"] = "male";
        a["IsSkinned"] = "True";
        a["ArmModelRequired"] = "shoulder";
        a["TopType"] = "";
    }
    if (m.slot == "Hair") {
        // Skate 1's hair comes in pairs: cachair_<style> (FE.InnerModel names its twin) and cachathair_<style> (FE.IsInner 1), the cut
        // worn under a hat, both with the same colour materials. Skate 3 pairs them by HairStyle + HairModelType full / hat (CorrectHair).
        const auto n = lower(m.name);
        const bool under_hat = fe("IsInner") == "1" || n.starts_with("cachathair_");
        a["HairModelType"] = under_hat ? "hat" : "full";
        const auto cut = n.find('_');
        a["HairStyle"] = cut == std::string::npos ? n : n.substr(cut + 1);
        a["Gender"] = "male"; // Skate 1's skaters are men
        // No hairline shadow: Skate 3's (the head variant CorrectRostral picks for a hair that asks for one) is painted for its own cuts'
        // hairline, lower than Skate 1's: under a Skate 1 cut it showed as a flat grey band on the forehead (it does not take the hair colour)
        a["RequiresHairlineShadowStyle"] = "off";
    }
}
// Skate 1's hair without a cut for under a hat (cachair_bald): a hat over it would find no twin of its game, so it is left out. (The hat
// cuts are known by their name: four of them say FE.IsInner 0.)
bool skate1_hair_without_twin(const CasDbModel& m) {
    return m.slot == "Hair" && !lower(m.name).starts_with("cachathair_") && m.attribute("FE.IsInner") != "1" && m.attribute("FE.InnerModel").empty();
}
void normalise_skate1(CasDbMaterial& m) {
    const auto fe = [&](const char* key) { const auto i = m.attributes.find(std::string("FE.") + key); return i == m.attributes.end() ? std::string() : i->second; };
    auto& a = m.attributes;
    if (const auto cost = fe("assetCost"); !cost.empty()) a["Cost"] = cost;
    const auto brand = fe("sponsorshipID");
    a["ManufacturerID"] = brand.empty() ? "no_brand" : brand;
    // ==== body base ==== a skin's tone (Skate 1 has eight, 00 cauc_light .. 07 african_dark, painted in; Skate 3 has light / dark and
    // tints them): "s1:tone<N>", which CasSession picks from the skater's skin colour (skate1_tone)
    if (const auto tone = fe("skintone"); !tone.empty() && tone != "-1") a["SkinTone"] = "s1:tone" + tone;
    // a head's face (bakedface_fehc_<hair colour>_febs_<beard>_febc_<beard colour>_fest_<tone>): Skate 1's beards are Skate 3's eight
    // facial hair styles (its CACBeardSelectorInfo clip names: Stubble, SoulPatch, Magnum, Handlebar, Goatee, Full, BillyGoat, None), its
    // hair colours 0 blonde, 1 / 2 brown, 3 black (the colour words of its cachair_ materials of each hairColor); the hairline is painted
    // on every head (HairlineShadowStyle on). It has no eyebrow choice (one style, the hair's colour).
    if (const auto beard = fe("beardStyle"); !beard.empty()) {
        static constexpr std::array<const char*, 8> styles{"stubble", "soul patch", "stache", "handle bar", "goatee", "full beard", "billy goat", "clean shaven"};
        static constexpr std::array<const char*, 4> beard_colours{"blond", "brown", "brown", "black"};
        static constexpr std::array<const char*, 5> hair_colours{"blonde", "medium brown", "medium brown", "black", ""};
        const int b = std::atoi(beard.c_str()), bc = std::atoi(fe("beardColor").c_str()), hc = std::atoi(fe("hairColor").c_str());
        if (b >= 0 && b < 8) a["FacialHairStyle"] = styles[static_cast<std::size_t>(b)];
        if (b != 7 && bc >= 0 && bc < 4) a["FacialHairColour"] = beard_colours[static_cast<std::size_t>(bc)];
        if (hc >= 0 && hc < 5) {
            a["HairlineShadowColour"] = hair_colours[static_cast<std::size_t>(hc)];
            a["EyebrowColour"] = hc == 0 ? "blond" : hc == 3 ? "black" : "brown";
        }
        a["HairlineShadowStyle"] = "on";
        a["EyebrowStyle"] = "style1";
    }
}
// Skate 1's decks come in pairs (RECOVERED, big_cac.xml: 75 pairs, all decks): the shop's clean deck "board_<x>c_material" (its
// assetCost, its lockGroup) names the worn one the game rides with, "board_<x>_material", in FE.inGameMatVar. Put in Skate 3's words
// (its decks' "_d" twins, research/SAVE_RECIPE_REGEN.md 4.1): the worn one IsUsedInGame (no list shows it; Correct swaps it in going
// into the game, GetInGamePart 0x82DDBAD0), and each names the other as its AlternateMaterialName (GetDisplayOnlyPart 0x82DDC350).
// (user 2026-12-21: "just show the dirty in game and clean in edit skater")
void pair_skate1_twins(CasDb& into, const CasDbModel& m) {
    std::unordered_map<std::string, std::uint64_t> by_name;
    for (const auto& lod : m.lods)
        if (lod.index == 0)
            for (const auto& inst : lod.instances)
                for (const auto& [id, name] : inst) by_name.emplace(name, id);
    for (const auto& [name, id] : by_name) {
        const auto clean = into.materials.find(id);
        if (clean == into.materials.end()) continue;
        const auto worn_name = clean->second.attribute("FE.inGameMatVar");
        const auto worn_id = worn_name.empty() || worn_name == name ? by_name.end() : by_name.find(worn_name);
        if (worn_id == by_name.end()) continue;
        const auto worn = into.materials.find(worn_id->second);
        if (worn == into.materials.end()) continue;
        clean->second.attributes["AlternateMaterialName"] = worn_name;
        worn->second.attributes["AlternateMaterialName"] = name;
        worn->second.attributes["IsUsedInGame"] = "1";
    }
}

} // namespace

// ------------------------------------------------------------------ merge
std::vector<std::uint64_t> merge_foreign_cas(CasDb& into, CasDb from, CosmeticSource source,
                                             const std::function<bool(const std::string&)>& taken, ForeignMergeStats* stats) {
    ForeignMergeStats local;
    auto& st = stats ? *stats : local;
    const bool skate1 = source == CosmeticSource::skate1;
    std::vector<std::uint64_t> merged;
    std::unordered_set<std::uint64_t> wanted_materials;
    struct Pending { CasDbModel model; bool body = false; };
    std::vector<Pending> pending;
    for (const auto original : from.model_order) {
        auto found = from.models.find(original);
        if (found == from.models.end()) continue;
        CasDbModel m = std::move(found->second);
        const std::string comp = m.slot;
        const bool body = body_component(source, comp) || (comp == "OuterTorso" && has(m.name, "full_torso")); // ==== body base ====
        if (!offered(source, comp) && !body) { ++st.other_slot; continue; }
        if (skate1 && skate1_hair_without_twin(m)) { ++st.other_slot; continue; }
        if (skate1) normalise_skate1(m, comp);
        // Skate 1's hair colours are separate materials (blonde, light brown, brown, black: the same cut); Skate 3 colours a hair with the
        // Hair screen's colour row (a grey map tinted). The first, the blonde, is kept: its map is made grey and tinted (cas_live_skater.hpp)
        if (skate1 && m.slot == "Hair")
            for (auto& lod : m.lods)
                for (auto& inst : lod.instances)
                    if (inst.size() > 1) inst.resize(1);
        // a bare torso (Skate 1's male_full_torso; Skate 2's skinned bare tops: PartDb::add_foreign_parts) is body, never a top in a
        // list: it is merged for the body base only
        if (m.lod0_arena == 0) continue;
        m.asset_id = foreign_model_id(source, original);
        if (into.models.contains(m.asset_id) || std::any_of(pending.begin(), pending.end(), [&](const Pending& p) { return p.model.asset_id == m.asset_id; })) { ++st.colliding; continue; }
        if (taken && taken(lower(cas_model_path(m)))) { ++st.no_file; continue; }
        for (const auto& lod : m.lods)
            for (const auto& inst : lod.instances)
                for (const auto& v : inst) wanted_materials.insert(v.first);
        pending.push_back({std::move(m), body});
    }
    // the materials those models name: each one whose id and texture files are free
    std::unordered_set<std::uint64_t> dropped;
    for (const auto id : wanted_materials) {
        const auto found = from.materials.find(id);
        if (found == from.materials.end()) { dropped.insert(id); continue; }
        bool free_files = !into.materials.contains(id);
        for (const auto& [channel, texture] : found->second.textures)
            if (taken && taken(lower(texture_path(texture)))) free_files = false;
        if (!free_files) { dropped.insert(id); ++st.colliding; continue; }
        auto material = std::move(found->second);
        if (skate1) normalise_skate1(material);
        into.materials.emplace(id, std::move(material));
        ++st.materials;
    }
    for (auto& p : pending) {
        auto& m = p.model;
        for (auto& lod : m.lods)
            for (auto& inst : lod.instances) std::erase_if(inst, [&](const auto& v) { return dropped.contains(v.first); });
        m.material_loops.clear();
        for (const auto& lod : m.lods)
            if (lod.index == 0)
                for (const auto& inst : lod.instances) {
                    auto& loop = m.material_loops.emplace_back();
                    for (const auto& v : inst) loop.push_back(v.first);
                }
        const bool any = std::any_of(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) {
            return l.index == 0 && std::any_of(l.instances.begin(), l.instances.end(), [](const auto& i) { return !i.empty(); });
        });
        if (!any) continue;
        if (skate1) pair_skate1_twins(into, m);
        const auto id = m.asset_id;
        into.model_order.push_back(id);
        into.models.emplace(id, std::move(m));
        merged.push_back(id);
        ++st.models;
        if (p.body) ++st.body;
    }
    return merged;
}

namespace {
// ==== open shirts ==== (user 2026-12-29: "make it openable") each marquee shirt of kOpenShirts once more, worn open: another wear style of it,
// Skate 3's own open shirt (its mesh, cloth, body shapes, the undershirt it asks for) in the shirt's pictures. Returns how many.
std::size_t add_open_shirts(CasDb& into, ForeignCas& f) {
    std::size_t added = 0;
    for (std::size_t k = 0, n = f.models.size(); k < n; ++k) {
        const auto closed = into.models.find(f.models[k]);
        if (closed == into.models.end()) continue;
        const auto style = std::find_if(std::begin(kOpenShirts), std::end(kOpenShirts), [&](const auto& s) { return s.first == closed->second.name; });
        if (style == std::end(kOpenShirts)) continue;
        const auto open = std::find_if(into.model_order.begin(), into.model_order.end(), [&](std::uint64_t id) {
            return foreign_model_source(id) == CosmeticSource::skate3 && into.models.at(id).name == style->second; });
        if (open == into.model_order.end()) continue;
        auto& shirt = closed->second;
        CasDbModel m = into.models.at(*open); // Skate 3's mesh, cloth, body shapes and what it asks for, in the shirt's own pictures
        m.asset_id = foreign_model_id(f.source, shirt.asset_id * 31u + m.asset_id);
        if (into.models.contains(m.asset_id)) continue;
        m.name = shirt.name + "_open";
        m.material_loops = shirt.material_loops;
        for (auto& lod : m.lods)
            for (const auto& own : shirt.lods)
                if (own.index == 0) lod.instances = own.instances;
        m.attributes["Skate3Mesh"] = "1";
        m.attributes["ThumbnailOf"] = shirt.name;
        for (const char* a : {"Marquee", "MarqueeGender"}) m.attributes[a] = shirt.attribute(a);
        m.attributes["StyleSubcategory"] = shirt.attributes["StyleSubcategory"] = shirt.name; // (marquee items are each their own: these two are one)
        shirt.attributes["IsDefaultWearStyle"] = "yes";
        const auto id = m.asset_id;
        into.model_order.push_back(id);
        into.models.emplace(id, std::move(m)); // (last: `shirt` may move)
        f.models.push_back(id);
        ++added;
    }
    if (added) std::cout << "FOREIGN_CAS " << f.game << ": " << added << " button shirt(s) also worn open, on Skate 3's\n";
    return added;
}
} // namespace

// ------------------------------------------------------------------ names
std::string foreign_item_name(std::string_view model, std::string_view variant) {
    std::string text(variant.empty() ? model : variant);
    for (const char* suffix : {"_material", "_mat", "_tga"}) {
        const std::string s(suffix);
        if (text.size() > s.size() && lower(text).ends_with(s)) { text.resize(text.size() - s.size()); break; }
    }
    std::string out;
    bool word_start = true;
    for (const char c : text) {
        if (c == '_' || c == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; word_start = true; continue; }
        out += static_cast<char>(word_start ? std::toupper(static_cast<unsigned char>(c)) : c);
        word_start = false;
    }
    return out.empty() ? "Item" : out;
}

// ------------------------------------------------------------------ opening
std::vector<ForeignCas> open_foreign_cas(CasDb& into, const std::function<bool(const std::string&)>& taken_by_skate3, const ForeignCasPaths& paths) {
    std::vector<ForeignCas> out;
    const auto taken = [&](const std::string& path) {
        if (taken_by_skate3 && taken_by_skate3(path)) return true;
        return std::any_of(out.begin(), out.end(), [&](const ForeignCas& f) { return f.big && f.big->contains(path); });
    };
    const auto open = [&](CosmeticSource source, const char* game, const std::optional<std::filesystem::path>& data, std::string_view xml_name,
                          const char* thumbnails) {
        if (!data) return;
        const auto began = std::chrono::steady_clock::now();
        try {
            ForeignCas f;
            f.source = source;
            f.game = game;
            f.path = *data / "content" / "createacharacter.big";
            f.big = std::make_shared<const Skate2Big>(f.path);
            const auto xml = f.big->read("data/content/recipe/createacharacter/" + std::string(xml_name));
            if (!xml) throw std::runtime_error(std::string("no ") + std::string(xml_name) + " in " + f.path.string());
            auto parsed = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml->data()), xml->size()));
            ForeignMergeStats stats;
            f.models = merge_foreign_cas(into, std::move(parsed), source, taken, &stats);
            if (thumbnails) {
                std::error_code ec;
                const auto fe = *data / "fe" / thumbnails;
                if (skate3::io::is_regular_file(fe, ec)) try { f.thumbnails = std::make_shared<const Skate2Big>(fe); } catch (const std::exception&) {}
            }
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
            char line[640];
            std::snprintf(line, sizeof line, "%s from %s: %zu models (%zu of them body skins for the body base), %zu materials offered (%zu models of other slots left out, %zu files Skate 3 holds, %zu ids Skate 3 holds), %s, %.0f ms",
                          game, f.path.string().c_str(), stats.models, stats.body, stats.materials, stats.other_slot, stats.no_file, stats.colliding,
                          f.thumbnails ? "with its thumbnails" : "no thumbnails", ms);
            f.summary = line;
            std::cout << "FOREIGN_CAS " << f.summary << '\n';
            if (!f.models.empty()) out.push_back(std::move(f));
        } catch (const std::exception& e) {
            std::cout << "FOREIGN_CAS " << game << " left out: " << e.what() << '\n';
        }
    };
    {
        std::optional<std::filesystem::path> data;
        if (!paths.skate2_data.empty()) data = paths.skate2_data;
        else data = find_skate2_data();
        if (data) {
            std::error_code ec;
            if (!skate3::io::is_regular_file(*data / "content" / "createacharacter.big", ec)) data.reset();
        }
        open(CosmeticSource::skate2, "Skate 2", data, "cas_db_000.xml", "cas.big");
    }
    {
        std::optional<std::filesystem::path> data;
        if (!paths.skate1_data.empty()) data = resolve_skate1_data(paths.skate1_data);
        else data = find_skate1_data();
        if (data) {
            std::error_code ec;
            if (!skate3::io::is_regular_file(*data / "content" / "createacharacter.big", ec)) data.reset();
        }
        open(CosmeticSource::skate1, "Skate 1", data, "big_cac.xml", nullptr);
    }
    return out;
}

// ------------------------------------------------------------------ marquee items
namespace {

// The character a recipe is, in words ("eric_koston_prop" -> "Eric Koston", "ai_skater_03" -> "Skater 03", "cuz_can" -> "Cuz")
std::string marquee_character(std::string recipe) {
    if (recipe.ends_with("_prop")) recipe.resize(recipe.size() - 5);
    static const std::unordered_map<std::string, std::string> special{
        {"cuz_can", "Cuz"}, {"deerman_of_darkwoods", "Deerman"}, {"tutorial_male", "Tutorial"},
        {"a_hero_skater", "Hero"}, {"ip_mike1", "Mike"}, {"tutorial_skater", "Tutorial"}}; // (Skate 1's)
    if (const auto s = special.find(recipe); s != special.end()) return s->second;
    if (recipe.starts_with("ai_skater_")) return "Skater " + recipe.substr(10);
    if (recipe.starts_with("ambient_skater_")) return "Skater " + recipe.substr(15);
    if (recipe.starts_with("ip_")) recipe.erase(0, 3);
    std::string out;
    bool start = true;
    for (const char c : recipe) {
        if (c == '_') { if (!out.empty() && out.back() != ' ') out += ' '; start = true; continue; }
        out += static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : c);
        start = false;
    }
    return out;
}

// A part's own words: the character's name and "mesh" / "prop" / "model" left out, run-together words split
std::string marquee_part_words(std::string_view recipe, std::string part) {
    part = lower(part);
    std::string base(recipe);
    if (base.ends_with("_prop")) base.resize(base.size() - 5);
    if (!base.empty() && part.starts_with(base + "_")) part.erase(0, base.size() + 1);
    static const std::unordered_map<std::string, std::string> words{
        {"popcan", "pop can"}, {"coffeecup", "coffee cup"}, {"waterbottle", "water bottle"}, {"cellphone", "cell phone"}, {"bull_horn", "bullhorn"},
        {"camera_dslr", "dslr camera"}, {"marqueepen", "pen"}, {"bag_mike", "backpack"}, {"piercing_sammy", "piercing"},
        {"bolt_cutter", "bolt cutter"}, {"new_era_hat", "new era hat"}, {"new_era", "new era hat"}, {"terry_kennedy_pendant", "pendant"},
        {"balaclarva", "balaclava"}}; // (the Deerman's, misspelt in marquee.big)
    for (const char* suffix : {"_mesh", "_prop", "_model"})
        if (part.size() > std::string_view(suffix).size() && part.ends_with(suffix)) part.resize(part.size() - std::string_view(suffix).size());
    if (const auto w = words.find(part); w != words.end()) part = w->second;
    std::string out;
    bool start = true;
    for (const char c : part) {
        if (c == '_' || c == ' ') { if (!out.empty() && out.back() != ' ') out += ' '; start = true; continue; }
        out += static_cast<char>(start ? std::toupper(static_cast<unsigned char>(c)) : c);
        start = false;
    }
    if (out == "Dslr Camera") out = "DSLR Camera";
    return out;
}

// The bind-pose top (highest y) of a part's points
float part_top(const CasPartGeometry& g) {
    float top = -1e9f;
    for (const auto& v : g.model.vertices) top = std::max(top, v.position[1]);
    return top;
}

// Skate 1's marquee parts are named by their files ("jacket_blazer_aliboulala_LOD"): the item's own word
std::string skate1_marquee_word(std::string_view part) {
    for (const auto& [find, word] : {std::pair{"windbreaker", "windbreaker"}, std::pair{"blazer", "blazer"}, std::pair{"cardigan", "cardigan"},
                                     std::pair{"jersey", "jersey"}, std::pair{"hoodie", "hoodie"}, std::pair{"jacket", "jacket"},
                                     std::pair{"button", "shirt"}, std::pair{"slvl", "long_sleeve_shirt"}})
        if (part.find(find) != std::string_view::npos) return word;
    return "t_shirt";
}

std::string marquee_top_type(std::string_view model_name, std::string_view arms) {
    const auto n = lower(model_name);
    if (n.find("hood") != std::string::npos) return "hoody";
    if (n.find("jacket") != std::string::npos) return "jacket";
    if (n.find("sweater") != std::string::npos) return "sweater";
    if (n.find("polo") != std::string::npos || n.find("button") != std::string::npos) return "buttonshirt";
    return arms == "wrist" ? "ls_tshirt" : "tshirt";
}

} // namespace

std::size_t cut_marquee_piece(CasPartGeometry& g, std::string_view piece) {
    const auto& v = g.model.vertices;
    const auto& idx = g.model.indices;
    // connected pieces (points welded by position)
    std::unordered_map<std::uint64_t, std::uint32_t> cells;
    std::vector<std::uint32_t> point(v.size()), parent;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const auto quant = [](float x) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(x * 10000.f)) & 0x1FFFFF); };
        const auto& p = v[i].position;
        const auto [it, added] = cells.emplace(quant(p[0]) | quant(p[1]) << 21 | quant(p[2]) << 42, static_cast<std::uint32_t>(parent.size()));
        if (added) parent.push_back(it->second);
        point[i] = it->second;
    }
    const auto find = [&](std::uint32_t i) { while (parent[i] != i) i = parent[i] = parent[parent[i]]; return i; };
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        for (std::size_t c = 1; c < 3; ++c) parent[find(point[idx[t + c]])] = find(point[idx[t]]);
    struct Box { float low = 9.f, high = -9.f, wide = 0.f; };
    std::unordered_map<std::uint32_t, Box> boxes;
    for (const auto i : idx) {
        auto& b = boxes[find(point[i])];
        const auto& p = v[i].position;
        b.low = std::min(b.low, p[1]), b.high = std::max(b.high, p[1]), b.wide = std::max(b.wide, std::abs(p[0]));
    }
    const auto keep = [&](std::size_t t) {
        const auto& b = boxes[find(point[idx[t]])];
        const bool shoes = b.high <= 0.16f, hat = b.low >= 1.5f;
        if (piece == "shoes") return shoes;
        if (piece == "hat") return hat;
        if (shoes || hat || b.wide > 0.27f) return false;
        if (b.high <= 1.13f) return true;
        // shorts sewn to a top (they reach down the thigh): cut at the waist
        return b.low < 0.75f && std::max({v[idx[t]].position[1], v[idx[t + 1]].position[1], v[idx[t + 2]].position[1]}) <= 1.1f;
    };
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        if (keep(t)) kept.insert(kept.end(), {idx[t], idx[t + 1], idx[t + 2]});
    // the vertices packed (the fits and the body-shape targets read every vertex)
    std::vector<std::uint32_t> at(v.size(), 0xFFFFFFFFu), from;
    for (auto& i : kept) {
        if (at[i] == 0xFFFFFFFFu) at[i] = static_cast<std::uint32_t>(from.size()), from.push_back(i);
        i = at[i];
    }
    const auto pack = [&](auto& list) {
        if (list.size() != at.size()) return;
        std::remove_reference_t<decltype(list)> out;
        out.reserve(from.size());
        for (const auto i : from) out.push_back(list[i]);
        list = std::move(out);
    };
    if (g.model.skin) pack(g.model.skin->joints), pack(g.model.skin->weights);
    pack(g.coord_index);
    pack(g.authored_normal);
    for (auto& m : g.morphs) pack(m.position);
    pack(g.model.vertices); // (last: `v` is this list)
    g.model.indices = std::move(kept);
    return g.model.indices.size() / 3;
}

namespace {
// A Skate 1 outfit that is two meshes only because one draw holds too few bones (Eric's, Mike's: a leg each, one picture): both as one.
CasPartGeometry read_both_halves(std::span<const std::uint8_t> bytes, std::string_view slot) {
    auto g = read_cas_part_geometry(bytes, slot, false, 0);
    const auto other = read_cas_part_geometry(bytes, slot, false, 1);
    if (!g.model.skin || !other.model.skin || g.model.skin->joint_names != other.model.skin->joint_names) throw std::runtime_error("the outfit's two meshes have other joints");
    const auto first = static_cast<std::uint32_t>(g.model.vertices.size());
    const auto add = [](auto& to, const auto& from) { to.insert(to.end(), from.begin(), from.end()); };
    add(g.model.vertices, other.model.vertices), add(g.model.skin->joints, other.model.skin->joints), add(g.model.skin->weights, other.model.skin->weights);
    add(g.coord_index, other.coord_index), add(g.authored_normal, other.authored_normal);
    for (const auto i : other.model.indices) g.model.indices.push_back(first + i);
    return g;
}
} // namespace

CasPartGeometry read_model_geometry(std::span<const std::uint8_t> bytes, const CasDbModel& model, std::string_view slot, bool hair_uv2) {
    const auto mesh = model.attribute("MarqueeMesh");
    auto g = mesh == "both" ? read_both_halves(bytes, slot) : read_cas_part_geometry(bytes, slot, hair_uv2, mesh.empty() ? std::optional<std::size_t>{} : std::optional<std::size_t>{static_cast<std::size_t>(std::atoi(mesh.c_str()))});
    if (const auto piece = model.attribute("MarqueePiece"); !piece.empty() && !cut_marquee_piece(g, piece)) throw std::runtime_error("no " + piece + " in the mesh");
    if (const auto source = foreign_model_source(model.asset_id);
        (source == CosmeticSource::skate2 || source == CosmeticSource::skate1) && !g.coord_index.empty())
        if (const auto sources = cas_sources())
            for (const auto& f : sources->foreign)
                if (f.source == source && f.marquee) marquee_cloth_key(f, bytes, g);
    return g;
}

void marquee_cloth_key(const ForeignCas& f, std::span<const std::uint8_t> bytes, CasPartGeometry& g) {
    if (g.model_key) {
        if (const auto marked = foreign_model_id(f.source, g.model_key); f.cloth_keys.contains(marked)) g.model_key = marked;
        return;
    }
    for (std::size_t at = 0; at + 8 <= std::min<std::size_t>(bytes.size(), 4096); at += 8) {
        std::uint64_t key = 0;
        for (std::size_t k = 0; k < 8; ++k) key = key << 8 | bytes[at + k];
        if (const auto marked = foreign_model_id(f.source, key); key && f.cloth_keys.contains(marked)) {
            g.model_key = marked;
            return;
        }
    }
}

std::string marquee_item_name(std::string_view model_name) {
    const auto at = model_name.find("__");
    if (at == std::string_view::npos) return foreign_item_name(model_name, {});
    const std::string recipe(model_name.substr(0, at));
    const auto words = marquee_part_words(recipe, std::string(model_name.substr(at + 2)));
    const auto who = marquee_character(recipe);
    return who.empty() ? words : who + " " + words;
}

std::optional<ForeignCas> open_marquee_cas(CasDb& into, const std::filesystem::path& marquee_big,
                                           const std::function<std::optional<std::vector<std::uint8_t>>(const std::string&)>& read_skate3,
                                           CosmeticSource source, std::shared_ptr<const Skate2Big> game_big) {
    const auto began = std::chrono::steady_clock::now();
    const bool skate3 = source == CosmeticSource::marquee, skate1 = source == CosmeticSource::skate1;
    const std::string game = skate3 ? "Marquee" : skate1 ? "Skate 1 marquee" : "Skate 2 marquee";
    std::error_code ec;
    if (marquee_big.empty() || !skate3::io::is_regular_file(marquee_big, ec)) {
        std::cout << "MARQUEE_CAS no " << marquee_big.string() << ": no " << game << " items\n";
        return std::nullopt;
    }
    try {
        ForeignCas f;
        f.source = source;
        f.marquee = true;
        f.game = game;
        f.path = marquee_big;
        if (!skate3) {
            f.big = std::move(game_big);
            f.prefix = skate1 ? "data/s1mq/" : "data/s2mq/";
        }
        if (!skate3) try { // (<data>/big/ropa2.big beside <data>/content/marquee.big)
            f.cloth = std::make_shared<const BigArchive>(marquee_big.parent_path().parent_path() / "big" / "ropa2.big", false);
            for (const auto& e : f.cloth->entries())
                if (const auto at = e.path.rfind("0x"); at != std::string::npos && e.path.ends_with(".r2b"))
                    f.cloth_keys.emplace(foreign_model_id(source, std::strtoull(e.path.c_str() + at, nullptr, 16)), e.path);
        } catch (const std::exception& e) { std::cout << "MARQUEE_CAS " << game << ": no cloth (" << e.what() << ")\n"; }
        const std::span<const std::string_view> repeats = skate3 ? std::span<const std::string_view>{}
                                                          : skate1 ? std::span<const std::string_view>(kSkate1Repeats)
                                                                   : std::span<const std::string_view>(kSkate2Repeats);
        const std::span<const LeftOut> left_out = skate3 ? std::span<const LeftOut>{}
                                                  : skate1 ? std::span<const LeftOut>(kSkate1LeftOut)
                                                           : std::span<const LeftOut>(kSkate2LeftOut);
        // ids of its own for a Skate 2 / Skate 1 marquee model, material and texture: the original mixed with what it is, under that
        // game's marker (a model or material of one name is used by several characters' recipes, each with its own picture)
        const auto own_id = [&](std::uint64_t id, std::string_view what) {
            if (skate3) return id;
            std::uint64_t h = 14695981039346656037ull; // FNV-1a
            for (const unsigned char c : what) h = (h ^ c) * 1099511628211ull;
            return foreign_model_id(source, id ^ h);
        };
        f.archive = std::make_shared<const BigArchive>(marquee_big, skate3);
        const auto& big = *f.archive;
        // Skate 3's own arm and leg cuts, by gender: the top of each (an arm cut starts lower the more sleeve it is worn under; a leg cut the
        // higher the shorter the pants)
        struct Cut { std::string gender, type; float top; };
        std::vector<Cut> arm_cuts, leg_cuts;
        std::string undershirt; // the InnerCutType of Skate 3's undershirts: what an open jacket asks for
        for (const auto id : into.model_order) {
            const auto& m = into.models.at(id);
            if (foreign_model_source(id) != CosmeticSource::skate3) continue;
            if (m.slot == "InnerTorso" && undershirt.empty()) undershirt = m.attribute("InnerCutType");
            if (skate1 || (m.slot != "Arm" && m.slot != "Leg")) continue; // (Skate 1's cuts are by its sleeves and legs themselves)
            const auto gender = m.attribute("Gender");
            const auto type = m.attribute(m.slot == "Arm" ? "ArmModelType" : "LegModelType");
            if (gender.empty() || type.empty() || type == "shoulder with tummy" || type == "legs_tight") continue;
            auto& cuts = m.slot == "Arm" ? arm_cuts : leg_cuts;
            if (std::any_of(cuts.begin(), cuts.end(), [&](const Cut& c) { return c.gender == gender && c.type == type; })) continue;
            try {
                if (const auto bytes = read_skate3 ? read_skate3(lower(cas_model_path(m))) : std::nullopt)
                    cuts.push_back({gender, type, part_top(read_cas_part_geometry(*bytes, m.slot, false))});
            } catch (const std::exception&) {}
        }
        const auto nearest = [](const std::vector<Cut>& cuts, const std::string& gender, float top) {
            const Cut* best = nullptr;
            for (const auto& c : cuts)
                if (c.gender == gender && (!best || std::abs(c.top - top) < std::abs(best->top - top))) best = &c;
            return best ? best->type : std::string();
        };
        // the recipes, by name (a character's own before its "_prop" twin, which repeats his clothes)
        const std::string prefix = "data/content/recipe/marquee/";
        std::vector<std::pair<std::string, const BigEntry*>> recipes;
        for (const auto& e : big.entries()) {
            const auto path = lower(e.path);
            if (!path.starts_with(prefix) || !path.ends_with(".xml")) continue;
            const auto name = path.substr(prefix.size(), path.size() - prefix.size() - 4);
            if (name.find('/') != std::string::npos) continue;
            // the scene props (z_tally_board, z_podium, z_pen ...), the skeleton character and a guard are not wardrobe. z_legend neither: it is
            // Isaac Clarke, the Dead Space cheat character (cheat_codes.cpp kDeadSpaceToo); its "backpack" (InnerTorso) is his suit's spine
            // and its "backpack1" (Accessory) a flat teal quad over the face (foreign_cosmetics_tests INFO MARQUEE PIECE; pictured
            // 2026-12-02). The wearable backpack is Mike's ("bag_mike").
            if (name.starts_with("z_") || name.starts_with("dem_bones") || name.starts_with("security_")) continue;
            recipes.emplace_back(name, &e);
        }
        std::sort(recipes.begin(), recipes.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::set<std::string> seen; // slot + diffuse texture: an item met before
        std::size_t parts = 0, same = 0, stock = 0, broken = 0, odd = 0, characters = 0;
        for (const auto& [name, entry] : recipes) {
            CasDb db;
            try {
                const auto xml = big.read(*entry);
                db = parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
            } catch (const std::exception& e) {
                std::cout << "MARQUEE_CAS " << name << " not read: " << e.what() << '\n';
                continue;
            }
            const auto file_of = [&](const CasDbModel& m) {
                char hex[24];
                std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(m.lod0_arena));
                return "data/content/marquee/model/" + name + "/" + m.slot + "/" + hex + ".rx2";
            };
            // the character: a woman when its body parts say so; the cut of its own arms and legs
            bool female = false;
            std::string arms, legs;
            for (const auto& [id, m] : db.models)
                if (((m.slot == "Arm" || m.slot == "Leg" || m.slot == "Rostral") && lower(m.name).find("female") != std::string::npos) ||
                    (skate1 && lower(m.name).find("_fml_") != std::string::npos))
                    female = true;
            const std::string gender = female ? "female" : "male";
            for (const auto id : db.model_order) {
                const auto& m = db.models.at(id);
                if ((m.slot != "Arm" && m.slot != "Leg") || !m.lod0_arena || skate1) continue; // (Skate 1's are its outfit's: below)
                const auto* file = big.find(file_of(m));
                if (!file) continue;
                try {
                    const float top = part_top(read_cas_part_geometry(big.read(*file), m.slot, false));
                    if (m.slot == "Arm") arms = nearest(arm_cuts, gender, top);
                    else legs = nearest(leg_cuts, gender, top);
                } catch (const std::exception&) {}
            }
            if (arms.empty()) arms = "bicept";
            // its own head (the first Rostral part): its hats and hair were made over it (cas_live_skater moves them onto the skater's head)
            std::string head_file;
            for (const auto id : db.model_order)
                if (const auto& m = db.models.at(id); m.slot == "Rostral" && m.lod0_arena && big.find(file_of(m))) { head_file = file_of(m); break; }
            if (!female) { // Skate 3's men's shorts name "knee" / "thigh" (its "... down" legs are the women's)
                if (legs == "knee down") legs = "knee";
                else if (legs == "thigh down" || legs == "mid_thigh_down") legs = "thigh";
            }
            bool any = false;
            // one item of a part: `comp` its recipe component (its files' folder), `slot` Skate 3's, `word` its name's second half,
            // `materials` what it wears, `mesh` / `piece`: one mesh of the file, one piece of a Skate 1 outfit (cut_marquee_piece)
            const auto offer = [&](const CasDbModel& from, const std::string& comp, std::string slot, const std::string& word,
                                   const std::vector<std::pair<std::uint64_t, std::string>>& materials, const std::string& top_type,
                                   const std::string& top_arms, const std::string& leg_type, int mesh, const char* piece, bool both = false) {
                const std::uint64_t first = materials.front().first;
                if (std::any_of(materials.begin(), materials.end(),
                                [&](const auto& v) { return into.materials.contains(v.first) && !seen.contains("material " + std::to_string(v.first)); })) {
                    ++stock;
                    return;
                }
                const std::string part = lower(from.name);
                std::string key = slot + " " + part + (piece ? piece : "");
                if (const auto mat = db.materials.find(first); mat != db.materials.end())
                    for (const auto& [channel, tex] : mat->second.textures)
                        if (channel == "diffuse" || (skate1 && channel == "transparency")) { key = slot + " " + std::to_string(tex) + (piece ? piece : ""); break; }
                if (!skate3 && slot == "WristItem") key += " " + part; // (Terry Kennedy's watch and bracelet share one picture)
                const std::string item = name + "__" + word;
                if (!seen.insert(key).second || std::find(repeats.begin(), repeats.end(), item) != repeats.end()) { ++same; return; }
                // HOST diagnostic SKATE3_MARQUEE_LEFT_OUT=1: the ones left out for their looks listed too (to look at them again)
                static const bool all = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_MARQUEE_LEFT_OUT") == 0 && e && *e == '1'; std::free(e); return on; }();
                for (const auto& [left, why] : left_out)
                    if (left == item && !all) { std::cout << "MARQUEE_CAS " << item << " left out: " << why << '\n'; ++odd; return; }
                CasDbModel m = from;
                // (a mesh or a piece of a file has an id of its own: a cap and a haircut share one Skate 1 file)
                const auto of_file = piece ? std::string(piece) : mesh >= 0 ? "mesh" + std::to_string(mesh) : std::string();
                m.asset_id = skate3 ? foreign_model_id(source, from.asset_id) : own_id(from.asset_id, name + "/" + comp + "/" + part + of_file);
                if (into.models.contains(m.asset_id)) { ++same; return; }
                m.path_dir = (skate3 ? std::string("data/content/marquee/") : f.prefix) + "model/" + name + "/" + comp;
                m.slot = slot;
                m.name = item; // unique (its picture's name), marquee_item_name its words
                auto& a = m.attributes;
                a["Marquee"] = name;
                a["MarqueeGender"] = gender;
                if (mesh >= 0) a["MarqueeMesh"] = both ? "both" : std::to_string(mesh);
                if (piece) a["MarqueePiece"] = piece;
                const bool mask = slot == "Equipment" && comp == "Hair";
                if ((slot == "Hat" || slot == "Hair" || mask) && !head_file.empty()) a["MarqueeHead"] = skate3 ? head_file : f.prefix + head_file.substr(std::string_view("data/content/marquee/").size());
                if (slot == "OuterTorso") {
                    a["Gender"] = gender;
                    // (open over nothing: the tee under it was its own character's, left with his outfit. Skate 3's undershirt goes under it)
                    if (!skate3 && std::find(std::begin(kOpenTops), std::end(kOpenTops), item) != std::end(kOpenTops)) a["InnerCutTypeRequired"] = undershirt;
                    a["ArmModelRequired"] = top_arms;
                    a["TopType"] = top_type;
                } else if (slot == "Pants") {
                    a["Gender"] = gender;
                    if (!leg_type.empty()) a["LegModelRequired"] = leg_type;
                } else if (slot == "Feet" || slot == "SkateBoard") a["Gender"] = female ? "female" : "unisex";
                else if (slot == "Hat") {
                    a["Gender"] = gender;
                    a["RequiresHairModelType"] = word.find("headband") != std::string::npos ? "full" : "hat";
                    if (part.find("new_era") != std::string::npos) a["HatType"] = "new era";
                } else if (slot == "Hair") {
                    a["Gender"] = gender;
                    a["HairModelType"] = "full";
                    a["HairStyle"] = name; // its own style (a hat over it finds no hat cut of it: no hair under the hat)
                } else a["Gender"] = ""; // props, rings, the pendant, glasses, wrist items: anyone (cas_live_skater moves a man's onto a woman)
                m.material_loops.clear();
                for (auto& lod : m.lods)
                    if (lod.index == 0 && mesh >= 0) {
                        if (static_cast<std::size_t>(mesh) >= lod.instances.size()) { ++broken; return; }
                        lod.instances = {lod.instances[static_cast<std::size_t>(mesh)]};
                    }
                for (auto& lod : m.lods)
                    for (auto& inst : lod.instances) {
                        // (an outfit's piece wears only the materials it was given: see the second colour below)
                        if (piece) std::erase_if(inst, [&](const auto& v) { return std::none_of(materials.begin(), materials.end(), [&](const auto& w) { return w.first == v.first; }); });
                        for (auto& v : inst) v.first = own_id(v.first, "material " + name);
                    }
                for (const auto& [id, variant] : materials) {
                    const auto own = own_id(id, "material " + name);
                    if (into.materials.contains(own)) continue;
                    const auto mat = db.materials.find(id);
                    if (mat == db.materials.end()) continue;
                    auto material = mat->second;
                    material.attributes["ManufacturerID"] = "no_brand";
                    for (auto& [channel, tex] : material.textures) {
                        if (skate3) continue;
                        char hex[24];
                        std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(tex));
                        const std::string mine = std::string("data/content/marquee/texture/") + hex + ".rx2";
                        const auto renamed = own_id(tex, "texture");
                        if (big.find(mine)) f.textures.emplace(renamed, mine);
                        else if (const std::string shared = cas_texture_path(tex); f.big && f.big->contains(shared)) f.textures.emplace(renamed, shared);
                        else std::cout << "MARQUEE_CAS " << item << ": its " << channel << " map " << hex << " is in neither archive\n";
                        tex = renamed;
                    }
                    into.materials.emplace(own, std::move(material));
                    if (skate3) seen.insert("material " + std::to_string(id));
                }
                for (const auto& lod : m.lods)
                    if (lod.index == 0)
                        for (const auto& inst : lod.instances) {
                            auto& loop = m.material_loops.emplace_back();
                            for (const auto& v : inst) loop.push_back(v.first);
                        }
                const auto id = m.asset_id;
                into.model_order.push_back(id);
                into.models.emplace(id, std::move(m));
                f.models.push_back(id);
                ++parts;
                any = true;
            };
            for (const auto original : db.model_order) {
                auto found = db.models.find(original);
                if (found == db.models.end() || !found->second.lod0_arena) continue;
                const CasDbModel& m = found->second;
                const std::string comp = m.slot, part = lower(m.name);
                const auto* file = big.find(file_of(m));
                if (!file) continue;
                // the part's LOD 0 materials, per mesh
                const auto lod0 = std::find_if(m.lods.begin(), m.lods.end(), [](const CasDbModel::Lod& l) { return l.index == 0; });
                if (lod0 == m.lods.end()) continue;
                std::vector<std::pair<std::uint64_t, std::string>> materials;
                for (const auto& inst : lod0->instances) for (const auto& v : inst) materials.push_back(v);
                if (materials.empty()) continue;
                const auto channels = [&](std::size_t mesh, std::string_view channel) {
                    if (mesh >= lod0->instances.size() || lod0->instances[mesh].empty()) return false;
                    const auto mat = db.materials.find(lod0->instances[mesh].front().first);
                    return mat != db.materials.end() && std::any_of(mat->second.textures.begin(), mat->second.textures.end(),
                                                                    [&](const auto& t) { return t.first == channel; });
                };
                const auto sleeve_reach = [&] { // how far out its sleeves go (the bind pose holds the arms out)
                    float reach = 0.f;
                    const auto bytes = big.read(*file);
                    for (std::size_t k = 0; k < std::max<std::size_t>(1, cas_part_mesh_count(bytes)); ++k)
                        for (const auto& v : read_cas_part_geometry(bytes, "OuterTorso", false, k).model.vertices) reach = std::max(reach, std::abs(v.position[0]));
                    return reach;
                };
                if (skate1) {
                    if (comp == "Torso") {
                        if (part.starts_with("tie_")) continue; // (worn with his shirt only: alone it would replace the shirt)
                        float reach = 0.f; // the sleeve's reach decides the arms under it
                        try { reach = sleeve_reach(); }
                        catch (const std::exception& e) { std::cout << "MARQUEE_CAS " << name << " " << part << " not read: " << e.what() << '\n'; ++broken; continue; }
                        // (two with an unbuttoned cuff, open up the wrist: the longer arm under it)
                        const bool open_cuff = name == "ip_freeway" || (name == "ip_eric" && part.find("button") != std::string::npos);
                        const std::string top_arms = reach > 0.48f ? (open_cuff ? "forearm" : "wrist") : reach > 0.27f ? "bicept" : "shoulder";
                        offer(m, comp, "OuterTorso", skate1_marquee_word(part), materials, skate1_top_type(part), top_arms, {}, -1, nullptr);
                    } else if (comp == "Equipment" || comp == "SkateBoard") {
                        offer(m, comp, "SkateBoard", "skateboard", materials, {}, {}, {}, -1, nullptr);
                    } else if (comp == "Hair") {
                        // eyelashes and beards are not items here (Edit Skater's beards are its own); three "hair" parts are beards and brows
                        if (part.find("eyelash") != std::string::npos || part.find("beard") != std::string::npos ||
                            name == "big_black" || name == "terry_kennedy" || name == "ryan_smith") continue;
                        const bool hat = part.find("_hat") != std::string::npos;
                        if (lod0->instances.size() < 2) { offer(m, comp, hat ? "Hat" : "Hair", hat ? "hat" : "hair", materials, {}, {}, {}, -1, nullptr); continue; }
                        // a cap welded to a haircut, two meshes: the cap's has a colour map, the strands' a transparency map
                        for (std::size_t k = 0; k < lod0->instances.size(); ++k) {
                            const bool cap = channels(k, "diffuse") && !channels(k, "transparency");
                            std::vector<std::pair<std::uint64_t, std::string>> own(lod0->instances[k].begin(), lod0->instances[k].end());
                            if (!own.empty()) offer(m, comp, cap ? "Hat" : "Hair", cap ? "cap" : "hair", own, {}, {}, {}, static_cast<int>(k), nullptr);
                        }
                    } else if (comp == "Leg") {
                        // the outfit's mesh with the most of each piece; a pair of shoes on one foot, or pants with one leg short (a cast), is left out
                        std::vector<CasPartGeometry> meshes;
                        try {
                            const auto bytes = big.read(*file);
                            for (std::size_t k = 0; k < cas_part_mesh_count(bytes); ++k) meshes.push_back(read_cas_part_geometry(bytes, "Pants", false, k));
                        } catch (const std::exception& e) { std::cout << "MARQUEE_CAS " << name << " outfit not read: " << e.what() << '\n'; ++broken; continue; }
                        for (const auto& [piece, slot] : {std::pair{"pants", "Pants"}, std::pair{"shoes", "Feet"}, std::pair{"hat", "Hat"}}) {
                            std::size_t best = 0, most = 0;
                            CasPartGeometry cut;
                            for (std::size_t k = 0; k < meshes.size(); ++k) {
                                if (!channels(k, "diffuse")) continue;
                                auto g = meshes[k];
                                if (const auto n = cut_marquee_piece(g, piece); n > most) best = k, most = n, cut = std::move(g);
                            }
                            if (most < 100) continue;
                            bool shin = false;
                            const auto one_side = [&] {
                                float left = 9.f, right = 9.f; // each side's lowest point
                                for (const auto& v : cut.model.vertices) {
                                    auto& side = v.position[0] < 0.f ? left : right;
                                    side = std::min(side, v.position[1]);
                                    shin = shin || (v.position[1] > 0.30f && v.position[1] < 0.40f);
                                }
                                return piece != std::string_view("hat") && (left > 8.f || right > 8.f || std::abs(left - right) > 0.1f);
                            };
                            bool both = false; // (a leg in each of two meshes)
                            if (one_side() && meshes.size() == 2) {
                                try {
                                    cut = read_both_halves(big.read(*file), slot);
                                    both = cut_marquee_piece(cut, piece) != 0;
                                } catch (const std::exception&) {} // (left out below)
                            }
                            if (one_side()) {
                                std::cout << "MARQUEE_CAS " << name << " " << piece << " left out: one side only\n";
                                ++broken;
                                continue;
                            }
                            std::vector<std::pair<std::uint64_t, std::string>> own(lod0->instances[best].begin(), lod0->instances[best].end());
                            if (own.empty()) continue;
                            // the outfit's picture is its first material's: a further one is a shoe's own picture (Chris Cole's black and white
                            // pair), which the outfit's places on the atlas would paint all over the pants
                            if (own.size() > 1) {
                                if (piece == std::string_view("pants")) std::cout << "MARQUEE_CAS " << name << " outfit: its colour " << own[1].second << " left out, a shoe's picture only\n";
                                own.resize(1);
                            }
                            offer(m, comp, slot, piece, own, {}, {}, slot == std::string_view("Pants") && !shin ? "knee" : "", static_cast<int>(best), piece, both);
                        }
                    }
                    continue;
                }
                std::string slot;
                // (user, 2026-12-07: "deer man of the dark woods hair crashes/softlocks the game i suspect its cause its actually a mask so move
                // it to props") a mask in a character's Hair component (the Deerman's "balaclarva", the deer head) is worn over the head, not
                // a haircut: a prop, fitted onto the skater's head as hats are (MarqueeHead above); the skater keeps their own hair
                const bool mask = comp == "Hair" && (part.find("balac") != std::string::npos || part.find("mask") != std::string::npos);
                if (mask) slot = "Equipment";
                else if (comp == "Torso" || comp == "OuterTorso") slot = "OuterTorso";
                else if (comp == "Hat" && part.find("wristband") != std::string::npos) slot = "WristItem"; // (Skate 2's Cole)
                else if (comp == "Pants" || comp == "Feet" || comp == "Hat" || comp == "Hair" || comp == "Glasses" || comp == "WristItem" ||
                         comp == "SkateBoard")
                    slot = comp;
                else if (comp == "Jewellery") slot = "Accessory"; // its rings are Skate 3's rings
                else if (comp == "Accessory") slot = part.find("pendant") != std::string::npos ? "Jewellery" : "Equipment";
                else if (comp == "Equipment") slot = "Equipment";
                if (slot.empty()) continue;
                std::string under = legs;
                // shorts of a character whose recipe names no legs (Skate 2's skater 02): the legs cut at the knee under them
                if (slot == "Pants" && under.empty())
                    try {
                        const auto g = read_cas_part_geometry(big.read(*file), "Pants", false);
                        if (std::all_of(g.model.vertices.begin(), g.model.vertices.end(), [](const auto& v) { return v.position[1] > 0.3f; })) {
                            under = female ? "knee down" : "knee";
                            std::cout << "MARQUEE_CAS " << name << " " << part << ": shorts with no legs of their own, worn with " << under << '\n';
                        }
                    } catch (const std::exception&) {} // (a part that does not read is reported when it is worn)
                std::string worn_arms = arms;
                // Skate 2's Danny Way: a tee, but his own arm part is his hands only (its forearms went missing under it)
                if (!skate3 && slot == "OuterTorso" && (arms == "wrist" || arms == "forearm"))
                    try {
                        if (sleeve_reach() < 0.45f) {
                            worn_arms = "bicept";
                            std::cout << "MARQUEE_CAS " << name << " " << part << ": short sleeves, worn with " << worn_arms << " arms, not its character's " << arms << '\n';
                        }
                    } catch (const std::exception&) {}
                offer(m, comp, slot, part, materials, marquee_top_type(part, worn_arms), worn_arms, under, -1, nullptr);
            }
            characters += any ? 1 : 0;
        }
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        char line[512];
        std::snprintf(line, sizeof line, "%s from %s: %zu items of %zu characters (%zu repeats and %zu stock items left out, %zu broken, %zu that look wrong; arm cuts %zu, leg cuts %zu measured), %.0f ms",
                      game.c_str(), marquee_big.string().c_str(), parts, characters, same, stock, broken, odd, arm_cuts.size(), leg_cuts.size(), ms);
        f.summary = line;
        std::cout << "MARQUEE_CAS " << f.summary << '\n';
        if (f.models.empty()) return std::nullopt;
        if (skate1) add_open_shirts(into, f); // ==== open shirts ====
        return f;
    } catch (const std::exception& e) {
        std::cout << "MARQUEE_CAS left out: " << e.what() << '\n';
        return std::nullopt;
    }
}

// ------------------------------------------------------------------ thumbnails
bool is_foreign_thumbnail(std::string_view key) {
    return key.starts_with("skate2/") || key.starts_with("skate1/") || key.starts_with("marquee/") || key.starts_with("marquee2/") || key.starts_with("marquee1/");
}

namespace {

// `source` fitted into a width x height square: area-averaged, centred, the rest transparent; `opaque`: the source's alpha ignored (a
// diffuse map's alpha is gloss).
SkateTexture fit_square(const SkateTexture& source, std::uint32_t width, std::uint32_t height, bool opaque) {
    SkateTexture out;
    out.name = source.name;
    out.width = width;
    out.height = height;
    out.rgba.assign(std::size_t(width) * height * 4, 0);
    if (!source.width || !source.height || source.rgba.size() < std::size_t(source.width) * source.height * 4) return out;
    const double fit = std::min(double(width) / source.width, double(height) / source.height);
    const auto fw = std::clamp(static_cast<std::uint32_t>(source.width * fit + .5), 1u, width);
    const auto fh = std::clamp(static_cast<std::uint32_t>(source.height * fit + .5), 1u, height);
    const auto left = (width - fw) / 2, top = (height - fh) / 2;
    for (std::uint32_t y = 0; y < fh; ++y)
        for (std::uint32_t x = 0; x < fw; ++x) {
            const auto x0 = x * source.width / fw, x1 = std::max(x0 + 1, (x + 1) * source.width / fw);
            const auto y0 = y * source.height / fh, y1 = std::max(y0 + 1, (y + 1) * source.height / fh);
            double sum[4] = {0, 0, 0, 0};
            std::size_t n = 0;
            for (auto sy = y0; sy < y1 && sy < source.height; ++sy)
                for (auto sx = x0; sx < x1 && sx < source.width; ++sx) {
                    const auto* p = &source.rgba[(std::size_t(sy) * source.width + sx) * 4];
                    const double a = opaque ? 255.0 : p[3];
                    sum[0] += p[0] * a; sum[1] += p[1] * a; sum[2] += p[2] * a; sum[3] += a;
                    ++n;
                }
            auto* o = &out.rgba[(std::size_t(top + y) * width + left + x) * 4];
            if (sum[3] > 0) for (int k = 0; k < 3; ++k) o[k] = static_cast<std::uint8_t>(std::clamp(sum[k] / sum[3] + .5, 0.0, 255.0));
            o[3] = static_cast<std::uint8_t>(n ? std::clamp(sum[3] / double(n) + .5, 0.0, 255.0) : 0.0);
        }
    return out;
}

} // namespace

// ------------------------------------------------------------------ Skate 1's parts on Skate 3's skater
void fit_skate1_headwear(CasPartGeometry& geometry) {
    // stretched up from the brow (y 1.60), not lifted: the top meets Skate 3's (1.744 -> 1.758) and the hairline stays where Skate 1
    // put it (a lift took the front edge up 1.4 cm and bared Skate 3's painted hairline shadow on the forehead as a grey band)
    constexpr float brow = 1.60f, stretch = (1.758f - brow) / (1.744f - brow);
    for (auto& v : geometry.model.vertices) {
        v.position[0] *= 1.09f; // the crown's width: Skate 3 0.168, Skate 1 0.154
        if (v.position[1] > brow) v.position[1] = brow + (v.position[1] - brow) * stretch;
    }
}
void fit_headwear_to_skate1(CasPartGeometry& geometry) {
    constexpr float brow = 1.60f, stretch = (1.758f - brow) / (1.744f - brow);
    for (auto& v : geometry.model.vertices) {
        v.position[0] /= 1.09f;
        if (v.position[1] > brow) v.position[1] = brow + (v.position[1] - brow) / stretch;
    }
    for (auto& t : geometry.morphs) // a target's offsets shrink with the shape
        for (auto& d : t.position) d[0] /= 1.09f;
}

namespace {
using V3 = std::array<float, 3>;
V3 sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 mul(const V3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
// the closest point of triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5)
V3 closest_on_triangle(const V3& p, const V3& a, const V3& b, const V3& c) {
    const V3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.f && d2 <= 0.f) return a;
    const V3 bp = sub(p, b);
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.f && d4 <= d3) return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f) return add(a, mul(ab, d1 / (d1 - d3)));
    const V3 cp = sub(p, c);
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) return add(a, mul(ac, d2 / (d2 - d6)));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.f && (d4 - d3) >= 0.f && (d5 - d6) >= 0.f) return add(b, mul(sub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
    const float denom = 1.f / (va + vb + vc);
    return add(a, add(mul(ab, vb * denom), mul(ac, vc * denom)));
}
} // namespace

namespace {
// Points welded by position (0.1 mm): a seam's copies are one point.
struct Welded {
    std::vector<std::uint32_t> group_of; // vertex -> point
    std::vector<V3> at;                  // point positions
};
Welded weld(const std::vector<V3>& positions) {
    Welded w;
    w.group_of.resize(positions.size());
    std::unordered_map<std::uint64_t, std::uint32_t> cells;
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto quant = [](float f) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(f * 10000.f)) & 0x1FFFFF); };
        const auto& p = positions[i];
        const std::uint64_t key = quant(p[0]) | quant(p[1]) << 21 | quant(p[2]) << 42;
        const auto [it, added] = cells.emplace(key, static_cast<std::uint32_t>(w.at.size()));
        if (added) w.at.push_back(p);
        w.group_of[i] = it->second;
    }
    return w;
}
std::vector<V3> positions_of(const CasPartGeometry& g) {
    std::vector<V3> out;
    out.reserve(g.model.vertices.size());
    for (const auto& v : g.model.vertices) out.push_back({v.position[0], v.position[1], v.position[2]});
    return out;
}
// `open`: which of its edges (bit 0 ab, 1 bc, 2 ca) no other triangle shares (the rim of an open sheet: an undershirt's front panel, an
// arm's top); `rim_corner`: which of its corners (bit 0 a, 1 b, 2 c) lie on such an edge (of any triangle)
struct BodyTri { V3 a, b, c, n, lo, hi; std::uint32_t piece = 0; std::uint8_t open = 0, rim_corner = 0; };
// Whether `spot` (a point of t) lies on the rim: one of its open edges, or a corner on one. When a point's nearest spot of a piece of the
// body is on its rim, the point is past the edge of that sheet, not over it, and the half-space of the rim's triangle says nothing about
// it (user 2026-12-01: "why are her shoulders pointy": Skate 3's female undershirt is a front panel at the shoulder, so every point of a
// top behind its top rim, within reach, read as inside it and the top of the shoulder rose 1-1.5 cm)
bool on_open_edge(const BodyTri& t, const V3& spot) {
    if (!t.open && !t.rim_corner) return false;
    const V3 e0 = sub(t.b, t.a), e1 = sub(t.c, t.a), e2 = sub(spot, t.a);
    const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
    if (den == 0.f) return false;
    const float wb = (d11 * d20 - d01 * d21) / den, wc = (d00 * d21 - d01 * d20) / den, wa = 1.f - wb - wc;
    constexpr float eps = 1e-4f;
    if (((t.open & 1) && wc < eps) || ((t.open & 2) && wa < eps) || ((t.open & 4) && wb < eps)) return true;
    return ((t.rim_corner & 1) && wa > 1.f - eps) || ((t.rim_corner & 2) && wb > 1.f - eps) || ((t.rim_corner & 4) && wc > 1.f - eps);
}
// The body's triangles with outward normals. The parts are wound consistently (TU3's character effects cull one winding,
// research/CULLING.md), so each connected piece (the torso, each arm, each leg) takes one sense for its whole winding: the one most of
// its area agrees is away from the piece's own vertical axis (the middle of its bounding box in x / z). (An earlier version turned each
// triangle away from the whole body's axis: an arm's inner side, which faces the torso, came out pointing inward.)
std::vector<BodyTri> body_triangles(const std::vector<V3>& positions, const std::vector<std::uint32_t>& indices, float reach) {
    const auto w = weld(positions);
    std::vector<std::uint32_t> root(w.at.size());
    for (std::uint32_t i = 0; i < root.size(); ++i) root[i] = i;
    const auto find = [&](std::uint32_t i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 1; k < 3; ++k) {
            const auto a = find(w.group_of[indices[i]]), b = find(w.group_of[indices[i + k]]);
            if (a != b) root[a] = b;
        }
    struct Box { float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; float vote = 0.f; };
    std::unordered_map<std::uint32_t, Box> pieces;
    for (std::uint32_t g = 0; g < w.at.size(); ++g) {
        auto& b = pieces[find(g)];
        b.x0 = std::min(b.x0, w.at[g][0]); b.x1 = std::max(b.x1, w.at[g][0]);
        b.z0 = std::min(b.z0, w.at[g][2]); b.z1 = std::max(b.z1, w.at[g][2]);
    }
    // edges by welded ends: how many triangles use each (one: an open edge)
    std::unordered_map<std::uint64_t, int> edge_use;
    const auto edge_key = [&](std::size_t i, std::size_t j) {
        const std::uint64_t a = w.group_of[indices[i]], b = w.group_of[indices[j]];
        return std::min(a, b) << 32 | std::max(a, b);
    };
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 0; k < 3; ++k) ++edge_use[edge_key(i + k, i + (k + 1) % 3)];
    std::vector<char> on_rim(w.at.size(), 0);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int k = 0; k < 3; ++k)
            if (edge_use[edge_key(i + k, i + (k + 1) % 3)] == 1) on_rim[w.group_of[indices[i + k]]] = on_rim[w.group_of[indices[i + (k + 1) % 3]]] = 1;
    std::vector<BodyTri> tris;
    std::vector<std::uint32_t> piece_of;
    tris.reserve(indices.size() / 3);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        BodyTri t{positions[indices[i]], positions[indices[i + 1]], positions[indices[i + 2]], {}, {}, {}};
        for (int k = 0; k < 3; ++k) {
            if (edge_use[edge_key(i + k, i + (k + 1) % 3)] == 1) t.open |= static_cast<std::uint8_t>(1u << k);
            if (on_rim[w.group_of[indices[i + k]]]) t.rim_corner |= static_cast<std::uint8_t>(1u << k);
        }
        const V3 n = cross(sub(t.b, t.a), sub(t.c, t.a));
        const float len = std::sqrt(dot(n, n));
        if (len < 1e-12f) continue;
        t.n = mul(n, 1.f / len);
        const auto piece = find(w.group_of[indices[i]]);
        auto& box = pieces[piece];
        const V3 mid = mul(add(add(t.a, t.b), t.c), 1.f / 3.f);
        box.vote += dot(n, V3{mid[0] - (box.x0 + box.x1) * .5f, 0.f, mid[2] - (box.z0 + box.z1) * .5f}); // area weighted
        for (int k = 0; k < 3; ++k) {
            t.lo[k] = std::min({t.a[k], t.b[k], t.c[k]}) - reach;
            t.hi[k] = std::max({t.a[k], t.b[k], t.c[k]}) + reach;
        }
        t.piece = piece;
        tris.push_back(t);
        piece_of.push_back(piece);
    }
    for (std::size_t t = 0; t < tris.size(); ++t)
        if (pieces[piece_of[t]].vote < 0.f) tris[t].n = mul(tris[t].n, -1.f);
    return tris;
}
// Where each vertex of a garment (`positions`, its triangles `indices`) goes to sit `margin` outside `body`, within `reach` of it. The
// garment moves smoothly (user 2026-12-01: "The jackets are not clean tf it's jagged": each point pushed along the body normal of its own
// nearest spot bent the surface, a jacket's pinstripes kinked): its points welded by position (a seam's copies move as one), each along
// the garment's own outward normal by what keeps it `margin` outside the body, that amount spread a little over the neighbours (never
// below what a point needs). `moved`: how many vertices moved.
std::vector<V3> pushed_outside(const std::vector<V3>& positions, const std::vector<std::uint32_t>& indices, const std::vector<BodyTri>& body,
                               float margin, float reach, std::size_t* moved = nullptr) {
    std::vector<V3> out = positions;
    if (moved) *moved = 0;
    if (body.empty() || positions.empty()) return out;
    const auto w = weld(positions);
    const auto& at = w.at;
    const std::size_t groups = at.size();
    std::vector<V3> normal(groups, V3{0.f, 0.f, 0.f});
    std::vector<std::vector<std::uint32_t>> next(groups);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        const std::uint32_t g[3] = {w.group_of[indices[i]], w.group_of[indices[i + 1]], w.group_of[indices[i + 2]]};
        const V3 n = cross(sub(at[g[1]], at[g[0]]), sub(at[g[2]], at[g[0]])); // area weighted, by winding
        for (int k = 0; k < 3; ++k) {
            normal[g[k]] = add(normal[g[k]], n);
            next[g[k]].push_back(g[(k + 1) % 3]);
            next[g[k]].push_back(g[(k + 2) % 3]);
        }
    }
    for (auto& n : normal) {
        const float len = std::sqrt(dot(n, n));
        if (len > 1e-12f) n = mul(n, 1.f / len);
    }
    // each point's nearest spot of each piece of the body (the torso, each arm, the jeans), within reach; a piece whose nearest spot is on
    // its rim (an open edge) does not count: the point is past the edge of that sheet (on_open_edge)
    struct Near { std::uint32_t piece; float dd; const BodyTri* tri; V3 spot; bool rim; };
    std::vector<std::vector<Near>> near_of(groups);
    for (std::size_t g = 0; g < groups; ++g) {
        const V3& p = at[g];
        auto& list = near_of[g];
        for (const auto& t : body) {
            if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2]) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd >= reach * reach) continue;
            auto e = std::find_if(list.begin(), list.end(), [&](const Near& x) { return x.piece == t.piece; });
            if (e == list.end()) list.push_back({t.piece, dd, &t, c, on_open_edge(t, c)});
            else if (dd < e->dd) *e = {t.piece, dd, &t, c, on_open_edge(t, c)};
        }
        std::erase_if(list, [](const Near& x) { return x.rim; });
    }
    // the garment's winding sense: the one most of its points near the body agree faces the same way as the body there (its nearest piece)
    float facing = 0.f;
    for (std::size_t g = 0; g < groups; ++g)
        if (!near_of[g].empty()) {
            const auto e = std::min_element(near_of[g].begin(), near_of[g].end(), [](const Near& x, const Near& y) { return x.dd < y.dd; });
            facing += dot(normal[g], e->tri->n);
        }
    if (facing < 0.f) for (auto& n : normal) n = mul(n, -1.f);
    // what each point needs along its own normal: the most any piece asks (user 2026-12-01: "clipping on the arms": a sleeve point by the
    // armpit had the torso as its nearest piece and sat outside it, while inside the arm, whose top then showed through the sleeve)
    std::vector<float> need(groups, 0.f);
    for (std::size_t g = 0; g < groups; ++g)
        for (const auto& e : near_of[g]) {
            const float outside = dot(sub(at[g], e.spot), e.tri->n);
            if (outside >= margin) continue;
            // a face of the garment that looks away from the body (a collar's inside, a hem's turn-up) is not pushed: pushed along its own
            // normal it went the wrong way (a jacket's stand-up collar rolled out into a thick turtleneck)
            const float facing_body = dot(normal[g], e.tri->n);
            if (facing_body < 0.3f) continue;
            need[g] = std::max(need[g], std::min((margin - outside) / facing_body, 0.02f));
        }
    // spread: a short diffusion that never goes below a point's need and fades within a few rings (user 2026-12-01: "the shapekeys expand
    // thing ... looks goofy": a long, slow spread swelled whole panels, and the garment ballooned)
    std::vector<float> amount = need, round(groups);
    const auto spread = [&] {
        amount = need;
        for (int r = 0; r < 6; ++r) {
            for (std::size_t g = 0; g < groups; ++g) {
                float sum = 0.f;
                for (const auto n : next[g]) sum += amount[n];
                const float mean = next[g].empty() ? amount[g] : sum / static_cast<float>(next[g].size());
                round[g] = std::max(need[g], .45f * amount[g] + .4f * mean);
            }
            amount.swap(round);
        }
    };
    spread();
    // From the body's side (user 2026-12-01: "clipping on the arms", a sliver of arm at the back of a Skate 1 sleeve's hem): a body point
    // that lies under a face of the garment (its closest point inside that face, not on an edge: the forearm below a sleeve's hem or the neck
    // above a collar is not under it) but less than `margin` inside it, between the garment's points where the point-by-point push cannot
    // see it, moves that face's corners out by the shortfall; twice, the spread again after each.
    std::vector<std::pair<V3, V3>> body_points; // position, outward normal (welded corners of the body's faces)
    {
        std::unordered_map<std::uint64_t, std::size_t> seen;
        const auto quant = [](float f) { return static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(f * 10000.f)) & 0x1FFFFF); };
        for (const auto& t : body)
            for (const V3* c : {&t.a, &t.b, &t.c}) {
                const std::uint64_t key = quant((*c)[0]) | quant((*c)[1]) << 21 | quant((*c)[2]) << 42;
                const auto [it, added] = seen.emplace(key, body_points.size());
                if (added) body_points.push_back({*c, t.n});
                else body_points[it->second].second = add(body_points[it->second].second, t.n);
            }
        for (auto& [p, n] : body_points) {
            const float len = std::sqrt(dot(n, n));
            if (len > 1e-12f) n = mul(n, 1.f / len);
        }
    }
    const float sense = facing < 0.f ? -1.f : 1.f; // the garment's faces' outward sense (its winding, as its points' normals above)
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<V3> now(groups);
        for (std::size_t g = 0; g < groups; ++g) now[g] = add(at[g], mul(normal[g], amount[g]));
        struct Face { std::uint32_t g[3]; V3 n, lo, hi; };
        std::vector<Face> faces;
        faces.reserve(indices.size() / 3);
        for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
            Face f{{w.group_of[indices[i]], w.group_of[indices[i + 1]], w.group_of[indices[i + 2]]}, {}, {}, {}};
            const V3 n = cross(sub(now[f.g[1]], now[f.g[0]]), sub(now[f.g[2]], now[f.g[0]]));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            f.n = mul(n, sense / len);
            for (int k = 0; k < 3; ++k) {
                f.lo[k] = std::min({now[f.g[0]][k], now[f.g[1]][k], now[f.g[2]][k]}) - reach;
                f.hi[k] = std::max({now[f.g[0]][k], now[f.g[1]][k], now[f.g[2]][k]}) + reach;
            }
            faces.push_back(f);
        }
        bool more = false;
        for (const auto& [bp, bn] : body_points) {
            float best = reach * reach;
            const Face* under = nullptr;
            V3 spot{};
            for (const auto& f : faces) {
                if (bp[0] < f.lo[0] || bp[0] > f.hi[0] || bp[1] < f.lo[1] || bp[1] > f.hi[1] || bp[2] < f.lo[2] || bp[2] > f.hi[2]) continue;
                const V3 c = closest_on_triangle(bp, now[f.g[0]], now[f.g[1]], now[f.g[2]]);
                const V3 d = sub(bp, c);
                const float dd = dot(d, d);
                if (dd < best) { best = dd; under = &f; spot = c; }
            }
            if (!under || dot(bn, under->n) < 0.3f) continue; // the body there faces another way (the face covers something else)
            // the closest spot inside the face, clear of its edges (barycentric, each corner's share at least 2 %)
            const V3 e0 = sub(now[under->g[1]], now[under->g[0]]), e1 = sub(now[under->g[2]], now[under->g[0]]), e2 = sub(spot, now[under->g[0]]);
            const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
            if (den == 0.f) continue;
            const float wb = (d11 * d20 - d01 * d21) / den, wc = (d00 * d21 - d01 * d20) / den, wa = 1.f - wb - wc;
            if (wa < .02f || wb < .02f || wc < .02f) continue;
            const float inside = -dot(sub(bp, spot), under->n); // how far the body point is inside the face (negative: out through it)
            if (inside >= margin) continue;
            const float short_by = std::min(margin - inside, 0.02f);
            for (const auto g : under->g)
                if (amount[g] + short_by > need[g]) { need[g] = std::min(amount[g] + short_by, 0.03f); more = true; }
        }
        if (!more) break;
        spread();
    }
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const auto g = w.group_of[i];
        if (amount[g] <= 1e-6f) continue;
        out[i] = add(at[g], mul(normal[g], amount[g]));
        if (moved) ++*moved;
    }
    return out;
}
bool fat_target(std::string_view name) { return name == "fat" || name.starts_with("fat_"); }
bool thin_target(std::string_view name) { return name == "thin" || name.starts_with("thin_"); }
// a part's body-shape offsets at Body Shape's fat (or thin) end: every fat_* (thin_*) target at full weight (cas_morph_weight)
std::vector<V3> shape_offsets(const CasPartGeometry& g, bool fat) {
    std::vector<V3> out(g.model.vertices.size(), V3{0.f, 0.f, 0.f});
    for (const auto& t : g.morphs)
        if ((fat ? fat_target(t.name) : thin_target(t.name)) && t.position.size() == out.size())
            for (std::size_t v = 0; v < out.size(); ++v)
                for (int k = 0; k < 3; ++k) out[v][k] += t.position[v][k];
    return out;
}
} // namespace

std::size_t push_outside(CasPartGeometry& top, const CasPartGeometry& body, float margin, float reach) {
    if (body.model.vertices.empty() || body.model.indices.size() < 3) return 0;
    const auto tris = body_triangles(positions_of(body), body.model.indices, reach);
    std::size_t moved = 0;
    const auto at = pushed_outside(positions_of(top), top.model.indices, tris, margin, reach, &moved);
    for (std::size_t i = 0; i < at.size(); ++i)
        for (int k = 0; k < 3; ++k) top.model.vertices[i].position[k] = at[i][k];
    return moved;
}

std::size_t drop_hidden_layers(CasPartGeometry& top, float hidden) {
    auto& v = top.model.vertices;
    auto& idx = top.model.indices;
    if (v.empty() || idx.size() < 6) return 0;
    // the pieces: triangles joined through shared corners, not welded by position: each island of the map (Gallant's tee is sewn to his
    // hoodie at the neck and hem, one piece by position, but its own island in the map)
    std::vector<std::uint32_t> weld(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) weld[i] = static_cast<std::uint32_t>(i);
    std::vector<std::uint32_t> parent(v.size());
    for (std::size_t i = 0; i < parent.size(); ++i) parent[i] = static_cast<std::uint32_t>(i);
    const auto find = [&](std::uint32_t x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    };
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        for (std::size_t c = 1; c < 3; ++c) {
            const auto a = find(weld[idx[t]]), b = find(weld[idx[t + c]]);
            if (a != b) parent[a] = b;
        }
    std::map<std::uint32_t, std::vector<std::size_t>> pieces; // root -> its triangles (first index)
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3) pieces[find(weld[idx[t]])].push_back(t);
    if (pieces.size() < 2) return 0;
    float mid_z = 0.f;
    for (const auto& p : v) mid_z += p.position[2];
    mid_z /= static_cast<float>(v.size());
    // Moller-Trumbore: does the ray from o along d meet triangle t within `reach`
    const auto meets = [&](const V3& o, const V3& d, std::size_t t, float reach) {
        const V3 a{v[idx[t]].position[0], v[idx[t]].position[1], v[idx[t]].position[2]};
        const V3 e1 = sub(V3{v[idx[t + 1]].position[0], v[idx[t + 1]].position[1], v[idx[t + 1]].position[2]}, a);
        const V3 e2 = sub(V3{v[idx[t + 2]].position[0], v[idx[t + 2]].position[1], v[idx[t + 2]].position[2]}, a);
        const auto pv = cross(d, e2);
        const float det = dot(e1, pv);
        if (std::abs(det) < 1e-12f) return false;
        const auto tv = sub(o, a);
        const float u = dot(tv, pv) / det;
        if (u < 0.f || u > 1.f) return false;
        const auto qv = cross(tv, e1);
        const float w = dot(d, qv) / det;
        if (w < 0.f || u + w > 1.f) return false;
        const float s = dot(e2, qv) / det;
        return s > 1e-4f && s < reach;
    };
    std::size_t dropped = 0;
    std::vector<bool> drop(idx.size() / 3, false);
    // the garment's lowest point, and how far out from the body's axis its main (largest) piece's hem is (its points' median in its
    // lowest 6 cm)
    const auto radius = [&](std::uint32_t i) { return std::hypot(v[i].position[0], v[i].position[2] - mid_z); };
    float bottom = 1e9f;
    for (const auto& p : v) bottom = std::min(bottom, p.position[1]);
    float hem = 0.f, main_low = 1e9f;
    {
        const auto main = std::max_element(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
        for (const auto t : main->second)
            for (std::size_t c = 0; c < 3; ++c) main_low = std::min(main_low, v[idx[t + c]].position[1]);
        std::vector<float> r;
        for (const auto t : main->second)
            for (std::size_t c = 0; c < 3; ++c)
                if (v[idx[t + c]].position[1] < main_low + 0.06f) r.push_back(radius(idx[t + c]));
        if (!r.empty()) std::nth_element(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(r.size() / 2), r.end()), hem = r[r.size() / 2];
    }
    for (const auto& [root, tris] : pieces) {
        if (tris.size() < 40) continue; // (a button, a zip pull: left)
        std::vector<std::uint32_t> points;
        for (const auto t : tris)
            for (std::size_t c = 0; c < 3; ++c) points.push_back(idx[t + c]);
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end()), points.end());
        std::size_t looked = 0, under = 0;
        float low = 1e9f, high = -1e9f;
        std::vector<float> seen; // the heights of the points not under another piece
        for (const auto i : points) low = std::min(low, v[i].position[1]), high = std::max(high, v[i].position[1]);
        for (std::size_t k = 0; k < points.size(); k += 2) {
            const auto& p = v[points[k]].position;
            V3 d{p[0], 0.f, p[2] - mid_z};
            const float len = std::sqrt(dot(d, d));
            if (len < 1e-4f) continue;
            d = mul(d, 1.f / len);
            ++looked;
            const V3 o{p[0], p[1], p[2]};
            bool covered = false;
            for (const auto& [other, others] : pieces) {
                if (other == root || covered) continue;
                for (const auto t : others)
                    if (meets(o, d, t, 0.08f)) { covered = true; break; }
            }
            under += covered ? 1 : 0;
            if (!covered) seen.push_back(p[1]);
        }
        // or a band of an under layer hanging out below the hem: at most 12 cm tall, at the garment's lowest edge and 1 cm or more below
        // the main piece's, inside its hem (Gallant's tee: a 9 cm band under his hoodie, 3 cm below it, two thirds of it in sight; a
        // tee's own folded hem ends level with it: Lizard King's raglan, taken, had specks of dark along its hem)
        std::vector<float> r;
        for (const auto i : points) r.push_back(radius(i));
        std::nth_element(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(r.size() / 2), r.end());
        const bool strip = hem > 0.f && high - low <= 0.12f && low <= bottom + 0.03f && low < main_low - 0.01f && r[r.size() / 2] <= hem * 1.02f &&
                           tris.size() * 4 < idx.size() / 3;
        if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_LAYER_DEBUG") == 0 && debug && (std::free(debug), true))
            std::printf("LAYER piece of %zu triangles: %zu of %zu points under another piece, y %.2f..%.2f, shown at y %.2f..%.2f%s\n", tris.size(), under, looked,
                        low, high, seen.empty() ? 0.f : *std::min_element(seen.begin(), seen.end()), seen.empty() ? 0.f : *std::max_element(seen.begin(), seen.end()),
                        strip ? " (an under layer's band below the hem)" : "");
        // (a hidden piece at the hem is the inside of the hem's fold, not a layer: taken, the hem was see-through in specks, Lizard King's
        // raglan and a challenge skater's tee)
        const bool hidden_layer = static_cast<float>(under) >= hidden * static_cast<float>(looked) && low > bottom + 0.04f;
        if (looked && (hidden_layer || strip)) {
            for (const auto t : tris) drop[t / 3] = true;
            dropped += tris.size();
        }
    }
    if (!dropped) return 0;
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
        if (!drop[t / 3]) kept.insert(kept.end(), idx.begin() + static_cast<std::ptrdiff_t>(t), idx.begin() + static_cast<std::ptrdiff_t>(t + 3));
    idx = std::move(kept);
    return dropped;
}

GarmentFit fit_garment_layered(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float bell, float most) {
    auto fitted = top;
    const auto counts = fit_garment(fitted, body);
    auto& v = top.model.vertices;
    if (fitted.model.vertices.size() != v.size()) return counts;
    for (std::size_t i = 0; most < 0.1f && i < v.size(); ++i) { // (shorts: a longer push, or one to the other leg, spanned a web between the legs; up or down it frayed the hem)
        auto& to = fitted.model.vertices[i].position;
        const float x = to[0] - v[i].position[0], z = to[2] - v[i].position[2], far = std::hypot(x, z);
        if (far > most || (x * v[i].position[0] < 0.f && std::abs(x) > 0.5f * far)) std::copy_n(v[i].position, 3, to);
        else to[1] = v[i].position[1];
    }
    std::vector<std::pair<std::array<float, 3>, std::array<float, 3>>> moves; // (where, how far) of the points the fit moved
    for (std::size_t i = 0; i < v.size(); ++i) {
        const std::array<float, 3> d{fitted.model.vertices[i].position[0] - v[i].position[0], fitted.model.vertices[i].position[1] - v[i].position[1],
                                     fitted.model.vertices[i].position[2] - v[i].position[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 1e-8f) moves.push_back({{v[i].position[0], v[i].position[1], v[i].position[2]}, d});
    }
    const float floor = std::exp(-0.5f), spread = 2.f * bell * bell;
    float bottom = 1e9f; // (the hem's height)
    for (const auto& p : v) bottom = std::min(bottom, p.position[1]);
    std::vector<std::array<float, 3>> shift(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        std::array<float, 3> sum{};
        float weight = 0.f;
        for (const auto& [at, d] : moves) {
            const float dx = v[i].position[0] - at[0], dy = v[i].position[1] - at[1], dz = v[i].position[2] - at[2];
            const float w = std::exp(-(dx * dx + dy * dy + dz * dz) / spread);
            for (std::size_t k = 0; k < 3; ++k) sum[k] += w * d[k];
            weight += w;
        }
        for (std::size_t k = 0; k < 3; ++k) shift[i][k] = sum[k] / std::max(weight, floor);
        // (at the hem, its lowest 8 cm, never less than its own push: averaged there, the jeans came through Lizard King's raglan hem in
        // specks; higher up the layers' moves stay averaged, each taking its own the lining came through Navarette's tee again)
        const std::array<float, 3> own{fitted.model.vertices[i].position[0] - v[i].position[0], fitted.model.vertices[i].position[1] - v[i].position[1],
                                       fitted.model.vertices[i].position[2] - v[i].position[2]};
        if (v[i].position[1] < bottom + 0.08f &&
            own[0] * own[0] + own[1] * own[1] + own[2] * own[2] > shift[i][0] * shift[i][0] + shift[i][1] * shift[i][1] + shift[i][2] * shift[i][2]) {
            // (`most` given: no more than half as far again as those round it, or a single point stood out of the hem as a flick)
            const float far = std::hypot(own[0], own[1], own[2]), round = std::hypot(shift[i][0], shift[i][1], shift[i][2]), part = most < 0.1f ? std::min(1.f, (1.5f * round + 0.003f) / far) : 1.f;
            for (std::size_t k = 0; k < 3; ++k) shift[i][k] = part * own[k];
        }
    }
    for (std::size_t i = 0; i < v.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k) v[i].position[k] += shift[i][k];
    top.morphs = std::move(fitted.morphs); // (the body-shape targets the fit made or took from the body)
    return counts;
}

GarmentFit fit_garment(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float margin, float reach) {
    GarmentFit fit;
    // the body as one mesh, with its offsets at the fat and thin ends
    CasPartGeometry merged;
    std::vector<V3> body_fat, body_thin;
    for (const auto* part : body) {
        if (!part || part->model.indices.size() < 3) continue;
        const auto base = static_cast<std::uint32_t>(merged.model.vertices.size());
        merged.model.vertices.insert(merged.model.vertices.end(), part->model.vertices.begin(), part->model.vertices.end());
        for (const auto i : part->model.indices) merged.model.indices.push_back(base + i);
        const auto f = shape_offsets(*part, true), t = shape_offsets(*part, false);
        body_fat.insert(body_fat.end(), f.begin(), f.end());
        body_thin.insert(body_thin.end(), t.begin(), t.end());
    }
    if (merged.model.indices.empty() || top.model.vertices.empty()) return fit;
    // a garment with no body-shape targets Skate 3 drives (Skate 1's) takes the body's first, each point its closest body point's
    const bool has_shape = std::any_of(top.morphs.begin(), top.morphs.end(), [](const CasMorphTarget& t) { return fat_target(t.name) || thin_target(t.name); });
    if (!has_shape) {
        auto& fat = merged.morphs.emplace_back();
        fat.name = "fat";
        for (const auto& d : body_fat) fat.position.push_back({d[0], d[1], d[2]});
        auto& thin = merged.morphs.emplace_back();
        thin.name = "thin";
        for (const auto& d : body_thin) thin.position.push_back({d[0], d[1], d[2]});
        fit.transferred = transfer_morphs(top, merged, "body") > 0;
    }
    const auto body_at = positions_of(merged);
    const auto shaped = [](const std::vector<V3>& at, const std::vector<V3>& offsets) {
        auto out = at;
        for (std::size_t v = 0; v < out.size(); ++v) out[v] = add(out[v], offsets[v]);
        return out;
    };
    const auto top_at = positions_of(top);
    const auto top_fat = shape_offsets(top, true), top_thin = shape_offsets(top, false);
    // the garment kept outside the body at the base shape and at each end of Body Shape, each on its own; the base is the garment's
    // shape, each end's difference a target of that end ("fat_fit" / "thin_fit"), so in between it follows the body as it swells
    const auto base = pushed_outside(top_at, top.model.indices, body_triangles(body_at, merged.model.indices, reach), margin, reach, &fit.base);
    const auto fat = pushed_outside(shaped(top_at, top_fat), top.model.indices, body_triangles(shaped(body_at, body_fat), merged.model.indices, reach),
                                    margin, reach, &fit.fat);
    const auto thin = pushed_outside(shaped(top_at, top_thin), top.model.indices, body_triangles(shaped(body_at, body_thin), merged.model.indices, reach),
                                     margin, reach, &fit.thin);
    for (std::size_t v = 0; v < base.size(); ++v)
        for (int k = 0; k < 3; ++k) top.model.vertices[v].position[k] = base[v][k];
    const auto correction = [&](const std::vector<V3>& end, const std::vector<V3>& own, const char* name) {
        CasMorphTarget t{name, {}};
        bool any = false;
        for (std::size_t v = 0; v < base.size(); ++v) {
            const V3 d = sub(sub(end[v], base[v]), own[v]); // what the end needs beyond the base's move and the garment's own target
            any = any || std::abs(d[0]) + std::abs(d[1]) + std::abs(d[2]) > 1e-6f;
            t.position.push_back({d[0], d[1], d[2]});
        }
        if (any) top.morphs.push_back(std::move(t));
    };
    correction(fat, top_fat, "fat_fit");
    correction(thin, top_thin, "thin_fit");
    return fit;
}

GarmentFit fit_garment_collar(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float bell) {
    const auto made = positions_of(top);
    const auto counts = fit_garment(top, body);
    const auto fitted = positions_of(top);
    // `moves` (one a point): from the chest up, the average of the points moved round each, fading where none are
    const auto together = [&](const std::vector<V3>& moves) {
        std::vector<std::uint32_t> moved;
        for (std::uint32_t i = 0; i < moves.size(); ++i)
            if (made[i][1] > 1.10f && dot(moves[i], moves[i]) > 1e-8f) moved.push_back(i);
        auto out = moves;
        const float floor = std::exp(-0.5f), spread = 2.f * bell * bell;
        for (std::size_t i = 0; i < moves.size(); ++i) {
            float share = std::clamp((made[i][1] - 1.20f) / 0.12f, 0.f, 1.f);
            if (share <= 0.f) continue;
            share *= share * (3.f - 2.f * share);
            V3 sum{0.f, 0.f, 0.f};
            float weight = 0.f;
            for (const auto m : moved) {
                const V3 d = sub(made[i], made[m]);
                const float w = std::exp(-dot(d, d) / spread);
                sum = add(sum, mul(moves[m], w));
                weight += w;
            }
            out[i] = add(mul(moves[i], 1.f - share), mul(sum, share / std::max(weight, floor)));
        }
        return out;
    };
    std::vector<V3> moves(made.size());
    for (std::size_t i = 0; i < made.size(); ++i) moves[i] = sub(fitted[i], made[i]);
    moves = together(moves);
    for (std::size_t i = 0; i < made.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k) top.model.vertices[i].position[k] = made[i][k] + moves[i][k];
    for (auto& t : top.morphs)
        if ((t.name == "fat_fit" || t.name == "thin_fit") && t.position.size() == made.size()) t.position = together(t.position);
    return counts;
}

std::size_t tuck_neck_flap(CasPartGeometry& head, const CasPartGeometry& top) {
    constexpr float through = 0.025f, behind = 0.003f;
    const auto& idx = head.model.indices;
    const auto w = weld(positions_of(head));
    std::vector<std::uint32_t> first(w.at.size(), 0); // a point's first copy
    for (std::size_t i = w.group_of.size(); i-- > 0;) first[w.group_of[i]] = static_cast<std::uint32_t>(i);
    // where the skin's points go under that cloth
    const auto put = [&](const std::vector<V3>& skin, const std::vector<V3>& garment) {
        std::vector<V3> normal(first.size(), V3{0.f, 0.f, 0.f});
        float outward = 0.f; // (the skin is wound one way all over)
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
            const V3 &a = skin[idx[t]], &b = skin[idx[t + 1]], &c = skin[idx[t + 2]];
            if (std::min({a[1], b[1], c[1]}) > 1.54f) continue;
            const V3 n = cross(sub(b, a), sub(c, a));
            for (int k = 0; k < 3; ++k) normal[w.group_of[idx[t + static_cast<std::size_t>(k)]]] = add(normal[w.group_of[idx[t + static_cast<std::size_t>(k)]]], n);
            outward += n[0] * a[0] + n[2] * a[2];
        }
        const auto cloth = body_triangles(garment, top.model.indices, through);
        std::vector<V3> move(first.size(), V3{0.f, 0.f, 0.f});
        for (std::size_t g = 0; g < first.size(); ++g) {
            const V3& p = skin[first[g]];
            const float len = std::sqrt(dot(normal[g], normal[g]));
            if (len < 1e-9f || p[1] > 1.52f) continue;
            const V3 n = mul(normal[g], (outward < 0.f ? -1.f : 1.f) / len);
            float deepest = -behind; // how far out through the innermost cloth it is (a collar's leaf lies over the shirt)
            for (const auto& t : cloth) {
                if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2] || dot(t.n, n) < 0.2f) continue;
                const V3 spot = closest_on_triangle(p, t.a, t.b, t.c), d = sub(p, spot);
                const float far = std::sqrt(dot(d, d)), outside = dot(d, t.n);
                if (outside <= deepest || far > through || (outside < 0.7f * far && far > behind)) continue; // (beside that face, not over it)
                if (on_open_edge(t, spot)) continue;                                                       // (past the cloth's edge: in its opening)
                deepest = outside;
                move[g] = mul(t.n, -outside - behind);
            }
        }
        return move;
    };
    const auto skin = positions_of(head), cloth = positions_of(top);
    const auto base = put(skin, cloth);
    // and at each end of Body Shape, as fit_garment: what it needs there beyond the base's move is a target of that end
    std::vector<CasMorphTarget> ends;
    for (const bool fat : {true, false}) {
        auto skin_end = skin, cloth_end = cloth;
        const auto skin_own = shape_offsets(head, fat), cloth_own = shape_offsets(top, fat);
        for (std::size_t i = 0; i < skin_end.size(); ++i) skin_end[i] = add(skin_end[i], skin_own[i]);
        for (std::size_t i = 0; i < cloth_end.size(); ++i) cloth_end[i] = add(cloth_end[i], cloth_own[i]);
        const auto end = put(skin_end, cloth_end);
        auto& t = ends.emplace_back();
        t.name = fat ? "fat_fit" : "thin_fit";
        for (const auto g : w.group_of) t.position.push_back(sub(end[g], base[g]));
    }
    std::size_t moved = 0;
    for (std::size_t i = 0; i < skin.size(); ++i) {
        const auto& d = base[w.group_of[i]];
        moved += dot(d, d) > 0.f;
        for (std::size_t k = 0; k < 3; ++k) head.model.vertices[i].position[k] = skin[i][k] + d[k];
    }
    for (auto& t : ends) head.morphs.push_back(std::move(t));
    return moved;
}

std::size_t hat_rigid_on_head(CasPartGeometry& part) {
    if (!part.model.skin) return 0;
    auto& s = *part.model.skin;
    std::size_t head = s.joint_names.size();
    for (std::size_t j = 0; j < s.joint_names.size() && head == s.joint_names.size(); ++j) {
        std::string n = s.joint_names[j];
        for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (n == "HEAD") head = j;
    }
    if (head >= s.joint_names.size() || head > 0xFF) return 0;
    const auto h = static_cast<std::uint8_t>(head);
    std::size_t moved = 0;
    for (std::size_t i = 0; i < s.joints.size() && i < s.weights.size(); ++i) {
        bool elsewhere = false;
        for (int k = 0; k < 4; ++k) elsewhere = elsewhere || (s.weights[i][k] > 0.f && s.joints[i][k] != h);
        if (!elsewhere) continue;
        s.joints[i] = {h, h, h, h};
        s.weights[i] = {1.f, 0.f, 0.f, 0.f};
        ++moved;
    }
    return moved;
}

HeadwearFit fit_marquee_headwear(CasPartGeometry& part, const CasPartGeometry& from, const CasPartGeometry& to, float room, float stand_off) {
    HeadwearFit fit;
    // each head's skull: its top 12 cm (above the brows): its crown's height, its middle and its width / depth there
    struct Skull { float top = -1e9f, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; };
    const auto skull = [](const CasPartGeometry& head) {
        Skull s;
        for (const auto& v : head.model.vertices) s.top = std::max(s.top, v.position[1]);
        for (const auto& v : head.model.vertices)
            if (v.position[1] > s.top - 0.12f)
                s.x0 = std::min(s.x0, v.position[0]), s.x1 = std::max(s.x1, v.position[0]), s.z0 = std::min(s.z0, v.position[2]), s.z1 = std::max(s.z1, v.position[2]);
        return s;
    };
    const auto a = skull(from), b = skull(to);
    if (a.x1 <= a.x0 || a.z1 <= a.z0 || b.x1 <= b.x0 || b.z1 <= b.z0) return fit;
    fit.width = (b.x1 - b.x0) / (a.x1 - a.x0);
    fit.depth = (b.z1 - b.z0) / (a.z1 - a.z0);
    const float height = 0.5f * (fit.width + fit.depth);
    fit.lift = b.top - a.top;
    const V3 from_middle{0.5f * (a.x0 + a.x1), a.top, 0.5f * (a.z0 + a.z1)}, to_middle{0.5f * (b.x0 + b.x1), b.top, 0.5f * (b.z0 + b.z1)};
    const auto place = [&](V3 p) {
        return V3{to_middle[0] + (p[0] - from_middle[0]) * fit.width, to_middle[1] + (p[1] - from_middle[1]) * height, to_middle[2] + (p[2] - from_middle[2]) * fit.depth};
    };
    for (auto& v : part.model.vertices) {
        const auto p = place({v.position[0], v.position[1], v.position[2]});
        for (std::size_t k = 0; k < 3; ++k) v.position[k] = p[k];
    }
    for (auto& t : part.morphs) // a target's offsets take the same scale
        for (auto& d : t.position) d[0] *= fit.width, d[1] *= height, d[2] *= fit.depth;
    // Where it covers the skull: each of its points over the head's top 10 cm within 3 cm of it (a brim further out is free), by the
    // signed distance to the head's nearest spot there (below 0: inside) and that spot's outward normal (the triangles' winding)
    struct Tri { V3 a, b, c, n; };
    std::vector<Tri> tris;
    {
        const auto& hv = to.model.vertices;
        const auto& hi = to.model.indices;
        for (std::size_t t = 0; t + 2 < hi.size(); t += 3) {
            const V3 ta{hv[hi[t]].position[0], hv[hi[t]].position[1], hv[hi[t]].position[2]};
            const V3 tb{hv[hi[t + 1]].position[0], hv[hi[t + 1]].position[1], hv[hi[t + 1]].position[2]};
            const V3 tc{hv[hi[t + 2]].position[0], hv[hi[t + 2]].position[1], hv[hi[t + 2]].position[2]};
            if (std::max({ta[1], tb[1], tc[1]}) < b.top - 0.14f) continue;
            auto n = cross(sub(tb, ta), sub(tc, ta));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            tris.push_back({ta, tb, tc, mul(n, 1.f / len)});
        }
    }
    struct Near { float d; V3 n, p; };
    const auto covering = [&]() {
        std::vector<Near> out;
        for (const auto& v : part.model.vertices) {
            const V3 p{v.position[0], v.position[1], v.position[2]};
            if (p[1] < b.top - 0.10f) continue; // (above the ears: they stand out of Skate 3's head, a beanie's band over them grew it x 1.3)
            float best = 1e9f;
            Near near{};
            for (const auto& t : tris) {
                const auto off = sub(p, closest_on_triangle(p, t.a, t.b, t.c));
                const float dist = std::sqrt(dot(off, off));
                if (dist < best) best = dist, near = {dot(off, t.n) < 0.f ? -dist : dist, t.n, p};
            }
            if (best < 0.03f) out.push_back(near);
        }
        return out;
    };
    const auto tenth = [](std::vector<Near> near, float otherwise) {
        if (near.empty()) return otherwise;
        std::sort(near.begin(), near.end(), [](const Near& x, const Near& y) { return x.d < y.d; });
        return near[near.size() / 10].d;
    };
    auto near = covering();
    fit.room_before = tenth(near, room);
    // the room a point wants: `room` over the crown (the hat hair), easing to 2 mm at the band 6 - 10 cm under it (Skate 3's caps hug
    // the forehead there; 5 mm all the way down, the low-cut trucker and flat cap came out bulky: user 2026-12-02 "too big", "too large")
    const auto wanted = [&](const V3& p) {
        return room <= 0.002f ? room : 0.002f + (room - 0.002f) * std::clamp((p[1] - (b.top - 0.10f)) / 0.04f, 0.f, 1.f);
    };
    const auto settle = [&]() {
        // First the whole part moved as one piece (never grown) toward where its short points want to be, at most 1 cm in all: the overlap
        // a placement leaves is mostly an offset, and pushed point by point it bulged.
        for (int round = 0; round < 6; ++round) {
            V3 shift{};
            std::size_t short_of = 0;
            for (const auto& n : near)
                if (const float want = wanted(n.p); n.d < want) shift = add(shift, mul(n.n, want - n.d)), ++short_of;
            if (short_of * 10 <= near.size()) break;
            shift = mul(shift, 0.6f / static_cast<float>(short_of));
            const float total = std::sqrt(dot(add(fit.shift, shift), add(fit.shift, shift)));
            if (total > 0.01f) shift = mul(shift, std::max(0.f, 1.f - (total - 0.01f) / std::max(1e-6f, std::sqrt(dot(shift, shift)))));
            for (auto& v : part.model.vertices)
                for (std::size_t k = 0; k < 3; ++k) v.position[k] += shift[k];
            fit.shift = add(fit.shift, shift);
            near = covering();
        }
        // Then what is still short (the forehead or the hat hair came through): each such point wants its room out along its spot's normal,
        // and that push is spread over the part (every point moves by the pushes near it, weighted by a 3 cm bell, fading where none are), a
        // few rounds, until no more than one point in ten stays short (a cut: room 0, nothing of it inside the head). Its size stays its own:
        // grown about the skull as one piece instead (x 1.15), the trucker, the flat cap and the fedora stood tall and wide over the head
        // (user 2026-12-02: "these three look wrong"); the push is smooth enough that a brim moves with the band it hangs from.
        constexpr float bell = 0.03f;
        for (int round = 0; round < 8; ++round) {
            std::vector<std::pair<V3, V3>> pushes; // (where, how far)
            for (const auto& n : near)
                if (const float want = wanted(n.p); n.d < want) pushes.emplace_back(n.p, mul(n.n, want - n.d));
            if (pushes.size() * 10 <= near.size()) break;
            std::vector<V3> move(part.model.vertices.size());
            for (std::size_t i = 0; i < move.size(); ++i) {
                const V3 p{part.model.vertices[i].position[0], part.model.vertices[i].position[1], part.model.vertices[i].position[2]};
                V3 sum{};
                float weight = 0.f;
                for (const auto& [at, push] : pushes) {
                    const auto off = sub(p, at);
                    const float w = std::exp(-dot(off, off) / (2.f * bell * bell));
                    sum = add(sum, mul(push, w));
                    weight += w;
                }
                // (normalised where pushes crowd, so a point among them moves as they do; fading to nothing one bell or more from any)
                move[i] = mul(sum, 1.f / std::max(weight, std::exp(-0.5f)));
            }
            for (std::size_t i = 0; i < move.size(); ++i) {
                for (std::size_t k = 0; k < 3; ++k) part.model.vertices[i].position[k] += move[i][k];
                fit.largest = std::max(fit.largest, std::sqrt(dot(move[i], move[i])));
            }
            near = covering();
        }
    };
    settle();
    // Then a part that stands off the skull more than Skate 3's caps do (their median 1.5 cm, 1.0 - 1.9: foreign_cosmetics_tests INFO
    // MARQUEE HATS; Dan Drehobl's trucker 2.3, Reda's flat cap 1.7: user 2026-12-02 "too big", "too large") is shrunk evenly about the
    // skull's middle to `stand_off`, and settled again (what the shrink took inside is pushed back out)
    const auto median = [&]() {
        if (near.empty()) return 0.f;
        std::vector<float> d;
        for (const auto& n : near) d.push_back(n.d);
        std::sort(d.begin(), d.end());
        return d[d.size() / 2];
    };
    if (const float off = median(); stand_off > 0.f && off > stand_off) {
        const V3 middle{to_middle[0], b.top - 0.09f, to_middle[2]};
        std::vector<float> reach;
        for (const auto& n : near) reach.push_back(std::sqrt(dot(sub(n.p, middle), sub(n.p, middle))));
        std::sort(reach.begin(), reach.end());
        fit.shrink = std::clamp(1.f - (off - stand_off) / std::max(0.05f, reach[reach.size() / 2]), 0.85f, 1.f);
        for (auto& v : part.model.vertices)
            for (std::size_t k = 0; k < 3; ++k) v.position[k] = middle[k] + (v.position[k] - middle[k]) * fit.shrink;
        for (auto& t : part.morphs)
            for (auto& d : t.position)
                for (auto& x : d) x *= fit.shrink;
        near = covering();
        settle();
    }
    fit.room_after = tenth(near, room);
    if (!near.empty()) { // (the median: how far it stands off the skull as a whole)
        std::sort(near.begin(), near.end(), [](const Near& x, const Near& y) { return x.d < y.d; });
        fit.room_median = near[near.size() / 2].d;
    }
    return fit;
}

std::size_t hat_off_skull(CasPartGeometry& hat, const CasPartGeometry& head, bool nape) {
    // the skull alone: its top 9 cm and (`nape`), 4 cm behind the middle, the back of the head down to 20 (pushed out from the ears too, a flat cap and
    // the helmet's rim bent)
    float top = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (const auto& v : head.model.vertices) top = std::max(top, v.position[1]);
    for (const auto& v : head.model.vertices)
        if (v.position[1] > top - 0.09f) z0 = std::min(z0, v.position[2]), z1 = std::max(z1, v.position[2]);
    const auto skull_point = [&](std::uint32_t i) {
        const auto& p = head.model.vertices[i].position;
        return p[1] > top - 0.09f || (nape && p[1] > top - 0.20f && p[2] < 0.5f * (z0 + z1) - 0.04f);
    };
    CasPartGeometry skull;
    skull.model.vertices = head.model.vertices;
    for (std::size_t t = 0; t + 2 < head.model.indices.size(); t += 3) {
        const auto* i = &head.model.indices[t];
        if (skull_point(i[0]) && skull_point(i[1]) && skull_point(i[2])) skull.model.indices.insert(skull.model.indices.end(), i, i + 3);
    }
    return push_outside(hat, skull, 0.005f, 0.02f);
}

HeadwearFit fit_skate1_hat(CasPartGeometry& hat, const CasPartGeometry& head) {
    for (auto& v : hat.model.vertices) v.position[0] *= 1.09f; // (fit_skate1_headwear's width)
    const auto fit = fit_marquee_headwear(hat, head, head, 0.005f);
    hat_off_skull(hat, head, false); // (they end over the nape: pushed out from it, the caps' rims bent)
    return fit;
}

namespace {

// measure_garment_excess: the reference's and the garment's outlines in 2 cm bands of height, per side (pants:
// each leg, split at x = 0)
struct GarmentBand {
    bool reference = false, garment = false;
    float mx = 0.f, mz = 0.f, rx = 0.f, rz = 0.f, gx = 0.f, gz = 0.f; // the reference's middle; its and the garment's 90th centile reach
};
struct GarmentBands {
    static constexpr float step = 0.02f;
    float y0 = 0.f;
    std::vector<std::array<GarmentBand, 2>> bands;
    int band(float y) const {
        const int i = static_cast<int>(std::floor((y - y0) / step));
        return i < 0 || i >= static_cast<int>(bands.size()) ? -1 : i;
    }
};
std::size_t garment_side(float x, bool legs) { return legs && x > 0.f ? 1 : 0; }
float centile90(std::vector<float>& v) {
    if (v.empty()) return 0.f;
    std::sort(v.begin(), v.end());
    return v[v.size() * 9 / 10];
}
GarmentBands garment_bands(const CasPartGeometry& garment, const CasPartGeometry& reference, bool legs) {
    GarmentBands b;
    float lo = 1e9f, hi = -1e9f;
    for (const auto& v : reference.model.vertices) lo = std::min(lo, v.position[1]), hi = std::max(hi, v.position[1]);
    if (hi < lo) return b;
    b.y0 = lo;
    b.bands.resize(static_cast<std::size_t>((hi - lo) / GarmentBands::step) + 1);
    std::vector<std::array<std::vector<std::array<float, 2>>, 2>> at(b.bands.size());
    for (const auto& v : reference.model.vertices)
        if (const int i = b.band(v.position[1]); i >= 0) at[static_cast<std::size_t>(i)][garment_side(v.position[0], legs)].push_back({v.position[0], v.position[2]});
    for (std::size_t i = 0; i < at.size(); ++i)
        for (std::size_t s = 0; s < 2; ++s) {
            auto& points = at[i][s];
            if (points.size() < 4) continue;
            auto& band = b.bands[i][s];
            for (const auto& p : points) band.mx += p[0], band.mz += p[1];
            band.mx /= static_cast<float>(points.size()), band.mz /= static_cast<float>(points.size());
            std::vector<float> dx, dz;
            for (const auto& p : points) dx.push_back(std::abs(p[0] - band.mx)), dz.push_back(std::abs(p[1] - band.mz));
            band.rx = centile90(dx), band.rz = centile90(dz);
            band.reference = true;
        }
    std::vector<std::array<std::array<std::vector<float>, 2>, 2>> reach(b.bands.size());
    for (const auto& v : garment.model.vertices) {
        const int i = b.band(v.position[1]);
        if (i < 0) continue;
        const auto s = garment_side(v.position[0], legs);
        const auto& band = b.bands[static_cast<std::size_t>(i)][s];
        if (!band.reference) continue;
        const float dx = std::abs(v.position[0] - band.mx);
        if (!legs && dx > 1.1f * band.rx + 0.02f) continue; // a sleeve (the bind pose's arms hang beside the torso: a tee reaches 43 cm out)
        reach[static_cast<std::size_t>(i)][s][0].push_back(dx);
        reach[static_cast<std::size_t>(i)][s][1].push_back(std::abs(v.position[2] - band.mz));
    }
    for (std::size_t i = 0; i < reach.size(); ++i)
        for (std::size_t s = 0; s < 2; ++s)
            if (reach[i][s][0].size() >= 4) {
                auto& band = b.bands[i][s];
                band.gx = centile90(reach[i][s][0]), band.gz = centile90(reach[i][s][1]);
                band.garment = true;
            }
    return b;
}

} // namespace

namespace {
// the body's middle, where an outline is measured: a top from the waist to the chest, pants from the thigh to the shin (the widest
// band was a collar, a hood or the crotch: Skate 3's own tees measured 23 cm past the undershirt)
bool garment_core(float y, bool legs) { return legs ? y > 0.35f && y < 0.85f : y > 1.05f && y < 1.35f; }
} // namespace

float measure_garment_excess(const CasPartGeometry& garment, const CasPartGeometry& reference, bool legs) {
    const auto b = garment_bands(garment, reference, legs);
    std::vector<float> excess;
    for (std::size_t i = 0; i < b.bands.size(); ++i)
        if (garment_core(b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step, legs))
            for (const auto& band : b.bands[i])
                if (band.reference && band.garment) excess.push_back(legs ? std::max(band.gx - band.rx, band.gz - band.rz) : band.gz - band.rz); // (a top: front to back, the sleeves beside it)
    if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_GARMENT_DEBUG") == 0 && debug && (std::free(debug), true))
        for (std::size_t i = 0; i < b.bands.size(); ++i)
            if (garment_core(b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step, legs) && b.bands[i][0].reference)
                std::printf("GARMENT band y %.2f: middle %.3f %.3f, reference %.3f %.3f, garment %.3f %.3f\n", b.y0 + (static_cast<float>(i) + 0.5f) * GarmentBands::step,
                            b.bands[i][0].mx, b.bands[i][0].mz, b.bands[i][0].rx, b.bands[i][0].rz, b.bands[i][0].gx, b.bands[i][0].gz);
    if (excess.empty()) return 0.f;
    std::sort(excess.begin(), excess.end());
    return excess[excess.size() / 2];
}

GarmentRetarget retarget_garment(CasPartGeometry& garment, const CasPartGeometry& from, const CasPartGeometry& to, float match, float reach) {
    GarmentRetarget out;
    if (from.model.indices.size() < 3 || to.model.indices.size() < 3 || garment.model.vertices.empty()) return out;
    // a body's faces with outward normals (one sense for the whole mesh, the one most of its area agrees is away from its vertical axis,
    // as body_triangles), its welded points' normals and neighbours
    struct Face { std::uint32_t g[3]; V3 n, lo, hi; };
    struct Body { Welded w; std::vector<Face> faces; std::vector<V3> normal; std::vector<std::vector<std::uint32_t>> next; };
    const auto make = [](const CasPartGeometry& part, float grow) {
        Body b;
        b.w = weld(positions_of(part));
        const auto& at = b.w.at;
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for (const auto& p : at) { x0 = std::min(x0, p[0]); x1 = std::max(x1, p[0]); z0 = std::min(z0, p[2]); z1 = std::max(z1, p[2]); }
        float vote = 0.f;
        const auto& idx = part.model.indices;
        for (std::size_t i = 0; i + 2 < idx.size(); i += 3) {
            Face f{{b.w.group_of[idx[i]], b.w.group_of[idx[i + 1]], b.w.group_of[idx[i + 2]]}, {}, {}, {}};
            const V3 n = cross(sub(at[f.g[1]], at[f.g[0]]), sub(at[f.g[2]], at[f.g[0]]));
            const float len = std::sqrt(dot(n, n));
            if (len < 1e-12f) continue;
            const V3 mid = mul(add(add(at[f.g[0]], at[f.g[1]]), at[f.g[2]]), 1.f / 3.f);
            vote += dot(n, V3{mid[0] - (x0 + x1) * .5f, 0.f, mid[2] - (z0 + z1) * .5f}); // area weighted
            f.n = mul(n, 1.f / len);
            for (int k = 0; k < 3; ++k) {
                f.lo[k] = std::min({at[f.g[0]][k], at[f.g[1]][k], at[f.g[2]][k]}) - grow;
                f.hi[k] = std::max({at[f.g[0]][k], at[f.g[1]][k], at[f.g[2]][k]}) + grow;
            }
            b.faces.push_back(f);
        }
        b.normal.assign(at.size(), V3{0.f, 0.f, 0.f});
        b.next.resize(at.size());
        for (auto& f : b.faces) {
            if (vote < 0.f) f.n = mul(f.n, -1.f);
            for (int k = 0; k < 3; ++k) {
                b.normal[f.g[k]] = add(b.normal[f.g[k]], f.n);
                b.next[f.g[k]].push_back(f.g[(k + 1) % 3]);
                b.next[f.g[k]].push_back(f.g[(k + 2) % 3]);
            }
        }
        for (auto& n : b.normal) {
            const float len = std::sqrt(dot(n, n));
            if (len > 1e-12f) n = mul(n, 1.f / len);
        }
        return b;
    };
    const Body a = make(from, reach), b = make(to, match);
    // each point of `from`: its move to the nearest spot of `to` that faces the same way, within `match`
    const std::size_t points = a.w.at.size();
    std::vector<V3> move(points, V3{0.f, 0.f, 0.f});
    std::vector<char> known(points, 0);
    for (std::size_t g = 0; g < points; ++g) {
        const V3& p = a.w.at[g];
        float best = match * match;
        for (const auto& f : b.faces) {
            if (p[0] < f.lo[0] || p[0] > f.hi[0] || p[1] < f.lo[1] || p[1] > f.hi[1] || p[2] < f.lo[2] || p[2] > f.hi[2]) continue;
            if (dot(f.n, a.normal[g]) < 0.3f) continue;
            const V3 d = sub(closest_on_triangle(p, b.w.at[f.g[0]], b.w.at[f.g[1]], b.w.at[f.g[2]]), p);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; move[g] = d; known[g] = 1; }
        }
    }
    // smoothed over the neighbours (the nearest spot jumps from face to face; a point with none takes its neighbours')
    for (int r = 0; r < 4; ++r) {
        auto moved_next = move;
        auto known_next = known;
        for (std::size_t g = 0; g < points; ++g) {
            V3 sum{0.f, 0.f, 0.f};
            int n = 0;
            for (const auto x : a.next[g]) if (known[x]) { sum = add(sum, move[x]); ++n; }
            if (n == 0) continue;
            const V3 mean = mul(sum, 1.f / static_cast<float>(n));
            moved_next[g] = known[g] ? add(mul(move[g], .5f), mul(mean, .5f)) : mean;
            known_next[g] = 1;
        }
        move.swap(moved_next);
        known.swap(known_next);
    }
    // each garment point moves as the nearest spot of `from` does, in full within 10 cm, fading to none at `reach`
    const auto gw = weld(positions_of(garment));
    std::vector<V3> shift(gw.at.size(), V3{0.f, 0.f, 0.f});
    for (std::size_t g = 0; g < gw.at.size(); ++g) {
        const V3& p = gw.at[g];
        float best = reach * reach;
        const Face* under = nullptr;
        V3 spot{};
        for (const auto& f : a.faces) {
            if (p[0] < f.lo[0] || p[0] > f.hi[0] || p[1] < f.lo[1] || p[1] > f.hi[1] || p[2] < f.lo[2] || p[2] > f.hi[2]) continue;
            const V3 c = closest_on_triangle(p, a.w.at[f.g[0]], a.w.at[f.g[1]], a.w.at[f.g[2]]);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; under = &f; spot = c; }
        }
        if (!under) continue;
        const V3 e0 = sub(a.w.at[under->g[1]], a.w.at[under->g[0]]), e1 = sub(a.w.at[under->g[2]], a.w.at[under->g[0]]), e2 = sub(spot, a.w.at[under->g[0]]);
        const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        const auto corner = [&](int k) { return known[under->g[k]] ? move[under->g[k]] : V3{0.f, 0.f, 0.f}; };
        const float far = std::sqrt(best);
        const float weight = far <= 0.10f ? 1.f : std::max(0.f, (reach - far) / std::max(reach - 0.10f, 1e-6f));
        shift[g] = mul(add(add(mul(corner(0), wa), mul(corner(1), wb)), mul(corner(2), wc)), weight);
    }
    double sum = 0.0;
    for (std::size_t i = 0; i < garment.model.vertices.size(); ++i) {
        const V3& s = shift[gw.group_of[i]];
        const float len = std::sqrt(dot(s, s));
        for (int k = 0; k < 3; ++k) garment.model.vertices[i].position[k] += s[k];
        if (len > 0.001f) ++out.moved;
        out.largest = std::max(out.largest, len);
        sum += len;
    }
    out.average = static_cast<float>(sum / static_cast<double>(garment.model.vertices.size()));
    return out;
}

// ==== sleeves ====
namespace {
struct ArmBones { V3 shoulder, elbow, wrist; };
float along(const V3& p, const V3& from, const V3& to) { return dot(sub(p, from), sub(to, from)) / dot(sub(to, from), sub(to, from)); }
float smooth(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
// (the cuff keeps what the hand under it gave it, and the games' wrists are as thick as each other)
float before_cuff(const V3& p, const ArmBones& b) { return smooth((0.95f - along(p, b.elbow, b.wrist)) / 0.25f); }
// both arms' joints in the bind pose of `part` (column-major, rigid moves), +x first; none if it lacks one
std::optional<std::array<ArmBones, 2>> arm_bones(const CasPartGeometry& part) {
    if (!part.model.skin) return {};
    const auto& s = *part.model.skin;
    const auto joint = [&](std::string_view name) {
        for (std::size_t j = 0; j < s.joint_names.size() && j < s.inverse_bind.size(); ++j)
            if (lower(s.joint_names[j]) == name) {
                const auto& b = s.inverse_bind[j];
                return std::optional(V3{-(b[0] * b[12] + b[1] * b[13] + b[2] * b[14]), -(b[4] * b[12] + b[5] * b[13] + b[6] * b[14]), -(b[8] * b[12] + b[9] * b[13] + b[10] * b[14])});
            }
        return std::optional<V3>();
    };
    std::array<ArmBones, 2> out{};
    for (const std::string side : {"left", "right"}) {
        const auto a = joint(side + "arm"), e = joint(side + "forearm"), w = joint(side + "hand");
        if (!a || !e || !w) return {};
        out[(*e)[0] > 0.f ? 0 : 1] = {*a, *e, *w};
    }
    return out;
}
} // namespace

std::vector<float> weight_on_arms(const CasPartGeometry& top) {
    std::vector<float> on_arm(top.model.vertices.size());
    if (!top.model.skin || top.model.skin->joints.size() != on_arm.size() || top.model.skin->weights.size() != on_arm.size()) return on_arm;
    const auto& skin = *top.model.skin;
    std::vector<char> arm(skin.joint_names.size());
    for (std::size_t j = 0; j < arm.size(); ++j) arm[j] = (has(skin.joint_names[j], "arm") || has(skin.joint_names[j], "hand")) && !has(skin.joint_names[j], "shoulder");
    for (std::size_t v = 0; v < on_arm.size(); ++v) {
        for (std::size_t k = 0; k < 4; ++k)
            if (skin.joints[v][k] < arm.size() && arm[skin.joints[v][k]]) on_arm[v] += skin.weights[v][k];
        on_arm[v] = std::min(on_arm[v], 1.f);
    }
    return on_arm;
}

std::size_t take_in_sleeves(CasPartGeometry& top, const CasPartGeometry& made_on, const CasPartGeometry& worn_on) {
    const auto bones = arm_bones(made_on);
    if (!bones) return 0;
    auto moved = top;
    retarget_garment(moved, made_on, worn_on);
    const auto on_arm = weight_on_arms(top); // (the hem is as far along as the wrist, but no sleeve)
    std::size_t count = 0;
    for (std::size_t v = 0; v < top.model.vertices.size(); ++v) {
        auto& at = top.model.vertices[v].position;
        const V3 p{at[0], at[1], at[2]};
        const auto& b = (*bones)[p[0] > 0.f ? 0 : 1];
        const float share = on_arm[v] * smooth((along(p, b.shoulder, b.elbow) - 0.5f) / 0.5f) * before_cuff(p, b);
        if (share <= 0.f) continue;
        for (std::size_t k = 0; k < 3; ++k) at[k] += share * (moved.model.vertices[v].position[k] - at[k]);
        ++count;
    }
    return count;
}

std::size_t transfer_skin_weights(CasPartGeometry& top, std::span<const CasPartGeometry* const> body, float full, float none, const std::function<float(std::size_t)>& most) {
    if (!top.model.skin || top.model.vertices.empty()) return 0;
    auto& skin = *top.model.skin;
    if (skin.joints.size() != top.model.vertices.size() || skin.weights.size() != top.model.vertices.size()) return 0;
    const auto upper = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
    // the body's triangles, each corner's weights by joint name, and each joint's inverse bind (for a joint the top lacks)
    struct Corner { std::array<std::pair<std::string, float>, 4> w; };
    struct Tri { V3 a, b, c, lo, hi; std::array<const Corner*, 3> corner; bool limb = false; };
    std::vector<std::vector<Corner>> corners;
    corners.reserve(body.size()); // the triangles point into these
    std::vector<Tri> tris;
    std::unordered_map<std::string, std::pair<std::string, std::array<float, 16>>> binds; // (and its name as spelled: the game's poses find it by that)
    // a sleeve reaches further from its arm than a torso panel from the chest (a loose tee's sleeve hangs 4-8 cm off the upper arm)
    const float limb_full = std::max(full, 0.06f), limb_none = std::max(none, 0.12f);
    for (const auto* part : body) {
        if (!part || !part->model.skin || part->model.skin->joints.size() != part->model.vertices.size()) continue;
        const auto& s = *part->model.skin;
        const bool limb = part->slot == "Arm";
        auto& cs = corners.emplace_back(part->model.vertices.size());
        for (std::size_t v = 0; v < cs.size(); ++v)
            for (int k = 0; k < 4; ++k) {
                const auto j = s.joints[v][static_cast<std::size_t>(k)];
                const float w = s.weights[v][static_cast<std::size_t>(k)];
                if (w > 0.f && j < s.joint_names.size()) cs[v].w[static_cast<std::size_t>(k)] = {upper(s.joint_names[j]), w};
            }
        for (std::size_t j = 0; j < s.joint_names.size() && j < s.inverse_bind.size(); ++j) binds.try_emplace(upper(s.joint_names[j]), s.joint_names[j], s.inverse_bind[j]);
        const auto& pv = part->model.vertices;
        const auto& pi = part->model.indices;
        for (std::size_t i = 0; i + 2 < pi.size(); i += 3) {
            Tri t{};
            t.limb = limb;
            const std::uint32_t idx[3] = {pi[i], pi[i + 1], pi[i + 2]};
            V3* at[3] = {&t.a, &t.b, &t.c};
            for (int k = 0; k < 3; ++k) {
                *at[k] = {pv[idx[k]].position[0], pv[idx[k]].position[1], pv[idx[k]].position[2]};
                t.corner[static_cast<std::size_t>(k)] = &cs[idx[k]];
            }
            for (int k = 0; k < 3; ++k) {
                t.lo[k] = std::min({t.a[k], t.b[k], t.c[k]});
                t.hi[k] = std::max({t.a[k], t.b[k], t.c[k]});
            }
            tris.push_back(t);
        }
    }
    if (tris.empty()) return 0;
    std::unordered_map<std::string, std::uint8_t> joint_of;
    for (std::size_t j = 0; j < skin.joint_names.size(); ++j) joint_of.emplace(upper(skin.joint_names[j]), static_cast<std::uint8_t>(j));
    std::size_t changed = 0;
    const bool any_limb = std::any_of(tris.begin(), tris.end(), [](const Tri& t) { return t.limb; });
    for (std::size_t v = 0; v < top.model.vertices.size(); ++v) {
        const float cap = most ? most(v) : 1.f;
        if (cap <= 0.f) continue;
        const auto& pp = top.model.vertices[v].position;
        const V3 p{pp[0], pp[1], pp[2]};
        // A sleeve point (the top weights it mostly to the arm's joints: *ARM*, *HAND*, not the shoulder blade) takes the arms' weights, any
        // other the torso's: by the nearest surface alone the back of a sleeve by the armpit took the torso's, stayed put while the arm
        // swung back in the hanging pose, and the arm's top showed through the sleeve (user 2026-12-01: "clipping on the arms")
        float arm_share = 0.f;
        for (int k = 0; k < 4; ++k)
            if (const auto j = skin.joints[v][static_cast<std::size_t>(k)]; j < skin.joint_names.size()) {
                const auto n = upper(skin.joint_names[j]);
                if ((n.find("ARM") != std::string::npos || n.find("HAND") != std::string::npos) && n.find("SHOULDER") == std::string::npos)
                    arm_share += skin.weights[v][static_cast<std::size_t>(k)];
            }
        // the nearest arm and the nearest torso point; a point nearer an arm than the torso is a sleeve point too (a Skate 1 sleeve's hem
        // at the back is weighted to its torso joints: it stayed while the arm swung, and a sliver of arm showed above the hem)
        struct Hit { const Tri* tri = nullptr; float dd = 0.f; V3 q{}; };
        Hit limb_hit{nullptr, limb_none * limb_none, {}}, torso_hit{nullptr, none * none, {}};
        for (const auto& t : tris) {
            auto& h = t.limb ? limb_hit : torso_hit;
            float away = 0.f; // to its box: no nearer than the nearest so far
            for (int k = 0; k < 3; ++k) { const float x = std::max({t.lo[k] - p[k], p[k] - t.hi[k], 0.f}); away += x * x; }
            if (away > h.dd * 1.0001f + 1e-10f) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < h.dd) h = {&t, dd, c};
        }
        const bool sleeve = any_limb && limb_hit.tri && (arm_share >= 0.5f || !torso_hit.tri || limb_hit.dd < torso_hit.dd);
        const auto& hit = sleeve ? limb_hit : torso_hit;
        const float reach_full = sleeve ? limb_full : full, reach_none = sleeve ? limb_none : none;
        const float best = hit.dd;
        const Tri* nearest = hit.tri;
        const V3 q = hit.q;
        if (!nearest) continue;
        const float share = cap * std::clamp((reach_none - std::sqrt(best)) / std::max(reach_none - reach_full, 1e-6f), 0.f, 1.f);
        if (share <= 0.f) continue;
        // the closest point's barycentric weights in its triangle, then the body's skin weights there by joint name
        const V3 e0 = sub(nearest->b, nearest->a), e1 = sub(nearest->c, nearest->a), e2 = sub(q, nearest->a);
        const float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float bary[3] = {1.f - wb - wc, wb, wc};
        std::map<std::string, float> mix;
        for (int k = 0; k < 4; ++k)
            if (const float w = skin.weights[v][static_cast<std::size_t>(k)]; w > 0.f && skin.joints[v][static_cast<std::size_t>(k)] < skin.joint_names.size())
                mix[upper(skin.joint_names[skin.joints[v][static_cast<std::size_t>(k)]])] += (1.f - share) * w;
        for (int c = 0; c < 3; ++c)
            for (const auto& [name, w] : nearest->corner[static_cast<std::size_t>(c)]->w)
                if (w > 0.f) mix[name] += share * bary[c] * w;
        std::vector<std::pair<float, std::string>> ranked;
        for (const auto& [name, w] : mix) ranked.emplace_back(w, name);
        std::sort(ranked.begin(), ranked.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        if (ranked.size() > 4) ranked.resize(4);
        float total = 0.f;
        for (const auto& r : ranked) total += r.first;
        if (total <= 0.f) continue;
        std::array<std::uint8_t, 4> joints{};
        std::array<float, 4> weights{};
        bool ok = true;
        for (std::size_t k = 0; k < ranked.size() && ok; ++k) {
            auto at = joint_of.find(ranked[k].second);
            if (at == joint_of.end()) { // a joint the top had no weight on: added to its table, with the body's bind
                const auto bind = binds.find(ranked[k].second);
                if (bind == binds.end() || skin.joint_names.size() >= 255) { ok = false; break; }
                at = joint_of.emplace(ranked[k].second, static_cast<std::uint8_t>(skin.joint_names.size())).first;
                skin.joint_names.push_back(bind->second.first);
                if (!skin.joint_parents.empty()) skin.joint_parents.push_back(-1);
                skin.inverse_bind.push_back(bind->second.second);
            }
            joints[k] = at->second;
            weights[k] = ranked[k].first / total;
        }
        if (!ok) continue;
        skin.joints[v] = joints;
        skin.weights[v] = weights;
        ++changed;
    }
    return changed;
}

std::size_t transfer_morphs(CasPartGeometry& part, const CasPartGeometry& reference, std::string_view reference_name) {
    const auto& rv = reference.model.vertices;
    const auto& ri = reference.model.indices;
    std::vector<const CasMorphTarget*> shapes;
    for (const auto& t : reference.morphs)
        if ((t.name == "fat" || t.name.starts_with("fat_") || t.name == "thin" || t.name.starts_with("thin_")) && t.position.size() == rv.size()) shapes.push_back(&t);
    if (shapes.empty() || ri.size() < 3 || part.model.vertices.empty()) return 0;
    const auto at = [&](std::uint32_t i) { const auto& p = rv[i].position; return V3{p[0], p[1], p[2]}; };
    std::vector<CasMorphTarget> made(shapes.size());
    for (std::size_t s = 0; s < shapes.size(); ++s) {
        const bool fat = shapes[s]->name.starts_with("fat");
        made[s].name = std::string(fat ? "fat" : "thin") + "_from_" + std::string(reference_name);
        made[s].position.resize(part.model.vertices.size());
    }
    for (std::size_t v = 0; v < part.model.vertices.size(); ++v) {
        const auto& pp = part.model.vertices[v].position;
        const V3 p{pp[0], pp[1], pp[2]};
        float best = 1e30f;
        std::size_t tri = 0;
        V3 q{};
        for (std::size_t i = 0; i + 2 < ri.size(); i += 3) {
            const V3 c = closest_on_triangle(p, at(ri[i]), at(ri[i + 1]), at(ri[i + 2]));
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; tri = i; q = c; }
        }
        // the closest point's barycentric weights in its triangle
        const V3 a = at(ri[tri]), b = at(ri[tri + 1]), c = at(ri[tri + 2]);
        const V3 v0 = sub(b, a), v1 = sub(c, a), v2 = sub(q, a);
        const float d00 = dot(v0, v0), d01 = dot(v0, v1), d11 = dot(v1, v1), d20 = dot(v2, v0), d21 = dot(v2, v1);
        const float den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        for (std::size_t s = 0; s < shapes.size(); ++s) {
            const auto& d = shapes[s]->position;
            for (int k = 0; k < 3; ++k)
                made[s].position[v][k] = d[ri[tri]][k] * wa + d[ri[tri + 1]][k] * wb + d[ri[tri + 2]][k] * wc;
        }
    }
    for (auto& t : made) part.morphs.push_back(std::move(t));
    return shapes.size();
}

std::size_t sleeves_as(CasPartGeometry& top, const CasPartGeometry& tee, std::span<const float> on_arm) {
    const auto bones = arm_bones(tee);
    if (!bones || on_arm.size() != top.model.vertices.size()) return 0;
    const auto own = top.morphs.size();
    if (transfer_morphs(top, tee, "sleeves"))
        for (std::size_t v = 0; v < on_arm.size(); ++v) {
            const auto& at = top.model.vertices[v].position;
            const float share = on_arm[v] * before_cuff(V3{at[0], at[1], at[2]}, (*bones)[at[0] > 0.f ? 0 : 1]);
            for (std::size_t t = 0; t < top.morphs.size(); ++t)
                if (v < top.morphs[t].position.size())
                    for (auto& x : top.morphs[t].position[v]) x *= t < own ? 1.f - share : share;
        }
    const std::array<const CasPartGeometry*, 1> body{&tee};
    return transfer_skin_weights(top, body, 0.03f, 0.07f, [&](std::size_t v) { return on_arm[v]; });
}

std::size_t collar_as(CasPartGeometry& top, const CasPartGeometry& body) {
    const auto own = top.morphs.size();
    if (!transfer_morphs(top, body, "body")) return 0;
    std::size_t changed = 0;
    for (std::size_t v = 0; v < top.model.vertices.size(); ++v) {
        const auto& p = top.model.vertices[v].position;
        const float share = std::clamp((p[1] - 1.40f) / 0.06f, 0.f, 1.f) * std::clamp((0.16f - std::abs(p[0])) / 0.04f, 0.f, 1.f);
        changed += share > 0.f;
        for (std::size_t t = 0; t < top.morphs.size(); ++t)
            if (v < top.morphs[t].position.size())
                for (auto& x : top.morphs[t].position[v]) x *= t < own ? 1.f - share : share;
    }
    return changed;
}
std::size_t transfer_all_morphs(CasPartGeometry& part, const CasPartGeometry& reference) {
    const auto& rv = reference.model.vertices;
    const auto& ri = reference.model.indices;
    std::vector<const CasMorphTarget*> shapes;
    for (const auto& t : reference.morphs)
        if (t.position.size() == rv.size()) shapes.push_back(&t);
    if (shapes.empty() || ri.size() < 3 || part.model.vertices.empty()) return 0;
    std::vector<CasMorphTarget> made(shapes.size());
    for (std::size_t s = 0; s < shapes.size(); ++s) {
        made[s].name = shapes[s]->name;
        made[s].position.resize(part.model.vertices.size());
    }
    const auto at = [&](std::uint32_t i) { const auto& p = rv[i].position; return std::array<float, 3>{p[0], p[1], p[2]}; };
    for (std::size_t v = 0; v < part.model.vertices.size(); ++v) {
        const auto& pp = part.model.vertices[v].position;
        const std::array<float, 3> p{pp[0], pp[1], pp[2]};
        float best = 1e30f;
        std::size_t tri = 0;
        std::array<float, 3> q{};
        for (std::size_t i = 0; i + 2 < ri.size(); i += 3) {
            const auto c = closest_on_triangle(p, at(ri[i]), at(ri[i + 1]), at(ri[i + 2]));
            const auto d = sub(p, c);
            const float dd = dot(d, d);
            if (dd < best) { best = dd; tri = i; q = c; }
        }
        const auto a = at(ri[tri]), b = at(ri[tri + 1]), c = at(ri[tri + 2]);
        const auto v0 = sub(b, a), v1 = sub(c, a), v2 = sub(q, a);
        const float d00 = dot(v0, v0), d01 = dot(v0, v1), d11 = dot(v1, v1), d20 = dot(v2, v0), d21 = dot(v2, v1), den = d00 * d11 - d01 * d01;
        float wb = den != 0.f ? (d11 * d20 - d01 * d21) / den : 0.f, wc = den != 0.f ? (d00 * d21 - d01 * d20) / den : 0.f;
        wb = std::clamp(wb, 0.f, 1.f);
        wc = std::clamp(wc, 0.f, 1.f - wb);
        const float wa = 1.f - wb - wc;
        for (std::size_t s = 0; s < shapes.size(); ++s) {
            const auto& d = shapes[s]->position;
            for (int k = 0; k < 3; ++k) made[s].position[v][k] = d[ri[tri]][k] * wa + d[ri[tri + 1]][k] * wb + d[ri[tri + 2]][k] * wc;
        }
    }
    for (auto& t : made) part.morphs.push_back(std::move(t));
    return shapes.size();
}

BackpackFit fit_marquee_backpack(CasPartGeometry& bag, std::span<const CasPartGeometry* const> body, float stand_off, float bag_off) {
    BackpackFit out;
    if (!bag.model.skin || bag.model.vertices.empty()) return out;
    const auto& skin = *bag.model.skin;
    if (skin.joints.size() != bag.model.vertices.size() || skin.weights.size() != bag.model.vertices.size()) return out;
    // the body as one list of triangles with outward normals (each part its own pieces)
    std::vector<V3> body_at;
    std::vector<std::uint32_t> body_idx;
    for (const auto* part : body) {
        if (!part) continue;
        const auto base = static_cast<std::uint32_t>(body_at.size());
        for (const auto& v : part->model.vertices) body_at.push_back({v.position[0], v.position[1], v.position[2]});
        for (const auto i : part->model.indices) body_idx.push_back(base + i);
    }
    constexpr float reach = 0.25f;
    const auto tris = body_triangles(body_at, body_idx, reach);
    if (tris.empty()) return out;
    struct Near { bool found = false; V3 spot{}, n{}; float s = 0.f; };
    const auto nearest = [&](const V3& p) {
        Near best;
        float dd_best = reach * reach;
        for (const auto& t : tris) {
            if (p[0] < t.lo[0] || p[0] > t.hi[0] || p[1] < t.lo[1] || p[1] > t.hi[1] || p[2] < t.lo[2] || p[2] > t.hi[2]) continue;
            const V3 c = closest_on_triangle(p, t.a, t.b, t.c);
            const V3 d = sub(p, c);
            const float dd = dot(d, d);
            if (dd >= dd_best || on_open_edge(t, c)) continue;
            // a point far behind a sheet is not inside the body: it is behind a front panel (an undershirt is only the front), the
            // bag behind the back read as 25 cm inside it
            if (dot(d, t.n) < -0.03f) continue;
            dd_best = dd;
            best = {true, c, t.n, dot(d, t.n)};
        }
        return best;
    };
    // the bag's pieces (welded, by index): the strap is the pieces weighted to a shoulder / clavicle joint, the rest (the bag, the tools)
    // moves as one
    const auto positions = positions_of(bag);
    const auto w = weld(positions);
    const std::size_t groups = w.at.size();
    std::vector<std::uint32_t> root(groups);
    for (std::uint32_t i = 0; i < groups; ++i) root[i] = i;
    const auto find = [&](std::uint32_t i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    const auto& idx = bag.model.indices;
    for (std::size_t i = 0; i + 2 < idx.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            const auto a = w.group_of[idx[i + static_cast<std::size_t>(k)]], b = w.group_of[idx[i + static_cast<std::size_t>((k + 1) % 3)]];
            if (find(a) != find(b)) root[find(a)] = find(b);
        }
    const auto upper = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
    std::unordered_set<std::uint32_t> strap_pieces;
    for (std::size_t v = 0; v < positions.size(); ++v)
        for (int k = 0; k < 4; ++k)
            if (const auto j = skin.joints[v][static_cast<std::size_t>(k)]; skin.weights[v][static_cast<std::size_t>(k)] >= 0.1f && j < skin.joint_names.size()) {
                const auto n = upper(skin.joint_names[j]);
                if (n.find("SHOULDER") != std::string::npos || n.find("CLAVICLE") != std::string::npos) strap_pieces.insert(find(w.group_of[v]));
            }
    if (strap_pieces.empty()) return out;
    std::vector<char> strap(groups, 0);
    for (std::uint32_t g = 0; g < groups; ++g) strap[g] = strap_pieces.contains(find(g)) ? 1 : 0;
    for (std::uint32_t g = 0; g < groups; ++g) (strap[g] ? out.strap_points : out.bag_points) += 1;
    std::vector<V3> at = w.at;
    const auto median_off = [&]() {
        std::vector<float> s;
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g]) if (const auto n = nearest(at[g]); n.found) s.push_back(n.s);
        if (s.empty()) return 0.f;
        std::nth_element(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(s.size() / 2), s.end());
        return s[s.size() / 2];
    };
    out.strap_before = median_off();
    // 1. the bag (and everything with it) in to the back: its point standing nearest the body sets the move, along the body's normal there
    {
        Near closest;
        for (std::uint32_t g = 0; g < groups; ++g)
            if (!strap[g])
                if (const auto n = nearest(at[g]); n.found && (!closest.found || n.s < closest.s)) closest = n;
        if (closest.found) {
            out.gap_before = closest.s;
            const float by = std::clamp(bag_off - closest.s, -0.08f, 0.08f);
            const V3 move = mul(closest.n, by);
            for (auto& p : at) p = add(p, move);
            out.gap_after = closest.s + by;
        }
    }
    // 2. the strap wrapped on: each point's need along the body's normal under it (its inner face's distance), faded near the bag
    std::vector<V3> move(groups, V3{0.f, 0.f, 0.f});
    {
        std::vector<Near> near_of(groups);
        for (std::uint32_t g = 0; g < groups; ++g) if (strap[g]) near_of[g] = nearest(at[g]);
        for (std::uint32_t g = 0; g < groups; ++g) {
            if (!strap[g] || !near_of[g].found) continue;
            float inner = near_of[g].s;
            for (std::uint32_t h = 0; h < groups; ++h)
                if (strap[h] && near_of[h].found) {
                    const V3 d = sub(at[h], at[g]);
                    if (dot(d, d) < 0.015f * 0.015f) inner = std::min(inner, near_of[h].s);
                }
            float to_bag = 1e9f;
            for (std::uint32_t h = 0; h < groups; ++h)
                if (!strap[h]) {
                    const V3 d = sub(at[h], at[g]);
                    to_bag = std::min(to_bag, dot(d, d));
                }
            const float fade = std::clamp((std::sqrt(to_bag) - 0.01f) / 0.07f, 0.f, 1.f);
            move[g] = mul(near_of[g].n, (stand_off - inner) * fade);
        }
        // smoothed: each strap point by the moves of the strap points within 2.5 cm (a cone falloff)
        std::vector<V3> smooth(groups, V3{0.f, 0.f, 0.f});
        constexpr float bell = 0.025f;
        for (std::uint32_t g = 0; g < groups; ++g) {
            if (!strap[g]) continue;
            V3 sum{0.f, 0.f, 0.f};
            float total = 0.f;
            for (std::uint32_t h = 0; h < groups; ++h) {
                if (!strap[h]) continue;
                const V3 d = sub(at[h], at[g]);
                const float r = std::sqrt(dot(d, d));
                if (r >= bell) continue;
                const float f = (1.f - r / bell) * (1.f - r / bell);
                sum = add(sum, mul(move[h], f));
                total += f;
            }
            smooth[g] = total > 0.f ? mul(sum, 1.f / total) : move[g];
        }
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g]) {
                at[g] = add(at[g], smooth[g]);
                out.largest = std::max(out.largest, std::sqrt(dot(smooth[g], smooth[g])));
            }
        // 3. nothing of the strap left inside: a point under `stand_off` (where the smoothing took a dip in the body) pushed out
        for (std::uint32_t g = 0; g < groups; ++g)
            if (strap[g])
                if (const auto n = nearest(at[g]); n.found && n.s < stand_off) at[g] = add(at[g], mul(n.n, stand_off - n.s));
    }
    out.strap_after = median_off();
    for (std::size_t v = 0; v < positions.size(); ++v)
        for (int k = 0; k < 3; ++k) bag.model.vertices[v].position[k] = at[w.group_of[v]][static_cast<std::size_t>(k)];
    // the strap bends with the body under it (its weights; the bag keeps its spine weights, the joint table only grows)
    {
        CasPartGeometry copy = bag;
        transfer_skin_weights(copy, body);
        auto& mine = *bag.model.skin;
        const auto& theirs = *copy.model.skin;
        const auto old_joints = mine.joints;
        const auto old_weights = mine.weights;
        mine.joint_names = theirs.joint_names;
        mine.joint_parents = theirs.joint_parents;
        mine.inverse_bind = theirs.inverse_bind;
        for (std::size_t v = 0; v < positions.size(); ++v) {
            const bool on_strap = strap[w.group_of[v]] != 0;
            mine.joints[v] = on_strap ? theirs.joints[v] : old_joints[v];
            mine.weights[v] = on_strap ? theirs.weights[v] : old_weights[v];
            if (on_strap && (theirs.joints[v] != old_joints[v] || theirs.weights[v] != old_weights[v])) ++out.reweighted;
        }
    }
    // and with Body Shape: the body-shape targets of the first body part (the top) for the whole bag
    if (!body.empty() && body.front()) out.targets = transfer_morphs(bag, *body.front(), "worn_top");
    return out;
}

HairUnderHatFit fit_hair_under_hat(CasPartGeometry& hair, const CasPartGeometry& hat, const CasPartGeometry* head, float room, int edge, bool hat_cut) {
    HairUnderHatFit out;
    if (hair.model.vertices.empty() || hat.model.vertices.empty() || hat.model.indices.size() < 3) return out;
    // the middle the directions are taken from: the skull's (the top 12 cm of the head, else of the hat) 9 cm under its crown
    const auto& skull_of = head && !head->model.vertices.empty() ? *head : hat;
    float top = -1e9f, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (const auto& v : skull_of.model.vertices) top = std::max(top, v.position[1]);
    for (const auto& v : skull_of.model.vertices)
        if (v.position[1] > top - 0.12f) x0 = std::min(x0, v.position[0]), x1 = std::max(x1, v.position[0]), z0 = std::min(z0, v.position[2]), z1 = std::max(z1, v.position[2]);
    const V3 middle{0.5f * (x0 + x1), top - 0.09f, 0.5f * (z0 + z1)};
    // directions in 5 degree bins: azimuth round the up axis (wrapping), elevation from straight down to straight up
    constexpr int az_bins = 72, el_bins = 36;
    constexpr float pi = 3.14159265f;
    // under the skull's middle the directions are level and the bins 9 mm of height (5 degrees at the skull's 10 cm; user 2026-12-25: "its still
    // messing up the hair in the back": taken straight out from the middle, hair hanging free behind the neck lay "over" a band higher up,
    // and was pulled in under it)
    constexpr float level_bin = 0.1f * pi / static_cast<float>(el_bins);
    const auto cell = [&](const V3& p, float& r, float& u, float& v) {
        const V3 d = sub(p, middle);
        r = std::sqrt(d[0] * d[0] + d[2] * d[2] + (d[1] > 0.f ? d[1] * d[1] : 0.f));
        if (r < 1e-5f) return false;
        u = (std::atan2(d[2], d[0]) + pi) / (2.f * pi) * static_cast<float>(az_bins);
        v = 0.5f * static_cast<float>(el_bins) + (d[1] > 0.f ? std::asin(std::min(d[1] / r, 1.f)) / pi * static_cast<float>(el_bins) : d[1] / level_bin);
        return true;
    };
    const auto index = [&](int a, int e) { return static_cast<std::size_t>(((a % az_bins) + az_bins) % az_bins) + static_cast<std::size_t>(std::clamp(e, 0, el_bins - 1)) * az_bins; };
    constexpr std::size_t bins = static_cast<std::size_t>(az_bins) * el_bins;
    // a surface sampled every 1.5 mm into the bins: the hat's nearest radius (its inside), the head's furthest (the skull)
    const auto sample = [&](const CasPartGeometry& g, std::vector<float>& into, bool nearest) {
        const auto& gv = g.model.vertices;
        const auto& gi = g.model.indices;
        const int most = std::clamp(static_cast<int>(std::sqrt(4e7f / static_cast<float>(gi.size() / 3 + 1))), 1, 96); // (a hat of tens of thousands of long triangles: coarser, not half a minute)
        for (std::size_t t = 0; t + 2 < gi.size(); t += 3) {
            if (gi[t] >= gv.size() || gi[t + 1] >= gv.size() || gi[t + 2] >= gv.size()) continue;
            const V3 a{gv[gi[t]].position[0], gv[gi[t]].position[1], gv[gi[t]].position[2]};
            const V3 b{gv[gi[t + 1]].position[0], gv[gi[t + 1]].position[1], gv[gi[t + 1]].position[2]};
            const V3 c{gv[gi[t + 2]].position[0], gv[gi[t + 2]].position[1], gv[gi[t + 2]].position[2]};
            const float longest = std::sqrt(std::max({dot(sub(b, a), sub(b, a)), dot(sub(c, b), sub(c, b)), dot(sub(a, c), sub(a, c))}));
            const int n = std::clamp(static_cast<int>(std::ceil(longest / 0.0015f)), 1, most);
            for (int i = 0; i <= n; ++i)
                for (int j = 0; i + j <= n; ++j) {
                    const float s = static_cast<float>(i) / static_cast<float>(n), q = static_cast<float>(j) / static_cast<float>(n);
                    const V3 p = add(a, add(mul(sub(b, a), s), mul(sub(c, a), q)));
                    float r = 0.f, u = 0.f, v = 0.f;
                    if (!cell(p, r, u, v)) continue;
                    auto& slot = into[index(static_cast<int>(u), static_cast<int>(v))];
                    if (slot <= 0.f || (nearest ? r < slot : r > slot)) slot = r;
                }
        }
    };
    std::vector<float> hat_r(bins, 0.f), hat_out(bins, 0.f), skull_r(bins, 0.f), skull_in(bins, 0.f);
    sample(hat, hat_r, true);
    sample(hat, hat_out, false);
    if (head) sample(*head, skull_r, false), sample(*head, skull_in, true);
    // the hat's opening at the back: the bins of a column between its strap and its crown with none of the hat outside the head (a snapback's
    // lining crosses it, but inside the skull). 50 degrees either side of straight back (-z), up to 40 over level: a turned cap's as well, but
    // not a helmet's gaps at the ears, the forehead in a cap worn backwards or a dent in the crown of a felt hat
    std::vector<char> open(bins, 0);
    for (int a = 8; a < 28; ++a) {
        const auto covered = [&](int e) { return hat_out[index(a, e)] > skull_in[index(a, e)]; };
        int lo = 0, hi = 25;
        while (lo < hi && !covered(lo)) ++lo;
        while (hi > lo && !covered(hi)) --hi;
        for (int e = lo; e < hi; ++e) open[index(a, e)] = !covered(e);
    }
    // what the hat covers: each azimuth's column from its lowest covered bin to its highest, the gaps between filled from above and
    // below (a snapback's opening, the strap under it); near the top (over 60 degrees) a bin too narrow for the samples takes the
    // nearest covered one round its row
    std::vector<int> lowest(az_bins, -1);
    for (int a = 0; a < az_bins; ++a) {
        int lo = -1, hi = -1;
        for (int e = 0; e < el_bins; ++e) if (hat_r[index(a, e)] > 0.f) { if (lo < 0) lo = e; hi = e; }
        lowest[static_cast<std::size_t>(a)] = lo;
        for (int e = lo + 1; lo >= 0 && e < hi; ++e) {
            if (hat_r[index(a, e)] > 0.f) continue;
            int below = e - 1, above = e + 1;
            while (hat_r[index(a, below)] <= 0.f) --below;
            while (hat_r[index(a, above)] <= 0.f) ++above;
            const float t = static_cast<float>(e - below) / static_cast<float>(above - below);
            hat_r[index(a, e)] = hat_r[index(a, below)] + (hat_r[index(a, above)] - hat_r[index(a, below)]) * t;
        }
    }
    for (int e = el_bins * 5 / 6; e < el_bins; ++e) {
        std::vector<float> row(az_bins);
        for (int a = 0; a < az_bins; ++a) row[static_cast<std::size_t>(a)] = hat_r[index(a, e)];
        for (int a = 0; a < az_bins; ++a) {
            if (row[static_cast<std::size_t>(a)] > 0.f) continue;
            for (int k = 1; k < az_bins / 2; ++k) {
                const float l = row[index(a - k, 0)], r = row[index(a + k, 0)];
                if (l > 0.f || r > 0.f) { hat_r[index(a, e)] = l > 0.f ? l : r; break; }
            }
        }
    }
    // within three bins of the opening the hair keeps 2 mm off the skull, or as far as the crown's outside lets it: the lining pulled it into
    // the head, and the opening was bare (user 2026-12-23: "make it not have bold spot")
    const auto off_skull = [&](std::size_t k) {
        const float off = skull_r[k] + 0.0035f;
        if (hat_r[k] > 0.f && skull_r[k] > 0.f) hat_r[k] = std::max(hat_r[k], (open[k] ? off : std::min(off, hat_out[k] - 0.003f)) + room);
    };
    for (int a = 0; a < az_bins; ++a)
        for (int e = 0; e < el_bins; ++e)
            for (int n = 0; open[index(a, e)] && n < 49; ++n) off_skull(index(a + n % 7 - 3, e + n / 7 - 3));
    if (edge == 0) for (std::size_t k = 0; k < bins; ++k) off_skull(k); // (the lining and a brim's inside run into the head all round)
    // the hair's furthest radius round each bin (its 3 x 3 neighbours: a cut's tufts are not squeezed apart from their neighbours)
    std::vector<V3> at(hair.model.vertices.size());
    std::vector<float> hair_max(bins, 0.f), hair_min(bins, 1e9f);
    for (std::size_t i = 0; i < at.size(); ++i) {
        const auto& p = hair.model.vertices[i].position;
        at[i] = {p[0], p[1], p[2]};
        float r = 0.f, u = 0.f, v = 0.f;
        if (!cell(at[i], r, u, v)) continue;
        for (int da = -1; da <= 1; ++da)
            for (int de = -1; de <= 1; ++de) {
                const auto k = index(static_cast<int>(u) + da, static_cast<int>(v) + de);
                hair_max[k] = std::max(hair_max[k], r);
                hair_min[k] = std::min(hair_min[k], r);
            }
    }
    // each bin's squeeze: the hair between the skull (2 mm off it; without a head, the hair's own inside) and its furthest is pressed
    // into the room under the hat less `room`. Over the hat's lowest `edge` bins (its band) the squeeze fades in from none at the edge
    // (user 2026-12-21: "by the edge smooth it through it doesn't matter if it clips a little just along as it's clipping on the
    // underside": pressed flat at the band, a fringe left skin bare under the brim); under the band the cut is as it is
    std::vector<float> scale(bins, 1.f), floor_r(bins, 0.f);
    for (std::size_t k = 0; k < bins; ++k) {
        if (hat_r[k] <= 0.f || hair_max[k] <= 0.f) continue;
        ++out.covered_bins;
        const float limit = hat_r[k] - room;
        float base = skull_r[k] > 0.f ? skull_r[k] + 0.002f : hair_min[k];
        base = std::min(base, limit - 0.001f);
        floor_r[k] = base;
        if (hair_max[k] > limit) scale[k] = std::clamp((limit - base) / std::max(1e-5f, hair_max[k] - base), 0.f, 1.f);
    }
    std::vector<char> band(bins, 0); // (the fade's bins: no clamp to the room there, below)
    for (int a = 0; a < az_bins; ++a) {
        const int lo = lowest[static_cast<std::size_t>(a)];
        for (int k = 0; lo >= 0 && k < edge && lo + k < el_bins; ++k) {
            const auto b = index(a, lo + k);
            scale[b] = 1.f - (1.f - scale[b]) * static_cast<float>(k) / static_cast<float>(edge);
            band[b] = 1;
        }
        // `edge` 0: pressed down to the hat's edge, and out again to the cut's own shape over the four bins (3.5 cm) under it
        for (int k = 1; lo >= 0 && edge == 0 && k <= 4 && lo - k >= 0; ++k) {
            const auto b = index(a, lo - k);
            const float t = static_cast<float>(k) / 5.f, held = hat_r[index(a, lo)] - room, limit = held + (hair_max[b] - held) * t * t * (3.f - 2.f * t);
            if (hair_max[b] <= held) continue;
            floor_r[b] = std::min(skull_r[b] > 0.f ? skull_r[b] + 0.002f : hair_min[b], limit - 0.001f);
            scale[b] = std::clamp((limit - floor_r[b]) / std::max(1e-5f, hair_max[b] - floor_r[b]), 0.f, 1.f);
        }
    }
    // each hair point pressed in by the squeeze round it (blended between the four bins' middles)
    // (`only_set`: the bins with a value, so a floor does not sink toward a bin that has none)
    const auto blend = [&](const std::vector<float>& f, float u, float v, bool only_set) {
        const float fu = u - 0.5f, fv = std::clamp(v - 0.5f, 0.f, static_cast<float>(el_bins - 1));
        const int a = static_cast<int>(std::floor(fu)), e = static_cast<int>(std::floor(fv));
        const float tu = fu - static_cast<float>(a), tv = fv - static_cast<float>(e);
        float sum = 0.f, weight = 0.f;
        for (const auto& [k, w] : {std::pair{index(a, e), (1.f - tu) * (1.f - tv)}, std::pair{index(a + 1, e), tu * (1.f - tv)},
                                   std::pair{index(a, e + 1), (1.f - tu) * tv}, std::pair{index(a + 1, e + 1), tu * tv}})
            if (!only_set || f[k] > 0.f) sum += f[k] * w, weight += w;
        return weight > 1e-6f ? sum / weight : 0.f;
    };
    // a hat cut is not pressed: in each column of the opening its top four bins are drawn up along the skull until its edge is two bins past
    // the opening's. The two columns next to it a side go with it, the next three less and less (under the crown: not seen)
    if (hat_cut) {
        std::vector<float> hair_r(bins, 0.f);
        sample(hair, hair_r, false);
        struct Column { float u, edge, lift; };
        std::vector<Column> columns;
        for (int a = 0; a < az_bins; ++a) {
            int rim = el_bins; // one past the opening's highest bin, `end` one past the hair's
            while (rim > 0 && !open[index(a, rim - 1)]) --rim;
            int end = rim + 2;
            while (end > 0 && hair_r[index(a, end - 1)] <= skull_r[index(a, end - 1)]) --end;
            if (rim > 0 && end > 0) columns.push_back({static_cast<float>(a) + 0.5f, static_cast<float>(end), static_cast<float>(rim + 2 - end)});
        }
        for (std::size_t i = 0; !columns.empty() && i < at.size(); ++i) {
            float r = 0.f, u = 0.f, v = 0.f;
            if (!cell(at[i], r, u, v)) continue;
            const auto away = [&](const Column& c) { return std::abs(std::remainder(u - c.u, static_cast<float>(az_bins))); };
            const auto& nearest = *std::min_element(columns.begin(), columns.end(), [&](const Column& a, const Column& b) { return away(a) < away(b); });
            const float along = std::clamp((v - nearest.edge) / 4.f + 1.f, 0.f, 1.f);
            const float up = nearest.lift * along * std::clamp((5.5f - away(nearest)) / 3.f, 0.f, 1.f);
            if (up <= 0.f) continue;
            const float skull = blend(skull_r, u, v + up, true);
            float to = r + skull - blend(skull_r, u, v, true); // as far off the skull as it was, but not out through the crown
            const auto over = index(static_cast<int>(u), static_cast<int>(v + up));
            if (!open[over] && hat_out[over] > 0.f) to -= along * std::max(0.f, to - std::max(hat_out[over] - 0.003f, skull + 0.001f));
            const float turn = u / static_cast<float>(az_bins) * 2.f * pi - pi, above = std::min(v + up - 0.5f * static_cast<float>(el_bins), 0.5f * static_cast<float>(el_bins));
            const float rise = std::max(above, 0.f) / static_cast<float>(el_bins) * pi;
            const V3 p = add(middle, V3{to * std::cos(rise) * std::cos(turn), above > 0.f ? to * std::sin(rise) : above * level_bin, to * std::cos(rise) * std::sin(turn)});
            const V3 d = sub(p, at[i]);
            out.largest = std::max(out.largest, std::sqrt(dot(d, d)));
            ++out.moved;
            for (std::size_t c = 0; c < 3; ++c) hair.model.vertices[i].position[c] = p[c];
        }
        return out;
    }
    for (std::size_t i = 0; i < at.size(); ++i) {
        float r = 0.f, u = 0.f, v = 0.f;
        if (!cell(at[i], r, u, v)) continue;
        const auto k = index(static_cast<int>(u), static_cast<int>(v));
        if (hat_r[k] > 0.f && r > hat_r[k]) ++out.outside_before;
        const float s = blend(scale, u, v, false);
        const float base = blend(floor_r, u, v, true);
        float to = s < 0.999f && base > 0.f && r > base ? base + (r - base) * s : r;
        // never past its own bin's room: blended with a bin whose hat stands further out (a fedora's pinched crown, a helmet's
        // vents), a point came through the hat (user's pictures, 2026-12-21: specks on the crown)
        if (hat_r[k] > 0.f && !band[k] && to > hat_r[k] - room) to = std::max(hat_r[k] - room, std::min(to, base));
        if (to >= r) {
            if (hat_r[k] > 0.f && r > hat_r[k]) ++out.outside_after;
            continue;
        }
        const V3 d = sub(at[i], middle), p = add(middle, V3{d[0] * to / r, d[1] > 0.f ? d[1] * to / r : d[1], d[2] * to / r});
        out.largest = std::max(out.largest, r - to);
        ++out.moved;
        if (hat_r[k] > 0.f && to > hat_r[k]) ++out.outside_after;
        for (std::size_t c = 0; c < 3; ++c) hair.model.vertices[i].position[c] = p[c];
    }
    return out;
}

namespace {
// ==== marquee items ==== a head's scalp: above a line from the forehead's hairline (3 cm under the crown) over the ears to the nape
// (faces look along +z)
struct Scalp {
    const std::vector<SkateVertex>& v;
    float top = -1e9f;
    V3 centre{0.f, 0.f, 0.f}; // the middle of the crown (its top 12 cm)
    explicit Scalp(const CasPartGeometry& head) : v(head.model.vertices) {
        for (const auto& p : v) top = std::max(top, p.position[1]);
        std::size_t crown = 0;
        for (std::size_t i = 0; i < v.size(); ++i)
            if (v[i].position[1] > top - 0.12f) centre = add(centre, at(i)), ++crown;
        centre = mul(centre, 1.f / static_cast<float>(std::max<std::size_t>(1, crown)));
    }
    V3 at(std::size_t i) const { return {v[i].position[0], v[i].position[1], v[i].position[2]}; }
    bool above(const V3& p, float more) const {
        const float forward = std::clamp(p[2] - centre[2], -0.1f, 0.1f);
        return p[1] > top - (0.105f - (forward > 0.f ? 0.85f : 0.6f) * forward) - more;
    }
    V3 outward(const V3& a, const V3& b, const V3& c) const { // the triangle's normal, away from the centre; zero for a sliver
        const V3 n = cross(sub(b, a), sub(c, a));
        const float len = std::sqrt(dot(n, n));
        if (len < 1e-12f) return {};
        return mul(n, (dot(n, sub(a, centre)) < 0.f ? -1.f : 1.f) / len);
    }
};
} // namespace

float raise_waist(CasPartGeometry& pants, const CasPartGeometry& reference) {
    // the middle of the front and of the back, where the shirt over it rides highest
    const auto edges = [](const CasPartGeometry& g) {
        std::array<float, 2> top{-1e9f, -1e9f};
        for (const auto& v : g.model.vertices)
            if (std::abs(v.position[0]) < 0.08f && std::abs(v.position[2]) > 0.02f) top[v.position[2] > 0.f ? 0 : 1] = std::max(top[v.position[2] > 0.f ? 0 : 1], v.position[1]);
        return top;
    };
    const auto have = edges(pants), want = edges(reference);
    const float up = std::max(want[0] - have[0], want[1] - have[1]);
    if (!(up > 0.01f && up < 0.2f)) return 0.f;
    float top = -1e9f;
    for (const auto& v : pants.model.vertices) top = std::max(top, v.position[1]);
    const float reach = std::max(0.15f, up * 3.f); // the cloth under the waist stretched over this much
    for (auto& v : pants.model.vertices) {
        const float t = std::clamp((v.position[1] - (top - reach)) / reach, 0.f, 1.f);
        v.position[1] += up * t * t * (3.f - 2.f * t);
    }
    return up;
}

std::size_t hem_over_shoes(CasPartGeometry& pants, const CasPartGeometry& shoes) {
    // each shoe seen from above: how far it reaches from its ankle's middle, by direction, up to each height
    constexpr int around = 24, levels = 16;
    constexpr float step = 0.01f, room = 0.004f, pi = 3.14159265f;
    std::size_t moved = 0;
    for (const float side : {-1.f, 1.f}) {
        float low = 1e9f, high = -1e9f;
        for (const auto& v : shoes.model.vertices)
            if (v.position[0] * side > 0.f) low = std::min(low, v.position[1]), high = std::max(high, v.position[1]);
        if (high <= low) continue;
        // the leg over the shoe: its middle at the shoe's top
        V3 leg{};
        std::size_t points = 0;
        for (const auto& v : pants.model.vertices)
            if (v.position[0] * side > 0.f && std::abs(v.position[1] - high) < 0.04f) leg[0] += v.position[0], leg[2] += v.position[2], ++points;
        if (!points) continue;
        leg = mul(leg, 1.f / static_cast<float>(points));
        const auto cell = [&](float x, float z) { return (static_cast<int>(std::floor((std::atan2(z - leg[2], x - leg[0]) + pi) / (2.f * pi) * around)) % around + around) % around; };
        const auto level = [&](float y) { return std::clamp(static_cast<int>((y - low) / step), 0, levels - 1); };
        std::vector<float> reach(static_cast<std::size_t>(around * levels), 0.f);
        for (const auto& v : shoes.model.vertices)
            if (v.position[0] * side > 0.f) {
                auto& r = reach[static_cast<std::size_t>(level(v.position[1]) * around + cell(v.position[0], v.position[2]))];
                r = std::max(r, std::hypot(v.position[0] - leg[0], v.position[2] - leg[2]));
            }
        for (auto& v : pants.model.vertices) {
            if (v.position[0] * side <= 0.f || v.position[1] < low - 0.01f || v.position[1] > high) continue;
            const float r = std::hypot(v.position[0] - leg[0], v.position[2] - leg[2]);
            if (r < 0.01f) continue;
            // the heel's side only: over the instep the hem lies on the shoe, and the toe stands out of it
            if (v.position[2] - leg[2] > 0.02f) continue;
            const int c = cell(v.position[0], v.position[2]), l = level(v.position[1]);
            float want = 0.f;
            for (int dl = -1; dl <= 1; ++dl)
                for (int dc = -1; dc <= 1; ++dc)
                    if (l + dl >= 0 && l + dl < levels) want = std::max(want, reach[static_cast<std::size_t>((l + dl) * around + (c + dc + around) % around)]);
            want += room;
            if (want <= r || want > r + 0.05f) continue;
            v.position[0] = leg[0] + (v.position[0] - leg[0]) * want / r;
            v.position[2] = leg[2] + (v.position[2] - leg[2]) * want / r;
            ++moved;
        }
    }
    return moved;
}

// ==== waists ==== (2026-12-24)
namespace {
// A garment's outside round the body: by direction (3 degrees) and height (4 mm), how far it reaches from the line x = 0, z = `mid`
struct Shell {
    static constexpr int turns = 120;
    static constexpr float step = 0.004f;
    float mid = 0.f, low = 0.f;
    int levels = 0;
    std::vector<float> r;   // 0: nothing there
    std::array<int, turns> top{}; // each direction's highest level with something, -1: none
    int turn(const V3& p) const { return static_cast<int>(std::floor((std::atan2(p[0], p[2] - mid) / 6.2831853f + 1.f) * turns)) % turns; }
    float& at(int a, int l) { return r[static_cast<std::size_t>(l * turns + (a + turns) % turns)]; }
    float at(int a, int l) const { return r[static_cast<std::size_t>(l * turns + (a + turns) % turns)]; }
    static constexpr std::uint32_t none = 0xFFFFFFFFu;
    struct Spot { std::uint32_t triangle = none; float b = 0.f, c = 0.f; }; // where on the garment (its triangle's first index, the shares of its 2nd and 3rd corner)
    // the outermost layer of what faces out; `skip`: points left out (arms); `spots`: what each reach came from
    Shell(const std::vector<V3>& v, const std::vector<std::uint32_t>& ix, float mid_z, float from, float to, const std::vector<char>* skip = nullptr, std::vector<Spot>* spots = nullptr)
        : mid(mid_z), low(from), levels(std::max(1, static_cast<int>(std::ceil((to - from) / step)))) {
        r.assign(static_cast<std::size_t>(levels * turns), 0.f);
        if (spots) spots->assign(r.size(), {});
        for (std::size_t t = 0; t + 2 < ix.size(); t += 3) {
            const V3 &a = v[ix[t]], &b = v[ix[t + 1]], &c = v[ix[t + 2]];
            if (std::max({a[1], b[1], c[1]}) < from || std::min({a[1], b[1], c[1]}) > to) continue;
            if (skip && ((*skip)[ix[t]] || (*skip)[ix[t + 1]] || (*skip)[ix[t + 2]])) continue;
            const V3 ab = sub(b, a), ac = sub(c, a), n = cross(ab, ac), m = mul(add(add(a, b), c), 1.f / 3.f);
            if (n[0] * m[0] + n[2] * (m[2] - mid) <= 0.f) continue;
            const V3 bc = sub(c, b);
            const int k = std::clamp(static_cast<int>(std::ceil(std::sqrt(std::max({dot(ab, ab), dot(ac, ac), dot(bc, bc)})) / 0.0025f)), 1, 80);
            for (int i = 0; i <= k; ++i)
                for (int j = 0; i + j <= k; ++j) {
                    const V3 p = add(a, add(mul(ab, static_cast<float>(i) / static_cast<float>(k)), mul(ac, static_cast<float>(j) / static_cast<float>(k))));
                    const int l = static_cast<int>(std::floor((p[1] - low) / step));
                    if (l < 0 || l >= levels) continue;
                    const float reach = std::hypot(p[0], p[2] - mid);
                    const auto cell = static_cast<std::size_t>(l * turns + turn(p));
                    if (reach <= r[cell]) continue;
                    r[cell] = reach;
                    if (spots) (*spots)[cell] = {static_cast<std::uint32_t>(t), static_cast<float>(i) / static_cast<float>(k), static_cast<float>(j) / static_cast<float>(k)};
                }
        }
        for (int a = 0; a < turns; ++a) {
            int before = -1;
            for (int l = 0; l < levels; ++l) {
                if (at(a, l) <= 0.f) continue;
                for (int k = before + 1; before >= 0 && k < l; ++k) // a gap between two covered heights
                    at(a, k) = at(a, before) + (at(a, l) - at(a, before)) * static_cast<float>(k - before) / static_cast<float>(l - before);
                before = l;
            }
            top[static_cast<std::size_t>(a)] = before;
        }
    }
    float height(int a) const { return low + step * static_cast<float>(top[static_cast<std::size_t>((a + turns) % turns)] + 1); } // of its upper edge there
    // evened out (each spot the mean of the least round it: never past what is there), so what is fitted to it runs smooth. `slant`: by the
    // middle of two spots as far to either side, so a waist that is wider at the side than in front does not count as uneven
    void even_out(bool slant = false) {
        auto least_of = r, mean_of = r;
        const auto pass = [&](const std::vector<float>& from, std::vector<float>& to, bool mean) {
            for (int l = 0; l < levels; ++l)
                for (int a = 0; a < turns; ++a) {
                    float x = 0.f, n = 0.f;
                    for (int d = slant ? 0 : -2; d <= 2; ++d)
                        if (const float y = beside(from, a, l, d, slant); y > 0.f) x = mean ? x + y : (n == 0.f ? y : std::min(x, y)), n += 1.f;
                    if (at(a, l) > 0.f) to[static_cast<std::size_t>(l * turns + a)] = mean ? x / n : x;
                }
        };
        pass(r, least_of, false);
        pass(least_of, mean_of, true);
        r = std::move(mean_of);
    }
    static float beside(const std::vector<float>& from, int a, int l, int d, bool both) {
        const auto one = [&](int b) { return from[static_cast<std::size_t>(l * turns + (b + turns) % turns)]; };
        const float x = one(a + d), y = both ? one(a - d) : x;
        return x > 0.f && y > 0.f ? 0.5f * (x + y) : 0.f;
    }
    // the least it reaches round that spot (3 directions x 3 heights), 0: nothing there
    float least(int a, int l, bool slant = false) const {
        float out = 0.f;
        for (int da = slant ? 0 : -1; da <= 1; ++da)
            for (int dl = -1; dl <= 1; ++dl)
                if (l + dl >= 0 && l + dl < levels)
                    if (const float x = beside(r, a, l + dl, da, slant); x > 0.f && (out <= 0.f || x < out)) out = x;
        return out;
    }
};
// The middle (z) and the upper edge of a pair of trousers' waist
std::array<float, 2> waist_of(const CasPartGeometry& pants) {
    float high = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for (const auto& v : pants.model.vertices) high = std::max(high, v.position[1]);
    for (const auto& v : pants.model.vertices)
        if (v.position[1] > high - 0.10f) z0 = std::min(z0, v.position[2]), z1 = std::max(z1, v.position[2]);
    return {0.5f * (z0 + z1), high};
}
// A new point between three of a part's points, by their shares (every array of the part grows by one)
std::uint32_t between(CasPartGeometry& g, const std::array<std::uint32_t, 3>& from, const std::array<float, 3>& share) {
    auto& m = g.model;
    const auto mean = [&](const auto& of, int n, float* out) {
        for (int k = 0; k < n; ++k) { out[k] = 0.f; for (std::size_t f = 0; f < 3; ++f) out[k] += share[f] * of(from[f])[k]; }
    };
    auto v = m.vertices[from[0]];
    mean([&](std::uint32_t i) { return m.vertices[i].position; }, 3, v.position);
    mean([&](std::uint32_t i) { return m.vertices[i].uv; }, 2, v.uv);
    mean([&](std::uint32_t i) { return m.vertices[i].lightmap_uv; }, 2, v.lightmap_uv);
    V3 t{}, b{}; // (the wire frame: the tangent in `normal`, the binormal in `decal_uv` and the last four bytes)
    for (std::size_t f = 0; f < 3; ++f) {
        const auto& x = m.vertices[from[f]];
        float bz;
        std::memcpy(&bz, x.tangent_frame, sizeof bz);
        t = add(t, mul(V3{x.normal[0], x.normal[1], x.normal[2]}, share[f]));
        b = add(b, mul(V3{x.decal_uv[0], x.decal_uv[1], bz}, share[f]));
    }
    for (auto* x : {&t, &b}) if (const float n = std::sqrt(dot(*x, *x)); n > 1e-6f) *x = mul(*x, 1.f / n);
    for (std::size_t k = 0; k < 3; ++k) v.normal[k] = t[k];
    v.decal_uv[0] = b[0];
    v.decal_uv[1] = b[1];
    std::memcpy(v.tangent_frame, &b[2], sizeof(float));
    m.vertices.push_back(v);
    if (auto& s = m.skin; s && s->joints.size() + 1 == m.vertices.size() && s->weights.size() + 1 == m.vertices.size()) {
        std::array<std::pair<float, std::uint8_t>, 12> mix{};
        std::size_t n = 0;
        for (std::size_t f = 0; f < 3; ++f)
            for (std::size_t k = 0; k < 4; ++k) {
                const float x = share[f] * s->weights[from[f]][k];
                if (x <= 0.f) continue;
                const auto joint = s->joints[from[f]][k];
                const auto end = mix.begin() + static_cast<std::ptrdiff_t>(n);
                if (const auto had = std::find_if(mix.begin(), end, [&](const auto& y) { return y.second == joint; }); had != end) had->first += x;
                else mix[n++] = {x, joint};
            }
        std::sort(mix.begin(), mix.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        const float sum = mix[0].first + mix[1].first + mix[2].first + mix[3].first;
        std::array<std::uint8_t, 4> joints{};
        std::array<float, 4> weights{};
        for (std::size_t k = 0; k < 4; ++k) joints[k] = mix[k].second, weights[k] = sum > 0.f ? mix[k].first / sum : 0.f;
        s->joints.push_back(joints);
        s->weights.push_back(weights);
    }
    for (auto& target : g.morphs)
        if (target.position.size() + 1 == m.vertices.size()) {
            std::array<float, 3> d{};
            mean([&](std::uint32_t i) { return target.position[i].data(); }, 3, d.data());
            target.position.push_back(d);
        }
    if (g.coord_index.size() + 1 == m.vertices.size()) g.coord_index.push_back(-1);
    if (g.authored_normal.size() + 1 == m.vertices.size()) {
        std::array<float, 3> d{};
        mean([&](std::uint32_t i) { return g.authored_normal[i].data(); }, 3, d.data());
        g.authored_normal.push_back(d);
    }
    return static_cast<std::uint32_t>(m.vertices.size() - 1);
}
// The points of a part that hang on the arms (more than half their weight), not on the body
std::vector<char> arm_points(const CasPartGeometry& g) {
    const auto& m = g.model;
    std::vector<char> arm(m.vertices.size(), 0);
    if (!m.skin || m.skin->joints.size() != arm.size() || m.skin->weights.size() != arm.size()) return arm;
    std::vector<char> joint(m.skin->joint_names.size(), 0);
    for (std::size_t j = 0; j < joint.size(); ++j) {
        std::string n = m.skin->joint_names[j];
        for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        joint[j] = n.find("ARM") != std::string::npos || n.find("HAND") != std::string::npos;
    }
    for (std::size_t i = 0; i < arm.size(); ++i) {
        float w = 0.f;
        for (std::size_t k = 0; k < 4; ++k)
            if (const auto j = m.skin->joints[i][k]; j < joint.size() && joint[j]) w += m.skin->weights[i][k];
        arm[i] = w > 0.5f;
    }
    return arm;
}
// The body-shape ends corrected as fit_garment does: `base` the new points, `end` the points wanted at that end, `own` the part's offsets there
void correct_end(CasPartGeometry& g, const std::vector<V3>& base, const std::vector<V3>& end, const std::vector<V3>& own, const char* name) {
    CasMorphTarget t{name, {}};
    bool any = false;
    t.position.reserve(base.size());
    for (std::size_t v = 0; v < base.size(); ++v) {
        const V3 d = sub(sub(end[v], base[v]), own[v]);
        any = any || std::abs(d[0]) + std::abs(d[1]) + std::abs(d[2]) > 1e-5f;
        t.position.push_back(d);
    }
    if (any) g.morphs.push_back(std::move(t));
}
// A part's lower open edge (edges of one triangle, by position, the part above them) lengthened straight down in rings, each point to the
// height `to` gives for it (nullopt: left as it is), its picture mirrored at the edge
template <typename To> void lengthen(CasPartGeometry& g, const To& to) {
    auto& m = g.model;
    const auto place = weld(positions_of(g)).group_of;
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> uses;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3)
        for (std::size_t k = 0; k < 3; ++k) ++uses[std::minmax(place[m.indices[t + k]], place[m.indices[t + (k + 1) % 3]])];
    const auto at = [&](std::uint32_t i) { return V3{m.vertices[i].position[0], m.vertices[i].position[1], m.vertices[i].position[2]}; };
    struct Edge { std::uint32_t a, b, over; };
    std::vector<Edge> rim;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3)
        for (std::size_t k = 0; k < 3; ++k) {
            const auto a = m.indices[t + k], b = m.indices[t + (k + 1) % 3], c = m.indices[t + (k + 2) % 3];
            if (uses[std::minmax(place[a], place[b])] == 1 && at(c)[1] > 0.5f * (at(a)[1] + at(b)[1]) && to(at(a)) && to(at(b))) rim.push_back({a, b, c});
        }
    constexpr int rings = 9;
    std::map<std::uint32_t, std::vector<std::uint32_t>> strands; // under each point of the edge, from it down
    const auto strand = [&](std::uint32_t i, std::uint32_t over) -> const std::vector<std::uint32_t>& {
        auto& s = strands[i];
        if (!s.empty()) return s;
        s.push_back(i);
        const auto start = m.vertices[i], up = m.vertices[over];
        const float rise = std::max(0.004f, up.position[1] - start.position[1]), end = *to(at(i));
        for (int k = 1; k <= rings; ++k) {
            const float down = (start.position[1] - end) * static_cast<float>(k) / static_cast<float>(rings), off = std::fmod(down, 0.024f), back = std::min(off, 0.024f - off) / rise; // (to and fro over its lowest 12 mm: further up is the navel)
            const auto n = between(g, {i, i, i}, {1.f, 0.f, 0.f});
            auto& v = m.vertices[n];
            v.position[1] = start.position[1] - down;
            for (int c = 0; c < 2; ++c) {
                v.uv[c] = start.uv[c] + (up.uv[c] - start.uv[c]) * back;
            }
            // (its second picture, the tattoos', goes straight on: mirrored, one over the belly's edge came again upside down; empty for the next 28 mm)
            v.lightmap_uv[0] = start.lightmap_uv[0];
            v.lightmap_uv[1] = start.lightmap_uv[1] + (start.lightmap_uv[1] - up.lightmap_uv[1]) * std::min(down, 0.028f) / rise;
            s.push_back(n);
        }
        return s;
    };
    for (const auto& e : rim) {
        const auto a = strand(e.a, e.over), b = strand(e.b, e.over);
        for (std::size_t k = 0; k + 1 < a.size(); ++k) m.indices.insert(m.indices.end(), {b[k], a[k], a[k + 1], b[k], a[k + 1], b[k + 1]});
    }
}
} // namespace

namespace {
// whether a part (its arms left out) goes round the body between two heights over the trousers' upper edge
bool rounds(const CasPartGeometry& arms, const CasPartGeometry& pants, float from, float to) {
    if (arms.model.indices.empty() || pants.model.vertices.empty()) return false;
    const auto [mid, high] = waist_of(pants);
    const auto arm = arm_points(arms);
    const Shell skin(positions_of(arms), arms.model.indices, mid, high + from, high + to, &arm);
    return std::count_if(skin.top.begin(), skin.top.end(), [](int l) { return l >= 0; }) > Shell::turns * 3 / 4;
}
} // namespace
bool has_belly(const CasPartGeometry& arms, const CasPartGeometry& pants) { return rounds(arms, pants, -0.03f, 0.10f); }
bool covers_waist(const CasPartGeometry& top, const CasPartGeometry& pants) { return rounds(top, pants, -0.06f, -0.02f); }

std::size_t widen_waist(CasPartGeometry& pants, const CasPartGeometry& torso) {
    constexpr float slack = 0.002f, most = 0.03f, depth = 0.12f;
    constexpr int band = 8; // (levels: their upper 3 cm)
    auto& m = pants.model;
    if (m.vertices.empty() || torso.model.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const float low = high - 0.20f;
    const auto offset = [](std::vector<V3> p, const std::vector<V3>& by) { for (std::size_t i = 0; i < p.size(); ++i) p[i] = add(p[i], by[i]); return p; };
    const auto round = [](int a) { return static_cast<std::size_t>((a + Shell::turns) % Shell::turns); };
    const auto arm = arm_points(torso);
    std::size_t moved = 0;
    const auto widened = [&](std::vector<V3> at, const std::vector<V3>& body) {
        const Shell waist(at, m.indices, mid, low, high + 0.004f), skin(body, torso.model.indices, mid, low, high + 0.004f, &arm); // (a torso that ends over their edge, on its own game's body, asks for nothing)
        std::array<float, Shell::turns> need{}, wide{}, by{};
        for (int a = 0; a < Shell::turns; ++a)
            for (int l = waist.top[round(a)]; l >= 0 && l > waist.top[round(a)] - band; --l) {
                const float r = waist.at(a, l), out = skin.at(a, l) - r;
                if (r > 0.f && out > slack) need[round(a)] = std::max(need[round(a)], std::min(most, out));
            }
        for (int a = 0; a < Shell::turns; ++a) for (int d = -2; d <= 2; ++d) wide[round(a)] = std::max(wide[round(a)], need[round(a + d)]);
        for (int a = 0; a < Shell::turns; ++a) for (int d = -5; d <= 5; ++d) by[round(a)] += wide[round(a + d)] / 11.f;
        for (auto& p : at) {
            const int a = waist.turn(p);
            const float reach = std::hypot(p[0], p[2] - mid);
            if (waist.top[static_cast<std::size_t>(a)] < 0 || reach < 0.05f) continue;
            const float t = std::clamp((p[1] - waist.height(a)) / depth + 1.f, 0.f, 1.f), x = by[static_cast<std::size_t>(a)] * t * t * (3.f - 2.f * t);
            if (x < 0.0002f) continue;
            p[0] *= (reach + x) / reach;
            p[2] = mid + (p[2] - mid) * (reach + x) / reach;
            ++moved;
        }
        return at;
    };
    const auto at = positions_of(pants), body = positions_of(torso);
    const auto fat = shape_offsets(pants, true), thin = shape_offsets(pants, false);
    const auto base = widened(at, body), fat_end = widened(offset(at, fat), offset(body, shape_offsets(torso, true))), thin_end = widened(offset(at, thin), offset(body, shape_offsets(torso, false)));
    for (std::size_t i = 0; i < base.size(); ++i) for (std::size_t k = 0; k < 3; ++k) m.vertices[i].position[k] = base[i][k];
    correct_end(pants, base, fat_end, fat, "fat_wide");
    correct_end(pants, base, thin_end, thin, "thin_wide");
    return moved;
}

std::size_t tuck_torso(CasPartGeometry& torso, const CasPartGeometry& pants) {
    constexpr float room = 0.0035f, ease = 0.06f, depth = 0.10f, bend = 0.045f, fine = 0.013f, wide = 0.24f;
    if (torso.model.vertices.empty() || pants.model.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const float low = high - 0.20f;
    const auto pants_at = positions_of(pants);
    const auto& pants_ix = pants.model.indices;
    Shell waist(pants_at, pants_ix, mid, low, high + 0.004f);
    if (std::none_of(waist.top.begin(), waist.top.end(), [](int l) { return l >= 0; })) return 0;
    waist.even_out(true);
    auto& m = torso.model;
    const auto near_body = [&](const SkateVertex& v) { return std::hypot(v.position[0], v.position[2] - mid) < wide; };
    // its long edges near the waist split (one rule for both sides of an edge and of a texture seam: no crack opens)
    const std::size_t before = m.vertices.size();
    for (int round = 0; round < 4; ++round) {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> halves;
        std::vector<std::uint32_t> out;
        out.reserve(m.indices.size() * 2);
        const auto half = [&](std::uint32_t i, std::uint32_t j) -> std::optional<std::uint32_t> {
            const auto &a = m.vertices[i], &b = m.vertices[j];
            const V3 d{a.position[0] - b.position[0], a.position[1] - b.position[1], a.position[2] - b.position[2]};
            if (std::min(a.position[1], b.position[1]) > high + ease || dot(d, d) <= fine * fine || !near_body(a) || !near_body(b)) return std::nullopt;
            const auto key = std::minmax(i, j);
            if (const auto it = halves.find(key); it != halves.end()) return it->second;
            const auto v = between(torso, {key.first, key.second, key.first}, {0.5f, 0.5f, 0.f});
            halves.emplace(key, v);
            return v;
        };
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            std::array<std::uint32_t, 3> p{m.indices[t], m.indices[t + 1], m.indices[t + 2]};
            std::array<std::optional<std::uint32_t>, 3> h{half(p[0], p[1]), half(p[1], p[2]), half(p[2], p[0])};
            const int n = (h[0] ? 1 : 0) + (h[1] ? 1 : 0) + (h[2] ? 1 : 0);
            // turned so that with one half it is the first edge's, with two the last edge has none
            while ((n == 1 && !h[0]) || (n == 2 && h[2])) std::rotate(p.begin(), p.begin() + 1, p.end()), std::rotate(h.begin(), h.begin() + 1, h.end());
            if (n == 0) out.insert(out.end(), {p[0], p[1], p[2]});
            else if (n == 1) out.insert(out.end(), {p[0], *h[0], p[2], *h[0], p[1], p[2]});
            else if (n == 2) out.insert(out.end(), {*h[0], p[1], *h[1], p[0], *h[0], *h[1], p[0], *h[1], p[2]});
            else out.insert(out.end(), {p[0], *h[0], *h[2], *h[0], p[1], *h[1], *h[2], *h[1], p[2], *h[0], *h[1], *h[2]});
        }
        const bool done = halves.empty();
        m.indices = std::move(out);
        if (done) break;
    }
    // its lower edge lengthened down into the trousers
    lengthen(torso, [&](const V3& p) -> std::optional<float> {
        if (std::hypot(p[0], p[2] - mid) >= wide || p[1] > high + 0.10f) return std::nullopt;
        const int a = waist.turn(p);
        return std::min(p[1], waist.top[static_cast<std::size_t>(a)] >= 0 ? waist.height(a) : p[1]) - depth;
    });
    // kept inside the trousers: under their upper edge `room` inside them, above it easing back to its own shape
    auto apart = arm_points(torso); // (and what is no part of the body there: judged at the base shape, a fat one reaches further)
    for (std::size_t i = 0; i < apart.size(); ++i) apart[i] = apart[i] || !near_body(m.vertices[i]);
    const auto tucked = [&](std::vector<V3> at, const Shell& in) {
        for (std::size_t i = 0; i < at.size(); ++i) {
            auto& p = at[i];
            const float reach = std::hypot(p[0], p[2] - in.mid);
            if (apart[i] || reach < 0.01f) continue;
            const int a = in.turn(p), top = in.top[static_cast<std::size_t>(a)];
            if (top < 0) continue;
            const float over = p[1] - in.height(a);
            if (over > ease) continue;
            const int level = std::clamp(static_cast<int>((p[1] - in.low) / Shell::step), 0, top);
            const float turn = (std::atan2(p[0], p[2] - in.mid) / 6.2831853f + 1.f) * Shell::turns - 0.5f, part = turn - std::floor(turn);
            const int b = static_cast<int>(std::floor(turn));
            const float one = in.least(b, level, true), two = in.least(b + 1, level, true), limit = one <= 0.f ? two : two <= 0.f ? one : one + (two - one) * part;
            if (limit <= 0.f) continue;
            // (further in the further down: bent at the lap, the skin right behind the waistband came through it. Hardly at first: straight in from their
            // edge, one looked past it into them from above)
            const float in_by = over > -0.03f ? 25.f * over * over : std::min(-1.5f * over - 0.0225f, 0.045f);
            float to = std::max(0.02f, limit - room + (over > 0.f ? 0.8f * over : -in_by));
            if (to >= reach) continue;
            if (over > 0.f) { const float t = over / ease; to += (reach - to) * t * t * (3.f - 2.f * t); } // (its own shape again at `ease`: no ledge round a belly)
            p[0] *= to / reach;
            p[2] = in.mid + (p[2] - in.mid) * to / reach;
        }
        return at;
    };
    const auto offset = [](std::vector<V3> at, const std::vector<V3>& by) { for (std::size_t i = 0; i < at.size(); ++i) at[i] = add(at[i], by[i]); return at; };
    const auto at = positions_of(torso);
    const auto base = tucked(at, waist);
    const auto fat = shape_offsets(torso, true), thin = shape_offsets(torso, false);
    Shell fat_waist(offset(pants_at, shape_offsets(pants, true)), pants_ix, mid, low, high + 0.03f), thin_waist(offset(pants_at, shape_offsets(pants, false)), pants_ix, mid, low, high + 0.03f);
    fat_waist.even_out(true);
    thin_waist.even_out(true);
    const auto fat_end = tucked(offset(at, fat), fat_waist), thin_end = tucked(offset(at, thin), thin_waist);
    for (std::size_t i = 0; i < base.size(); ++i) for (std::size_t k = 0; k < 3; ++k) m.vertices[i].position[k] = base[i][k];
    correct_end(torso, base, fat_end, fat, "fat_fit");
    correct_end(torso, base, thin_end, thin, "thin_fit");
    // and it moves with the waistband round it
    CasPartGeometry band = pants;
    band.model.indices.clear();
    for (std::size_t t = 0; t + 2 < pants_ix.size(); t += 3)
        if (std::max({pants_at[pants_ix[t]][1], pants_at[pants_ix[t + 1]][1], pants_at[pants_ix[t + 2]][1]}) > high - 0.14f) band.model.indices.insert(band.model.indices.end(), {pants_ix[t], pants_ix[t + 1], pants_ix[t + 2]});
    const std::array<const CasPartGeometry*, 1> body{&band};
    // (all of it below their edge, however far in: left partly on the spine, the belly came out through the fly in a crouch. Above it less and less over
    // 4.5 cm: over 15 the belly caved in over the waistband in a crouch, where on Skate 3's own trousers it hangs over it)
    std::vector<float> with(m.vertices.size(), 0.f);
    for (std::size_t i = 0; i < with.size(); ++i) {
        const int a = waist.turn(base[i]);
        if (apart[i] || waist.top[static_cast<std::size_t>(a)] < 0) continue;
        float edge = 0.f, n = 0.f; // (evened out: it goes up and down in steps)
        for (int d = -2; d <= 2; ++d)
            if (waist.top[static_cast<std::size_t>((a + d + Shell::turns) % Shell::turns)] >= 0) edge += waist.height(a + d), n += 1.f;
        const float t = base[i][1] < waist.height(a) ? 1.f : std::clamp(1.f - (base[i][1] - edge / n) / bend, 0.f, 1.f);
        with[i] = t * t * (3.f - 2.f * t);
    }
    transfer_skin_weights(torso, body, 0.30f, 0.40f, [&](std::size_t i) { return with[i]; });
    return m.vertices.size() - before;
}

std::size_t close_hem(CasPartGeometry& top, const CasPartGeometry& pants) {
    constexpr float room = 0.004f, depth = 0.05f, overlap = 0.008f, most = 0.10f;
    if (top.model.vertices.empty() || pants.model.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const float low = high - 0.16f;
    Shell waist(positions_of(pants), pants.model.indices, mid, low, high + 0.004f);
    waist.even_out();
    const auto arm = arm_points(top);
    std::vector<Shell::Spot> spots;
    const Shell cover(positions_of(top), top.model.indices, mid, low, high + 0.24f, &arm, &spots);
    std::array<int, Shell::turns> hem{};
    std::array<char, Shell::turns> open{};
    for (int a = 0; a < Shell::turns; ++a) {
        auto& h = hem[static_cast<std::size_t>(a)] = -1;
        for (int l = 0; l < cover.levels && h < 0; ++l) if (spots[static_cast<std::size_t>(l * Shell::turns + a)].triangle != Shell::none) h = l;
        if (h < 0 || waist.top[static_cast<std::size_t>(a)] < 0) continue;
        const float over = low + Shell::step * static_cast<float>(h) - waist.height(a);
        open[static_cast<std::size_t>(a)] = over > -overlap && over < most;
    }
    // (36 degrees of it at least: an open jacket's front edges are no hem, slivers of cloth hung from them)
    for (int a = 0; a < Shell::turns; ++a) {
        const auto is = [&](int i) -> char& { return open[static_cast<std::size_t>((i + Shell::turns) % Shell::turns)]; };
        if (!is(a) || is(a - 1)) continue;
        int run = 1;
        while (run < Shell::turns && is(a + run)) ++run;
        if (run < 12) for (int k = 0; k < run; ++k) is(a + k) = 0;
    }
    if (std::none_of(open.begin(), open.end(), [](char x) { return x; })) return 0;
    // a strip of its own, taken from the cloth over the hem as a mirror shows it, from just inside the hem over the waistband's edge down into it
    CasPartGeometry strip = top;
    auto& m = strip.model;
    m.indices.clear();
    const std::size_t first = m.vertices.size();
    constexpr int rings = 8;
    std::array<std::uint32_t, Shell::turns> column{};
    std::array<char, Shell::turns> made{};
    for (int a = 0; a < Shell::turns; ++a) {
        const auto near_open = [&](int d) { return open[static_cast<std::size_t>((a + d + Shell::turns) % Shell::turns)] != 0; };
        const int h = hem[static_cast<std::size_t>(a)];
        if (h < 0 || waist.top[static_cast<std::size_t>(a)] < 0 || !(near_open(-1) || near_open(0) || near_open(1))) continue;
        made[static_cast<std::size_t>(a)] = 1;
        column[static_cast<std::size_t>(a)] = static_cast<std::uint32_t>(m.vertices.size());
        const float from = low + Shell::step * (static_cast<float>(h) + 3.5f), edge = waist.height(a), to = std::min(from, edge) - depth;
        const float start = std::min(cover.least(a, h), cover.least(a, std::min(h + 2, cover.levels - 1))) - 0.0015f, w = (static_cast<float>(a) + 0.5f) / static_cast<float>(Shell::turns) * 6.2831853f;
        for (int k = 0; k <= rings; ++k) {
            const float y = from + (to - from) * static_cast<float>(k) / static_cast<float>(rings);
            int l = h + static_cast<int>((from - y) / Shell::step);
            while (l > h && (l >= cover.levels || spots[static_cast<std::size_t>(l * Shell::turns + a)].triangle == Shell::none)) --l;
            const auto& spot = spots[static_cast<std::size_t>(l * Shell::turns + a)];
            const auto n = between(strip, {top.model.indices[spot.triangle], top.model.indices[spot.triangle + 1], top.model.indices[spot.triangle + 2]}, {1.f - spot.b - spot.c, spot.b, spot.c});
            const float inside = waist.least(a, std::clamp(static_cast<int>((y - low) / Shell::step), 0, waist.top[static_cast<std::size_t>(a)])) - room;
            const float reach = y <= edge || from <= edge ? std::min(start, inside) : std::min(start, inside + (start - inside) * (y - edge) / (from - edge));
            auto& p = m.vertices[n].position;
            p[0] = std::sin(w) * reach;
            p[1] = y;
            p[2] = mid + std::cos(w) * reach;
        }
    }
    for (int a = 0; a < Shell::turns; ++a) {
        const int b = (a + 1) % Shell::turns;
        if (!made[static_cast<std::size_t>(a)] || !made[static_cast<std::size_t>(b)]) continue;
        for (int k = 0; k < rings; ++k) {
            const auto x = column[static_cast<std::size_t>(a)] + static_cast<std::uint32_t>(k), y = column[static_cast<std::size_t>(b)] + static_cast<std::uint32_t>(k);
            m.indices.insert(m.indices.end(), {x, x + 1, y, y, x + 1, y + 1}); // (a to b runs to the skater's left at the front: facing out)
        }
    }
    // and inside them at each end of Body Shape (its cloth swells as the top does, more or less than they do)
    const auto at = positions_of(strip), pants_at = positions_of(pants);
    for (const bool fat : {true, false}) {
        const auto own = shape_offsets(strip, fat), theirs = shape_offsets(pants, fat);
        auto worn = pants_at, end = at;
        for (std::size_t i = 0; i < worn.size(); ++i) worn[i] = add(worn[i], theirs[i]);
        Shell in(worn, pants.model.indices, mid, low, high + 0.03f);
        in.even_out();
        for (std::size_t i = 0; i < end.size(); ++i) {
            auto& p = end[i];
            p = add(p, own[i]);
            if (i < first) continue;
            const float reach = std::hypot(p[0], p[2] - mid);
            const int a = in.turn(p), t = in.top[static_cast<std::size_t>(a)];
            if (t < 0 || reach < 0.01f || (p[1] >= in.height(a) && at[i][1] >= waist.height(waist.turn(at[i])))) continue; // (over the edge at both shapes; at one only, it is under it half way)
            const float to = in.least(a, std::clamp(static_cast<int>((p[1] - low) / Shell::step), 0, t)) - room;
            p[0] *= to / reach;
            p[2] = mid + (p[2] - mid) * to / reach;
        }
        correct_end(strip, at, end, own, fat ? "fat_fit" : "thin_fit");
    }
    // its lower end moves with the trousers, the top's own points stay as they are
    const std::array<const CasPartGeometry*, 1> body{&pants};
    transfer_skin_weights(strip, body, 0.010f, 0.035f, [&](std::size_t v) { return v < first ? 0.f : 1.f; });
    m.indices.insert(m.indices.begin(), top.model.indices.begin(), top.model.indices.end());
    top = std::move(strip);
    return top.model.vertices.size() - first;
}

CasPartGeometry swollen(const CasPartGeometry& part, float by) {
    auto out = part;
    const auto at = positions_of(part);
    const auto welded = weld(at);
    std::vector<V3> normal(welded.at.size(), V3{0.f, 0.f, 0.f});
    const auto& ix = part.model.indices;
    for (std::size_t t = 0; t + 2 < ix.size(); t += 3) {
        const V3 n = cross(sub(at[ix[t + 1]], at[ix[t]]), sub(at[ix[t + 2]], at[ix[t]])); // (its length: the larger triangles count more)
        for (std::size_t k = 0; k < 3; ++k) { auto& m = normal[welded.group_of[ix[t + k]]]; m = add(m, n); }
    }
    for (std::size_t i = 0; i < at.size(); ++i) {
        const V3& n = normal[welded.group_of[i]];
        if (const float len = std::sqrt(dot(n, n)); len > 1e-12f) for (std::size_t k = 0; k < 3; ++k) out.model.vertices[i].position[k] += n[k] / len * by;
    }
    return out;
}

std::size_t leg_weights(CasPartGeometry& shorts, const CasPartGeometry& legs) {
    if (!shorts.model.skin || !legs.model.skin) return 0;
    // a point's side by its joints: 1 left, -1 right, 0 neither
    const auto sides = [](const CasPartGeometry& g) {
        const auto& s = *g.model.skin;
        std::vector<int> joint(s.joint_names.size(), 0), out(s.joints.size(), 0);
        for (std::size_t j = 0; j < joint.size(); ++j) {
            std::string n = s.joint_names[j];
            for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            joint[j] = n.starts_with("LEFT") ? 1 : n.starts_with("RIGHT") ? -1 : 0;
        }
        for (std::size_t v = 0; v < out.size(); ++v) {
            float sum = 0.f;
            for (std::size_t k = 0; k < 4; ++k) if (s.joints[v][k] < joint.size()) sum += s.weights[v][k] * static_cast<float>(joint[s.joints[v][k]]);
            out[v] = sum > 0.2f ? 1 : sum < -0.2f ? -1 : 0;
        }
        return out;
    };
    const auto mine = sides(shorts), theirs = sides(legs);
    std::size_t changed = 0;
    for (const int side : {1, -1}) {
        CasPartGeometry leg = legs;
        leg.model.indices.clear();
        const auto& ix = legs.model.indices;
        for (std::size_t t = 0; t + 2 < ix.size(); t += 3)
            if (theirs[ix[t]] + theirs[ix[t + 1]] + theirs[ix[t + 2]] != -3 * side && theirs[ix[t]] != -side) leg.model.indices.insert(leg.model.indices.end(), {ix[t], ix[t + 1], ix[t + 2]});
        const std::array<const CasPartGeometry*, 1> body{&leg};
        changed += transfer_skin_weights(shorts, body, 0.08f, 0.14f, [&](std::size_t v) { return mine[v] == side || (mine[v] == 0 && side == 1) ? 1.f : 0.f; });
    }
    return changed;
}

std::size_t waist_weights(CasPartGeometry& pants, const CasPartGeometry& reference, bool as_waistband, float depth) {
    if (pants.model.vertices.empty() || reference.model.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const std::array<const CasPartGeometry*, 1> body{&reference};
    const auto at = positions_of(pants);
    const auto share = [&](std::size_t v) {
        const float t = std::clamp((at[v][1] - (high - depth)) / (0.5f * depth), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    };
    if (!as_waistband) return transfer_skin_weights(pants, body, 0.08f, 0.14f, share);
    // each point where the reference is a quarter as far under its own upper edge
    const auto [their_mid, their_high] = waist_of(reference);
    const Shell own(at, pants.model.indices, mid, high - 0.30f, high + 0.004f), theirs(positions_of(reference), reference.model.indices, their_mid, their_high - 0.30f, their_high + 0.004f);
    CasPartGeometry there = pants;
    for (std::size_t v = 0; v < at.size(); ++v) {
        const auto a = static_cast<std::size_t>(own.turn(at[v]));
        const float edge = own.top[a] >= 0 ? own.height(static_cast<int>(a)) : high, theirs_edge = theirs.top[a] >= 0 ? theirs.height(static_cast<int>(a)) : their_high;
        there.model.vertices[v].position[1] = theirs_edge - 0.25f * (edge - at[v][1]);
    }
    const auto changed = transfer_skin_weights(there, body, 0.08f, 0.14f, share);
    pants.model.skin = std::move(there.model.skin);
    return changed;
}

std::size_t line_waist(CasPartGeometry& pants) {
    constexpr float depth = 0.14f, floor_at = 0.08f;
    auto& m = pants.model;
    if (m.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const auto at = positions_of(pants);
    std::vector<Shell::Spot> spots;
    const Shell waist(at, m.indices, mid, high - 0.28f, high + 0.004f, nullptr, &spots);
    const auto inside = [&](std::uint32_t i) { // (of each direction's own upper edge: many slant)
        const int a = waist.turn(at[i]);
        return waist.top[static_cast<std::size_t>(a)] >= 0 && at[i][1] > waist.height(a) - depth;
    };
    std::map<std::uint32_t, std::uint32_t> copies;
    const auto copy = [&](std::uint32_t i) {
        const auto [it, fresh] = copies.emplace(i, 0);
        if (fresh) {
            it->second = between(pants, {i, i, i}, {1.f, 0.f, 0.f});
            auto& v = m.vertices[it->second];
            for (float& x : v.normal) x = -x; // (its normal is tangent x binormal)
            if (pants.coord_index.size() == m.vertices.size()) pants.coord_index.back() = pants.coord_index[i]; // it moves with the same bit of cloth
        }
        return it->second;
    };
    const std::size_t count = m.indices.size();
    for (std::size_t t = 0; t + 2 < count; t += 3) {
        const auto a = m.indices[t], b = m.indices[t + 1], c = m.indices[t + 2];
        if (inside(a) || inside(b) || inside(c)) { const std::array<std::uint32_t, 3> back{copy(a), copy(c), copy(b)}; m.indices.insert(m.indices.end(), back.begin(), back.end()); }
    }
    // and 8 cm down a floor of the same cloth across them, facing up: from straight above one looked past the belly down wide ones
    std::vector<std::uint32_t> ring;
    for (int a = 0; a < Shell::turns; a += 3) {
        int l = waist.top[static_cast<std::size_t>(a)] - static_cast<int>(floor_at / Shell::step);
        while (l > 0 && spots[static_cast<std::size_t>(l * Shell::turns + a)].triangle == Shell::none) --l;
        if (l <= 0) continue;
        const auto& s = spots[static_cast<std::size_t>(l * Shell::turns + a)];
        ring.push_back(between(pants, {m.indices[s.triangle], m.indices[s.triangle + 1], m.indices[s.triangle + 2]}, {1.f - s.b - s.c, s.b, s.c}));
        if (pants.coord_index.size() == m.vertices.size()) pants.coord_index.back() = pants.coord_index[m.indices[s.triangle]];
        auto& p = m.vertices[ring.back()].position;
        const float reach = std::hypot(p[0], p[2] - mid), to = reach > 0.02f ? (reach - 0.002f) / reach : 1.f;
        p[0] *= to;
        p[2] = mid + (p[2] - mid) * to;
    }
    if (const auto n = ring.size(); n >= 12) {
        const auto middle = between(pants, {ring[0], ring[n / 3], ring[2 * n / 3]}, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f});
        if (pants.coord_index.size() == m.vertices.size()) pants.coord_index.back() = pants.coord_index[ring[0]];
        for (std::size_t i = 0; i < n; ++i) m.indices.insert(m.indices.end(), {middle, ring[i], ring[(i + 1) % n]});
    }
    return (m.indices.size() - count) / 3;
}

std::size_t belt_on(CasPartGeometry& belt, const CasPartGeometry& pants, bool raise) {
    constexpr float room = 0.0015f, most = 0.05f, under_edge = 0.005f, as_made = 0.010f;
    auto& m = belt.model;
    const auto& ix = pants.model.indices;
    if (m.vertices.empty() || ix.empty()) return 0;
    const auto [mid, high] = waist_of(pants);
    const float low = high - 0.30f;
    const auto round = [](int a) { return static_cast<std::size_t>((a + Shell::turns) % Shell::turns); };
    const auto offset = [](std::vector<V3> p, const std::vector<V3>& by) { for (std::size_t i = 0; i < p.size(); ++i) p[i] = add(p[i], by[i]); return p; };
    using Ring = std::array<float, Shell::turns>;
    const auto even = [&](const Ring& x) { // where it is not known (0) as beside it, then the middle one of nine, then their mean
        auto full = x, middle = x, out = x;
        if (std::none_of(x.begin(), x.end(), [](float y) { return y != 0.f; })) return x;
        for (int a = 0; a < Shell::turns; ++a)
            for (int d = 1; full[round(a)] == 0.f; ++d) full[round(a)] = x[round(a - d)] != 0.f ? x[round(a - d)] : x[round(a + d)];
        for (int a = 0; a < Shell::turns; ++a) {
            std::array<float, 9> near{};
            for (int d = -4; d <= 4; ++d) near[static_cast<std::size_t>(d + 4)] = full[round(a + d)];
            std::nth_element(near.begin(), near.begin() + 4, near.end());
            middle[round(a)] = near[4];
        }
        for (int a = 0; a < Shell::turns; ++a) {
            out[round(a)] = 0.f;
            for (int d = -4; d <= 4; ++d) out[round(a)] += middle[round(a + d)] / 9.f;
        }
        return out;
    };
    const auto pants_at = positions_of(pants);
    // the waistband it belongs on: the trousers' upper edge without boxers that show over it (a piece of the mesh of its own, all round and
    // short: on Skate 1's low jeans the belt sat on the boxers)
    std::vector<std::uint32_t> piece(pants_at.size());
    for (std::uint32_t i = 0; i < piece.size(); ++i) piece[i] = i;
    const auto root = [&](std::uint32_t i) { while (piece[i] != i) i = piece[i] = piece[piece[i]]; return i; };
    for (std::size_t t = 0; t + 2 < ix.size(); t += 3) piece[root(ix[t])] = root(ix[t + 1]), piece[root(ix[t + 1])] = root(ix[t + 2]);
    struct Piece { float low = 1e9f, high = -1e9f; std::set<int> round; };
    std::map<std::uint32_t, Piece> pieces;
    for (const auto i : ix) {
        auto& p = pieces[root(i)];
        p.low = std::min(p.low, pants_at[i][1]);
        p.high = std::max(p.high, pants_at[i][1]);
        p.round.insert(static_cast<int>(std::floor((std::atan2(pants_at[i][0], pants_at[i][2] - mid) / 6.2831853f + 1.f) * 12.f)) % 12);
    }
    std::vector<std::uint32_t> cloth;
    for (std::size_t t = 0; t + 2 < ix.size(); t += 3)
        if (const auto& p = pieces[root(ix[t])]; !(p.high > high - 0.03f && p.low > high - 0.16f && p.round.size() >= 9)) cloth.insert(cloth.end(), {ix[t], ix[t + 1], ix[t + 2]});
    Shell own(pants_at, cloth.empty() ? ix : cloth, mid, low, high + 0.03f);
    own.even_out(); // (without the belt loops, which it runs through)
    const auto at = positions_of(belt);
    Ring edge{}, top{}, up{};
    for (int a = 0; a < Shell::turns; ++a) if (own.top[round(a)] >= 0) edge[round(a)] = own.height(a);
    for (const auto& p : at) { auto& t = top[static_cast<std::size_t>(own.turn(p))]; t = std::max(t, p[1]); }
    edge = even(even(edge)); // (a calm line: not each dip of the cloth)
    top = even(even(top));
    // up or down and tilted as one flat ring: each bit on its own, a belt with a big buckle humped at the back
    std::array<float, 3> ring{}; // the mean, by the front, by the side
    for (int a = 0; a < Shell::turns; ++a) {
        const float w = (static_cast<float>(a) + 0.5f) / static_cast<float>(Shell::turns) * 6.2831853f, x = (edge[round(a)] - under_edge - top[round(a)]) / static_cast<float>(Shell::turns);
        ring = {ring[0] + x, ring[1] + 2.f * x * std::cos(w), ring[2] + 2.f * x * std::sin(w)};
    }
    const float far = std::clamp((std::abs(ring[0]) + std::hypot(ring[1], ring[2])) / as_made - 1.f, 0.f, 1.f); // (a centimetre off is as it was made for its own jeans, from there to 2 cm more and more of it)
    for (int a = 0; a < Shell::turns; ++a) {
        const float w = (static_cast<float>(a) + 0.5f) / static_cast<float>(Shell::turns) * 6.2831853f;
        up[round(a)] = far * std::clamp(ring[0] + ring[1] * std::cos(w) + ring[2] * std::sin(w), -0.12f, raise ? 0.12f : 0.f);
    }
    std::size_t moved = 0;
    const auto on = [&](std::vector<V3> belt_at, const std::vector<V3>& worn) {
        Shell waist(worn, ix, mid, low, high + 0.03f);
        // (what is at least 3 cm wide there as it is: a loop is less, but the cloth beside a side seam came through the belt)
        auto broad = waist.r;
        for (int l = 0; l < waist.levels; ++l) {
            Ring least{};
            for (int a = 0; a < Shell::turns; ++a) least[round(a)] = std::min({waist.at(a, l), waist.at(a + 1, l), waist.at(a + 2, l), waist.at(a + 3, l)});
            for (int a = 0; a < Shell::turns; ++a) broad[static_cast<std::size_t>(l * Shell::turns + a)] = std::max({least[round(a)], least[round(a - 1)], least[round(a - 2)], least[round(a - 3)]});
        }
        waist.even_out();
        std::vector<char> here(belt_at.size(), 0);
        for (std::size_t i = 0; i < belt_at.size(); ++i) {
            auto& p = belt_at[i];
            if (const float y = up[static_cast<std::size_t>(waist.turn(p))]; y != 0.f) p[1] += y, here[i] = 1;
        }
        // each direction in or out as a whole: out where it sinks into the trousers, in where moving it left it standing off them
        const auto fit = [&](bool in) {
            Ring need{}, wide{}, by{};
            std::array<char, Shell::turns> known{};
            for (std::size_t i = 0; i < belt_at.size(); ++i) {
                const auto& p = belt_at[i];
                const auto a = static_cast<std::size_t>(waist.turn(p));
                const int l = static_cast<int>(std::floor((p[1] - low) / Shell::step));
                if (l < 0 || l > waist.top[a]) continue;
                const float there = in ? waist.at(static_cast<int>(a), l) : std::max(waist.at(static_cast<int>(a), l), broad[static_cast<std::size_t>(l * Shell::turns) + a]);
                float x = there + room - std::hypot(p[0], p[2] - mid);
                if (in && !here[i]) x = std::min(0.f, x + 0.006f); // (as it was made, a few mm off; a woman's waist left it hanging in the air)
                need[a] = known[a] ? std::max(need[a], x) : x;
                known[a] = 1;
            }
            for (int a = 0; a < Shell::turns; ++a) {
                if (in) { for (int d = -4; d <= 4; ++d) by[round(a)] += std::clamp(need[round(a + d)], -0.06f, 0.f) / 9.f; continue; }
                for (int d = -4; d <= 4; ++d) wide[round(a)] = std::max(wide[round(a)], std::min(need[round(a + d)], most));
            }
            if (!in) for (int a = 0; a < Shell::turns; ++a) for (int d = -4; d <= 4; ++d) by[round(a)] += wide[round(a + d)] / 9.f;
            for (auto& p : belt_at) {
                const float x = by[static_cast<std::size_t>(waist.turn(p))], reach = std::hypot(p[0], p[2] - mid);
                if (std::abs(x) < 0.0002f || reach < 0.05f) continue;
                p[0] *= (reach + x) / reach;
                p[2] = mid + (p[2] - mid) * (reach + x) / reach;
                ++moved;
            }
        };
        fit(true);
        fit(false);
        return belt_at;
    };
    const auto fat = shape_offsets(belt, true), thin = shape_offsets(belt, false);
    const auto base = on(at, pants_at), fat_end = on(offset(at, fat), offset(pants_at, shape_offsets(pants, true))), thin_end = on(offset(at, thin), offset(pants_at, shape_offsets(pants, false)));
    for (std::size_t i = 0; i < base.size(); ++i) for (std::size_t k = 0; k < 3; ++k) m.vertices[i].position[k] = base[i][k];
    correct_end(belt, base, fat_end, fat, "fat_fit");
    correct_end(belt, base, thin_end, thin, "thin_fit");
    const std::array<const CasPartGeometry*, 1> body{&pants};
    return moved + transfer_skin_weights(belt, body);
}

// ==== undershirts ====
namespace {
// away from the body (its middle at z `mid`), on the shoulders up
bool faces_out(const V3& p, const V3& n, float mid) { return p[0] * n[0] + std::max(0.f, p[1] - 1.25f) * n[1] + (p[2] - mid) * n[2] > 0.f; }
// each welded point's way out: the mean normal of the outward faces round it (1.5 cm). A folded neckband's own normals point every way, to the neck too
std::vector<V3> ways_out(const std::vector<V3>& at, const std::vector<std::uint32_t>& indices, const Welded& w, float mid) {
    std::vector<std::array<V3, 2>> faces; // middle, area normal
    for (const float sense : {1.f, -1.f}) {
        std::vector<std::array<V3, 2>> found;
        float area[2]{};
        for (std::size_t t = 0; t + 2 < indices.size(); t += 3) {
            const V3 &a = at[indices[t]], &b = at[indices[t + 1]], &c = at[indices[t + 2]], n = mul(cross(sub(b, a), sub(c, a)), sense), p = mul(add(a, add(b, c)), 1.f / 3.f);
            const bool out = faces_out(p, n, mid);
            area[out] += std::sqrt(dot(n, n));
            if (out) found.push_back({p, n});
        }
        if (area[1] > area[0]) faces = std::move(found);
    }
    std::vector<V3> n(w.at.size(), V3{0.f, 0.f, 0.f}), place(w.at.size());
    for (std::size_t i = 0; i < at.size(); ++i) place[w.group_of[i]] = at[i];
    for (std::size_t g = 0; g < n.size(); ++g) {
        for (const auto& [p, f] : faces) {
            const V3 d = sub(p, place[g]);
            n[g] = add(n[g], mul(f, std::exp(-dot(d, d) / (2.f * 0.015f * 0.015f))));
        }
        if (const float len = std::sqrt(dot(n[g], n[g])); len > 1e-20f) n[g] = mul(n[g], 1.f / len);
    }
    return n;
}
} // namespace

std::size_t tuck_undershirt(CasPartGeometry& tee, const CasPartGeometry& top, float room) {
    constexpr float through = 0.012f; // (how far out through the top it may be, and the most it goes in: further, it went after a collar's deeper folds)
    auto& m = tee.model;
    if (m.indices.empty() || top.model.indices.empty()) return 0;
    const auto w = weld(positions_of(tee));
    const float mid = waist_of(top)[0];
    // where its points go under that cloth: looked at every 8 mm of its faces (a fold of the top dips in between its points), each corner in
    // by its share of what is missing, until nothing is
    const auto put = [&](std::vector<V3> at, const std::vector<V3>& garment, std::size_t& moved) {
        auto cloth = body_triangles(garment, top.model.indices, through);
        std::erase_if(cloth, [&](const BodyTri& f) { return !faces_out(mul(add(f.a, add(f.b, f.c)), 1.f / 3.f), f.n, mid); }); // (a collar's side to the neck, a lining)
        const auto normal = ways_out(at, m.indices, w, mid); // (as it was worn: taken again from what had moved, a crumpled spot turned over)
        std::vector<float> in(w.at.size(), 0.f); // how far each has gone in
        for (int round = 0; round < 8; ++round) {
            std::vector<float> more(w.at.size(), 0.f);
            bool any = false;
            for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
                const V3 &a = at[m.indices[t]], &b = at[m.indices[t + 1]], &c = at[m.indices[t + 2]];
                const std::array<std::uint32_t, 3> g{w.group_of[m.indices[t]], w.group_of[m.indices[t + 1]], w.group_of[m.indices[t + 2]]};
                V3 lo, hi;
                for (std::size_t k = 0; k < 3; ++k) lo[k] = std::min({a[k], b[k], c[k]}), hi[k] = std::max({a[k], b[k], c[k]});
                std::vector<const BodyTri*> near_by;
                for (const auto& f : cloth)
                    if (hi[0] >= f.lo[0] && lo[0] <= f.hi[0] && hi[1] >= f.lo[1] && lo[1] <= f.hi[1] && hi[2] >= f.lo[2] && lo[2] <= f.hi[2]) near_by.push_back(&f);
                if (near_by.empty()) continue;
                const V3 ab = sub(b, a), ac = sub(c, a), bc = sub(c, b);
                const int k = std::clamp(static_cast<int>(std::ceil(std::sqrt(std::max({dot(ab, ab), dot(ac, ac), dot(bc, bc)})) / 0.008f)), 1, 12);
                for (int i = 0; i <= k; ++i)
                    for (int j = 0; i + j <= k; ++j) {
                        const std::array<float, 3> s{1.f - static_cast<float>(i + j) / static_cast<float>(k), static_cast<float>(i) / static_cast<float>(k), static_cast<float>(j) / static_cast<float>(k)};
                        const V3 p = add(mul(a, s[0]), add(mul(b, s[1]), mul(c, s[2]))), n = add(mul(normal[g[0]], s[0]), add(mul(normal[g[1]], s[1]), mul(normal[g[2]], s[2])));
                        float need = 0.f; // (behind the innermost layer: a collar's leaf lies over the shirt)
                        for (const auto* f : near_by) {
                            const float facing = dot(f->n, n); // (a lapel's edge faces across the opening: not the tee's cover)
                            if (facing < 0.6f) continue;
                            const V3 spot = closest_on_triangle(p, f->a, f->b, f->c), d = sub(p, spot);
                            const float far = std::sqrt(dot(d, d)), outside = dot(d, f->n);
                            if (outside + room <= need * facing || far > through || (outside < 0.7f * far && far > room) || on_open_edge(*f, spot)) continue; // (beside that face, or in the top's opening)
                            need = (outside + room) / facing;
                        }
                        if (need < 0.0003f) continue;
                        const float share = s[0] * s[0] + s[1] * s[1] + s[2] * s[2];
                        for (std::size_t q = 0; q < 3; ++q) more[g[q]] = std::max(more[g[q]], need * std::min(1.f, s[q] / share));
                        any = true;
                    }
            }
            if (!any) break;
            for (std::size_t g = 0; g < in.size(); ++g) more[g] = std::min(more[g], through - in[g]), in[g] += more[g];
            for (std::size_t i = 0; i < at.size(); ++i) at[i] = sub(at[i], mul(normal[w.group_of[i]], more[w.group_of[i]]));
        }
        moved += static_cast<std::size_t>(std::count_if(in.begin(), in.end(), [](float x) { return x > 0.f; }));
        return at;
    };
    const auto offset = [](std::vector<V3> p, const std::vector<V3>& by) { for (std::size_t i = 0; i < p.size(); ++i) p[i] = add(p[i], by[i]); return p; };
    const auto at = positions_of(tee), over = positions_of(top);
    const auto fat = shape_offsets(tee, true), thin = shape_offsets(tee, false);
    std::array<std::size_t, 3> each{};
    auto fat_run = std::async(std::launch::async, [&] { return put(offset(at, fat), offset(over, shape_offsets(top, true)), each[1]); });
    auto thin_run = std::async(std::launch::async, [&] { return put(offset(at, thin), offset(over, shape_offsets(top, false)), each[2]); });
    const auto base = put(at, over, each[0]);
    const auto fat_end = fat_run.get(), thin_end = thin_run.get();
    for (std::size_t i = 0; i < base.size(); ++i) for (std::size_t k = 0; k < 3; ++k) m.vertices[i].position[k] = base[i][k];
    correct_end(tee, base, fat_end, fat, "fat_press");
    correct_end(tee, base, thin_end, thin, "thin_press");
    return each[0] + each[1] + each[2];
}

std::size_t trim_undershirt(CasPartGeometry& tee, const CasPartGeometry& top) {
    auto& m = tee.model;
    if (m.indices.empty() || top.model.indices.empty()) return 0;
    const float mid = waist_of(top)[0];
    const auto over = positions_of(top), base = positions_of(tee);
    const auto arm = arm_points(top);
    const Shell belly(over, top.model.indices, mid, 1.05f, 1.15f, &arm);
    if (std::count(belly.top.begin(), belly.top.end(), -1) > 2) return 0; // (open in front)
    const auto cloth = body_triangles(over, top.model.indices, 0.06f);
    const auto w = weld(base);
    const auto normal = ways_out(base, m.indices, w, mid);
    std::vector<V3> seen; // its points in the neck's opening: nothing of the top straight out from them
    for (std::size_t g = 0; g < w.at.size(); ++g) {
        const V3& p = w.at[g];
        if (p[1] < 1.15f) continue;
        const bool covered = std::any_of(cloth.begin(), cloth.end(), [&](const BodyTri& f) {
            const float facing = dot(f.n, normal[g]);
            if (p[0] < f.lo[0] || p[0] > f.hi[0] || p[1] < f.lo[1] || p[1] > f.hi[1] || p[2] < f.lo[2] || p[2] > f.hi[2] || facing < 0.05f) return false;
            const float out = dot(sub(f.a, p), f.n) / facing;
            const V3 hit = add(p, mul(normal[g], out)), d = sub(hit, closest_on_triangle(hit, f.a, f.b, f.c));
            return out > 0.f && out < 0.06f && dot(d, d) < 1e-8f;
        });
        if (!covered) seen.push_back(p);
    }
    std::vector<std::uint32_t> kept;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        bool near_opening = false;
        for (std::size_t k = 0; k < 3 && !near_opening; ++k)
            near_opening = std::any_of(seen.begin(), seen.end(), [&](const V3& s) { const V3 d = sub(base[m.indices[t + k]], s); return dot(d, d) < 0.05f * 0.05f; });
        if (near_opening) kept.insert(kept.end(), {m.indices[t], m.indices[t + 1], m.indices[t + 2]});
    }
    const auto dropped = (m.indices.size() - kept.size()) / 3;
    m.indices = std::move(kept); // (its points stay: their morphs and skin keep their places)
    return dropped;
}

std::size_t press_under(CasPartGeometry& part, std::span<const CasPartGeometry* const> tops, const CasPartGeometry* reference, float room, const CasPartGeometry* leg) {
    constexpr float most = 0.08f, slope = 0.2f;
    auto& m = part.model;
    if (m.vertices.empty()) return 0;
    const auto [mid, high] = waist_of(part);
    const float low = high - 0.55f; // (down to the knees: 5 cm pressed in at a long tee's hem take 25 cm to come out again)
    const auto offset = [](std::vector<V3> p, const std::vector<V3>& by) { for (std::size_t i = 0; i < p.size(); ++i) p[i] = add(p[i], by[i]); return p; };
    // what is worn over it, at the base shape (0) and at each end of Body Shape (1 fat, 2 thin): each part's outside, the least of them
    // (a jacket over an undershirt: under the undershirt where it hangs that low, else under the jacket)
    std::array<std::optional<Shell>, 3> covers;
    std::array<std::vector<float>, 3> keep; // what the outline never goes inside of, covered or not: `reference`, `leg`
    for (const auto* top : tops) {
        if (!top || top->model.indices.empty()) continue;
        const auto at = positions_of(*top);
        const auto arm = arm_points(*top);
        for (std::size_t end = 0; end < 3; ++end) {
            Shell one(end ? offset(at, shape_offsets(*top, end == 1)) : at, top->model.indices, mid, low, high + 0.04f, &arm);
            auto& all = covers[end];
            if (!all) { all = std::move(one); continue; }
            for (std::size_t i = 0; i < one.r.size(); ++i)
                if (one.r[i] > 0.f) all->r[i] = all->r[i] > 0.f ? std::min(all->r[i], one.r[i]) : one.r[i];
        }
    }
    if (!covers[0]) return 0;
    // and where they are hidden, no wider than `reference` (from 8 cm over the hem up, eased in from the hem, where they stay as wide as the
    // top leaves them: held in there too, baggy jeans flared out under a tee they had filled): what fits under a top standing still came
    // through its back when he sat down. Nor narrower than it anywhere: a shirt drawn in at its hem crushed them to a tube, inside the legs
    if (reference && !reference->model.indices.empty()) {
        const auto at = positions_of(*reference);
        for (std::size_t end = 0; end < 3; ++end) {
            const Shell jeans(end ? offset(at, shape_offsets(*reference, end == 1)) : at, reference->model.indices, mid, low, high + 0.04f);
            auto& cover = *covers[end];
            keep[end] = jeans.r;
            for (int a = 0; a < Shell::turns; ++a)
                for (int l = 0, h = -1; l < cover.levels; ++l) {
                    if (cover.at(a, l) <= 0.f) continue;
                    if (h < 0) h = l;
                    const float r = jeans.at(a, l);
                    if (r <= 0.f) continue;
                    if (r + 0.005f < cover.at(a, l)) cover.at(a, l) += (r + 0.005f - cover.at(a, l)) * std::min(1.f, static_cast<float>(l - h) * Shell::step / 0.08f);
                    cover.at(a, l) = std::max(cover.at(a, l), r + 0.006f);
                }
        }
    }
    if (leg && !leg->model.indices.empty()) { // (and shorts outside the thigh, thicker than the jeans in places)
        const auto at = positions_of(*leg);
        for (std::size_t end = 0; end < 3; ++end) {
            const Shell skin(end ? offset(at, shape_offsets(*leg, end == 1)) : at, leg->model.indices, mid, low, high + 0.04f);
            keep[end].resize(skin.r.size(), 0.f);
            for (std::size_t i = 0; i < skin.r.size(); ++i) {
                if (skin.r[i] <= 0.f) continue;
                if (auto& r = covers[end]->r[i]; r > 0.f) r = std::max(r, skin.r[i] + room + 0.004f);
                keep[end][i] = std::max(keep[end][i], skin.r[i] + 0.003f);
            }
        }
    }
    // points at one place (texture seams) move as one
    const auto welded = weld(positions_of(part));
    const auto together = [&](std::vector<float>& x) {
        std::vector<float> group(welded.at.size(), 0.f);
        for (std::size_t i = 0; i < x.size(); ++i) group[welded.group_of[i]] = std::max(group[welded.group_of[i]], x[i]);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = group[welded.group_of[i]];
    };
    const auto pressed = [&](std::vector<V3> at, const Shell& cover, const std::vector<float>& least, std::size_t& moved) {
        std::vector<float> in(at.size(), 0.f); // how far each point goes in
        std::array<int, Shell::turns> hem{}; // the lowest covered height by direction, -1: open there
        for (int a = 0; a < Shell::turns; ++a) {
            hem[static_cast<std::size_t>(a)] = -1;
            for (int l = 0; l < cover.levels; ++l) if (cover.at(a, l) > 0.f) { hem[static_cast<std::size_t>(a)] = l; break; }
        }
        for (int round = 0; round < 8; ++round) {
            std::vector<float> more(at.size(), 0.f);
            bool any = false;
            for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
                const std::array<std::uint32_t, 3> ix{m.indices[t], m.indices[t + 1], m.indices[t + 2]};
                const V3 &a = at[ix[0]], &b = at[ix[1]], &c = at[ix[2]];
                if (std::max({a[1], b[1], c[1]}) < low || std::min({a[1], b[1], c[1]}) > high + 0.04f) continue;
                const V3 ab = sub(b, a), ac = sub(c, a), bc = sub(c, b);
                const int k = std::clamp(static_cast<int>(std::ceil(std::sqrt(std::max({dot(ab, ab), dot(ac, ac), dot(bc, bc)})) / 0.006f)), 1, 24);
                for (int i = 0; i <= k; ++i)
                    for (int j = 0; i + j <= k; ++j) {
                        const std::array<float, 3> w{1.f - static_cast<float>(i + j) / static_cast<float>(k), static_cast<float>(i) / static_cast<float>(k), static_cast<float>(j) / static_cast<float>(k)};
                        const V3 p = add(mul(a, w[0]), add(mul(b, w[1]), mul(c, w[2])));
                        const int l = static_cast<int>(std::floor((p[1] - low) / Shell::step));
                        if (l < 0 || l >= cover.levels) continue;
                        const float limit = cover.least(cover.turn(p), l);
                        if (limit <= 0.f) continue;
                        const float reach = std::hypot(p[0], p[2] - mid) - (w[0] * in[ix[0]] + w[1] * in[ix[1]] + w[2] * in[ix[2]]);
                        const float need = reach - (limit - room);
                        if (need < 0.0003f || need > most) continue;
                        const float share = w[0] * w[0] + w[1] * w[1] + w[2] * w[2];
                        for (std::size_t n = 0; n < 3; ++n) more[ix[n]] = std::max(more[ix[n]], need * std::min(1.f, w[n] / share)); // (never past the need: the rounds close the rest)
                        any = true;
                    }
            }
            if (!any) break;
            together(more);
            for (std::size_t i = 0; i < at.size(); ++i) in[i] = std::min(most, in[i] + more[i]);
        }
        // Round the hem all points go in alike, and below it the outline widens by `slope` at most (user 2026-12-25: "i dont want the pants to
        // spike out by the waist"): how far each direction's outline stands out over that at each height, widened and evened out round the
        // body and up and down (never less than any point needs), goes in as a whole, layers and pockets alike
        const Shell self(at, m.indices, mid, low, high + 0.04f);
        std::vector<float> out(self.r.size(), 0.f);
        for (int a = 0; a < Shell::turns; ++a) {
            const int h = hem[static_cast<std::size_t>(a)];
            if (h < 0) continue;
            const float limit = cover.least(a, h) - room;
            for (int l = 0; l < std::min(self.levels, h + 12); ++l)
                if (const float r = self.at(a, l); r > 0.f) out[static_cast<std::size_t>(l * Shell::turns + a)] = std::clamp(r - (limit + slope * Shell::step * static_cast<float>(std::max(0, h - l))), 0.f, most);
        }
        const auto spread = [&](bool round_body, int by) { // the most within `by`, then the mean within `by`
            for (const bool mean : {false, true}) {
                const auto from = out;
                for (int l = 0; l < self.levels; ++l)
                    for (int a = 0; a < Shell::turns; ++a) {
                        float x = 0.f;
                        for (int d = -by; d <= by; ++d) {
                            const int al = round_body ? l : std::clamp(l + d, 0, self.levels - 1), aa = round_body ? (a + d + Shell::turns) % Shell::turns : a;
                            const float y = from[static_cast<std::size_t>(al * Shell::turns + aa)];
                            x = mean ? x + y / static_cast<float>(2 * by + 1) : std::max(x, y);
                        }
                        out[static_cast<std::size_t>(l * Shell::turns + a)] = x;
                    }
            }
        };
        spread(true, 6);
        spread(false, 5);
        for (std::size_t i = 0; i < at.size(); ++i) {
            const int l = static_cast<int>(std::floor((at[i][1] - low) / Shell::step));
            if (l < 0 || l >= self.levels) continue;
            const auto cell = static_cast<std::size_t>(l * Shell::turns + self.turn(at[i]));
            const float fade = std::min(1.f, (at[i][1] - low) / 0.08f); // (the Shell ends there: no shelf round the thighs)
            const float reach = std::hypot(at[i][0], at[i][2] - mid), free = cell < least.size() ? std::max(0.f, reach - least[cell] - 0.001f) : most;
            if (self.r[cell] > 0.f) in[i] = std::max(in[i], std::min(free, fade * out[cell] * std::min(1.f, reach / self.r[cell]))); // (a leg's inner side less)
        }
        together(in);
        for (std::size_t i = 0; i < at.size(); ++i) {
            const float x = in[i], reach = std::hypot(at[i][0], at[i][2] - mid);
            if (x < 0.0002f || reach < x + 0.02f) continue;
            at[i][0] *= (reach - x) / reach;
            at[i][2] = mid + (at[i][2] - mid) * (reach - x) / reach;
            ++moved;
        }
        return at;
    };
    const auto at = positions_of(part);
    const auto fat = shape_offsets(part, true), thin = shape_offsets(part, false);
    std::array<std::size_t, 3> each{}; // (the three shapes at once: 50 ms or more a top one after the other)
    auto fat_run = std::async(std::launch::async, [&] { return pressed(offset(at, fat), *covers[1], keep[1], each[1]); });
    auto thin_run = std::async(std::launch::async, [&] { return pressed(offset(at, thin), *covers[2], keep[2], each[2]); });
    const auto base = pressed(at, *covers[0], keep[0], each[0]);
    const auto fat_end = fat_run.get(), thin_end = thin_run.get();
    const std::size_t moved = each[0] + each[1] + each[2];
    for (std::size_t i = 0; i < base.size(); ++i) for (std::size_t k = 0; k < 3; ++k) m.vertices[i].position[k] = base[i][k];
    correct_end(part, base, fat_end, fat, "fat_press");
    correct_end(part, base, thin_end, thin, "thin_press");
    return moved;
}

std::size_t lift_hair_off_scalp(CasPartGeometry& hair, const CasPartGeometry& head) {
    const Scalp scalp(head);
    std::vector<std::array<V3, 4>> tris; // a, b, c, outward
    const auto& hi = head.model.indices;
    for (std::size_t t = 0; t + 2 < hi.size(); t += 3) {
        const V3 a = scalp.at(hi[t]), b = scalp.at(hi[t + 1]), c = scalp.at(hi[t + 2]);
        if (std::max({a[1], b[1], c[1]}) < scalp.top - 0.2f) continue;
        tris.push_back({a, b, c, scalp.outward(a, b, c)});
    }
    constexpr float inside = 0.03f, near = 0.005f, least = 0.0025f;
    std::size_t moved = 0;
    for (auto& v : hair.model.vertices) {
        const V3 p{v.position[0], v.position[1], v.position[2]};
        if (!scalp.above(p, 0.01f)) continue;
        float best = inside;
        V3 n{};
        for (const auto& t : tris) {
            const auto off = sub(p, closest_on_triangle(p, t[0], t[1], t[2]));
            if (const float d = std::sqrt(dot(off, off)); d < std::abs(best)) best = dot(off, t[3]) < 0.f ? -d : d, n = t[3];
        }
        if (best >= near || dot(n, n) < 0.5f) continue;
        const float to = least + (near - least) * (best + inside) / (near + inside); // [-30, 5] mm -> [2.5, 5] mm
        for (std::size_t k = 0; k < 3; ++k) v.position[k] += n[k] * (to - best);
        ++moved;
    }
    return moved;
}

std::optional<ScalpPatch> hair_scalp_patch(const SkateTexture& diffuse, const SkateTexture* alpha, float shade) {
    const std::uint32_t w = diffuse.width, h = diffuse.height;
    if (!w || !h || diffuse.rgba.size() < std::size_t(w) * h * 4) return std::nullopt;
    if (alpha && (!alpha->width || !alpha->height || alpha->rgba.size() < std::size_t(alpha->width) * alpha->height * 4)) return std::nullopt;
    const auto cut_out = [&](std::uint32_t x, std::uint32_t y) {
        if (!alpha) return diffuse.rgba[(std::size_t(y) * w + x) * 4 + 3];
        return alpha->rgba[(std::size_t(y * std::uint64_t(alpha->height) / h) * alpha->width + x * std::uint64_t(alpha->width) / w) * 4];
    };
    // chamfer distance (in texels, 4-connected) from each opaque texel to the nearest see-through one; the map's edge counts as see-through
    std::vector<std::uint32_t> dist(std::size_t(w) * h);
    const auto at = [&](std::uint32_t x, std::uint32_t y) { return std::size_t(y) * w + x; };
    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            if (cut_out(x, y) < 200) { dist[at(x, y)] = 0; continue; }
            const std::uint32_t up = y ? dist[at(x, y - 1)] : 0, left = x ? dist[at(x - 1, y)] : 0;
            dist[at(x, y)] = std::min(up, left) + 1;
        }
    for (std::uint32_t y = h; y-- > 0;)
        for (std::uint32_t x = w; x-- > 0;) {
            auto& d = dist[at(x, y)];
            if (!d) continue;
            const std::uint32_t down = y + 1 < h ? dist[at(x, y + 1)] : 0, right = x + 1 < w ? dist[at(x + 1, y)] : 0;
            d = std::min(d, std::min(down, right) + 1);
        }
    const auto grey = [&](std::size_t i) {
        return float(diffuse.rgba[i * 4] * 77u + diffuse.rgba[i * 4 + 1] * 150u + diffuse.rgba[i * 4 + 2] * 29u) / 256.f;
    };
    std::uint32_t deepest = 0;
    double sum = 0.;
    std::size_t opaque = 0;
    for (std::size_t i = 0; i < dist.size(); ++i)
        if (dist[i]) { deepest = std::max(deepest, dist[i]); sum += grey(i); ++opaque; }
    if (!opaque) return std::nullopt;
    const float wanted = shade * float(sum / double(opaque));
    const std::uint32_t enough = std::max<std::uint32_t>(1, deepest - deepest / 4); // within the deepest quarter
    std::size_t best = 0;
    float best_off = 1e9f;
    for (std::size_t i = 0; i < dist.size(); ++i)
        if (dist[i] >= enough)
            if (const float off = std::abs(grey(i) - wanted); off < best_off) { best_off = off; best = i; }
    const float reach = float(dist[best] / 3); // (a square inside the diamond the distance measures, away from its rim for the mips)
    return ScalpPatch{{(float(best % w) + .5f) / float(w), (float(best / w) + .5f) / float(h)}, {reach / float(w), reach / float(h)}};
}

std::size_t add_scalp_layer(CasPartGeometry& hair, const CasPartGeometry& head, const CasPartGeometry& worn, const ScalpPatch& patch, float lift, float reach) {
    const auto& hv = head.model.vertices;
    const auto& hi = head.model.indices;
    auto& m = hair.model;
    if (hv.empty() || hi.size() < 3 || m.indices.size() < 3 || worn.model.vertices.size() != hv.size()) return 0;
    const Scalp scalp(worn);
    // the hair's triangles, for the rays
    const auto hair_at = [&](std::size_t i) { return V3{m.vertices[i].position[0], m.vertices[i].position[1], m.vertices[i].position[2]}; };
    struct Card { V3 a, b, c; };
    std::vector<Card> cards;
    cards.reserve(m.indices.size() / 3);
    for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3) cards.push_back({hair_at(m.indices[i]), hair_at(m.indices[i + 1]), hair_at(m.indices[i + 2])});
    const auto hits_hair = [&](const V3& from, const V3& dir) { // Moller-Trumbore, both faces, within `reach`
        for (const auto& c : cards) {
            const V3 e1 = sub(c.b, c.a), e2 = sub(c.c, c.a), p = cross(dir, e2);
            const float det = dot(e1, p);
            if (std::abs(det) < 1e-12f) continue;
            const float inv = 1.f / det;
            const V3 s = sub(from, c.a);
            const float u = dot(s, p) * inv;
            if (u < 0.f || u > 1.f) continue;
            const V3 q = cross(s, e1);
            const float v = dot(dir, q) * inv;
            if (v < 0.f || u + v > 1.f) continue;
            const float t = dot(e2, q) * inv;
            if (t > 0.f && t <= reach) return true;
        }
        return false;
    };
    // the scalp's triangles, and those the cut covers
    const std::size_t count = hi.size() / 3;
    std::vector<char> under(count, 0), on_scalp(count, 0);
    // (only the skull, which moves with the HEAD joint alone: the forehead and temples move with the face, and came through the layer)
    std::vector<char> skull(hv.size(), 1);
    if (const auto& s = head.model.skin; s && s->joints.size() == hv.size() && s->weights.size() == hv.size())
        for (std::size_t i = 0; i < hv.size(); ++i) {
            float own = 0.f;
            for (std::size_t k = 0; k < 4; ++k) {
                const auto j = s->joints[i][k];
                if (j < s->joint_names.size() && s->joint_names[j].size() == 4 && (s->joint_names[j][0] | 32) == 'h' && (s->joint_names[j][1] | 32) == 'e' &&
                    (s->joint_names[j][2] | 32) == 'a' && (s->joint_names[j][3] | 32) == 'd')
                    own += s->weights[i][k];
            }
            skull[i] = own > 0.98f;
        }
    for (std::size_t t = 0; t < count; ++t) {
        if (!skull[hi[t * 3]] || !skull[hi[t * 3 + 1]] || !skull[hi[t * 3 + 2]]) continue;
        const V3 a = scalp.at(hi[t * 3]), b = scalp.at(hi[t * 3 + 1]), c = scalp.at(hi[t * 3 + 2]);
        const V3 mid = mul(add(add(a, b), c), 1.f / 3.f), n = scalp.outward(a, b, c);
        if (!scalp.above(mid, 0.f) || dot(n, n) < 0.5f) continue;
        on_scalp[t] = 1;
        under[t] = hits_hair(add(mid, mul(n, 0.0005f)), n);
        for (std::size_t i = 0; !under[t] && i < m.vertices.size(); ++i) {
            const V3 d = sub(hair_at(i), mid);
            under[t] = dot(d, d) < 0.01f * 0.01f;
        }
    }
    // holes inside the cut filled (bare triangles that do not reach the scalp's rim), a covered triangle on its own dropped
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::vector<std::size_t>> edges;
    const auto edge = [&](std::size_t t, std::size_t k) {
        const auto x = hi[t * 3 + k], y = hi[t * 3 + (k + 1) % 3];
        return std::pair{std::min(x, y), std::max(x, y)};
    };
    for (std::size_t t = 0; t < count; ++t)
        if (on_scalp[t])
            for (std::size_t k = 0; k < 3; ++k) edges[edge(t, k)].push_back(t);
    std::vector<char> seen = under;
    for (std::size_t first = 0; first < count; ++first) {
        if (!on_scalp[first] || seen[first]) continue;
        std::vector<std::size_t> bare{first};
        seen[first] = 1;
        bool rim = false;
        for (std::size_t i = 0; i < bare.size(); ++i)
            for (std::size_t k = 0; k < 3; ++k) {
                const auto& both = edges[edge(bare[i], k)];
                rim = rim || both.size() < 2;
                for (const auto o : both)
                    if (!seen[o]) { seen[o] = 1; bare.push_back(o); }
            }
        if (!rim) for (const auto t : bare) under[t] = 1;
    }
    // at the front and the sides it ends two rows of triangles behind the scalp's rim: on the hairline its edge showed under the strands
    std::vector<char> at_rim(hv.size(), 0);
    for (const auto& [pair, both] : edges)
        if (both.size() < 2 && scalp.at(pair.first)[2] > scalp.centre[2] - 0.03f) at_rim[pair.first] = at_rim[pair.second] = 1;
    for (int row = 0; row < 2; ++row) {
        const auto before = at_rim;
        for (std::size_t t = 0; t < count; ++t) {
            if (!on_scalp[t] || (!before[hi[t * 3]] && !before[hi[t * 3 + 1]] && !before[hi[t * 3 + 2]])) continue;
            under[t] = 0;
            for (std::size_t k = 0; k < 3; ++k) at_rim[hi[t * 3 + k]] = 1;
        }
    }
    for (std::size_t t = 0; t < count; ++t) {
        if (!under[t]) continue;
        bool alone = true;
        for (std::size_t k = 0; k < 3; ++k)
            for (const auto o : edges[edge(t, k)]) alone = alone && (o == t || !under[o]);
        if (alone) under[t] = 0;
    }
    if (std::find(under.begin(), under.end(), char(1)) == under.end()) return 0;
    // the head's own body-shape and face targets on the layer, under their names (the hair's target of that name if it has one, else a
    // new one, zero on the cards): the skater's weights move the layer with the head it wears, so it stays `lift` out of it
    std::vector<int> follows(hair.morphs.size(), -1); // per hair target: the head target it takes on the layer
    for (std::size_t k = 0; k < head.morphs.size(); ++k) {
        const auto& t = head.morphs[k];
        if (t.position.size() != hv.size()) continue;
        const auto f = std::find_if(hair.morphs.begin(), hair.morphs.end(), [&](const CasMorphTarget& x) { return x.name == t.name; });
        if (f == hair.morphs.end()) {
            hair.morphs.push_back({t.name, std::vector<std::array<float, 3>>(m.vertices.size(), std::array<float, 3>{0.f, 0.f, 0.f})});
            follows.push_back(static_cast<int>(k));
        } else if (f->position.size() == m.vertices.size()) follows[static_cast<std::size_t>(f - hair.morphs.begin())] = static_cast<int>(k);
    }
    std::optional<std::uint8_t> head_joint;
    if (m.skin)
        for (std::size_t j = 0; j < m.skin->joint_names.size() && j < 256 && !head_joint; ++j) {
            std::string name = m.skin->joint_names[j];
            for (auto& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (name == "HEAD") head_joint = static_cast<std::uint8_t>(j);
        }
    // the layer's points: the head's, `lift` out along its smooth normals; both UV sets run back and forth over the patch, down from the
    // crown and round it (Skate 3's hair programs read the cut-out through the second, TEXCOORD_1)
    const auto wave = [](float x) { return 4.f * std::abs(x - std::floor(x + .5f)) - 1.f; }; // a triangle wave, -1 .. 1, period 1
    std::unordered_map<std::uint32_t, std::uint32_t> made;
    const std::size_t hair_points = m.vertices.size();
    const auto point = [&](std::uint32_t h) {
        if (const auto f = made.find(h); f != made.end()) return f->second;
        const auto& src = hv[h];
        const V3 base{src.position[0], src.position[1], src.position[2]}, out = sub(scalp.at(h), scalp.centre);
        V3 n{src.normal[0], src.normal[1], src.normal[2]};
        if (dot(n, n) < 1e-12f) n = out; // no normal: straight out from the crown's middle
        n = mul(n, 1.f / std::max(1e-6f, std::sqrt(dot(n, n))));
        if (dot(n, out) < 0.f) n = mul(n, -1.f);
        std::size_t nearest = 0;
        float best = 1e30f;
        for (std::size_t i = 0; i < hair_points; ++i) {
            const V3 d = sub(hair_at(i), scalp.at(h));
            if (const float dd = dot(d, d); dd < best) { best = dd; nearest = i; }
        }
        auto v = m.vertices[nearest];
        const V3 p = add(base, mul(n, lift));
        for (std::size_t c = 0; c < 3; ++c) { v.position[c] = p[c]; v.normal[c] = n[c]; }
        const float round = std::atan2(out[0], out[2]) / 6.2831853f, down = std::acos(std::clamp(out[1] / std::max(1e-6f, std::sqrt(dot(out, out))), -1.f, 1.f)) / 3.1415927f;
        v.uv[0] = v.lightmap_uv[0] = patch.uv[0] + patch.reach[0] * wave(round * 8.f);
        v.uv[1] = v.lightmap_uv[1] = patch.uv[1] + patch.reach[1] * wave(down * 4.f);
        m.vertices.push_back(v);
        if (m.skin) {
            m.skin->joints.push_back(head_joint ? std::array<std::uint8_t, 4>{*head_joint, *head_joint, *head_joint, *head_joint} : m.skin->joints[nearest]);
            m.skin->weights.push_back(head_joint ? std::array<float, 4>{1.f, 0.f, 0.f, 0.f} : m.skin->weights[nearest]);
        }
        if (!hair.coord_index.empty()) hair.coord_index.push_back(-1); // (no cloth particle)
        if (!hair.authored_normal.empty()) hair.authored_normal.push_back({n[0], n[1], n[2]});
        for (std::size_t k = 0; k < hair.morphs.size(); ++k) {
            auto& morph = hair.morphs[k];
            if (morph.position.empty()) continue;
            const int from = follows[k];
            morph.position.push_back(from >= 0 ? head.morphs[static_cast<std::size_t>(from)].position[h] : std::array<float, 3>{0.f, 0.f, 0.f});
        }
        const auto index = static_cast<std::uint32_t>(m.vertices.size() - 1);
        made.emplace(h, index);
        return index;
    };
    std::size_t added = 0;
    for (std::size_t t = 0; t < count; ++t) {
        if (!under[t]) continue;
        std::uint32_t corner[3] = {hi[t * 3], hi[t * 3 + 1], hi[t * 3 + 2]};
        const V3 a = scalp.at(corner[0]), b = scalp.at(corner[1]), c = scalp.at(corner[2]);
        if (dot(cross(sub(b, a), sub(c, a)), scalp.outward(a, b, c)) < 0.f) std::swap(corner[1], corner[2]); // facing out, whatever the head's winding
        for (const auto h : corner) m.indices.push_back(point(h));
        ++added;
    }
    return added;
}

void skate1_normal_to_skate3(SkateTexture& normal) {
    for (std::size_t i = 0; i + 3 < normal.rgba.size(); i += 4) {
        const auto x = normal.rgba[i], y = normal.rgba[i + 1];
        normal.rgba[i] = normal.rgba[i + 1] = normal.rgba[i + 2] = y; // y in green (red / blue copies, as Skate 3's maps have it)
        normal.rgba[i + 3] = x;                                       // x in alpha
    }
}

void marquee_hair_to_grey(SkateTexture& diffuse) {
    const auto grey = [&](std::size_t i) { return (diffuse.rgba[i] * 77u + diffuse.rgba[i + 1] * 150u + diffuse.rgba[i + 2] * 29u) >> 8; };
    std::array<std::size_t, 256> count{};
    const std::size_t texels = diffuse.rgba.size() / 4;
    for (std::size_t i = 0; i < texels; ++i) ++count[grey(i * 4)];
    unsigned light = 255;
    for (std::size_t above = count[255]; light > 1 && above * 20 < texels; above += count[--light]) {}
    for (std::size_t i = 0; i < texels; ++i) {
        const auto g = static_cast<std::uint8_t>(std::min(255u, grey(i * 4) * 200u / light));
        diffuse.rgba[i * 4] = diffuse.rgba[i * 4 + 1] = diffuse.rgba[i * 4 + 2] = g;
    }
}

void skate1_cloth_gloss(SkateTexture& diffuse, const SkateTexture* specular) {
    if (specular) skate1_gloss_to_diffuse_alpha(diffuse, *specular);
    else for (std::size_t i = 3; i < diffuse.rgba.size(); i += 4) diffuse.rgba[i] = 34;
}

void skate1_gloss_to_diffuse_alpha(SkateTexture& diffuse, const SkateTexture& specular, float gloss_scale) {
    if (!diffuse.width || !diffuse.height || !specular.width || !specular.height || specular.rgba.size() < std::size_t(specular.width) * specular.height * 4) return;
    for (std::uint32_t y = 0; y < diffuse.height; ++y)
        for (std::uint32_t x = 0; x < diffuse.width; ++x) {
            // bilinear: the specular map is smaller (128 / 256 square against a 512 diffuse)
            const float u = (float(x) + .5f) * float(specular.width) / float(diffuse.width) - .5f;
            const float v = (float(y) + .5f) * float(specular.height) / float(diffuse.height) - .5f;
            const int x0 = std::clamp(int(std::floor(u)), 0, int(specular.width) - 1), y0 = std::clamp(int(std::floor(v)), 0, int(specular.height) - 1);
            const int x1 = std::min(x0 + 1, int(specular.width) - 1), y1 = std::min(y0 + 1, int(specular.height) - 1);
            const float fx = std::clamp(u - float(x0), 0.f, 1.f), fy = std::clamp(v - float(y0), 0.f, 1.f);
            const auto red = [&](int sx, int sy) { return float(specular.rgba[(std::size_t(sy) * specular.width + std::size_t(sx)) * 4]); };
            const float r = (red(x0, y0) * (1.f - fx) + red(x1, y0) * fx) * (1.f - fy) + (red(x0, y1) * (1.f - fx) + red(x1, y1) * fx) * fy;
            const std::size_t at = (std::size_t(y) * diffuse.width + x) * 4 + 3;
            if (at < diffuse.rgba.size()) diffuse.rgba[at] = static_cast<std::uint8_t>(std::clamp(std::lround(r * gloss_scale), 0l, 255l));
        }
}

// Skate 1's own shaders: "skate 1 codebase\Skate 1 Shaders\Source\xbox2", charactercloth.psh / hairnormalspec.psh. Its RGB normal map is
// repacked as Skate 3's .ag; its cloth gloss, the specular map's red (two Blinn lobes there), made the diffuse alpha Skate 3's cloth reads
// as gloss (Skate 1's diffuse alpha is 255: read as gloss it made every Skate 1 part shiny). The specular map stays for the variants that
// sample one (skin: its red, as Skate 3's skin).
void skate1_maps_to_skate3(std::vector<std::pair<std::string, SkateTexture>>& textures, Skate1Maps kind, bool own_colour) {
    for (auto& [channel, t] : textures)
        if (channel == "normal") skate1_normal_to_skate3(t);
    const auto find = [&](std::string_view channel) { return std::find_if(textures.begin(), textures.end(), [&](const auto& t) { return t.first == channel; }); };
    const auto spec = find("specular");
    const std::optional<SkateTexture> gloss = spec != textures.end() ? std::optional<SkateTexture>(spec->second) : std::nullopt;
    if (kind == Skate1Maps::hair) {
        // Skate 1's hair is a coloured diffuse whose alpha is the cut-out ("transparency" names that same map; a marquee cut has only that
        // one). Skate 3's hair is a grey diffuse (the Hair screen's colour tints it; its alpha a dim shine, 0..111) and an "alpha" map whose
        // RGB is the cut-out: made so
        if (find("diffuse") == textures.end())
            if (const auto strands = find("transparency"); strands != textures.end()) strands->first = "diffuse";
        std::erase_if(textures, [](const auto& t) { return t.first == "transparency" || t.first == "alpha"; });
        const auto d = find("diffuse");
        if (d == textures.end()) return;
        auto& diffuse = d->second;
        SkateTexture mask;
        mask.name = diffuse.name + "_cutout";
        mask.width = diffuse.width;
        mask.height = diffuse.height;
        mask.rgba.resize(diffuse.rgba.size());
        std::vector<std::uint8_t> cut_out(diffuse.rgba.size() / 4);
        for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4) {
            const auto a = diffuse.rgba[i + 3];
            cut_out[i / 4] = a;
            // Skate 1 blends its hair (hairnormalspec.psh: out alpha = the diffuse alpha); Skate 3 cuts its alpha map at a threshold: the
            // soft edges are strengthened (x 2.5) so a fringe stays hair
            const auto cut = static_cast<std::uint8_t>(std::min(255u, a * 5u / 2u));
            mask.rgba[i] = mask.rgba[i + 1] = mask.rgba[i + 2] = cut;
            mask.rgba[i + 3] = 255;
            const auto grey = static_cast<std::uint8_t>((diffuse.rgba[i] * 77u + diffuse.rgba[i + 1] * 150u + diffuse.rgba[i + 2] * 29u) >> 8);
            if (!own_colour) diffuse.rgba[i] = diffuse.rgba[i + 1] = diffuse.rgba[i + 2] = grey;
            diffuse.rgba[i + 3] = static_cast<std::uint8_t>(a * 111u / 255u);
        }
        // the hair's shine: Skate 1's specular mask (its anisotropic lobes' weight) where there is hair, not a flat one
        if (gloss) {
            skate1_gloss_to_diffuse_alpha(diffuse, *gloss);
            for (std::size_t i = 0; i + 3 < diffuse.rgba.size(); i += 4)
                diffuse.rgba[i + 3] = static_cast<std::uint8_t>(diffuse.rgba[i + 3] * cut_out[i / 4] / 255u);
        }
        textures.emplace_back("alpha", std::move(mask));
    } else if (kind == Skate1Maps::cloth) {
        // a cloth's gloss: Skate 1's specular mask (no map: Skate 3's cloth average, 34 of 255)
        for (auto& [channel, t] : textures)
            if (channel == "diffuse") skate1_cloth_gloss(t, gloss ? &*gloss : nullptr);
    }
}

void skate2_skin_to_skate3(std::vector<std::pair<std::string, SkateTexture>>& textures) {
    if (std::any_of(textures.begin(), textures.end(), [](const auto& t) { return t.first == "specular"; })) return;
    const auto d = std::find_if(textures.begin(), textures.end(), [](const auto& t) { return t.first == "diffuse"; });
    if (d == textures.end()) return;
    SkateTexture shine = d->second;
    shine.name += "_shine";
    for (std::size_t i = 0; i + 3 < shine.rgba.size(); i += 4) {
        shine.rgba[i] = shine.rgba[i + 1] = shine.rgba[i + 2] = shine.rgba[i + 3];
        shine.rgba[i + 3] = d->second.rgba[i + 3] = 255;
    }
    textures.emplace_back("specular", std::move(shine));
}

std::optional<SkateTexture> load_foreign_cosmetic_thumbnail(std::string_view key, std::uint32_t width, std::uint32_t height) {
    if (!is_foreign_thumbnail(key) || !width || !height) return std::nullopt;
    // ("marquee2" / "marquee1": Skate 2's / Skate 1's marquee characters' items, foreign_cosmetics.hpp)
    const bool marquee = key.starts_with("marquee");
    const auto source = key.starts_with("skate2/") || key.starts_with("marquee2/") ? CosmeticSource::skate2
                        : key.starts_with("skate1/") || key.starts_with("marquee1/") ? CosmeticSource::skate1 : CosmeticSource::marquee;
    key.remove_prefix(key.find('/') + 1);
    const auto slash = key.find('/');
    if (slash != 16) return std::nullopt; // the material id
    std::uint64_t material = 0;
    for (const char c : key.substr(0, 16)) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return std::nullopt;
        material = material << 4 | static_cast<std::uint64_t>(d);
    }
    const auto rest = std::string(key.substr(slash + 1));
    const auto sources = cas_sources();
    if (!sources) return std::nullopt;
    const ForeignCas* game = nullptr;
    for (const auto& f : sources->foreign) if (f.source == source && f.marquee == marquee) game = &f;
    if (!game) return std::nullopt;
    try {
        if (game->thumbnails)
            if (const auto bytes = game->thumbnails->read("data/fe/cas/" + rest + ".rx2")) {
                auto decoded = decode_rx2_ui_textures(*bytes, rest);
                if (!decoded.empty()) {
                    if (decoded.front().width == width && decoded.front().height == height) return std::move(decoded.front());
                    return fit_square(decoded.front(), width, height, false);
                }
            }
        // ==== foreign cosmetics ==== a Skate 1 item's picture built into the game (user 2026-12-01: "pack these icons directly into the
        // exe"): rendered by the game's cosmetic thumbnail tool, Graphics Overhaul off (tools/render_skate1_icons.py), 128 x 128 PNGs in
        // assets/art/skate1_cas_icons/<model>_<variant>.png, each an RCDATA resource "S1_<model>_<variant>" (tools/deck_viewer/CMakeLists.txt)
        // ==== marquee items ==== a marquee item's likewise (tools/render_skate1_icons.py --set marquee): assets/art/marquee_cas_icons/
        // <character>__<part>_<variant>.png, resources "MQ_<character>__<part>_<variant>" (Skate 2's and Skate 1's in the same folder,
        // as s2_<...>.png and s1_<...>.png)
        if (source == CosmeticSource::skate1 || marquee) {
            const auto slash_at = rest.find_last_of("/\\");
            const char* kind = !marquee ? "S1_" : source == CosmeticSource::skate2 ? "MQ_s2_" : source == CosmeticSource::skate1 ? "MQ_s1_" : "MQ_";
            const auto picture = kind + (slash_at == std::string::npos ? rest : rest.substr(slash_at + 1));
            if (auto icon = decode_image_resource(picture)) {
                if (icon->width == width && icon->height == height) return icon;
                return fit_square(*icon, width, height, false);
            }
        }
        // its own picture: the diffuse map
        const auto m = sources->db->materials.find(material);
        if (m == sources->db->materials.end()) return std::nullopt;
        for (const auto& [channel, id] : m->second.textures)
            if (channel == "diffuse" || channel == "transparency")
                if (const auto bytes = sources->read(cas_texture_path(id))) {
                    auto texture = decode_cas_texture(*bytes, rest);
                    return fit_square(texture, width, height, true);
                }
    } catch (const std::exception&) {}
    return std::nullopt;
}

namespace {

// marquee_deck_texture: a deck's triangles in its own frame. `at` per corner: s along the deck and t across it (-1 .. 1 over the deck),
// h up (metres, the grip side up); `face` 0 the grip, 1 the underside (the graphic), 2 the edge.
struct DeckFace {
    std::array<std::array<float, 3>, 3> at{};
    std::array<std::array<float, 2>, 3> uv{};
    int face = 2;
};
struct DeckFrame {
    int along = 0, across = 1, up = 2;
    float sign = 1.f; // the grip side: +1 when it is towards +up
    std::array<float, 3> centre{}, half{1.f, 1.f, 1.f};
};

// the deck's own points: those on the board's root joint (not the trucks, not the wheels); every point when none is
std::vector<bool> deck_points(const CasPartGeometry& g) {
    std::vector<bool> keep(g.model.vertices.size(), true);
    if (!g.model.skin || g.model.skin->joints.size() != keep.size() || g.model.skin->weights.size() != keep.size()) return keep;
    const auto& s = *g.model.skin;
    std::size_t kept = 0;
    for (std::size_t v = 0; v < keep.size(); ++v) {
        std::size_t best = 0;
        for (std::size_t k = 1; k < 4; ++k)
            if (s.weights[v][k] > s.weights[v][best]) best = k;
        const auto j = s.joints[v][best];
        keep[v] = j < s.joint_names.size() && lower(s.joint_names[j]).find("skateboard") != std::string::npos;
        kept += keep[v] ? 1 : 0;
    }
    if (!kept) std::fill(keep.begin(), keep.end(), true);
    return keep;
}

DeckFrame deck_frame(const CasPartGeometry& g, const std::vector<bool>& keep) {
    std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    for (std::size_t v = 0; v < g.model.vertices.size(); ++v)
        if (keep[v])
            for (std::size_t a = 0; a < 3; ++a)
                low[a] = std::min(low[a], g.model.vertices[v].position[a]), high[a] = std::max(high[a], g.model.vertices[v].position[a]);
    DeckFrame f;
    std::array<float, 3> extent{};
    for (std::size_t a = 0; a < 3; ++a) {
        extent[a] = high[a] - low[a];
        f.centre[a] = 0.5f * (high[a] + low[a]);
        f.half[a] = std::max(0.5f * extent[a], 1e-4f);
    }
    f.along = static_cast<int>(std::max_element(extent.begin(), extent.end()) - extent.begin());
    f.up = static_cast<int>(std::min_element(extent.begin(), extent.end()) - extent.begin());
    f.across = 3 - f.along - f.up;
    double under = 0.0; // the trucks and wheels hang under the deck
    std::size_t n = 0;
    for (std::size_t v = 0; v < g.model.vertices.size(); ++v)
        if (!keep[v]) under += g.model.vertices[v].position[f.up] - f.centre[static_cast<std::size_t>(f.up)], ++n;
    f.sign = n && under > 0.0 ? -1.f : 1.f;
    return f;
}

// p's weights on the triangle a b c (2D); false when it is degenerate
bool deck_barycentric(const std::array<float, 2>& a, const std::array<float, 2>& b, const std::array<float, 2>& c, const std::array<float, 2>& p,
                      std::array<float, 3>& w) {
    const float d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
    if (std::abs(d) < 1e-12f) return false;
    w[0] = ((b[1] - c[1]) * (p[0] - c[0]) + (c[0] - b[0]) * (p[1] - c[1])) / d;
    w[1] = ((c[1] - a[1]) * (p[0] - c[0]) + (a[0] - c[0]) * (p[1] - c[1])) / d;
    w[2] = 1.f - w[0] - w[1];
    return true;
}

std::vector<DeckFace> deck_faces(const CasPartGeometry& g, const std::vector<bool>& keep, const DeckFrame& f) {
    const auto& vertices = g.model.vertices;
    const auto& indices = g.model.indices;
    std::vector<DeckFace> out;
    std::vector<float> up; // each face's normal, its up part
    const auto al = static_cast<std::size_t>(f.along), ac = static_cast<std::size_t>(f.across), u = static_cast<std::size_t>(f.up);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
        if (!keep[indices[i]] || !keep[indices[i + 1]] || !keep[indices[i + 2]]) continue;
        DeckFace d;
        std::array<std::array<float, 3>, 3> p{};
        for (std::size_t c = 0; c < 3; ++c) {
            const auto& v = vertices[indices[i + c]];
            p[c] = {v.position[0], v.position[1], v.position[2]};
            d.at[c] = {(p[c][al] - f.centre[al]) / f.half[al], (p[c][ac] - f.centre[ac]) / f.half[ac], (p[c][u] - f.centre[u]) * f.sign};
            d.uv[c] = {v.uv[0], v.uv[1]};
        }
        const std::array<float, 3> e1{p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, e2{p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        const std::array<float, 3> n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (len < 1e-12f) continue;
        up.push_back(n[u] * f.sign / len);
        out.push_back(d);
    }
    // Which side, not by the normal's sign: the decks' triangles are not wound one way, and a marquee deck carries its trucks' baseplates
    // under it (lying faces too). A face standing on end (its normal less than 60 degrees from level) is the edge; a lying one is the grip
    // when no other lying face is above its middle (deck_layer), else the underside (deck_spot reads the second face down there).
    for (std::size_t i = 0; i < out.size(); ++i) out[i].face = std::abs(up[i]) < 0.5f ? 2 : 0;
    std::vector<int> layer(out.size(), 0);
    for (std::size_t i = 0; i < out.size(); ++i)
        if (out[i].face != 2) {
            const std::array<float, 2> p{(out[i].at[0][0] + out[i].at[1][0] + out[i].at[2][0]) / 3.f, (out[i].at[0][1] + out[i].at[1][1] + out[i].at[2][1]) / 3.f};
            const float h = (out[i].at[0][2] + out[i].at[1][2] + out[i].at[2][2]) / 3.f;
            for (std::size_t k = 0; k < out.size() && !layer[i]; ++k) {
                if (k == i || out[k].face == 2) continue;
                std::array<float, 3> w{};
                const auto& d = out[k];
                if (deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w) && w[0] >= -1e-4f && w[1] >= -1e-4f &&
                    w[2] >= -1e-4f && w[0] * d.at[0][2] + w[1] * d.at[1][2] + w[2] * d.at[2][2] > h + 1e-4f)
                    layer[i] = 1;
            }
        }
    for (std::size_t i = 0; i < out.size(); ++i)
        if (out[i].face != 2) out[i].face = layer[i];
    return out;
}

// marquee_deck_texture: a deck's map spot at (s, t) on a face. The lying faces (grip and underside together) in a 32 x 32 grid over (s, t);
// the grip is the top lying face there, the underside the next one down (a truck's baseplate lower still); else the nearest face of that
// kind (its weights clamped).
class DeckLookup {
public:
    explicit DeckLookup(const std::vector<DeckFace>& faces) : faces_(faces), grid_(cells * cells) {
        for (std::size_t i = 0; i < faces.size(); ++i) {
            const auto& d = faces[i];
            of_face_[static_cast<std::size_t>(d.face)].push_back(i);
            if (d.face == 2) continue;
            const float s0 = std::min({d.at[0][0], d.at[1][0], d.at[2][0]}), s1 = std::max({d.at[0][0], d.at[1][0], d.at[2][0]});
            const float t0 = std::min({d.at[0][1], d.at[1][1], d.at[2][1]}), t1 = std::max({d.at[0][1], d.at[1][1], d.at[2][1]});
            for (int y = cell(t0); y <= cell(t1); ++y)
                for (int x = cell(s0); x <= cell(s1); ++x) grid_[static_cast<std::size_t>(y * cells + x)].push_back(i);
        }
    }
    std::optional<std::array<float, 2>> operator()(int face, float s, float t) const {
        auto f = static_cast<std::size_t>(face);
        if (of_face_[f].empty()) f = !of_face_[0].empty() ? 0 : !of_face_[1].empty() ? 1 : 2;
        if (of_face_[f].empty()) return std::nullopt;
        const std::array<float, 2> p{s, t};
        std::array<float, 3> w{};
        const auto uv_at = [](const DeckFace& d, std::array<float, 3> b) {
            for (auto& x : b) x = std::max(x, 0.f);
            const float sum = std::max(b[0] + b[1] + b[2], 1e-6f);
            return std::array<float, 2>{(b[0] * d.uv[0][0] + b[1] * d.uv[1][0] + b[2] * d.uv[2][0]) / sum,
                                        (b[0] * d.uv[0][1] + b[1] * d.uv[1][1] + b[2] * d.uv[2][1]) / sum};
        };
        if (f != 2) {
            struct Under { float h; std::size_t face; std::array<float, 3> w; };
            std::vector<Under> under; // the lying faces over (s, t), highest first
            for (const auto i : grid_[static_cast<std::size_t>(cell(t) * cells + cell(s))]) {
                const auto& d = faces_[i];
                if (deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w) && w[0] >= -1e-4f && w[1] >= -1e-4f &&
                    w[2] >= -1e-4f)
                    under.push_back({w[0] * d.at[0][2] + w[1] * d.at[1][2] + w[2] * d.at[2][2], i, w});
            }
            std::sort(under.begin(), under.end(), [](const Under& a, const Under& b) { return a.h > b.h; });
            // (two faces at one height are one surface split at a shared edge: the next one down is past them)
            std::size_t pick = 0;
            if (f == 1)
                while (pick < under.size() && under[pick].h > under.front().h - 1e-3f) ++pick;
            if (pick < under.size()) return uv_at(faces_[under[pick].face], under[pick].w);
        }
        std::size_t best = of_face_[f].front();
        float nearest = 1e30f;
        for (const auto i : of_face_[f]) {
            const auto& d = faces_[i];
            const float cs = (d.at[0][0] + d.at[1][0] + d.at[2][0]) / 3.f, ct = (d.at[0][1] + d.at[1][1] + d.at[2][1]) / 3.f;
            const float dist = (cs - s) * (cs - s) + (ct - t) * (ct - t);
            if (dist < nearest) nearest = dist, best = i;
        }
        const auto& d = faces_[best];
        if (f != 2 && deck_barycentric({d.at[0][0], d.at[0][1]}, {d.at[1][0], d.at[1][1]}, {d.at[2][0], d.at[2][1]}, p, w)) return uv_at(d, w);
        return uv_at(d, {1.f, 1.f, 1.f}); // an edge face stands on end over (s, t): its middle
    }

private:
    static constexpr int cells = 32;
    static int cell(float x) { return std::clamp(static_cast<int>((x + 1.05f) / 2.1f * cells), 0, cells - 1); }
    const std::vector<DeckFace>& faces_;
    std::vector<std::vector<std::size_t>> grid_;
    std::array<std::vector<std::size_t>, 3> of_face_;
};

std::array<float, 4> sample_bilinear(const SkateTexture& t, float u, float v) {
    std::array<float, 4> out{};
    if (!t.width || !t.height || t.rgba.size() < std::size_t(t.width) * t.height * 4) return out;
    u -= std::floor(u), v -= std::floor(v);
    const float x = u * static_cast<float>(t.width) - 0.5f, y = v * static_cast<float>(t.height) - 0.5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    for (int k = 0; k < 4; ++k) {
        const int px = std::clamp(x0 + (k & 1), 0, static_cast<int>(t.width) - 1), py = std::clamp(y0 + (k >> 1), 0, static_cast<int>(t.height) - 1);
        const float w = ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
        const auto* s = &t.rgba[(static_cast<std::size_t>(py) * t.width + static_cast<std::size_t>(px)) * 4];
        for (std::size_t c = 0; c < 4; ++c) out[c] += w * s[c];
    }
    return out;
}

} // namespace

SkateTexture marquee_deck_texture(const SkateTexture& atlas, const CasPartGeometry& board, const CasPartGeometry& deck, std::uint32_t size) {
    const auto board_keep = deck_points(board), deck_keep = deck_points(deck);
    const auto from_frame = deck_frame(board, board_keep);
    auto to_frame = deck_frame(deck, deck_keep);
    if (to_frame.up == from_frame.up) to_frame.sign = from_frame.sign; // a deck alone has no trucks to tell its grip side: both boards share the rig's frame
    const auto from = deck_faces(board, board_keep, from_frame), to = deck_faces(deck, deck_keep, to_frame);
    const DeckLookup spot(from), to_spot(to);
    // the deck laid out; `turned`: the marquee deck read end for end (turned 180 degrees about its up)
    const auto lay = [&](bool turned) {
    SkateTexture out;
    out.name = atlas.name + "_deck";
    out.width = out.height = size;
    out.colour_space = atlas.colour_space;
    out.rgba.assign(static_cast<std::size_t>(size) * size * 4, 0);
    std::vector<std::uint8_t> done(static_cast<std::size_t>(size) * size, 0);
    const float side = static_cast<float>(size);
    for (const auto& d : to) {
        float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
        for (const auto& uv : d.uv) u0 = std::min(u0, uv[0]), u1 = std::max(u1, uv[0]), v0 = std::min(v0, uv[1]), v1 = std::max(v1, uv[1]);
        const int x0 = std::max(0, static_cast<int>(std::floor(u0 * side - 0.5f))), x1 = std::min(static_cast<int>(size) - 1, static_cast<int>(std::ceil(u1 * side)));
        const int y0 = std::max(0, static_cast<int>(std::floor(v0 * side - 0.5f))), y1 = std::min(static_cast<int>(size) - 1, static_cast<int>(std::ceil(v1 * side)));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                std::array<float, 3> w{};
                const std::array<float, 2> p{(static_cast<float>(x) + 0.5f) / side, (static_cast<float>(y) + 0.5f) / side};
                if (!deck_barycentric(d.uv[0], d.uv[1], d.uv[2], p, w) || w[0] < -1e-3f || w[1] < -1e-3f || w[2] < -1e-3f) continue;
                const float s = w[0] * d.at[0][0] + w[1] * d.at[1][0] + w[2] * d.at[2][0], t = w[0] * d.at[0][1] + w[1] * d.at[1][1] + w[2] * d.at[2][1];
                const auto uv = turned ? spot(d.face, -s, -t) : spot(d.face, s, t);
                if (!uv) continue;
                const auto c = sample_bilinear(atlas, (*uv)[0], (*uv)[1]);
                const auto at = static_cast<std::size_t>(y) * size + static_cast<std::size_t>(x);
                for (std::size_t k = 0; k < 4; ++k) out.rgba[at * 4 + k] = static_cast<std::uint8_t>(std::clamp(c[k] + 0.5f, 0.f, 255.f));
                done[at] = 1;
            }
    }
    // past the faces' edges: the colour beside them (eight steps out), the rest the deck's average (no seam where a mip reads past an edge)
    for (int pass = 0; pass < 8; ++pass) {
        auto next = done;
        for (std::uint32_t y = 0; y < size; ++y)
            for (std::uint32_t x = 0; x < size; ++x) {
                const auto at = static_cast<std::size_t>(y) * size + x;
                if (done[at]) continue;
                std::array<unsigned, 4> sum{};
                unsigned n = 0;
                const auto take = [&](std::uint32_t nx, std::uint32_t ny) {
                    const auto o = static_cast<std::size_t>(ny) * size + nx;
                    if (!done[o]) return;
                    for (std::size_t k = 0; k < 4; ++k) sum[k] += out.rgba[o * 4 + k];
                    ++n;
                };
                if (x > 0) take(x - 1, y);
                if (x + 1 < size) take(x + 1, y);
                if (y > 0) take(x, y - 1);
                if (y + 1 < size) take(x, y + 1);
                if (!n) continue;
                for (std::size_t k = 0; k < 4; ++k) out.rgba[at * 4 + k] = static_cast<std::uint8_t>(sum[k] / n);
                next[at] = 1;
            }
        done = std::move(next);
    }
    std::array<double, 4> mean{};
    std::size_t filled = 0;
    for (std::size_t i = 0; i < done.size(); ++i)
        if (done[i]) {
            for (std::size_t k = 0; k < 4; ++k) mean[k] += out.rgba[i * 4 + k];
            ++filled;
        }
    for (std::size_t i = 0; i < done.size(); ++i)
        if (!done[i])
            for (std::size_t k = 0; k < 4; ++k) out.rgba[i * 4 + k] = filled ? static_cast<std::uint8_t>(mean[k] / static_cast<double>(filled)) : 128;
    return out;
    };
    // Which way round: the graphic runs along the deck as its atlas holds it (upright, as Skate 3's decks' maps hold theirs: u along the
    // deck). Some marquee boards carry theirs end for end on the mesh (ai_skater_02's "ZERO" came out upside down beside "KROOKED" and
    // "BAKER"; a fit of the underside's coordinates does not tell, its baseplates and kicks muddle it): along the middle of the underside,
    // from 40 % of the way to one end to 40 % of the way to the other, the map's u grows one way on the marquee deck and the other on
    // Skate 3's: the deck is read turned 180 degrees about its up.
    const auto run = [](const DeckLookup& lookup) {
        const auto a = lookup(1, -0.4f, 0.f), b = lookup(1, 0.4f, 0.f);
        return a && b ? (*b)[0] - (*a)[0] : 0.f;
    };
    const float from_run = run(spot), to_run = run(to_spot);
    if (char* debug = nullptr; _dupenv_s(&debug, nullptr, "SKATE3_DECK_DEBUG") == 0 && debug && (std::free(debug), true))
        std::printf("DECK %s: the underside's u from end to end %.3f on the marquee deck, %.3f on Skate 3's\n", atlas.name.c_str(), from_run, to_run);
    return lay(from_run * to_run < 0.f);
}

// ==== griptape ==== (griptape.hpp) the deck map's texels under the grip faces, with a margin of 6 texels no other face reads
GripTexels deck_grip_texels(const CasPartGeometry& deck, std::uint32_t width, std::uint32_t height) {
    GripTexels out;
    out.width = width, out.height = height;
    out.on.assign(std::size_t(width) * height, 0);
    out.at.assign(out.on.size(), {0.f, 0.f});
    const auto keep = deck_points(deck);
    auto frame = deck_frame(deck, keep);
    out.aspect = frame.half[static_cast<std::size_t>(frame.along)] / frame.half[static_cast<std::size_t>(frame.across)];
    auto faces = deck_faces(deck, keep, frame);
    const auto middle = [&] { // the grip faces' mean v: the map's top half is the grip (a deck alone has no trucks to tell its up side by)
        float sum = 0.f, n = 0.f;
        for (const auto& d : faces) if (d.face == 0) for (const auto& uv : d.uv) sum += uv[1], n += 1.f;
        return n > 0.f ? sum / n : 1.f;
    };
    if (middle() > .5f) { frame.sign = -frame.sign; faces = deck_faces(deck, keep, frame); }
    std::vector<std::uint8_t> taken(out.on.size(), 0);
    for (const int pass : {0, 1}) // the grip, then what the other faces read (where both do, the grip keeps it)
        for (const auto& d : faces) {
            const bool grip = d.face == 0 && (d.uv[0][0] + d.uv[1][0] + d.uv[2][0]) / 3.f < .905f; // the rim's up-facing bevel reads the ply's strips (u > .91)
            if (grip != (pass == 0)) continue;
            const float w = static_cast<float>(width), h = static_cast<float>(height);
            const int x0 = std::max(0, static_cast<int>(std::floor(std::min({d.uv[0][0], d.uv[1][0], d.uv[2][0]}) * w - .5f)));
            const int x1 = std::min(static_cast<int>(width) - 1, static_cast<int>(std::ceil(std::max({d.uv[0][0], d.uv[1][0], d.uv[2][0]}) * w)));
            const int y0 = std::max(0, static_cast<int>(std::floor(std::min({d.uv[0][1], d.uv[1][1], d.uv[2][1]}) * h - .5f)));
            const int y1 = std::min(static_cast<int>(height) - 1, static_cast<int>(std::ceil(std::max({d.uv[0][1], d.uv[1][1], d.uv[2][1]}) * h)));
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    std::array<float, 3> b{};
                    const std::array<float, 2> p{(static_cast<float>(x) + .5f) / w, (static_cast<float>(y) + .5f) / h};
                    if (!deck_barycentric(d.uv[0], d.uv[1], d.uv[2], p, b) || b[0] < -1e-3f || b[1] < -1e-3f || b[2] < -1e-3f) continue;
                    const auto at = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
                    if (pass) { taken[at] = 1; continue; }
                    out.on[at] = 1;
                    for (std::size_t k = 0; k < 2; ++k) out.at[at][k] = b[0] * d.at[0][k] + b[1] * d.at[1][k] + b[2] * d.at[2][k];
                    out.at[at][0] = -out.at[at][0]; // (seen from above a picture is not mirrored)
                }
        }
    for (int step = 0; step < 6; ++step) {
        const auto was = out.on;
        for (std::uint32_t y = 0; y < height; ++y)
            for (std::uint32_t x = 0; x < width; ++x) {
                const auto at = std::size_t(y) * width + x;
                if (was[at] || taken[at]) continue;
                for (const auto from : {x > 0 ? at - 1 : at, x + 1 < width ? at + 1 : at, y > 0 ? at - width : at, y + 1 < height ? at + width : at})
                    if (was[from]) { out.on[at] = 2; out.at[at] = out.at[from]; break; }
            }
    }
    // the eight bolt heads, where Skate 3's own deck maps draw them
    constexpr std::array<std::array<float, 2>, 8> bolts{{{199.5f, 201.5f}, {259.5f, 200.5f}, {200.5f, 312.5f}, {261.5f, 314.f},
                                                         {664.f, 197.f}, {723.5f, 197.5f}, {665.5f, 306.5f}, {724.f, 306.5f}}};
    for (std::uint32_t y = 0; y < height / 2; ++y)
        for (std::uint32_t x = 0; x < width; ++x)
            for (const auto& b : bolts) {
                const float dx = ((static_cast<float>(x) + .5f) / static_cast<float>(width) * 1024.f - b[0]) / 6.f;
                const float dy = ((static_cast<float>(y) + .5f) / static_cast<float>(height) * 1024.f - b[1]) / 12.5f;
                if (auto& on = out.on[std::size_t(y) * width + x]; on && dx * dx + dy * dy <= 1.f) on = 3;
            }
    return out;
}

} // namespace skate3::assets
