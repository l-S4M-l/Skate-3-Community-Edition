// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== city layer ==== HOST (driifty, 2026-12-28: "make it so da park edita is the objekt droppa now in out of parks"): what the player
// built outside a skate.Park with the Park Editor (FE state 53 instead of the retail open-world spawner 55). TU3 has nothing like it: its
// spawner's props have no locator and go with the world. One file per map, <profile>/CITY_PARKS/<map>.city, never SPARK_SKATER and
// never the map: the pieces and spawned props as a park data block (assets/content_save, as Save Park writes it), then the street objects
// (world_dmos locators) the player moved or deleted in the editor, so that what was built around them still fits after a restart.
// The host's half (the props' way into the editor and back) is in main.cpp's dropper_live. research/CITY_PARK_EDITOR.md.
#include "skate3/assets/content_save.hpp"
#include "skate3/assets/memcard_save.hpp"
#include "skate3/assets/park.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace city_layer {
namespace sa = skate3::assets;

struct Street { bool deleted = false; sa::ParkRows rows{}; }; // a street object the player deleted, or where the player put it
using Streets = std::map<std::uint64_t, Street>;              // by locator id
struct Built { std::uint64_t id = 0; sa::ParkRows placed{}; }; // a built prop's own id (below) and where the player placed it (the block has where it is now)
struct Layer { sa::SavedPark park; std::vector<Built> props; Streets streets; }; // props: one per park.objects, in its order

inline constexpr std::uint32_t kMagic = 0x53334354u, kVersion = 1; // "S3CT"
inline constexpr std::size_t kMost = 1000; // pieces, and props (the budget: 748 and 48)

inline std::vector<std::uint8_t> encode(const Layer& layer) {
    std::vector<std::uint8_t> out;
    const auto put = [&](std::uint64_t v, int bytes) { for (int b = bytes; b-- > 0;) out.push_back(static_cast<std::uint8_t>(v >> (8 * b))); };
    const auto block = sa::build_park_block(layer.park);
    put(kMagic, 4); put(kVersion, 4); put(block.size(), 4);
    out.insert(out.end(), block.begin(), block.end());
    const auto put_rows = [&](const sa::ParkRows& rows) { for (const auto& row : rows) for (const float v : row) put(std::bit_cast<std::uint32_t>(v), 4); };
    put(layer.props.size(), 4);
    for (const auto& p : layer.props) { put(p.id, 8); put_rows(p.placed); }
    put(layer.streets.size(), 4);
    for (const auto& [id, s] : layer.streets) { put(id, 8); put(s.deleted ? 1 : 0, 1); put_rows(s.rows); }
    return out;
}
// Throws when the bytes are not a whole layer file (a newer version included): the caller keeps the file and does not write over it.
inline Layer decode(std::span<const std::uint8_t> bytes) {
    std::size_t at = 0;
    const auto take = [&](int n) {
        if (bytes.size() - at < static_cast<std::size_t>(n)) throw std::runtime_error("city layer: file cut short");
        std::uint64_t v = 0;
        for (int b = 0; b < n; ++b) v = v << 8 | bytes[at++];
        return v;
    };
    if (take(4) != kMagic) throw std::runtime_error("city layer: not a city layer file");
    if (take(4) != kVersion) throw std::runtime_error("city layer: another version");
    const auto size = static_cast<std::size_t>(take(4));
    if (bytes.size() - at < size) throw std::runtime_error("city layer: file cut short");
    Layer layer;
    layer.park = sa::parse_park_block(bytes.subspan(at, size));
    at += size;
    const auto take_rows = [&](sa::ParkRows& rows) { for (auto& row : rows) for (auto& v : row) v = std::bit_cast<float>(static_cast<std::uint32_t>(take(4))); };
    if (take(4) != layer.park.objects.size()) throw std::runtime_error("city layer: its props do not match");
    for (std::size_t k = 0; k < layer.park.objects.size(); ++k) { auto& p = layer.props.emplace_back(); p.id = take(8); take_rows(p.placed); }
    for (auto n = take(4); n-- > 0;) {
        const auto id = take(8);
        auto& s = layer.streets[id];
        s.deleted = take(1) != 0;
        take_rows(s.rows);
    }
    // It can come from anybody (a demo has one in it): no more than any budget lets a player build, and numbers the collision world takes
    // (it takes no NaN or infinity: the map would not load again).
    if (layer.park.terrain.size() > kMost || layer.park.objects.size() > kMost) throw std::runtime_error("city layer: more pieces than can be built");
    const auto sound = [](const auto& values, float most = 1e5f) {
        for (const float v : values) if (!(std::abs(v) <= most)) throw std::runtime_error("city layer: a number in it is broken");
    };
    for (const auto& p : layer.park.terrain) { sound(p.position); sound(p.rotation, 1.1f); sound(p.tint); }
    for (const auto& o : layer.park.objects) { sound(o.position); sound(o.rotation, 1.1f); }
    for (const auto& p : layer.props) for (const auto& row : p.placed) sound(row);
    for (const auto& [id, s] : layer.streets) for (const auto& row : s.rows) sound(row);
    sound(layer.park.start_matrix);
    const auto& doors = layer.park.teleporters; // u32 4, then per teleporter 12 floats and a byte for each end (park_session::teleport_slots)
    for (std::size_t end = 0; end < 8 && doors.size() >= 4 + 49 * (end + 1); ++end) {
        std::array<float, 12> rows{};
        for (std::size_t k = 0; k < 12; ++k) { std::uint32_t v = 0; for (std::size_t b = 0; b < 4; ++b) v = v << 8 | doors[4 + 49 * end + 4 * k + b]; rows[k] = std::bit_cast<float>(v); }
        sound(rows);
    }
    return layer;
}

