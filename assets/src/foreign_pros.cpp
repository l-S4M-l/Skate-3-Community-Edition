// SPDX-License-Identifier: GPL-3.0-only
// ==== Skate 1 / 2 pros ==== (foreign_pros.hpp)
#include "skate3/assets/foreign_pros.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace skate3::assets {
namespace {

// Stances. Skate 2: RECOVERED, its db.big characters_marquee, the regular flag Skate 3's roster reads (foreign_pros_tests checks each row
// against the player's disc). Skate 1's pros: RECOVERED, its NISBackEnd::Init 0x83870DC0 (mIsGoofy per pro). Its other characters have
// no stance in its files: INFERRED, the same person's in Skate 2, and for Eric, Joel and Fabio (in no other game) the record's default.
constexpr ForeignPro kPros[] = {
    {"s2_alex_chalmers", "Alex Chalmers", true, false, "alex_chalmers"},
    {"s2_attiba_jefferson", "Atiba Jefferson", true, true, "attiba_jefferson"},
    {"s2_brayden_szafranski", "Braydon Szafranski", true, true, "brayden_szafranski"},
    {"s2_chris_cole", "Chris Cole", true, true, "chris_cole"},
    {"s2_chris_haslam", "Chris Haslam", true, false, "chris_haslam"},
    {"s2_colin_mckay", "Colin McKay", true, false, "colin_mckay"},
    {"s2_danny_way", "Danny Way", true, true, "danny_way"},
    {"s2_darren_navarette", "Darren Navarrette", true, true, "darren_navarette"},
    {"s2_dennis_busenitz", "Dennis Busenitz", true, false, "dennis_busenitz"},
    {"s2_eric_koston", "Eric Koston", true, false, "eric_koston"},
    {"s2_jake_brown", "Jake Brown", true, false, "jake_brown"},
    {"s2_jason_dill", "Jason Dill", true, true, "jason_dill"},
    {"s2_jerry_hsu", "Jerry Hsu", true, false, "jerry_hsu"},
    {"s2_john_cardiel", "John Cardiel", true, false, "john_cardiel"},
    {"s2_john_rattray", "John Rattray", true, true, "john_rattray"},
    {"s2_lucas_puig", "Lucas Puig", true, true, "lucas_puig"},
    {"s2_marc_johnson", "Marc Johnson", true, true, "marc_johnson"},
    {"s2_mark_appleyard", "Mark Appleyard", true, false, "mark_appleyard"},
    {"s2_michael_burnette", "Michael Burnett", true, false, "michael_burnette"},
    {"s2_mike_carroll", "Mike Carroll", true, false, "mike_carroll"},
    {"s2_pj_ladd", "PJ Ladd", true, true, "pj_ladd"},
    {"s2_pat_duffy", "Pat Duffy", true, false, "pat_duffy"},
    {"s2_ray_barbee", "Ray Barbee", true, false, "ray_barbee"},
    {"s2_rob_dyrdek", "Rob Dyrdek", true, false, "rob_dyrdek"},
    {"s2_ryan_gallant", "Ryan Gallant", true, false, "ryan_gallant"},
    {"s2_ryan_smith", "Ryan Smith", true, true, "ryan_smith"},
    {"s2_terry_kennedy", "Terry Kennedy", true, true, "terry_kennedy"},
    {"s2_big_black", "Big Black", false, false, "big_black"},
    {"s2_cuz", "Cuz", false, false, "cuz"},
    {"s2_freeway", "Freeway", false, false, ""},
    {"s2_mike", "Mike", false, false, "mike_prop"},
    {"s2_giovanni_reda", "Reda", false, true, "giovanni_reda"},
    {"s2_sammy", "Sammy", false, false, "sammy"},
    {"s2_seb", "Seb", false, true, "seb"},
    {"s2_shingo", "Shingo", false, false, "shingo"},
    {"s2_slappy", "Slappy", false, false, ""},

    {"s1_alex_chalmers", "Alex Chalmers", true, false, "alex_chalmers"},
    {"s1_ali_boulala", "Ali Boulala", true, false, ""},
    {"s1_chris_cole", "Chris Cole", true, true, "chris_cole"},
    {"s1_chris_haslam", "Chris Haslam", true, false, "chris_haslam"},
    {"s1_colin_mckay", "Colin McKay", true, false, "colin_mckay"},
    {"s1_danny_way", "Danny Way", true, true, "danny_way"},
    {"s1_dennis_busenitz", "Dennis Busenitz", true, false, "dennis_busenitz"},
    {"s1_jason_dill", "Jason Dill", true, true, "jason_dill"},
    {"s1_jerry_hsu", "Jerry Hsu", true, false, "jerry_hsu"},
    {"s1_john_rattray", "John Rattray", true, true, "john_rattray"},
    {"s1_mark_gonzales", "Mark Gonzales", true, false, ""},
    {"s1_mike_carroll", "Mike Carroll", true, false, "mike_carroll"},
    {"s1_pj_ladd", "PJ Ladd", true, true, "pj_ladd"},
    {"s1_pat_duffy", "Pat Duffy", true, false, "pat_duffy"},
    {"s1_paul_rodriguez", "Paul Rodriguez", true, false, ""},
    {"s1_rob_dyrdek", "Rob Dyrdek", true, false, "rob_dyrdek"},
    {"s1_rhyan_gallant", "Ryan Gallant", true, false, "ryan_gallant"},
    {"s1_ryan_smith", "Ryan Smith", true, true, "ryan_smith"},
    {"s1_terry_kennedy", "Terry Kennedy", true, true, "terry_kennedy"},
    {"s1_big_black", "Big Black", false, false, "big_black"},
    {"s1_ip_eric", "Eric", false, false, ""},
    {"s1_ip_fabio", "Fabio", false, false, ""},
    {"s1_ip_freeway", "Freeway", false, false, ""},
    {"s1_ip_joel", "Joel", false, false, ""},
    {"s1_ip_mike1", "Mike", false, false, "mike_prop"},
    {"s1_ip_sammy", "Sammy", false, false, "sammy"},
    {"s1_ip_shingo", "Shingo", false, false, "shingo"},
    {"s1_ip_slappy", "Slappy", false, false, ""},
};

std::optional<std::filesystem::path> game_data(CosmeticSource game) {
    return game == CosmeticSource::skate2 ? find_skate2_data() : game == CosmeticSource::skate1 ? find_skate1_data() : std::nullopt;
}

} // namespace

