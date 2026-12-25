// SPDX-License-Identifier: GPL-3.0-only
// ==== face / hand tattoos ==== the live builder (tools/deck_viewer/cas_live_skater.hpp) on Skate 3's own part data, asked as main.cpp's Edit
// Skater frame asks it; no window: the maps of the skater on show are kept here. Whatever way a look came on show, its maps are, byte for
// byte, those of a skater built whole with it (build_for_puppet, which keeps nothing of the set's):
//  - TattooFace / TattooHand lines: what reads, what is skipped, at most sixteen;
//  - the first tattoo and the last one gone build the skater, a moved one is painted in place, and only its part;
//  - of quick moves the last one shows, also one made while a part is being swapped; a repaint the viewer refuses is built whole;
//  - a moved tattoo and then other clothes, a recolour, another body shape, the look of before: never the charts of another moment;
//  - a picture at many places is held once; a sheet that cannot be read costs only its own tattoo; saved and read back.
// Writes only to its temporary folder.
#include "skate3/io/long_path.hpp"
#include "../../tools/deck_viewer/cas_live_skater.hpp"
#include <set>
#include <stdexcept>
using namespace skate3;
namespace fs = std::filesystem;
using viewer::host::CasLiveSkater;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }

// the sheets the inked parts on show hold: a private member (which an explicit instantiation may name)
template <auto Member> struct Reach { friend auto& inked_parts(CasLiveSkater& live) { return live.*Member; } };
template struct Reach<&CasLiveSkater::inked_>;
auto& inked_parts(CasLiveSkater&);

using Maps = std::map<std::pair<std::string, std::uint32_t>, assets::SkateTexture>; // by material and kind (18 / 19: the ink / colour chart)
static Maps by_name(std::vector<assets::MaterialMap> maps) {
    Maps out;
    for (auto& m : maps) out[{m.material, m.kind}] = std::move(m.texture);
    return out;
}
static bool same(const Maps& a, const Maps& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const auto& x, const auto& y) {
        const bool equal = x.first == y.first && x.second.width == y.second.width && x.second.height == y.second.height && x.second.rgba == y.second.rgba;
        if (!equal) std::cout << "    differs: " << x.first.first << " kind " << x.first.second << " / " << y.first.first << " kind " << y.first.second << '\n';
        return equal;
    });
}

// main.cpp's Edit Skater frame, with the shown maps in place of the viewer
struct Set {
    CasLiveSkater& live;
    Maps shown{};
    std::string look{}, ways{}; // the last one asked for; how what was asked for came on show
    std::uint64_t revision = 0;
    bool refuse = false; // the viewer does not take the next repaint

    bool patch(const std::vector<assets::MaterialMapPatch>& patches) { // DebugViewer::patch_character_maps
        for (const auto& p : patches) if (!shown.contains({p.material, p.kind})) return false;
        for (const auto& p : patches) {
            auto& map = shown.at({p.material, p.kind});
            if (p.image) map = *p.image;
            else if (!assets::patch_material_map_words(map, p.words)) return false;
        }
        return true;
    }
    void ask(const std::string& text) {
        auto r = CasLiveSkater::parse(look = text);
        r.revision = ++revision;
        const auto patches = live.retinted(r);
        if (patches && patch(*patches)) ways += "recolour ";
        else if (!patches && live.morphed(r)) ways += "morph ";
        else live.submit(std::move(r));
    }
    std::string settle() {
        while (live.busy()) {
            auto b = live.take();
            if (!b) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }
            if (b->failed) ways += "failed ";
            else if (!b->repaint) { shown = by_name(std::move(b->maps)); ways += "build "; }
            else if (!std::exchange(refuse, false) && patch(*b->repaint)) ways += "repaint ";
            else { ways += "refused "; live.forget_shown(); ask(look); }
        }
        return std::exchange(ways, {});
    }
    std::string show(const std::string& text) { ask(text); return settle(); }
    Maps whole(const std::string& text) { return by_name(live.build_for_puppet(CasLiveSkater::parse(text)).maps); }
    bool right() { return same(shown, whole(look)); }
    bool chart(const char* material, std::uint32_t kind = 18) const { return shown.contains({material, kind}); }
};

