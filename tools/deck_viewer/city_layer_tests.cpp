// SPDX-License-Identifier: GPL-3.0-only
// ==== city layer ==== (city_layer.hpp) the per-map file of what was built outside a skate.Park: a round trip through the disk, a damaged
// file kept aside and never written over, nothing left when everything is removed, and which street objects count as moved or deleted.
#include "city_layer.hpp"

#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
namespace sa = skate3::assets;
void expect(bool ok, const std::string& what) { if (!ok) throw std::runtime_error(what); }
sa::ParkRows at(float x, float y, float z) { return sa::park_rows_yaw({x, y, z}, 0.f); }
} // namespace

int main() {
    const auto folder = std::filesystem::temp_directory_path() / "skate3_city_layer_tests";
    try {
        std::filesystem::remove_all(folder);
        city_layer::folder = folder;
        sa::ParkState park;
        park.add_piece(0x2C70170300001234ull, at(-1802.25f, 37.5f, 1204.125f), {0.25f, 0.5f, 1.f});
        park.add_piece(0x2C70170300005678ull, at(4.f, 0.f, -3.f), {1.f, 1.f, 1.f});
        const auto bin = park.add_object(0x99ull, at(1.f, 2.f, 3.f));
        city_layer::Layer layer;
        layer.park = park.to_saved({});
        const auto bin_id = city_layer::new_id();
        layer.props = {{bin_id, at(1.f, 2.5f, 3.f)}};
        layer.streets[0xABCDEF0123456789ull] = {true, at(9.f, 8.f, 7.f)};

        expect(!city_layer::load("Town"), "a map nothing was built on has no layer");
        city_layer::save("Town", layer);
        const auto back = city_layer::load("Town");
        expect(back.has_value(), "the saved layer is read back");
        const auto again = sa::ParkState::from_saved(back->park);
        expect(again.pieces.size() == 2 && again.objects.size() == 1, "pieces and props come back");
        expect(back->props.size() == 1 && back->props[0].id == bin_id && back->props[0].placed == at(1.f, 2.5f, 3.f), "a prop keeps its id and the place it was put");
        city_layer::keep_id(bin_id + 40);
        expect(city_layer::built(bin_id) && !city_layer::built(1) && city_layer::new_id() == bin_id + 41, "a new prop never gets an id a file has");
        for (std::size_t k = 0; k < 2; ++k)
            expect(again.pieces[k].id == park.pieces[k].id && again.pieces[k].rows[3] == park.pieces[k].rows[3] && again.pieces[k].tint == park.pieces[k].tint,
                   "a piece keeps its model, place and colour");
        expect(back->streets.size() == 1 && back->streets.begin()->second.deleted && back->streets.begin()->second.rows == at(9.f, 8.f, 7.f), "a street object's edit comes back");

        const auto bytes = city_layer::encode(layer);
        for (const std::size_t n : {std::size_t{0}, std::size_t{11}, bytes.size() / 2, bytes.size() - 1}) {
            bool threw = false;
            try { (void)city_layer::decode(std::span(bytes).first(n)); } catch (const std::exception&) { threw = true; }
            expect(threw, "a file cut at " + std::to_string(n) + " bytes is refused");
        }
        const float broken = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
        const auto refused = [](const city_layer::Layer& l) {
            try { (void)city_layer::decode(city_layer::encode(l)); } catch (const std::exception&) { return true; }
            return false;
        };
        expect(!refused(layer), "a sound layer is read");
        auto bad = layer; bad.park.terrain[1].position[2] = broken;
        expect(refused(bad), "a piece at no place is refused");
        bad = layer; bad.park.terrain[0].tint[1] = endless;
        expect(refused(bad), "a piece with a broken colour is refused");
        bad = layer; bad.park.objects[0].rotation[3] = broken;
        expect(refused(bad), "a prop with a broken turn is refused");
        bad = layer; bad.streets.begin()->second.rows[3][0] = endless;
        expect(refused(bad), "a street object at no place is refused");
        bad = layer; bad.park.terrain[0].rotation[1] = 1e30f;
        expect(refused(bad), "a turn that is no turn is refused");
        bad = layer; bad.park.terrain[0].position[0] = 1e7f;
        expect(refused(bad), "a piece far off any map is refused");
        bad = layer; bad.park.terrain.assign(city_layer::kMost + 1, layer.park.terrain[0]);
        expect(refused(bad), "more pieces than can be built are refused");
        bad = layer; bad.park.teleporters.assign(524, 0); bad.park.teleporters[4 + 98 + 49 + 36] = 0x7F; bad.park.teleporters[4 + 98 + 49 + 37] = 0xC0;
        expect(refused(bad), "a teleporter that leads nowhere is refused");
        { std::ofstream f(city_layer::path("Town"), std::ios::binary | std::ios::trunc); f << "broken"; }
        expect(!city_layer::load("Town"), "a damaged file gives no layer");
        expect(std::filesystem::exists(folder / "Town.city.bad"), "the damaged file is kept aside");
        city_layer::save("Town", layer);
        expect(std::filesystem::exists(folder / "Town.city.bad") && city_layer::load("Town"), "saving again does not touch the file kept aside");
        city_layer::save("Town", {});
        expect(!std::filesystem::exists(city_layer::path("Town")), "nothing built: no file");

        city_layer::save("Town", {}, true);
        expect(std::filesystem::exists(city_layer::path("Town")) && city_layer::load("Town") && city_layer::empty(*city_layer::load("Town")), "asked for, an empty layer keeps its file");
        { // a newer version's file is no broken one: it stays, and nothing is written over it
            auto newer = city_layer::encode(layer);
            newer[7] = 99;
            { std::ofstream f(city_layer::path("Later"), std::ios::binary); f.write(reinterpret_cast<const char*>(newer.data()), static_cast<std::streamsize>(newer.size())); }
            expect(!city_layer::load("Later"), "a newer version's file is not read");
            city_layer::save("Later", layer);
            expect(std::filesystem::file_size(city_layer::path("Later")) == newer.size() && !std::filesystem::exists(folder / "Later.city.bad"), "and not touched");
        }

        const auto bench = park.add_object(0x77ull, at(5.f, 0.f, 5.f));
        city_layer::held = {{bin, {1, true, at(1.f, 2.f, 3.f)}}, {bench, {2, false, at(5.f, 0.f, 5.f)}}, {9999u, {3, true, at(0.f, 0.f, 0.f)}}};
        park.object(bin)->rows = at(1.5f, 2.f, 3.f); // knocked, not placed
        auto edits = city_layer::edited({}, park);
        expect(edits.size() == 1 && edits.at(3).deleted, "a knocked street object is no edit, a removed one is");
        park.object(bench)->placed = at(6.f, 1.f, 5.f);
        park.object(bench)->rows = at(6.f, 0.f, 5.f);
        edits = city_layer::edited(edits, park);
        expect(edits.size() == 2 && !edits.at(2).deleted && edits.at(2).rows == at(6.f, 0.f, 5.f), "a placed one is saved where it came to rest");
        std::filesystem::remove_all(folder);
        std::puts("city layer: ok");
        return 0;
    } catch (const std::exception& e) {
        std::filesystem::remove_all(folder);
        std::fprintf(stderr, "city layer: %s\n", e.what());
        return 1;
    }
}
