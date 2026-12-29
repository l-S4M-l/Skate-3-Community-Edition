// SPDX-License-Identifier: GPL-3.0-only
// ==== online ==== The edge of the play area of EVERY online place (online_boundary_files.hpp area_of, as main.cpp online_bounds_load
// reads it), without rendering. research/ONLINE.md "Edges on every competition map".
//   skate3_online_edges_tests                       the made-up areas only
//   skate3_online_edges_tests <game data folder>    every place too: a line each (its map, file, points, metres to spare), with the
//                                                   player's Skate 1 / Skate 2 (SKATE1_DATA, SKATE2_DATA, SKATE2_DLC) their places
// For each area: skaters ride from the start at points all along every edge and at its corners, slowly and fast. On the way the static
// has to come up, the first tick outside has to be seen, the breadcrumb the game's own history then gives has to be inside with 13 m to
// spare and free of static, and it must not be sent back again from there.
// A place no game has an edge for stays without one (without_edge: the whole list).
#include "online_boundary_files.hpp"
#include "online_play.hpp"
#include "party_play_host.hpp"
#include "respawn.hpp"
#include "skate1_party_play.hpp"
#include "skate2_online_places.hpp"
#include "skate2_party_play.hpp"
#include "../../viewer/examples/world_directory.hpp"
#include "skate3/challenge/retail_catalog.hpp"

#include <future>
#include <iostream>
#include <map>
#include <set>

namespace op = online_play;
namespace ob = skate3::viewer::online_boundary;
namespace rsp = skate3::viewer::reference::respawn;
using namespace skate3;

namespace {

struct Result { // one place's checks (places run side by side)
    std::size_t rides = 0;
    std::vector<std::string> failures;
    void check(bool ok, const std::string& what) { if (!ok && failures.size() < 5) failures.push_back(what); }
};

// The winding number: inside / outside by another way than is_inside's crossings.
bool wound(ob::Point p, const ob::Polygon& poly) {
    double turn = 0.;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const auto a = poly[i], b = poly[(i + 1) % poly.size()];
        const double ax = double(a[0]) - p[0], az = double(a[1]) - p[1], bx = double(b[0]) - p[0], bz = double(b[1]) - p[1];
        turn += std::atan2(ax * bz - az * bx, ax * bx + az * bz);
    }
    return std::llround(turn / 6.283185307179586) % 2 != 0; // (even-odd, as the game's test)
}

struct AreaScene { // the respawn scene of a flat, empty world: only the play area says no
    const ob::Boundaries* area;
    bool location(const rsp::Matrix& m) const { return area->is_position_ok(m[3][0], m[3][2], -1.f); }
    std::optional<rsp::Ground> ground(const rsp::Matrix& m) const { rsp::Ground g{}; g.position = m[3]; return g; }
    bool occupants(const rsp::Matrix&) const { return true; }
    bool edges(const rsp::Matrix&) const { return true; }
};
rsp::Matrix at(ob::Point p) { auto m = viewer::reference::kIdentity; m[3] = {p[0], 0.f, p[1], 1.f}; return m; }