static std::string hex(std::uint64_t v) { std::ostringstream o; o << std::hex << v; return o.str(); }
static std::string tattoo(const char* slot, std::uint64_t sheet, std::array<float, 4> placement, int location, const std::string& picture = {}) {
    std::ostringstream o;
    o << (picture.empty() ? "stamp\t" : "stamp_png\t") << slot << '\t' << hex(sheet);
    for (const float v : placement) o << '\t' << v;
    o << '\t' << location;
    if (!picture.empty()) o << '\t' << picture << "\t1";
    o << '\n';
    return o.str();
}

static void lines() {
    const auto two = CasLiveSkater::parse(tattoo("TattooFace", 0xa1, {.5f, 2, .001f, -.002f}, 3) + tattoo("TattooHand", 0, {0, 2, 0, 0}, 1, "local-png:a.png"));
    check(two.ink.size() == 2 && two.stamps.empty() && two.ink[0].zone == assets::ink_zone_face && two.ink[0].location == 3 && two.ink[0].material == 0xa1 &&
              two.ink[0].placement == std::array<float, 4>{.5f, 2, .001f, -.002f} && two.ink[1].zone == assets::ink_zone_hand && two.ink[1].location == 1 &&
              two.ink[1].local_png == "local-png:a.png" && two.ink[1].file_revision == "1",
          "a face and a hand tattoo's lines are read");
    const auto odd = CasLiveSkater::parse("stamp\tTattooFace\n" "stamp\tTattooFace\t1\t0\t1\t0\t0\n" "stamp\tTattooFace\t1\tx\t1\t0\t0\t0\n" "stamp\tTattooHand\t1\t0\t1\t0\t0\t4\n"
                                          "stamp\tTattooHand\t1\t0\t1\t0\t0\t-1\n" "stamp\tTattooHand\t1\t0\t1\t0\t0\t99999999999999\n" "stamp_png\tTattooHand\t0\t0\t1\t0\t0\t1\n");
    check(odd.ink.empty() && odd.stamps.empty() && odd.key.empty(), "lines that do not read are skipped");
    const auto far = CasLiveSkater::parse("stamp\tTattooFace\t1\tnan\tinf\t1e9\t-1e9\t2\n");
    check(far.ink.size() == 1 && far.ink[0].placement == assets::checked_ink_placement(assets::ink_zone_face, 2, far.ink[0].placement), "a placement out of reach is brought back");
    std::string many;
    for (int i = 0; i < 40; ++i) many += tattoo("TattooHand", 1, {0, 1, 0, 0}, 0);
    check(CasLiveSkater::parse(many).ink.size() == assets::cas_ink_most, "sixteen at most");
}