std::span<const ForeignPro> foreign_pros() { return kPros; }

const ForeignPro* find_foreign_pro(std::string_view recipe) {
    for (const auto& p : kPros)
        if (p.recipe == recipe) return &p;
    return nullptr;
}

std::shared_ptr<const BigArchive> foreign_marquee(CosmeticSource game) {
    static std::mutex mutex;
    static std::map<std::filesystem::path, std::shared_ptr<const BigArchive>> opened; // (one that cannot be read stays nullptr, logged once)
    const auto data = game_data(game);
    if (!data) return nullptr;
    const auto path = *data / "content" / "marquee.big";
    std::lock_guard lock(mutex);
    const auto [at, first] = opened.try_emplace(path);
    if (first) try {
        std::error_code ec;
        if (skate3::io::is_regular_file(path, ec)) at->second = std::make_shared<const BigArchive>(path, false);
        else std::cout << "FOREIGN_PROS no " << path.string() << '\n';
    } catch (const std::exception& e) { std::cout << "FOREIGN_PROS " << path.string() << " unreadable: " << e.what() << '\n'; }
    return at->second;
}

bool foreign_pro_available(const ForeignPro& pro) {
    const auto big = foreign_marquee(pro.game());
    return big && big->find("data/content/recipe/marquee/" + std::string(pro.source_recipe()) + ".xml");
}

