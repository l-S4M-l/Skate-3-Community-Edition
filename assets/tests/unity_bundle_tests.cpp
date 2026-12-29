// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition): the Unity bundle reader (unity_bundle.hpp). No game data and no Skater XL map needed: an LZ4 block
// written out by hand and an LZMA block made with Python's lzma (FORMAT_ALONE, preset 6, its 8-byte size field removed as Unity
// stores it) of the text the test builds itself, a crunched texture and a bundle written out byte by byte. Real maps:
// tools/skaterxl_inspect.
#include "skate3/assets/unity_bundle.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3::assets::unity;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}

std::vector<std::uint8_t> lzma_source() {
    std::string s;
    for (int i = 0; i < 20; ++i) s += "Skater XL map bundle test. ";
    std::vector<std::uint8_t> out(s.begin(), s.end());
    for (int i = 0; i < 256; ++i) out.push_back(static_cast<std::uint8_t>(i));
    for (int i = 0; i < 30; ++i) for (const char c : std::string("abcabcabcabc")) out.push_back(static_cast<std::uint8_t>(c));
    return out;
}

const std::vector<std::uint8_t> kLzmaBlock = {
    0x5d,0x00,0x00,0x80,0x00,0x00,0x29,0x9a,0xc8,0x27,0x77,0x90,0xfa,0xbf,0x92,0xb7,0xd1,0x27,0xd2,0xe8,0x8a,0x2b,0x04,
    0x84,0xe8,0x88,0x59,0x85,0x83,0xe7,0xcc,0x65,0x7f,0xe7,0x5f,0xef,0x28,0x25,0x5d,0x50,0x80,0x25,0xdc,0xe6,0x0b,0x8d,
    0x81,0x1c,0x9b,0x13,0x7c,0xdc,0xbb,0x57,0x08,0x29,0x6b,0xbd,0x64,0xaa,0xa6,0x0c,0xb0,0x5c,0xb5,0x96,0x5c,0xa9,0xc0,
    0x4a,0x7f,0xa5,0x32,0xc3,0xfc,0x0c,0x00,0xed,0xbe,0x49,0xff,0x73,0x92,0x1b,0xb2,0xdf,0x6c,0xf8,0x02,0x93,0x07,0x9e,
    0x62,0x8b,0x7f,0x70,0x40,0xdf,0x59,0x52,0x2f,0x09,0x2f,0xf4,0x2f,0xaf,0x08,0x66,0x33,0x13,0xb7,0x48,0x45,0x54,0x22,
    0x9f,0xab,0x0b,0xf0,0x8b,0x33,0xda,0xb8,0x06,0x30,0xc3,0xad,0x19,0x03,0x51,0x63,0x81,0xf8,0x76,0x1b,0x38,0x1c,0x80,
    0x86,0x52,0x1c,0x30,0x60,0xb4,0x8b,0x87,0xa2,0x66,0x89,0xe8,0xe4,0x30,0xc1,0xea,0x7e,0xc8,0x8f,0x25,0x10,0x2b,0x36,
    0xe3,0x64,0xdc,0x6f,0x36,0x5a,0xcd,0x9f,0x34,0x43,0x97,0xc0,0x52,0x40,0xc3,0x50,0x2c,0x0d,0x8b,0x49,0xce,0x5e,0x42,
    0x09,0xe3,0x07,0x47,0x9a,0x85,0x10,0x4a,0xd2,0xc2,0xca,0x63,0x44,0x64,0xe3,0xc7,0x5d,0x87,0x8b,0x62,0xa4,0x4e,0x6d,
    0x1c,0xf3,0x51,0x94,0x84,0x09,0x19,0x2e,0x14,0x0b,0x17,0xd3,0x52,0x49,0x2b,0x53,0x71,0x6a,0xe5,0x09,0xdf,0x9f,0x14,
    0x5c,0x5a,0xe0,0x7b,0x00,0xf2,0xcf,0xac,0x0e,0x49,0xd4,0x27,0x7c,0x11,0xca,0x3c,0xb3,0x00,0x70,0x2b,0xaa,0xed,0xbd,
    0xe7,0xbb,0xa7,0xab,0x15,0xb8,0x2e,0x7d,0x3e,0x85,0x25,0x96,0xc4,0xb7,0x5f,0x3a,0xb5,0xda,0x06,0x52,0x2d,0x4b,0x7f,
    0xff,0xea,0xb7,0x24,0x00,
};

