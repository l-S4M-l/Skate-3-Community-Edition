// SPDX-License-Identifier: GPL-3.0-only
// ==== Skate 1 / 2 pros ==== (foreign_pros.hpp) the list, its maps in Skate 3's terms, and nothing without the other games' files. With
// the player's own Skate 2 / Skate 1 (SKATE2_DATA / SKATE1_DATA): every one listed is in his game, his stance the one his game gives him.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/foreign_pros.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

using namespace skate3::assets;

namespace {
unsigned checks = 0;
void require(bool ok, const std::string& what) {
    ++checks;
    if (!ok) throw std::runtime_error(what);
}
SkateTexture flat(std::array<std::uint8_t, 4> c) {
    SkateTexture t;
    t.width = t.height = 1;
    t.rgba.assign(c.begin(), c.end());
    return t;
}
const SkateTexture& map_of(const std::vector<std::pair<std::string, SkateTexture>>& maps, std::string_view channel) {
    const auto at = std::find_if(maps.begin(), maps.end(), [&](const auto& m) { return m.first == channel; });
    require(at != maps.end(), "no " + std::string(channel) + " map");
    return at->second;
}
} // namespace

int main() {
    try {
        std::set<std::string_view> seen;
        const ForeignPro* before = nullptr;
        for (const auto& p : foreign_pros()) {
            const std::string who(p.recipe);
            require(seen.insert(p.recipe).second, who + " is listed twice");
            require(p.recipe.starts_with("s2_") || p.recipe.starts_with("s1_"), who + " names no game");
            require(p.recipe.size() <= 48 && std::all_of(p.recipe.begin(), p.recipe.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }),
                    who + " cannot go online (online::valid_look_name)");
            require(!p.recipe.ends_with("_prop") && p.source_recipe() != "dem_bones" && !p.source_recipe().starts_with("z_") && !p.source_recipe().starts_with("security"), who + " is not a skater");
            require(find_foreign_pro(p.recipe) == &p, who + " is not found by name");
            if (before && before->game() == p.game()) {
                require(before->pro || !p.pro, who + ": the pros come before the others");
                if (before->pro == p.pro) require(before->name < p.name, who + " is out of order");
            } else if (before) require(p.game() == CosmeticSource::skate1, "Skate 2 comes before Skate 1");
            before = &p;
        }
        require(foreign_pros().size() == 64, "36 of Skate 2 and 28 of Skate 1");
        require(!find_foreign_pro("mike_carroll") && !find_foreign_pro("s2_") && !find_foreign_pro(""), "a Skate 3 recipe is none of them");

        // Skate 1's strands have no colour picture: the map is both, and keeps its colours
        std::vector<std::pair<std::string, SkateTexture>> hair{{"transparency", flat({90, 60, 30, 200})}, {"specular", flat({100, 100, 100, 255})}};
        skate1_maps_to_skate3(hair, Skate1Maps::hair, true);
        require(map_of(hair, "diffuse").rgba[0] == 90 && map_of(hair, "diffuse").rgba[2] == 30 && map_of(hair, "alpha").rgba[0] == 255, "hair keeps its colour and gets a cut-out");
        // the fringe (left half of the map) takes the first tint and no shine, the hair the second and Skate 3's strength of it
        CasPartGeometry cut;
        cut.model.vertices.resize(8);
        for (std::size_t i = 0; i < 8; ++i) cut.model.vertices[i].uv[0] = (i < 4 ? 0.f : .5f) + (i % 2 ? .5f : 0.f), cut.model.vertices[i].uv[1] = i % 4 < 2 ? 0.f : 1.f;
        cut.hair_blend = {0, 0, 0, 0, 1, 1, 1, 1};
        cut.model.indices = {0, 1, 2, 1, 3, 2, 4, 5, 6, 5, 7, 6};
        SkateTexture strands;
        strands.width = strands.height = 16;
        for (std::size_t i = 0; i < 256; ++i) strands.rgba.insert(strands.rgba.end(), {200, 200, 200, 255});
        auto plain = strands;
        const std::array<std::array<float, 3>, 2> tints{{{.5f, .5f, .5f}, {1.f, .25f, 1.f}}};
        paint_skate1_hair(strands, cut, tints);
        const auto at = [&](std::size_t x) { return &strands.rgba[(8 * 16 + x) * 4]; };
        require(at(3)[0] == 100 && at(3)[3] == 0 && at(12)[0] == 200 && at(12)[1] == 50 && at(12)[3] == 111, "Skate 1's fringe and hair take their own tint and shine");
        cut.hair_blend.clear();
        paint_skate1_hair(plain, cut, tints);
        require(plain.rgba[12] == 200 && plain.rgba[13] == 50 && plain.rgba[15] == 111, "hair without the pair is all hair");
        std::vector<std::pair<std::string, SkateTexture>> cloth{{"diffuse", flat({9, 9, 9, 255})}, {"specular", flat({40, 40, 40, 255})}, {"normal", flat({10, 20, 255, 255})}};
        auto skin = cloth;
        skate1_maps_to_skate3(cloth, Skate1Maps::cloth);
        require(map_of(cloth, "diffuse").rgba[3] == 40 && map_of(cloth, "normal").rgba[1] == 20 && map_of(cloth, "normal").rgba[3] == 10, "cloth: gloss in the alpha, the normal repacked");
        skate1_maps_to_skate3(skin, Skate1Maps::skin);
        require(map_of(skin, "diffuse").rgba[3] == 255 && map_of(skin, "specular").rgba[0] == 40, "skin: the alpha stays, the shine is the specular map");
        std::vector<std::pair<std::string, SkateTexture>> skin2{{"diffuse", flat({50, 60, 70, 33})}};
        skate2_skin_to_skate3(skin2);
        require(map_of(skin2, "diffuse").rgba[3] == 255 && map_of(skin2, "specular").rgba[0] == 33, "Skate 2's skin: its alpha is the shine");

        for (const auto game : {CosmeticSource::skate2, CosmeticSource::skate1}) {
            const auto big = foreign_marquee(game);
            if (!big) { std::cout << "SKIP " << cosmetic_source_title(game) << " is not set up\n"; continue; }
            for (const auto& p : foreign_pros()) if (p.game() == game) require(foreign_pro_available(p), std::string(p.recipe) + " is not in his game");
        }
        if (const auto data = find_skate2_data(); data && foreign_marquee(CosmeticSource::skate2)) { // his stance: Skate 2's own record
            const auto db = skate2_vault(*data);
            for (const auto& p : foreign_pros()) {
                if (p.game() != CosmeticSource::skate2) continue;
                bool found = false;
                for (const auto& c : db->collections()) {
                    if (c.class_key != attrib_hash64("characters_marquee")) continue;
                    const auto recipe = db->resolve_field(c, "recipe"), regular = db->resolve_field(c, 0xA43E91B7F8380244ull);
                    if (!recipe || !recipe->value || recipe->value->text() != p.source_recipe() || !regular || !regular->value) continue;
                    found = true;
                    require((regular->value->raw[0] != 0) == p.regular, std::string(p.recipe) + " stands the other way in Skate 2");
                }
                require(found, std::string(p.recipe) + " has no characters_marquee record");
            }
        }
        if (const auto big = foreign_marquee(CosmeticSource::skate1)) { // Mark Gonzales' dark grey, and a white class
            const auto tint = [&](const std::string& who) {
                for (const auto& e : big->entries()) {
                    auto path = e.path; // (some of its folders are in capitals)
                    for (auto& c : path) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (path.find("marquee/model/" + who + "/hair/") != std::string::npos) return skate1_hair_tints(big->read(e));
                }
                throw std::runtime_error(who + " has no hair in Skate 1's marquee.big");
            };
            const auto gonzales = tint("mark_gonzales"), hsu = tint("jerry_hsu");
            std::cout << "Mark Gonzales' hair " << gonzales[0][0] << " and " << gonzales[1][0] << '\n';
            require(gonzales[0] != gonzales[1] && std::min(gonzales[0][0], gonzales[1][0]) < 0.6f && hsu[1][0] == 1.f, "Skate 1's own hair colours");
        }

        // without the files: none of them, nothing thrown
#ifdef _WIN32
        _putenv_s("SKATE2_DATA", "no such folder"), _putenv_s("SKATE1_DATA", "no such folder");
#else
        setenv("SKATE2_DATA", "no such folder", 1), setenv("SKATE1_DATA", "no such folder", 1);
#endif
        require(!foreign_marquee(CosmeticSource::skate1), "Skate 1 is gone");
        if (!find_skate2_data()) // (a "skate 2 data" folder above the test's is found without the setting)
            for (const auto& p : foreign_pros()) require(!foreign_pro_available(p), std::string(p.recipe) + " is offered without his game");
        std::cout << "PASS " << checks << " Skate 1 / 2 pro checks\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