inline std::filesystem::path folder; // <profile>/CITY_PARKS
inline std::filesystem::path path(const std::string& stem) { return folder / (stem + ".city"); }

inline std::string written_stem;                   // the map `written` belongs to
inline std::vector<std::uint8_t> written;          // what its file holds (no write when nothing changed)
inline std::string problem;                        // for the player: his file could not be read (shown once, then cleared)
inline std::set<std::string> untouchable;         // maps whose file is there but could not be read or set aside: nothing is written over it

// nullopt: nothing built on this map yet. A broken file is set aside as <map>.city.bad; one that is locked just now or from a newer version
// stays where it is, and this run does not write that map's file.
inline std::optional<Layer> load(const std::string& stem) {
    written_stem = stem;
    written.clear();
    untouchable.erase(stem);
    const auto file = path(stem);
    if (folder.empty() || !skate3::io::exists(file)) return std::nullopt;
    bool broken = false;
    try {
        skate3::io::ifstream in(file, std::ios::binary);
        for (int waited = 0; !in.is_open() && waited < 20; ++waited) { // (a virus scanner or a sync program may hold it for a moment, as SKATER.P's)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            in.clear();
            in.open(file, std::ios::binary);
        }
        if (!in) throw std::runtime_error("it cannot be opened");
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        if (in.bad()) throw std::runtime_error("it cannot be read");
        in.close();
        broken = !(bytes.size() >= 8 && std::equal(bytes.begin(), bytes.begin() + 4, std::array<std::uint8_t, 4>{0x53, 0x33, 0x43, 0x54}.begin()) && (bytes[4] | bytes[5] | bytes[6] || bytes[7] > kVersion)); // (not a newer version's)
        auto layer = decode(bytes);
        written = std::move(bytes);
        return layer;
    } catch (const std::exception& e) {
        auto bad = file;
        bad += ".bad";
        std::error_code ec;
        for (int n = 2; skate3::io::exists(bad, ec); ++n) { bad = file; bad += ".bad" + std::to_string(n); }
        if (broken) skate3::io::rename(file, bad, ec);
        if (!broken || ec) untouchable.insert(stem);
        problem = untouchable.count(stem) ? "What you built on this map could not be read. The file is left as it is, and nothing you build here now is saved."
                                          : "What you built on this map could not be read. The file is kept beside the new one, and you start without it.";
        std::cout << "CITY_LAYER " << file.string() << " unreadable (" << e.what() << "): " << (untouchable.count(stem) ? "left as it is, nothing built on this map is saved now" : "kept as " + bad.filename().string()) << '\n';
        return std::nullopt;
    }
}
inline bool empty(const Layer& layer) { return layer.park.terrain.empty() && layer.park.objects.empty() && layer.streets.empty(); }
// keep_empty: an empty layer is written too (an old private/parks layout of the map would bring its props back otherwise).
inline void save(const std::string& stem, const Layer& layer, bool keep_empty = false) {
    if (folder.empty() || untouchable.count(stem)) return;
    try {
        if (empty(layer) && !keep_empty) { // everything removed: no file
            if (written_stem == stem && written.empty()) return;
            std::error_code ec;
            skate3::io::remove(path(stem), ec);
            written_stem = stem;
            written.clear();
            return;
        }
        auto bytes = encode(layer);
        if (written_stem == stem && bytes == written) return;
        skate3::io::create_directories(folder);
        sa::write_file_atomic(path(stem), bytes);
        written_stem = stem;
        written = std::move(bytes);
        std::cout << "CITY_LAYER saved " << stem << ": " << layer.park.terrain.size() << " pieces, " << layer.park.objects.size() << " props, "
                  << layer.streets.size() << " street objects moved or deleted\n";
    } catch (const std::exception& e) { std::cout << "CITY_LAYER not saved: " << e.what() << '\n'; }
}

// A built prop's own locator id. TU3's spawned DMOs have the null id (they go with the world, the session marker cannot take them and a
// reset culls them); one that stays is an object like the map's: the marker can take it, and a reset puts it back where it was placed.
inline bool built(std::uint64_t locator) { return locator >> 48 == 0xC17Bull; }
inline std::uint64_t last_id = 0xC17Bull << 48;
inline std::uint64_t new_id() { return ++last_id; }
inline void keep_id(std::uint64_t id) { if (built(id)) last_id = std::max(last_id, id); } // one read from a file: no new prop gets it

// ---- the street objects while the editor holds them ----
struct Held { std::uint64_t locator = 0; bool live = false; sa::ParkRows placed{}; }; // live: it was spawned; placed: where it was taken from
inline std::map<std::uint32_t, Held> held; // park object serial -> the street object it stands for
// The edits so far: an object that is gone was deleted, one committed somewhere else was moved (ParkObject::placed changes only with a
// commit, not when a body is knocked); `rows` = where it is now.
inline Streets edited(Streets streets, const sa::ParkState& park) {
    for (const auto& [serial, h] : held) {
        const sa::ParkObject* o = nullptr;
        for (const auto& p : park.objects) if (p.serial == serial) { o = &p; break; }
        if (!o) streets[h.locator] = {true, h.placed};
        else if (o->placed != h.placed) streets[h.locator] = {false, o->rows};
        else if (const auto s = streets.find(h.locator); s != streets.end()) s->second = {false, o->rows}; // (moved in an earlier session)
    }
    return streets;
}

} // namespace city_layer