using Bytes = std::vector<std::uint8_t>;
void put(Bytes& out, std::uint64_t v, int size, bool little = false) {
    for (int i = 0; i < size; ++i) out.push_back(static_cast<std::uint8_t>(v >> 8 * (little ? i : size - 1 - i)));
}
void put(Bytes& out, const std::string& s) { out.insert(out.end(), s.begin(), s.end()); out.push_back(0); }
void add(Bytes& out, const Bytes& more) { out.insert(out.end(), more.begin(), more.end()); }

struct Bits {
    Bytes bytes;
    int left = 0;
    void put(std::uint32_t v, int size) {
        while (size-- > 0) {
            if (!left) { bytes.push_back(0); left = 8; }
            bytes.back() = static_cast<std::uint8_t>(bytes.back() | (v >> size & 1u) << --left);
        }
    }
    // a code table of two symbols, one bit each; `overfull`: its own lengths come from a table of 19 one-bit codes
    void table(bool overfull = false) {
        put(2, 14); put(19, 5);
        for (int i = 0; i < 18; ++i) put(overfull, 3);
        put(1, 3); put(0, 2);
    }
};
// The smallest crunched texture (crn_defs.h crn_header): 4 x 4 pixels, BC1, one level, one entry in each colour palette.
Bytes crunched(bool overfull = false) {
    Bits tables, ends, picks;
    tables.table(overfull); tables.table(); tables.table();
    ends.table(); ends.table(); ends.put(0b101000, 6); // red 1, green 0, blue 1, then the second colour
    picks.table(); picks.put(0x80, 8);
    const auto header = 74u, ends_at = header + static_cast<unsigned>(tables.bytes.size()), picks_at = ends_at + static_cast<unsigned>(ends.bytes.size()),
               level_at = picks_at + static_cast<unsigned>(picks.bytes.size());
    Bytes out;
    put(out, 0x4878, 2); put(out, header, 2); put(out, 0, 2); put(out, level_at + 2, 4); put(out, 0, 2);
    put(out, 4, 2); put(out, 4, 2); put(out, 1, 1); put(out, 1, 1); put(out, 0, 1);
    out.resize(33);
    put(out, ends_at, 3); put(out, ends.bytes.size(), 3); put(out, 1, 2);
    put(out, picks_at, 3); put(out, picks.bytes.size(), 3); put(out, 1, 2);
    out.resize(65);
    put(out, tables.bytes.size(), 2); put(out, header, 3); put(out, level_at, 4);
    add(out, tables.bytes); add(out, ends.bytes); add(out, picks.bytes); put(out, 0, 2);
    return out;
}

// A bundle with one scene file, whose one object is a list of `count` things that take no bytes. at / size: what it says of the scene's place.
Bytes bundle(std::int32_t count, std::optional<std::uint64_t> at = {}, std::optional<std::uint64_t> size = {}) {
    Bytes nodes, meta, scene, table(16), out;
    std::string names;
    int n = 0;
    const auto node = [&](int level, int flags, const char* type, const char* name) {
        put(nodes, 1, 2, true); put(nodes, static_cast<unsigned>(level), 1); put(nodes, static_cast<unsigned>(flags), 1);
        for (const char* s : {type, name}) { put(nodes, names.size(), 4, true); (names += s) += '\0'; }
        put(nodes, 0, 4); put(nodes, static_cast<unsigned>(n++), 4, true); put(nodes, 0, 4);
    };
    node(0, 0, "Thing", "Base"); node(1, 0, "vector", "list"); node(2, 1, "Array", "Array"); node(3, 0, "int", "size"); node(3, 0, "Nothing", "data");
    put(meta, "2019.3.15f1"); put(meta, 19, 4, true); put(meta, 1, 1);
    put(meta, 1, 4, true); put(meta, 1000, 4, true); put(meta, 0, 3); put(meta, 0, 8); put(meta, 0, 8); // one type
    put(meta, static_cast<unsigned>(n), 4, true); put(meta, names.size(), 4, true); add(meta, nodes); meta.insert(meta.end(), names.begin(), names.end());
    put(meta, 1, 4, true); // one object
    meta.resize((meta.size() + 3) / 4 * 4);
    put(meta, 7, 8, true); put(meta, 0, 4); put(meta, 4, 4, true); put(meta, 0, 4);
    put(meta, 0, 8); // no scripts, no other files
    put(scene, meta.size(), 4); put(scene, 24 + meta.size(), 4); put(scene, 17, 4); put(scene, 20 + meta.size(), 4); put(scene, 0, 4);
    add(scene, meta); put(scene, static_cast<std::uint32_t>(count), 4, true);
    put(table, 1, 4); put(table, scene.size(), 4); put(table, scene.size(), 4); put(table, 0, 2); // one block, stored
    put(table, 1, 4); put(table, at.value_or(0), 8); put(table, size.value_or(scene.size()), 8); put(table, 4, 4); put(table, "scene");
    put(out, "UnityFS"); put(out, 6, 4); put(out, "5.x.x"); put(out, "2019.3.15f1");
    put(out, out.size() + 20 + table.size() + scene.size(), 8); put(out, table.size(), 4); put(out, table.size(), 4); put(out, 0, 4);
    add(out, table); add(out, scene);
    return out;
}
} // namespace