// One skater from `start` straight at `target` (outside) and on, `speed` m/s, 60 ticks a second.
void ride(const ob::Boundaries& area, ob::Point start, ob::Point target, float speed, const std::string& what, Result& out) {
    ++out.rides;
    const float dx = target[0] - start[0], dz = target[1] - start[1], length = std::hypot(dx, dz);
    if (length < 1.f) return;
    AreaScene scene{&area};
    rsp::History history(rsp::Candidate{at(start), 0u, false, 0.f}); // (an online arrival starts the history: main.cpp 702's end)
    const float step = speed / 60.f;
    float last_static = 0.f;
    int still = 0;
    for (int tick = 0; tick < 60 * 600; ++tick) {
        const float along = step * static_cast<float>(tick);
        const ob::Point p{start[0] + dx / length * along, start[1] + dz / length * along};
        if (area.is_position_ok(p[0], p[1], 0.f)) {
            last_static = area.warning_amount(p[0], p[1]).value_or(0.f);
            rsp::Observation seen{};
            seen.measurements = tick;
            seen.root_position = seen.com_position = {p[0], 0.f, p[1], 1.f};
            seen.riding_transform = seen.offboard_transform = at(p);
            seen.physical_state = 100;
            seen.state_frames = 1000;
            seen.ground_category = 1;
            history.observe(seen, 15, scene);
            continue;
        }
        out.check(last_static > ob::kMinWarningAmount, what + ": no static in the tick before the edge");
        out.check(area.warning_amount(p[0], p[1]) == ob::kMaxWarningAmount, what + ": full static in the first tick outside"); // (a tick is under 5 m)
        history.current_position = {p[0], 0.f, p[1], 1.f};
        for (; still < 40; ++still) { // sent back again and again without riding on: the history empties, and ends at the start
            const auto back = history.automatic(0u, scene).transform;
            if (std::hypot(back[3][0] - start[0], back[3][2] - start[1]) < .1f) continue; // (the start itself: under 13 m in five places)
            out.check(area.is_position_ok(back[3][0], back[3][2], -1.f), what + ": sent back to less than 13 m inside, " + std::to_string(back[3][0]) + ' ' + std::to_string(back[3][2]));
            out.check(!area.warning_amount(back[3][0], back[3][2]), what + ": static where he is sent back to");
        }
        return;
    }
    out.check(false, what + ": never outside");
}

// Every edge and corner of one area, from one start.
void edges(const ob::Boundaries& area, ob::Point start, const std::string& what, Result& out) {
    for (const auto& poly : area.polygons) {
        float cx0 = 1e9f, cx1 = -1e9f, cz0 = 1e9f, cz1 = -1e9f;
        for (const auto& q : poly) cx0 = std::min(cx0, q[0]), cx1 = std::max(cx1, q[0]), cz0 = std::min(cz0, q[1]), cz1 = std::max(cz1, q[1]);
        for (int i = 0; i <= 60; ++i) // a net over it and round it, the corners' own rows too (a ray through a corner)
            for (int k = 0; k <= 60 + static_cast<int>(poly.size()); ++k) {
                const ob::Point p{cx0 - 30.f + (cx1 - cx0 + 60.f) * static_cast<float>(i) / 60.f + .013f,
                                  k <= 60 ? cz0 - 30.f + (cz1 - cz0 + 60.f) * static_cast<float>(k) / 60.f : poly[static_cast<std::size_t>(k) - 61][1]};
                if (ob::distance_squared(p, poly) > 1e-3f)
                    out.check(ob::is_inside(p, poly) == wound(p, poly), what + ": inside or outside at " + std::to_string(p[0]) + ' ' + std::to_string(p[1]));
            }
        for (std::size_t i = 0; i < poly.size(); ++i) {
            const auto a = poly[i], b = poly[(i + 1) % poly.size()];
            const float ex = b[0] - a[0], ez = b[1] - a[1], length = std::hypot(ex, ez);
            if (length < 1e-3f) continue;
            for (const float t : {.001f, .1f, .3f, .5f, .7f, .9f, .999f}) {
                for (const float side : {-2.f, 2.f}) { // 2 m either side of the edge: one of them is outside (a thin tongue has both)
                    const ob::Point p{a[0] + ex * t - ez / length * side, a[1] + ez * t + ex / length * side};
                    if (ob::is_inside(p, poly)) continue;
                    for (const float speed : {3.f, 14.f, 60.f}) // a slow roll, a fast ride, far past any speed glitch
                        ride(area, start, p, speed, what + " edge " + std::to_string(i + 1) + " at " + std::to_string(static_cast<int>(t * 100.f)) + " %, " + std::to_string(static_cast<int>(speed)) + " m/s", out);
                }
            }
        }
    }
}