std::array<std::array<float, 3>, 2> skate1_hair_tints(std::span<const std::uint8_t> rx2) {
    // material class (its key: most names are hashed in the database) -> its two tints, read once
    static const auto tints = [] {
        std::unordered_map<std::uint64_t, std::array<std::array<float, 3>, 2>> out;
        const auto data = find_skate1_data();
        if (!data) return out;
        try {
            const auto slurp = [&](const char* name) {
                skate3::io::ifstream in(*data / "db" / name, std::ios::binary);
                return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            };
            const auto vlt = slurp("skater.vlt"), bin = slurp("skater.bin");
            const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
            const auto tint = [&](const AttribCollection& c, std::string_view field) -> std::optional<std::array<float, 3>> {
                const auto f = db.resolve_field(c, field);
                if (!f || !f->value || f->value->raw.size() < 12) return std::nullopt;
                std::array<float, 3> rgb{};
                for (std::size_t k = 0; k < 3; ++k) {
                    std::uint32_t word = 0;
                    for (std::size_t b = 0; b < 4; ++b) word = word << 8 | f->value->raw[k * 4 + b];
                    rgb[k] = std::bit_cast<float>(word);
                    if (!(rgb[k] >= 0.f && rgb[k] <= 1.f)) return std::nullopt;
                }
                return rgb;
            };
            for (const auto& c : db.collections()) {
                if (c.class_key != attrib_hash64("material_model")) continue;
                const auto tip = tint(c, "diffuse_tint");
                if (!tip) continue;
                out[c.key] = {tint(c, "diffuse_tint0").value_or(*tip), *tip};
            }
        } catch (const std::exception& e) { std::cout << "FOREIGN_PROS Skate 1's hair colours left out: " << e.what() << '\n'; }
        return out;
    }();
    // the part names its classes "model_<class>" (a cap and the hair under it are two)
    constexpr std::string_view prefix = "model_";
    const std::string_view text(reinterpret_cast<const char*>(rx2.data()), rx2.size());
    for (auto at = text.find(prefix); at != std::string_view::npos; at = text.find(prefix, at + 1)) {
        const auto name = text.substr(at + prefix.size(), std::min<std::size_t>(text.find('\0', at), text.size()) - at - prefix.size());
        if (name.find("hair") == std::string_view::npos) continue;
        if (const auto found = tints.find(attrib_hash64(name)); found != tints.end()) return found->second;
    }
    return {{{1.f, 1.f, 1.f}, {1.f, 1.f, 1.f}}};
}

void paint_skate1_hair(SkateTexture& diffuse, const CasPartGeometry& hair, const std::array<std::array<float, 3>, 2>& tints) {
    const int w = static_cast<int>(diffuse.width), h = static_cast<int>(diffuse.height);
    if (w <= 0 || h <= 0 || diffuse.rgba.size() < std::size_t(w) * h * 4) return;
    std::vector<float> blend(std::size_t(w) * h, 1.f); // (hair without the pair is drawn by hairnormalspec.psh: diffuse_tint alone)
    const auto& index = hair.model.indices;
    if (hair.hair_blend.size() == hair.model.vertices.size())
        for (std::size_t t = 0; t + 2 < index.size(); t += 3) {
            std::array<double, 3> x{}, y{}, b{};
            for (std::size_t k = 0; k < 3; ++k) {
                const auto& v = hair.model.vertices[index[t + k]];
                x[k] = v.uv[0] * w - 0.5, y[k] = v.uv[1] * h - 0.5, b[k] = std::clamp(hair.hair_blend[index[t + k]], 0.f, 1.f);
            }
            const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
            const auto [x0, x1] = std::minmax_element(x.begin(), x.end());
            const auto [y0, y1] = std::minmax_element(y.begin(), y.end());
            if (std::abs(area) < 1e-6 || *x1 - *x0 > 2. * w || *y1 - *y0 > 2. * h) continue; // (no surface; more than the map twice over)
            for (int py = static_cast<int>(std::floor(*y0)) - 1; py <= static_cast<int>(std::ceil(*y1)) + 1; ++py)
                for (int px = static_cast<int>(std::floor(*x0)) - 1; px <= static_cast<int>(std::ceil(*x1)) + 1; ++px) {
                    double sum = 0., total = 0.;
                    bool in = true;
                    for (std::size_t k = 0; k < 3 && in; ++k) {
                        const auto i = (k + 1) % 3, j = (k + 2) % 3;
                        const double part = ((x[i] - px) * (y[j] - py) - (x[j] - px) * (y[i] - py)) / area;
                        in = part * std::abs(area) >= -std::hypot(x[j] - x[i], y[j] - y[i]); // a texel past each edge: its filtering reads it
                        const double share = std::max(part, 0.);
                        sum += share * b[k], total += share;
                    }
                    if (in && total > 0.) blend[std::size_t((py % h + h) % h) * w + std::size_t((px % w + w) % w)] = static_cast<float>(sum / total);
                }
        }
    for (std::size_t i = 0; i < blend.size(); ++i) {
        for (std::size_t k = 0; k < 3; ++k) diffuse.rgba[i * 4 + k] = static_cast<std::uint8_t>(diffuse.rgba[i * 4 + k] * std::lerp(tints[0][k], tints[1][k], blend[i]) + 0.5f);
        // the shine: Skate 1's mask runs to 255, the alpha Skate 3's hair reads it from to 111 (its own hair maps)
        diffuse.rgba[i * 4 + 3] = static_cast<std::uint8_t>(diffuse.rgba[i * 4 + 3] * blend[i] * (111.f / 255.f) + 0.5f);
    }
}

} // namespace skate3::assets
