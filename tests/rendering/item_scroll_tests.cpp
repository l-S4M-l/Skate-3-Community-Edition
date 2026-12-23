// SPDX-License-Identifier: GPL-3.0-only
// ==== item scrolling ==== (user 2026-12-23: a list stood still on one item for seconds) Edit Skater with its real movie and the live
// builder, no window, each part file made to wait as on a busy disk (CasLiveSkater::read_delay_ms):
//  - every press steps a selector row while a part is still being built, and the skater ends on the last one;
//  - a slow build is given up for a newer request; going back to the skater on show does not leave the one being built on it;
//  - a pack item whose mesh cannot be read is left out, and the next one is built;
//  - Finish's Yes waits for the last pick (its photo is of the skater on show).
// The row is Facial Hair's Style (each step is another head). The pack is generated here (hats: a small dome and a flat picture each).
// Writes only to its temporary folder.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "../../tools/deck_viewer/cas_live_skater.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <thread>
using namespace skate3;
namespace fs = std::filesystem;
using viewer::host::CasLiveSkater;
using assets::FeInput;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }

static std::string dome_glb() {
    constexpr int rings = 6, sides = 12;
    std::vector<float> p, uv;
    std::vector<std::uint32_t> idx;
    for (int r = 0; r <= rings; ++r)
        for (int s = 0; s <= sides; ++s) {
            const float a = 1.5f * float(r) / rings, b = 6.2831853f * float(s) / sides;
            for (const float v : {.12f * std::sin(a) * std::cos(b), 1.7f + .12f * std::cos(a), .12f * std::sin(a) * std::sin(b)}) p.push_back(v);
            for (const float v : {float(s) / sides, float(r) / rings}) uv.push_back(v);
            if (r < rings && s < sides)
                for (const int i : {0, 1, sides + 1, 1, sides + 2, sides + 1}) idx.push_back(std::uint32_t(r * (sides + 1) + s + i));
        }
    const auto a = p.size() * 4, b = uv.size() * 4, c = idx.size() * 4;
    const auto n = [](std::size_t v) { return std::to_string(v); };
    std::string json = R"({"asset":{"version":"2.0"},"nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2}]}],"buffers":[{"byteLength":)" + n(a + b + c) +
        R"(}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":)" + n(a) + R"(},{"buffer":0,"byteOffset":)" + n(a) + R"(,"byteLength":)" + n(b) +
        R"(},{"buffer":0,"byteOffset":)" + n(a + b) + R"(,"byteLength":)" + n(c) + R"(}],"accessors":[{"bufferView":0,"componentType":5126,"count":)" + n(p.size() / 3) +
        R"(,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":)" + n(uv.size() / 2) + R"(,"type":"VEC2"},{"bufferView":2,"componentType":5125,"count":)" + n(idx.size()) + R"(,"type":"SCALAR"}]})";
    json.resize((json.size() + 3) & ~std::size_t{3}, ' ');
    std::string out;
    const auto word = [&](std::size_t v) { const auto u = static_cast<std::uint32_t>(v); out.append(reinterpret_cast<const char*>(&u), 4); };
    word(0x46546C67u); word(2); word(12 + 8 + json.size() + 8 + a + b + c);
    word(json.size()); word(0x4E4F534Au); out += json;
    word(a + b + c); word(0x004E4942u);
    out.append(reinterpret_cast<const char*>(p.data()), a).append(reinterpret_cast<const char*>(uv.data()), b).append(reinterpret_cast<const char*>(idx.data()), c);
    return out;
}
static void write_pack(const fs::path& packs, int items, int broken) {
    const auto pack = packs / "scroll";
    fs::create_directories(pack / "mod");
    const auto glb = dome_glb();
    std::string info = R"({"id":"scroll","name":"Scroll","type":"cosmetics_texture","cosmetic_data":[)";
    for (int i = 0; i < items; ++i) {
        const auto name = "item" + std::to_string(i);
        std::ofstream(pack / "mod" / (name + ".glb"), std::ios::binary) << (i == broken ? glb.substr(0, 200) : glb);
        assets::SkateTexture picture;
        picture.width = picture.height = 32;
        for (int k = 0; k < 32 * 32; ++k) for (const int v : {40 + 20 * i, 90, 60, 255}) picture.rgba.push_back(static_cast<std::uint8_t>(v));
        if (!assets::write_png_file(pack / "mod" / (name + ".png"), picture)) throw std::runtime_error("no picture written");
        info += std::string(i ? "," : "") + R"({"id":")" + name + R"(","name":")" + name + R"(","model":"beanie_hat_male","image_file":")" + name + R"(.png","mesh_file":")" + name + R"(.glb"})";
    }
    std::ofstream(pack / "info.json", std::ios::binary) << info + "]}";
}