struct Box { std::array<ob::Point, 4> corners; };
struct Place {
    std::string kind, name, map;
    std::vector<ob::Point> starts;  // where players arrive, wait and start (the first: where the test rides from)
    std::vector<Box> scoring;       // the boxes tricks count in
    bool open = false;              // no edge on purpose
};
Box box_of(const assets::ArenaTriggerVolume& v) {
    Box out;
    for (int c = 0; c < 4; ++c) {
        const float x = (c & 1 ? 1.f : -1.f) * v.half_extent[0], z = (c & 2 ? 1.f : -1.f) * v.half_extent[2];
        out.corners[static_cast<std::size_t>(c)] = {v.rows[3][0] + v.rows[0][0] * x + v.rows[2][0] * z, v.rows[3][2] + v.rows[0][2] * x + v.rows[2][2] * z};
    }
    return out;
}
void boxes(Place& place, const missions::ChallengeDataProvider& data, const assets::MissionSpatialIndex& index) {
    using V = missions::ChallengeValue;
    std::set<std::string> ids;
    for (const char* field : {"SpotVolumes", "ScoringBoundary"})
        if (const auto v = data.field(field)) {
            if (v->kind == V::Kind::String) ids.insert(v->s);
            for (const auto& i : v->items) if (i.kind == V::Kind::String) ids.insert(i.s);
        }
    for (const auto& id : ids)
        if (const auto it = index.volumes.find(std::stoull("0" + id, nullptr, 16)); it != index.volumes.end()) place.scoring.push_back(box_of(it->second));
}
void starts_along(Place& place, const std::array<float, 16>& m) { // main.cpp's arrival: 1.2 m a slot along the locator's right axis
    for (int slot = 0; slot < 8; ++slot) place.starts.push_back({m[12] + m[0] * 1.2f * static_cast<float>(slot), m[14] + m[2] * 1.2f * static_cast<float>(slot)});
}
// The places no game has an edge for. The rest must have theirs, and one of these that gets one leaves the list.
bool without_edge(const Place& p) {
    static const std::set<std::string> names{
        "freeskate_dlc_maloof", "freeskate_dlc_dannyway", "freeskate_dlc_zenplaza_full", "freeskate_dlc_zenplaza_empty", "freeskate_dlc_backlotpark",
        "freeskate_dlc_backlotpark_empty", "freeskate_dlc_dtpark_night", "freeskate_dlc_dtpark_night_empty", "ots_dwgh_01_ol", "hom_dwgh_01_ol",
        "skate1_free_z_diypark", "skate1_free_z_monument", "skate1_free_z_urbanrestop", "domination_test_01", "vert_skp5_01"};
    return names.contains(p.name) || (p.kind.starts_with("Skate 2") && p.map != "sanvanelona"); // (Skate 2's DLC worlds)
}
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Every place this install can play online, as main.cpp lists them (free skates, TU3's games and the DLC packs', Skate 2's, Skate 1's).
std::vector<Place> every_place(const std::filesystem::path& data) {
    std::vector<Place> out;
    std::vector<std::filesystem::path> packs;
    try { packs = assets::find_dlc_bigs(); } catch (const std::exception&) {}
    const missions::ChallengeDatabase db(data / "big" / "db.big", packs);
    const auto worlds = viewer::host::WorldDirectory::from_game_data(data, {"."});
    const auto stem_of = [&](const std::string& world) -> std::string {
        const auto* w = worlds.find(world);
        if (!w || !viewer::map_available(worlds.map(world), data / "big")) return {};
        return lower(viewer::host::WorldDirectory::map_stem(w->stream.empty() ? w->world : w->stream));
    };
    const assets::ChallengeDb catalog_db(data / "big" / "db.big", packs);
    challenge::RetailCatalogOptions options;
    options.game_data = data;
    options.dlc_bigs = packs;
    const auto catalog = challenge::build_retail_catalog(catalog_db, options);
    const auto spatial = assets::load_mission_spatial_index(data / "content", packs);
    const auto start_of = [&](Place& place, const std::string& name) {
        if (const auto* m = catalog.find(name); m && m->start) {
            std::array<float, 16> rows{};
            std::copy(m->start->begin(), m->start->end(), rows.begin());
            starts_along(place, rows);
        }
    };
    std::vector<op::Skate3DlcFreeSkate> dlc3;
    for (const auto& c : db.challenges())
        if (c.type == 22 && (c.name.starts_with("freeskate_dlc_") || c.name.starts_with("freeskate_afterdark_")) &&
            std::none_of(dlc3.begin(), dlc3.end(), [&](const auto& p) { return p.name == c.name; }))
            if (const auto stem = stem_of(c.world); !stem.empty()) dlc3.push_back({c.name, stem, c.world, stem, c.world});
    op::set_skate3_dlc_free_skates(dlc3);
    for (const auto& c : db.challenges()) {
        const auto net = op::challenge_net_type(c.type);
        if (!net || c.start_locator.empty() || c.graph == "dummy") continue;
        const auto self = db.data(c);
        const auto online = self ? self->field("AvailableOnline") : std::nullopt;
        const auto stem = stem_of(c.world);
        if (stem.empty() || !online || !online->truthy()) continue;
        Place p{"Skate 3 game", c.name, stem, {}, {}};
        start_of(p, c.name);
        boxes(p, *self, spatial);
        auto own = spatial; // where its rounds start and wait (online_challenge.hpp load, teleport_player): hom_indu_02_ol's own, its career twin's is 93 m outside
        assets::prefer_group_locations(own, data / "content", c.name);
        const bool turns = self->field("TurnBasedAttemptSpawnPoint").has_value(); // (their StartLocation is unread: ots_dwtn_01_ol's names ots_dwtn_02's spot, 306 m outside)
        for (const char* field : {turns ? "TurnBasedAttemptSpawnPoint" : "StartLocation", "StartLocationRotation", "WaitLocationRotation", "TurnBasedWaitingLocation"})
            if (const auto v = self->field(field)) {
                auto items = v->items;
                if (items.empty()) items.push_back(*v);
                for (const auto& i : items) {
                    const auto* locator = i.get("Locator");
                    if (!locator || locator->s.empty()) continue;
                    const auto& spot = locator->s;
                    const auto it = own.locations.find(spot);
                    if (it == own.locations.end()) { std::printf("%s: %s %s not found\n", c.name.c_str(), field, spot.c_str()); continue; }
                    const auto& at = it->second.rows[3];
                    p.starts.push_back({at[0], at[2]});
                }
            }
        for (const auto& v : party_play::kManualVariants)
            if (v.game == c.name) { auto manual = p; manual.name += party_play::kManualSuffix; out.push_back(std::move(manual)); }
        out.push_back(std::move(p));
    }
    std::vector<op::Skate2DlcFreeSkates> dlc2;
    if (const auto skate2 = assets::find_skate2_data(); skate2 && assets::skate2_world_available()) {
        const auto s2db = std::make_shared<missions::Skate2Database>(*skate2 / "db" / "db.big");
        const auto& places = skate2_places::catalog(s2db);
        const auto s2 = party_play::skate2::spatial(*skate2);
        for (const auto& c : places.places) {
            Place p{"Skate 2 game", c.name, lower(c.world), {}, {}};
            for (int slot = 0; slot < 8; ++slot) { const auto m = places.spawn(c, slot).transform; p.starts.push_back({m[12], m[14]}); }
            if (c.net_type == op::net::challenge::ONLINE_FREE_SKATE) {
                p.kind = "Skate 2 free skate";
                if (p.map != "sanvanelona") {
                    auto w = std::find_if(dlc2.begin(), dlc2.end(), [&](const auto& f) { return f.stem == p.map; });
                    if (w == dlc2.end()) { dlc2.push_back({p.map, c.area, {}, "whole_" + p.map}); w = std::prev(dlc2.end()); }
                    w->names.push_back(c.name);
                }
            } else if (c.net_type != 5 && c.net_type != 0 && c.net_type != 7 && c.net_type != 6) continue;
            else if (const auto built = missions::build_skate2_own_challenge(s2db, c.name); built && built->data) boxes(p, *built->data, s2.index);
            out.push_back(std::move(p));
        }
        op::set_skate2_dlc_free_skates(dlc2);
    }
    for (const auto& b : party_play::skate1::battles()) {
        if (!party_play::skate1::available(b)) continue;
        Place p{"Skate 1 game", std::string(party_play::skate1::prefix) + b.id, lower(std::string(assets::kSkate1WorldStem)), {}, {}};
        for (const auto* locator : {&b.observer_locator, &b.attempt_locator})
            for (const auto& l : b.world_locations)
                if (l.name == *locator)
                    for (int slot = 0; slot < (locator == &b.observer_locator ? 8 : 1); ++slot) { const auto m = assets::spawn_location(l, slot); p.starts.push_back({m[3][0], m[3][2]}); }
        for (const auto* list : {&b.scoring_boundaries, &b.spot_volumes})
            for (const auto& v : *list) if (v.shape) p.scoring.push_back(box_of(*v.shape));
        out.push_back(std::move(p));
    }
    op::each_location([&](const op::District& district, std::string_view name) {
        if (std::any_of(out.begin(), out.end(), [&](const Place& p) { return p.name == name && p.map == district.map_stem; })) return; // (Skate 2's, above)
        Place p{"free skate", std::string(name), std::string(district.map_stem), {}, {}};
        p.open = online_teams::without_team(name) == district.whole; // "All of ...": the whole map, no edge
        if (const auto* s1 = op::skate1_free_skate(name)) // the slots stand on free ground at most 3 x 3 steps of 1.2 m round it (skate1_free_spawn)
            for (const float x : {0.f, -5.1f, 5.1f}) for (const float z : {0.f, -5.1f, 5.1f}) p.starts.push_back({s1->transform[12] + x, s1->transform[14] + z});
        else if (!p.open) start_of(p, p.name);
        out.push_back(std::move(p));
    });
    return out;
}

} // namespace