int main() try {
    lines();

    // Skate 3's own data alone, one of its tattoo sheets' files missing
    const auto createacharacter = assets::find_createacharacter_big();
    check(!createacharacter.empty(), "the game's data");
    const auto game = assets::open_cas_sources(createacharacter, {});
    auto db = std::make_shared<assets::CasDb>(*game->db);
    std::vector<std::uint64_t> sheets;
    for (const auto& [id, m] : db->materials)
        if (!m.attribute("TattooCategory").empty() && m.attribute("TattooCategory") != "none" && std::any_of(m.textures.begin(), m.textures.end(), [](const auto& t) { return t.first == "decal"; }))
            sheets.push_back(id);
    std::sort(sheets.begin(), sheets.end());
    check(sheets.size() > 4, "the game's tattoo sheets");
    const auto missing = sheets[4];
    for (auto& [channel, texture] : db->materials.at(missing).textures) if (channel == "decal") texture = 0xdeadbeef;
    auto sources = std::make_shared<assets::CasSources>(*game);
    sources->db = db;
    CasLiveSkater live;
    check(live.open(sources, assets::find_cas_game_file("big/db.big").parent_path().parent_path(), "private"), "the live builder");

    const auto part = [&](const std::string& slot, const std::string& name, const std::string& beard = {}) -> std::string {
        for (const auto id : db->model_order) {
            const auto& m = db->models.at(id);
            if (m.slot != slot || (name.empty() ? m.attribute("Gender") != "male" : m.name != name)) continue;
            for (const auto& loop : m.material_loops)
                for (const auto material : loop)
                    if (const auto at = db->materials.find(material); at != db->materials.end() && at->second.shader.find("pedestrian") == std::string::npos &&
                                                                      (beard.empty() || at->second.attribute("FacialHairStyle") == beard))
                        return "select\t" + slot + '\t' + hex(id) + '\t' + hex(material) + '\n';
        }
        throw std::runtime_error("no part " + slot + ' ' + name);
    };
    // a beard painted into the head's map and brows laid over it (no ink on either); a woman without a top (her torso has the hands)
    const std::string man = part("Rostral", "head_mesh", "full beard") + "tint\tFaceBrow\t0.4,0.2,0.1\t0,0,0\n" + part("Arm", "male_arms_wristdown") + "male\t1\n";
    const std::string woman = part("Rostral", "female_thin_head") + part("OuterTorso", "arms_female_wholetorso_female") + "male\t0\n";
    const std::string hat = part("Hat", "");
    const auto faces = [&](float x) { return tattoo("TattooFace", sheets[0], {40 * x, 2, x, 0}, 1) + tattoo("TattooFace", sheets[1], {0, 3, 0, x}, 0); };
    const auto hands = [&](float x) { return tattoo("TattooHand", sheets[2], {0, 2, x, 0}, 0) + tattoo("TattooHand", sheets[3], {40 * x, 4, 0, 0}, 3); };

    for (const auto& [who, body, skin] : {std::tuple{std::string("a man in sleeves: "), man, "Retail_Arm"}, {std::string("a woman without a top: "), woman, "Retail_OuterTorso"}}) {
        Set set{live};
        check(set.show(body) == "build " && !set.chart("Retail_Rostral") && !set.chart(skin) && set.right(), who + "no charts without a tattoo");
        const auto plain = set.shown;
        check(set.show(body + faces(0) + hands(0)) == "build " && set.chart("Retail_Rostral") && set.chart(skin) && !set.chart(skin, 19) && set.right(), who + "the first tattoos are a build");
        const auto first = set.shown;

        std::string ways;
        for (int i = 1; i <= 6; ++i) ways += set.show(body + faces(.001f * i) + hands(.001f * i));
        check(ways == "repaint repaint repaint repaint repaint repaint " && set.shown.at({skin, 18}).rgba != first.at({skin, 18}).rgba && set.right(), who + "moved ones are painted in place, as a build has them");
        const auto before = set.shown;
        check(set.show(body + faces(.006f) + hands(.009f)) == "repaint " && set.right(), who + "one zone's moved");
        check(std::all_of(before.begin(), before.end(), [&](const auto& m) { return m.first.first == skin || set.shown.at(m.first).rgba == m.second.rgba; }), who + "the head is left alone");

        for (int i = 1; i <= 12; ++i) set.ask(body + faces(-.001f * i) + hands(.001f * i)); // (nothing taken in between: the first is painted, then the newest)
        check(set.settle() == "repaint repaint " && set.right(), who + "of twelve quick moves the last one shows");

        check(set.show(body + hat + faces(-.012f) + hands(.012f)) == "build " && set.right(), who + "a hat with moved ones on");
        check(set.show(body + hat + faces(.003f) + hands(.003f)) == "repaint " && set.right(), who + "moved again");
        check(set.show(body + faces(-.012f) + hands(.012f)) == "build " && set.right(), who + "the hat off and the tattoos back in one step");
        check(set.show(body + faces(.003f) + hands(.003f)) == "repaint " && set.right(), who + "and moved to where they were");
        set.ask(body + hat + faces(0) + hands(0));
        for (int i = 1; i <= 3; ++i) set.ask(body + hat + faces(.002f * i) + hands(.002f * i));
        set.settle();
        check(set.right(), who + "moved while the hat was still being put on");

        const std::string tan = "tint\t" + std::string(skin + 7) + "\t0.6,0.5,0.4\t1,1,1\n";
        check(set.show(body + hat + tan + faces(.006f) + hands(.006f)) == "recolour " && set.right(), who + "a recolour stays in place");
        check(set.show(body + hat + tan + faces(.002f) + hands(.002f)) == "repaint " && set.right(), who + "and a move after it");

        std::string fat;
        for (const char* v : {"0.2", "0.5", "0.8"}) set.ask(body + hat + tan + (fat = std::string("scalar\tmorphs.fat\t") + v + '\n') + faces(.002f) + hands(.002f));
        set.settle(); // (whichever way it goes)
        check(set.right(), who + "another body shape under them");
        check(set.show(body + hat + tan + fat + faces(.005f) + hands(.005f)) == "repaint " && set.right(), who + "and a move on it");

        set.refuse = true;
        check(set.show(body + hat + tan + fat + faces(.004f) + hands(.004f)) == "refused build " && set.right(), who + "a repaint the viewer refuses is built whole");

        check(set.show(body + faces(.006f)) == "build " && !set.chart(skin) && set.chart("Retail_Rostral") && set.right(), who + "the last hand tattoo gone is a build, the face's moved with it");
        check(set.show(body) == "build " && same(set.shown, plain), who + "and with the last one the skater is as before");
    }

    { // sixteen places, two pictures: a sheet of the game's and one of the player's
        assets::SkateTexture picture;
        picture.width = picture.height = 512;
        for (int i = 0; i < 512 * 512; ++i) for (const int v : {200, i % 256, i / 1024, (i / 64 + i / 32768) % 2 * 255}) picture.rgba.push_back(static_cast<std::uint8_t>(v));
        assets::set_streamed_cas_graphic("a1.png", {{std::make_shared<const assets::SkateTexture>(std::move(picture))}});
        const auto look = [&](float x) {
            std::string s = man;
            for (int i = 0; i < 16; ++i) { // (the forehead's 10 cm wide: over the brows)
                const int at = i / 2 % 4;
                s += tattoo(i < 8 ? "TattooFace" : "TattooHand", i % 2 ? 0 : sheets[0], {0, 1.f + at, x, 0}, at, i % 2 ? "net-png:a1.png" : "");
            }
            return s;
        };
        const auto held = [&] {
            std::vector<const void*> out;
            for (const auto& [slot, e] : inked_parts(live)) for (const auto& k : e.ink) out.push_back(k.sheet.get());
            return out;
        };
        Set set{live};
        set.show(man + faces(0) + hands(0));
        check(set.show(look(0)) == "build " && set.chart("Retail_Rostral", 19) && set.chart("Retail_Arm", 19) && set.right(), "the first of the player's pictures is a build, with colour charts");
        const auto were = held();
        check(were.size() == 16 && std::set(were.begin(), were.end()).size() == 2, "two pictures at sixteen places are held twice, not sixteen times");
        check(set.show(look(.002f)) == "repaint " && set.right() && held() == were, "all sixteen moved at once, nothing read again");

        const auto dir = fs::temp_directory_path() / "skate3-ink-live-tests";
        fs::remove_all(dir);
        fs::create_directories(dir);
        const bool saved = live.save(CasLiveSkater::parse(set.look), dir / "skater.s3skater");
        const auto back = saved ? by_name(assets::load_material_maps(dir / "skater.native.s3matx")) : Maps{};
        fs::remove_all(dir);
        check(saved && same(back, set.shown), "saved and read back as shown");
    }
    { // the sheet whose file is missing, beside a good one
        Set set{live};
        const auto good = man + tattoo("TattooFace", sheets[0], {0, 2, 0, 0}, 1), bad = tattoo("TattooFace", missing, {0, 2, 0, 0}, 0);
        const auto without = set.whole(good + hat);
        set.show(good);
        check(set.show(good + hat + bad) == "build " && same(set.shown, without), "a sheet that cannot be read costs the head none of its maps");
        set.show(good + hat);
        check(set.show(good + hat + bad) == "repaint " && same(set.shown, without), "nor when it is put on in place");
    }
    std::cout << "live face / hand tattoos: all checks passed\n";
    return 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