int main() try {
    const auto tmp = fs::temp_directory_path() / "skate3-item-scroll-tests";
    fs::remove_all(tmp);
    write_pack(tmp / "packs", 2, 0); // (item0 cut short, item1 whole)
    assets::set_custom_cosmetics_dir(tmp / "packs");
    CasLiveSkater::read_delay_ms = 0;

    viewer::host::PauseMenuOptions o;
    o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
    o.mute_audio = true;
    auto host = viewer::host::PauseMenuHost::load(o);
    check(host && host->create_skater(), "front end loaded, with Edit Skater");
    auto& cas = viewer::host::PauseMenuHost::cas_session();
    cas.profile = nullptr;
    cas.record_path = tmp / "cas" / "record.txt";
    check(cas.ensure_loaded(), "the part database");
    cas.new_player(true);
    const auto data = o.game_big_dir->parent_path();
    CasLiveSkater live;
    check(live.open(data / "content" / "createacharacter.big", data, "private"), "the live builder");

    // main.cpp's Edit Skater frame: a new revision is submitted, a finished build is shown
    std::uint64_t submitted = ~0ull;
    std::vector<std::string> shown; // each shown skater's key
    std::vector<assets::SkaterMaterial> materials; // the last one's
    const auto wanted = [&] { return CasLiveSkater::parse(cas.profile_text()); };
    const auto frame = [&] {
        if (cas.revision != submitted) {
            auto r = wanted();
            r.revision = submitted = cas.revision;
            if (live.morphed(r)) cas.shown_revision = std::max(cas.shown_revision, r.revision);
            else live.submit(std::move(r));
        }
        if (auto b = live.take()) {
            if (!b->failed) { shown.push_back(b->key); materials = b->model.materials; }
            cas.shown_revision = std::max(cas.shown_revision, b->revision);
        }
        host->update_for_test(1.0 / 60.0);
    };
    const auto settle = [&] { do { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } while (live.busy() || cas.swapping()); };
    const auto press = [&](FeInput key, int frames) { host->input(key); for (int i = 0; i < frames; ++i) frame(); };
    const auto has_hat = [&] { return std::any_of(materials.begin(), materials.end(), [](const auto& m) { return m.name == "Retail_Hat"; }); };

    check(host->open_cas(false), "Edit Skater opens");
    for (int i = 0; i < 120; ++i) frame();
    settle();
    press(FeInput::select, 60); // Body Mods
    for (int i = 0; i < 6; ++i) press(FeInput::down, 20);
    press(FeInput::select, 60);
    check(!cas.fe.stack.empty() && cas.fe.stack.back() == 21, "Body Mods > Facial Hair is open, on Style");
    settle();
    check(!shown.empty() && shown.back() == wanted().key, "the skater shows");

    { // every press steps the row while the first one's files are still being read
        CasLiveSkater::read_delay_ms = 150;
        const auto before = shown.size();
        bool stepped = true;
        for (int i = 0; i < 5; ++i) {
            const auto was = wanted().key;
            press(FeInput::right, 3);
            stepped = stepped && wanted().key != was;
        }
        check(stepped && cas.swapping(), "five quick presses, five steps, the first of them still being built");
        settle();
        check(shown.back() == wanted().key, "the skater ends on the last one");
        check(shown.size() - before <= 3, "the ones passed by are not all built (" + std::to_string(shown.size() - before) + " were)");
    }
    { // stepping on and straight back: the build under way must not stay over the skater on show
        const auto on_show = wanted().key;
        press(FeInput::right, 2);
        check(live.busy() && wanted().key != on_show, "the next one is being built");
        press(FeInput::left, 2);
        settle();
        check(wanted().key == on_show && shown.back() == on_show, "back on the one before it: that one shows in the end");
    }
    { // a pack item whose mesh is cut short, and the one after it
        CasLiveSkater::read_delay_ms = 0;
        const auto wear = [&](const std::string& name) {
            for (const int i : cas.parts.by_slot[assets::cac::hat])
                if (const auto* c = assets::custom_cosmetic_by_material(cas.parts.parts[static_cast<std::size_t>(i)].material); c && c->name == name) {
                    cas.record.installed[assets::cac::hat] = i;
                    cas.swap_revision = ++cas.revision;
                    settle();
                    return shown.back() == wanted().key;
                }
            return false;
        };
        check(wear("item0") && !has_hat(), "a broken item is left out of the skater");
        check(wear("item1") && has_hat(), "the item after it shows");
    }
    { // a slow build is given up: a builder with nothing read yet takes seconds for its first skater
        CasLiveSkater cold;
        check(cold.open(data / "content" / "createacharacter.big", data, "private"), "a second builder");
        CasLiveSkater::read_delay_ms = 60;
        auto first = wanted();
        press(FeInput::right, 1);
        auto second = wanted();
        cold.submit(first);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        cold.submit(second);
        std::vector<std::string> built;
        while (cold.busy()) { if (auto b = cold.take()) built.push_back(b->key); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        check(first.key != second.key && built == std::vector<std::string>{second.key}, "a slow build is given up for the newer one");
        CasLiveSkater::read_delay_ms = 0;
        settle();
    }
    { // Finish's Yes while the last pick is still being built
        CasLiveSkater::read_delay_ms = 200;
        press(FeInput::right, 1); // (one not read yet)
        check(cas.swapping(), "one more pick, still being built");
        for (const auto key : {FeInput::select, FeInput::back, FeInput::back}) press(key, 10); // Facial Hair (A leaves it), Body Mods, Edit Skater
        check(host->create_skater()->popup.has_value(), "Finish asks");
        host->input(FeInput::select);
        check(cas.swapping() && cas.active, "Yes waits for the last pick");
        settle();
        for (int i = 0; i < 10; ++i) frame();
        check(!cas.active && fs::exists(cas.record_path), "then Edit Skater is left and the record saved");
    }
    host.reset();
    fs::remove_all(tmp);
    std::cout << "item scrolling: all checks passed\n";
    return 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