int main(int argc, char** argv) try {
    std::size_t failures = 0, rides = 0;
    const auto report = [&](const std::string& what, const Result& r) {
        rides += r.rides;
        for (const auto& f : r.failures) ++failures, std::cerr << "FAIL: " << what << ": " << f << '\n';
    };
    { // made-up areas: a notch, a corner of 6 degrees, a neck thinner than twice the 13 m, corners on one line with others
        const std::vector<std::pair<std::string, ob::Polygon>> shapes{
            {"square", {{0.f, 0.f}, {200.f, 0.f}, {200.f, 200.f}, {0.f, 200.f}}},
            {"notch", {{0.f, 0.f}, {200.f, 0.f}, {200.f, 200.f}, {100.f, 100.f}, {0.f, 200.f}}},
            {"needle", {{0.f, 0.f}, {200.f, 0.f}, {200.f, 60.f}, {800.f, 100.f}, {200.f, 140.f}, {200.f, 200.f}, {0.f, 200.f}}},
            {"neck", {{0.f, 0.f}, {200.f, 0.f}, {200.f, 90.f}, {300.f, 90.f}, {300.f, 0.f}, {500.f, 0.f}, {500.f, 200.f}, {300.f, 200.f}, {300.f, 110.f}, {200.f, 110.f}, {200.f, 200.f}, {0.f, 200.f}}}};
        for (const auto& [name, poly] : shapes) {
            Result r;
            edges(ob::Boundaries{{poly}}, {60.f, 40.f}, name, r);
            report(name, r);
        }
    }
    // the names a place's file goes by
    const auto first = [](std::string_view place) { const auto names = ob::file_names(place); return names.empty() ? std::string() : names.front(); };
    Result names;
    names.check(first("ots_indu_02_ol~manual") == "ots_indu_02_ol", "a (Manual) row has its game's area");
    names.check(first("skate2_f_1a_28_ots_svm05_funpark_ol") == "f_1a_28_ots_svm05_funpark_ol", "Party Play's name of a Skate 2 game");
    names.check(first("skate1_mp_fp_u1_ownspot01") == "ol_fp_u1_ownspot01" && first("skate1_mp_fp_u1_ownspot_09") == "ol_fp_u1_ownspot09", "a Skate 1 battle's online twin");
    names.check(first("skate1_free_z_xgames") == "freeskate_financial_xgames", "the X Games' free skate");
    names.check(first("freeskate_university_central") == "freeskate_university_central", "a retail place's own file");
    report("names", names);
    if (argc < 2) {
        if (!failures) std::cout << "online edges: " << rides << " rides over the made-up areas passed; no game data given, the places not checked\n";
        return failures ? 1 : 0;
    }

    const std::filesystem::path data(argv[1]);
    const auto places = every_place(data);
    std::map<std::string, std::array<std::size_t, 2>> kinds; // kind -> places, with an edge
    std::vector<std::future<Result>> work;
    std::vector<ob::Area> areas;
    for (const auto& p : places) areas.push_back(p.open ? ob::Area{} : ob::area_of(p.name, p.map, data / "big"));
    const unsigned at_once = 6; // (other work runs on this PC)
    std::vector<Result> results(places.size());
    for (unsigned w = 0; w < at_once; ++w)
        work.push_back(std::async(std::launch::async, [&, w] {
            Result none;
            for (std::size_t i = w; i < places.size(); i += at_once) {
                const auto& p = places[i];
                auto& r = results[i];
                if (p.open) continue;
                if (without_edge(p)) r.check(!areas[i].polygon, "has an edge now: off the list of places without one");
                else r.check(areas[i].polygon.has_value(), "no edge");
                if (!areas[i].polygon) continue;
                r.check(!p.starts.empty(), "no arrival spot found");
                if (p.starts.empty()) continue;
                const ob::Boundaries area{{*areas[i].polygon}};
                for (const auto& s : p.starts) r.check(area.is_position_ok(s[0], s[1], 0.f), "a start outside: " + std::to_string(s[0]) + ' ' + std::to_string(s[1]));
                if (area.is_position_ok(p.starts.front()[0], p.starts.front()[1], 0.f)) edges(area, p.starts.front(), "from the start", r);
            }
            return none;
        }));
    for (auto& w : work) w.get();
    std::printf("%-18s %-22s %-46s %-52s %4s %7s %8s\n", "kind", "map", "place", "area from", "pts", "start", "scoring");
    for (std::size_t i = 0; i < places.size(); ++i) {
        const auto& p = places[i];
        ++kinds[p.kind][0];
        if (areas[i].polygon) ++kinds[p.kind][1];
        const auto spare = [&](ob::Point q) { const float d = std::sqrt(ob::distance_squared(q, *areas[i].polygon)); return ob::is_inside(q, *areas[i].polygon) ? d : -d; };
        float start = 1e9f, scoring = 1e9f;
        if (areas[i].polygon) {
            for (const auto& s : p.starts) start = std::min(start, spare(s));
            for (const auto& b : p.scoring) for (const auto& c : b.corners) scoring = std::min(scoring, spare(c));
        }
        std::printf("%-18s %-22s %-46s %-52s %4zu %7.0f %8.0f\n", p.kind.c_str(), p.map.c_str(), p.name.c_str(), p.open ? "none (the whole map)" : areas[i].polygon ? areas[i].source.c_str() : "NONE",
                    areas[i].polygon ? areas[i].polygon->size() : 0, start > 1e8f ? 0.f : start, scoring > 1e8f ? 0.f : scoring);
        report(p.name + " [" + p.map + "]", results[i]);
    }
    for (const auto& [kind, n] : kinds) std::cout << kind << ": " << n[1] << " of " << n[0] << " with an edge\n";
    if (!failures) std::cout << "online edges: " << rides << " rides over every edge of " << places.size() << " places passed\n";
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