int main() {
    { // LZ4: three literals, a 12-byte overlapping match at distance 3, then one literal
        const std::vector<std::uint8_t> block = {0x38, 'a', 'b', 'c', 0x03, 0x00, 0x10, 'x'};
        const auto out = lz4_block(block, 16);
        check(std::string(out.begin(), out.end()) == "abcabcabcabcabcx", "lz4 overlapping match");
        bool threw = false;
        try { lz4_block(block, 20); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "lz4 wrong size throws");
        const std::vector<std::uint8_t> bad = {0x38, 'a', 'b', 'c', 0x09, 0x00, 0x10, 'x'};
        threw = false;
        try { lz4_block(bad, 16); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "lz4 offset before the start throws");
    }
    { // LZMA
        const auto want = lzma_source();
        const auto got = lzma_block(kLzmaBlock, want.size());
        check(got == want, "lzma block decodes to the source");
        bool threw = false;
        try { lzma_block(std::vector<std::uint8_t>(kLzmaBlock.begin(), kLzmaBlock.begin() + 40), want.size()); } catch (const std::runtime_error&) { threw = true; }
        check(threw, "lzma cut short throws");
    }
    { // Value lookups
        Value v;
        v.kind = Value::Kind::record;
        Value id;
        id.kind = Value::Kind::integer;
        id.integer = 42;
        v.fields.emplace_back("m_PathID", id);
        check(v.path_id() == 42 && v.file_id() == 0 && !v["missing"].present(), "pptr lookups");
    }
    { // a crunched texture, then ones whose numbers do not fit their data
        const auto good = crunch_unpack(crunched());
        check(good && good->levels.size() == 1 && good->levels[0].blocks == Bytes{1, 8, 0, 0, 2, 0, 0, 0}, "the smallest crunched texture reads");
        check(!crunch_unpack(crunched(true)), "crunched: a table with more codes than fit is refused");
        for (const std::size_t at : {33, 36, 65, 67, 70}) { // the colours' place and length, the tables' length and place, the level's place
            auto bad = crunched();
            bad[at] = 0x7F;
            check(!crunch_unpack(bad), "crunched: a part outside the data is refused");
        }
    }
    { // a bundle, then ones whose numbers do not fit it
        const auto file = std::filesystem::temp_directory_path() / ("skate3_unity_bundle_tests_" + std::to_string(std::random_device{}()));
        const auto things = [&](const Bytes& bytes) -> std::optional<std::size_t> { // how many its object lists; nothing when it is refused
            std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            try {
                const Bundle b(file);
                const SerializedFile scene(b, b.nodes().at(0));
                return scene.read(scene.objects().at(0))["list"].size();
            } catch (const std::runtime_error&) { return {}; }
        };
        check(things(bundle(100)) == 100u, "a bundle's object reads");
        check(!things(bundle(3000000)), "a list of three million things in four bytes is refused");
        check(!things(bundle(100, ~0ull - 7, 16)), "a scene that starts before the data is refused");
        {
            things(bundle(100));
            const Bundle b(file);
            int refused = 0;
            try { b.read(~0ull - 3, 8); } catch (const std::runtime_error&) { ++refused; }
            try { b.read(0, std::size_t{1} << 40); } catch (const std::runtime_error&) { ++refused; }
            check(refused == 2, "a read outside the bundle is refused");
        }
        std::filesystem::remove(file);
    }
    if (failures) return 1;
    std::printf("unity_bundle_tests: all passed\n");
    return 0;
}
