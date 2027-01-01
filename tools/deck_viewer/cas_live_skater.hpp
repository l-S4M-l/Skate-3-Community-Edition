#pragma once
// ==== Create-A-Skater ==== the set's skater assembled from the game's own part data (assets/cas_parts.hpp) and swapped in place
// (DebugViewer::replace_character), as TU3 builds the CAS character from its components: part models (RX2) and material
// textures read from data/content/createacharacter.big, native banks built per part, morphs applied to the live positions.
// Parts, textures and banks are cached for the session; a build runs on a worker thread; a morph-only change (same parts)
// gives new positions at once (DebugViewer::set_character_positions). Replaces tools/cas/cas_build.py for the set.
#include "skate3/assets/face_hair.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/cas_surface_tattoo.hpp"
#include "skate3/assets/create_skater.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/full_character.hpp"
#include "skate3/assets/foreign_cosmetics.hpp"
#include "skate3/assets/foreign_pros.hpp"
#include "skate3/assets/griptape.hpp"
#include "skate3/assets/item_texture.hpp"
#include "skate3/assets/ropa.hpp"
#include "skate3/assets/xenos_texture.hpp"
#include "skate3/render/stream_image.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <filesystem>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace skate3::viewer::host {

class CasLiveSkater {
public:
    // CasSession::profile_text: the parts (after CASAssembler::Correct), morphs, tints and stamps.
    struct Request {
        struct Part {
            std::string slot;
            std::uint64_t asset = 0, material = 0;
            // ==== body base ==== (HOST) the game of the skater's body (its head's) and its gender: how a part of another game is fitted
            // to it (geometry()); parse() sets them on every part
            assets::CosmeticSource body = assets::CosmeticSource::skate3;
            bool female = false;
        };
        struct Stamp {
            std::uint64_t material = 0;
            std::array<float, 4> placement{};
            int zone = 0;
            std::string local_png, file_revision;
        };
        std::vector<Part> parts;                                            // CasSession slot order
        assets::CasMorphValues morphs;
        std::map<std::string, std::array<std::array<float, 3>, 2>> tints;  // by slot
        std::map<std::string, bool> whole;                                  // by slot: the tint multiplies the whole item (HOST)
        std::map<std::string, Stamp> stamps;                                // by slot
        std::map<std::string, std::vector<Stamp>> tattoos;                  // ==== tattoos ==== (HOST) by slot: the zone's other tattoos or graphics
        // ==== tattoos ==== (HOST, cas_surface_tattoo.hpp) the face and hand tattoos, in the order they were put on (lines TattooFace /
        // TattooHand): `zone` 5 / 6, `placement` round the zone's place `location`
        struct Ink : Stamp {
            int location = 0;
            bool same_sheet(const Ink& o) const { return material == o.material && local_png == o.local_png && file_revision == o.file_revision; }
            bool operator==(const Ink& o) const { return same_sheet(o) && zone == o.zone && location == o.location && placement == o.placement; }
        };
        std::vector<Ink> ink;
        // ==== Custom Cosmetics meshes ==== (HOST) a top with its own shape: the bare torso whose uncovered skin shows (by slot)
        struct Skin { std::uint64_t asset = 0, material = 0; };
        std::map<std::string, Skin> skins;
        // ==== item textures ==== (HOST, item_texture.hpp) by slot: the pictures on the part, the top one last, and their own sizes
        struct Texture {
            std::uint64_t material = 0; std::string picture, file_revision; std::uint32_t width = 0, height = 0;
            std::optional<assets::ItemTexturePlacement> placement; // none: over the whole map
            bool operator==(const Texture&) const = default;
        };
        std::map<std::string, std::vector<Texture>> textures;
        // ==== full characters ==== (HOST, full_character.hpp) the "character" line: the skater is that character's glb (0: none). The
        // parts stay listed: the board is built from them, and the character's look falls back to them where it cannot be built.
        std::uint64_t character = 0;
        assets::FaceHairLook face; // ==== face hair ==== (HOST) the head's brow colour and facial hair style (tint lines FaceBrow / FaceHair_<style>)
        assets::GripLook grip; // ==== griptape ==== (HOST) tint lines GripColour / GripGraphic_<material>, the stamp_png line GripGraphic
        // ==== moving grip ==== Edit Skater's CasSession::FeState::grip_still (set by the host after parse, never in the profile text): a
        // moving grip picture painted still while the sticks move it, so each step is an in-place repaint (retinted) and no new player
        bool grip_still = false;
        bool male = true;
        std::uint64_t revision = 0; // CasSession::revision it was made from (the host's shown_revision once displayed)
        std::string key; // everything but the morphs: equal keys = same parts, materials, tints and stamps
        // ==== hex colours ==== everything but the morphs and tints (equal: a recolour only, retinted()); of the face / hand tattoos only
        // which zones have any and any picture of the player's (their charts are there or not): moving one is an in-place repaint (repainted())
        std::string shape_key;
    };
    // ==== tattoos ==== (HOST) a TattooFace / TattooHand line; nothing for one that does not read (another player's text)
    static std::optional<Request::Ink> read_ink(const std::vector<std::string>& f) {
        const bool png = f[0] == "stamp_png";
        if (f.size() < (png ? 10u : 8u)) return std::nullopt;
        Request::Ink k;
        k.zone = f[1] == "TattooFace" ? assets::ink_zone_face : assets::ink_zone_hand;
        const auto number = [](const std::string& s, auto& v) {
            const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v);
            return error == std::errc{} && end == s.data() + s.size();
        };
        for (std::size_t i = 0; i < 4; ++i)
            if (!number(f[3 + i], k.placement[i])) return std::nullopt;
        if (!number(f[7], k.location) || k.location < 0 || static_cast<std::size_t>(k.location) >= assets::cas_ink_spots(k.zone).size()) return std::nullopt;
        k.placement = assets::checked_ink_placement(k.zone, k.location, k.placement);
        k.material = std::strtoull(f[2].c_str(), nullptr, 16);
        if (png) k.local_png = f[8], k.file_revision = f[9];
        return k;
    }
    // ==== look limits ==== what one look may hold, whoever wrote it (another player's and a demo's come through parse() too): what Edit
    // Skater can make is inside it. The stamps: 16 on each of the five zones' parts and on the skin a shaped top leaves bare
    static constexpr std::size_t parts_most = 64, stamps_most = 6 * assets::item_pictures_most;
    static float within(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); } // (in this order a broken number is `lo`)
    static Request parse(std::string_view profile) {
        Request r;
        std::size_t stamped = 0;
        const auto colour = [](const std::string& text, std::array<float, 3>& c) {
            const bool read = sscanf_s(text.c_str(), "%f,%f,%f", &c[0], &c[1], &c[2]) == 3;
            for (auto& v : c) v = within(v, 0.f, 8.f);
            return read;
        };
        std::istringstream in{std::string(profile)};
        std::ostringstream key, shape;
        bool gripped = false;
        const auto hex = [](const std::string& s) { return static_cast<std::uint64_t>(std::stoull(s, nullptr, 16)); };
        for (std::string line; std::getline(in, line);) {
            std::vector<std::string> f;
            std::istringstream cells(line);
            for (std::string c; std::getline(cells, c, '\t');) f.push_back(c);
            if (f.empty()) continue;
            if (f[0] == "select" && f.size() >= 4) { // a part a slot, the slots the game's own
                if (r.parts.size() >= parts_most || !assets::cac::is_slot_name(f[1]) || std::any_of(r.parts.begin(), r.parts.end(), [&](const auto& p) { return p.slot == f[1]; })) continue;
                r.parts.push_back({f[1], hex(f[2]), hex(f[3])}); key << line << '\n'; shape << line << '\n';
            } else if (f[0] == "scalar" && f.size() >= 3 && f[1].starts_with("morphs.")) {
                const auto name = f[1].substr(7);
                const float v = within(std::stof(f[2]), -1.f, 2.f); // (cac_morph_params: 0 to 0.5)
                r.morphs.targets[name] = v;
                if (name == "fat") r.morphs.fat = v;
                if (name == "thin") r.morphs.thin = v;
            } else if (f[0] == "tint" && f.size() >= 4 && f[1].starts_with("Face")) { // ==== face hair ==== a change rebuilds the head's maps
                std::array<float, 3> c{};
                if (colour(f[2], c)) {
                    if (f[1] == "FaceBrow") r.face.brow = c;
                    else if (f[1] == "FaceBeard") r.face.beard = c; // (user 2026-12-10) the game's beard in a colour of its own
                    else if (f[1].starts_with("FaceHair_") && assets::find_face_hair_style(f[1].substr(9))) { r.face.style = f[1].substr(9); r.face.style_colour = c; }
                }
                key << line << '\n'; shape << line << '\n';
            } else if ((f[0] == "tint" && f.size() >= 4 && f[1].starts_with("Grip")) || (f[0] == "stamp_png" && f.size() >= 10 && f[1] == "GripGraphic")) {
                // ==== griptape ==== drawn in place (retinted); the first of them and the last one gone build the board again
                if (f[1] == "GripColour") {
                    std::array<float, 3> c{};
                    if (sscanf_s(f[2].c_str(), "%f,%f,%f", &c[0], &c[1], &c[2]) == 3) {
                        for (auto& v : c) v = v >= 0.f && v <= 1.f ? v : 0.f;
                        r.grip.colour = c;
                    }
                } else {
                    std::array<float, 4> at = assets::GripGraphic::start;
                    const bool png = f[0] == "stamp_png";
                    if (png) for (std::size_t k = 0; k < 4; ++k) at[k] = std::stof(f[3 + k]);
                    else sscanf_s((f[2] + ',' + f[3]).c_str(), "%f,%f,%f,%f", &at[0], &at[1], &at[2], &at[3]);
                    assets::GripGraphic g;
                    g.placement = assets::checked_grip_placement(at, true); // (Unlimited's placement too)
                    if (png) g.local_png = f[8];
                    else if (f[1].starts_with("GripGraphic_")) g.material = std::strtoull(f[1].c_str() + 12, nullptr, 16);
                    if (auto read = assets::parse_grip_graphic(assets::grip_graphic_text(g)); read && r.grip.graphics.size() < assets::item_pictures_most) { // (checked as the record's is)
                        if (png) read->file_revision = f[9];
                        r.grip.graphics.push_back(std::move(*read));
                    }
                }
                key << line << '\n';
                if (!gripped) shape << "Grip\n";
                gripped = true;
            } else if (f[0] == "stamp_png" && f.size() >= 10 && f[1].starts_with("Texture_")) { // ==== item textures ====
                const auto side = [&](std::size_t k) { return static_cast<std::uint32_t>(std::clamp(std::strtol(f[k].c_str(), nullptr, 10), 0l, 65535l)); };
                const auto placement = f[7] == "1" ? assets::parse_item_texture_placement(f[3] + ',' + f[4] + ',' + f[5] + ',' + f[6]) : std::nullopt;
                if (auto& on = r.textures[f[1].substr(8)]; on.size() < assets::item_pictures_most) on.push_back({hex(f[2]), f[8], f[9], side(3), side(4), placement});
                key << line << '\n'; shape << f[1] << ' ' << f[2] << ' ' << f[8] << ' ' << f[9] << '\n'; // (moved: painted again in place, retinted)
            } else if (f[0] == "tint" && f.size() >= 4) {
                auto& t = r.tints[f[1]];
                for (std::size_t k = 0; k < 2; ++k) colour(f[2 + k], t[k]);
                if (f.size() >= 5 && f[4] == "whole") {
                    r.whole[f[1]] = true; // ==== hex colours ==== (CasSession's profile text)
                    if (f[1] == "Hair") shape << "HairWhole\n"; // ==== marquee items ==== its map is greyed (material()): a rebuild
                }
                key << line << '\n';
            } else if ((f[0] == "stamp" || f[0] == "stamp_png") && f.size() >= 2 && (f[1] == "TattooFace" || f[1] == "TattooHand")) { // ==== tattoos ====
                if (auto k = read_ink(f); k && r.ink.size() < assets::cas_ink_most) {
                    r.ink.push_back(std::move(*k));
                    key << line << '\n';
                }
            } else if ((f[0] == "stamp" && f.size() >= 8) || (f[0] == "stamp_png" && f.size() >= 10)) {
                Request::Stamp read{hex(f[2]), {std::stof(f[3]), std::stof(f[4]), std::stof(f[5]), std::stof(f[6])}, std::stoi(f[7]), {}, {}};
                if (read.zone < 0 || read.zone > 4 || ++stamped > stamps_most) continue;
                if (f[0] == "stamp_png") { read.local_png = f[8]; read.file_revision = f[9]; }
                // ==== tattoos ==== (HOST) the last stamp line of a part is its stamp; an earlier one of the same zone is another tattoo or
                // graphic there (CasSession::profile_text writes a zone's others first)
                if (const auto had = r.stamps.find(f[1]); had != r.stamps.end() && had->second.zone == read.zone)
                    if (auto& others = r.tattoos[f[1]]; others.size() + 1 < assets::item_pictures_most) others.push_back(std::move(had->second));
                auto& stamp = r.stamps[f[1]];
                stamp = std::move(read);
                static const bool trace_stamps = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_TRACE") == 0 && e; std::free(e); return on; }();
                if (trace_stamps) std::cout << "CAS_TRACE stamp " << f[1] << " material " << f[2] << " zone " << f[7] << '\n'; // diagnostic: which part a stamp decorates
                key << line << '\n'; shape << line << '\n';
            } else if (f[0] == "male" && f.size() >= 2) { r.male = f[1] != "0"; key << line << '\n'; shape << line << '\n'; }
            else if (f[0] == "skin" && f.size() >= 4 && f[1] == "OuterTorso") { r.skins[f[1]] = {hex(f[2]), hex(f[3])}; key << line << '\n'; shape << line << '\n'; }
            else if (f[0] == "character" && f.size() >= 2) { // ==== full characters ==== (HOST) the skater is this character's glb
                if (const auto id = assets::parse_full_character(f[1])) { r.character = *id; key << line << '\n'; shape << line << '\n'; }
            }
        }
        // ==== body base ==== the body's game (its head's) and the gender, on every part
        auto body = assets::CosmeticSource::skate3;
        for (const auto& p : r.parts) if (p.slot == "Rostral") body = assets::foreign_model_source(p.asset);
        for (auto& p : r.parts) { p.body = body; p.female = !r.male; }
        // ==== item textures ==== only on the part it was made for (online, a part this game lacks is drawn as another one)
        std::erase_if(r.textures, [&](auto& on) {
            std::erase_if(on.second, [&](const Request::Texture& t) {
                return (!t.placement && (!t.width || !t.height)) ||
                       std::none_of(r.parts.begin(), r.parts.end(), [&](const Request::Part& p) { return p.slot == on.first && p.material == t.material; });
            });
            return on.second.empty();
        });
        for (const int zone : {assets::ink_zone_face, assets::ink_zone_hand}) { // ==== tattoos ==== (shape_key)
            const auto has = [&](bool picture) { return std::any_of(r.ink.begin(), r.ink.end(), [&](const Request::Ink& k) { return k.zone == zone && (!picture || !k.local_png.empty()); }); };
            if (has(false)) shape << "Ink " << zone << (has(true) ? " picture\n" : "\n");
        }
        r.key = key.str();
        r.shape_key = shape.str();
        return r;
    }
    struct Built {
        assets::SkaterModel model;
        std::vector<assets::MaterialMap> maps;
        std::string key;
        std::uint64_t revision = 0;
        bool failed = false;
        // ==== tattoos ==== (HOST) no new skater: only a face / hand tattoo of the one on show moved (repainted()), these are its charts and
        // their window (DebugViewer::patch_character_maps)
        std::optional<std::vector<assets::MaterialMapPatch>> repaint{};
    };

    // createacharacter: the game's data/content/createacharacter.big; game_data: a data folder holding big/db.big and
    // big/shaders_final.big (the bank inputs); repo_private: the checkout's private/.
    // ==== DLC ==== the parts come from the process-wide assets::cas_sources() (that big plus the installed DLC packs, the
    // newest cas_db TU3 picks: cas_sources.hpp), the same database Edit Skater's part list is built from.
    bool open(const std::filesystem::path& createacharacter, const std::filesystem::path& game_data, const std::filesystem::path& repo_private) {
        assets::set_cas_createacharacter(createacharacter);
        return open(assets::cas_sources(), game_data, repo_private);
    }
    bool open(std::shared_ptr<const assets::CasSources> sources, const std::filesystem::path& game_data, const std::filesystem::path& repo_private) {
        try {
            if (!sources || !sources->db) throw std::runtime_error("no cas_db recipe (createacharacter.big not found or unreadable)");
            sources_ = std::move(sources);
            db_ = sources_->db;
            banks_ = assets::load_cas_bank_context(game_data, repo_private);
            std::cout << "CAS_PARTS " << cdb()->models.size() << " models, " << cdb()->materials.size() << " materials from "
                      << sources_->archives.front()->path().string() << " + " << sources_->archives.size() - 1 << " DLC packs\n";
            return true;
        } catch (const std::exception& e) {
            std::cout << "CAS_PARTS unavailable: " << e.what() << '\n';
            sources_.reset(); db_.reset(); banks_.reset();
            return false;
        }
    }
    bool ready() const { return db_ && banks_; }
    // ==== full characters ==== (HOST, full_character.hpp) the game's default skater of a gender as profile text (main.cpp
    // default_recipe_text): the skeleton a character's glb stands on (its joints, their binds). Set by the host when it opens this.
    std::function<std::optional<std::string>(bool female)> default_profile;
    // ==== full characters ==== the game's skater a character of that gender stands on (composed once; online_items.hpp builds another
    // player's character on it). Throws when the game data has none.
    std::shared_ptr<const assets::SkaterModel> full_character_skeleton(bool female) { return character_reference(female); }
    const assets::CasBankContext* banks() const { return banks_.get(); } // ==== Free Play characters ==== marquee_skater.hpp builds pros with them
    bool busy() const { return job_.valid(); }
    std::shared_ptr<const assets::CasDb> db() const { return db_; } // ==== saves ==== Edit Skater's recipe rebuild (CasSession::recipe_db)

    // A whole build on the worker thread (parts read once, then cached). The latest request wins: one still waiting is replaced, and
    // ==== item scrolling ==== a running one that is slow is given up for it (outdated()).
    void submit(Request r) {
        if (!ready()) return;
        if (job_.valid()) { pending_ = std::move(r); pending_follows_ = false; newer_waits_ = true; return; }
        start(std::move(r));
    }
    std::optional<Built> take() {
        if (!job_.valid() || job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
        std::optional<Built> out;
        try { out = job_.get(); }
        catch (const Outdated&) { std::cout << "CAS revision " << job_revision_ << " given up for a newer one\n"; }
        catch (NotInPlace& e) { // ==== tattoos ==== built whole, or what was asked for meanwhile
            if (!pending_) pending_ = std::move(e.request);
            pending_follows_ = false;
        }
        catch (const std::exception& e) {
            std::cout << "CAS build failed: " << e.what() << '\n';
            out.emplace().revision = job_revision_; // (the skater on show stays; nothing waits for this one)
            out->failed = true;
        }
        if (pending_) { auto next = std::move(*pending_); pending_.reset(); start(std::move(next), std::exchange(pending_follows_, false)); }
        return out;
    }
    // ==== tattoos ==== (HOST) the skater on show is not what was last built (a repaint did not reach it): the next request builds it whole
    void forget_shown() {
        std::lock_guard lock(shown_mutex_);
        shown_.reset();
        shown_request_.reset();
        shown_key_.clear();
    }
    // The shown skater's positions for new morph values; nothing when `r` changes more than the morphs.
    // ==== tattoos ==== the face / hand tattoos on a part they move are painted again on its new shape, on the worker (take()'s `repaint`,
    // the newest shape last): their size and form are measured on the skin as it is worn. The positions do not wait for it.
    std::optional<std::vector<std::array<float, 3>>> morphed(const Request& r) {
        auto out = moved(r);
        if (out && !r.ink.empty()) {
            if (!job_.valid()) start(r, true);
            else pending_ = r, pending_follows_ = true;
        }
        return out;
    }
    // ==== hex colours ==== (HOST, user 2026-11-28: "why is i lagging so much when applying the color ... just multiply it like the
    // customizable clothes") A recolour of the shown skater: `r` has its parts, stamps and gender and only other tints. The words of
    // the bank (or a PBR item's strip) each part whose tint changed takes (cas_part_tint_words: i_modulateColor1 / 2, the whole-item
    // tint), for DebugViewer::patch_character_maps; the shown state is then `r`'s. Nothing when `r` changes more than tints or a
    // build is under way (it would land with the old tints): the caller rebuilds instead.
    std::optional<std::vector<assets::MaterialMapPatch>> retinted(const Request& r) {
        if (!ready() || busy()) return std::nullopt;
        std::lock_guard lock(shown_mutex_);
        if (!shown_ || !shown_request_ || shown_request_->shape_key != r.shape_key) return std::nullopt;
        if (shown_request_->ink != r.ink) return std::nullopt; // ==== tattoos ==== painted on the worker (submit(): repainted())
        const auto& was = shown_request_->morphs; // a morph with it: the rebuild (the caller does not move the shape)
        if (was.fat != r.morphs.fat || was.thin != r.morphs.thin || was.targets != r.morphs.targets) return std::nullopt;
        std::vector<assets::MaterialMapPatch> out;
        for (const auto& p : r.parts) {
            const auto tint = tint_of(r, p.slot);
            const bool whole = tint && r.whole.contains(p.slot);
            // ==== item textures ==== the painted map carries the item's colour: painted again in place; one that plays keeps its map's name
            // through a rebuild only (as a moving grip below)
            const auto texture = r.textures.find(p.slot);
            const auto shown = shown_request_->textures.find(p.slot);
            const bool stilled = texture != r.textures.end() && any_placed(texture->second) && r.grip_still != shown_request_->grip_still;
            const bool dyed = texture != r.textures.end() && (stilled || tint != tint_of(*shown_request_, p.slot) || shown == shown_request_->textures.end() || !(texture->second == shown->second));
            if (texture != r.textures.end() && any_moving(texture->second) && !(r.grip_still && shown_request_->grip_still) &&
                (dyed || r.grip_still != shown_request_->grip_still || (p.slot == "SkateBoard" && !(r.grip == shown_request_->grip))))
                return std::nullopt;
            if (dyed && !(p.slot == "SkateBoard" && !r.grip.empty())) { // (under a grip: grip_map paints both)
                const bool placed = texture->second.back().placement && (r.grip_still || !any_moving(texture->second)); // (moves every tick: its map alone)
                Request bare = r;
                if (placed) bare.textures.erase(p.slot);
                std::shared_ptr<const assets::CasPartMaterial> m;
                std::shared_ptr<const assets::SkateTexture> image;
                try {
                    const auto g = geometry(p);
                    m = material(bare, p, *g);
                    const auto map = std::find_if(m->maps.begin(), m->maps.end(), base_map);
                    if (map == m->maps.end()) return std::nullopt;
                    image = placed ? std::make_shared<const assets::SkateTexture>(pictured_map(r, p, *g, m, *map)) : std::shared_ptr<const assets::SkateTexture>(m, &map->texture);
                    out.push_back({"Retail_" + p.slot, map->kind, {}, std::move(image)});
                } catch (const std::exception&) { return std::nullopt; }
            }
            // ==== moving grip ==== a grip with a moving picture plays from its painted map's own name (grip_map), which only a rebuild
            // gives the shown map (an in-place image patch is a still over it): a change to such a grip, or to the deck's colour under it,
            // rebuilds; so does starting or stopping play. One held still (grip_still, while Adjust Graphic moves it) repaints in place.
            if (const bool plays = plays_grip(r), played = plays_grip(*shown_request_);
                p.slot == "SkateBoard" && (plays || played) &&
                (plays != played || !(r.grip == shown_request_->grip) || tint != tint_of(*shown_request_, p.slot)))
                return std::nullopt;
            if (p.slot == "SkateBoard" && !r.grip.empty()) { // ==== griptape ==== the painted map carries the grip's and the deck's colours
                if (r.grip == shown_request_->grip && !dyed && tint == tint_of(*shown_request_, p.slot)) continue;
                try {
                    auto [kind, image] = grip_map(r, p, *geometry(p));
                    if (!image) return std::nullopt;
                    out.push_back({"Retail_" + p.slot, kind, {}, std::move(image)});
                } catch (const std::exception&) { return std::nullopt; }
                continue;
            }
            if (tint == tint_of(*shown_request_, p.slot) && whole == (tint && shown_request_->whole.contains(p.slot))) continue;
            Geometry g;
            try { g = geometry(p); } catch (const std::exception&) { return std::nullopt; }
            auto patch = tint_patch(p, *g, bank_tint(r, p.slot), whole);
            if (!patch) return std::nullopt;
            out.push_back(std::move(*patch));
        }
        for (const auto& p : r.parts) { // ==== Custom Cosmetics meshes ==== an item's "base_under" shape follows the item's colour
            const auto* item = assets::custom_cosmetic_by_material(p.material);
            if (!item || item->mesh.empty() || !item->under_material || tint_of(r, p.slot) == tint_of(*shown_request_, p.slot)) continue;
            Geometry g;
            try { g = under_geometry(p.slot, p.asset); } catch (const std::exception&) { return std::nullopt; }
            auto words = assets::cas_part_tint_words(g->shader_variant, tint_of(r, p.slot), true, *banks_);
            if (words.empty()) return std::nullopt;
            out.push_back({"Retail_" + g->slot, 4, std::move(words)});
        }
        if (tint_of(r, "Arm") != tint_of(*shown_request_, "Arm")) // ==== Custom Cosmetics meshes ==== the bare skin follows the skin colour
            for (const auto& [slot, sk] : r.skins) {
                Geometry bare;
                try { bare = geometry({slot, sk.asset, sk.material}); } catch (const std::exception&) { return std::nullopt; }
                auto words = assets::cas_part_tint_words(bare->shader_variant, tint_of(r, "Arm"), false, *banks_);
                if (words.empty()) return std::nullopt;
                out.push_back({"Retail_" + slot + "Skin", 4, std::move(words)});
            }
        shown_request_->tints = r.tints;
        shown_request_->whole = r.whole;
        shown_request_->grip = r.grip;
        shown_request_->textures = r.textures;
        shown_request_->grip_still = r.grip_still;
        shown_request_->key = shown_key_ = r.key;
        return out;
    }
    // ==== online ==== another player's created skater (their profile text off the wire, tools/deck_viewer/online_looks.hpp):
    // the same build on the caller's thread, kept in memory. A part this game cannot read (a DLC pack that is not installed,
    // an id of another build) is left out instead of failing the skater, nothing is remembered for morphed(), and no cloth
    // is set up (extra actors are skinned rigidly). Throws when no part at all could be built.
    // ==== online ==== `with`: the database to build it from in place of this game's (a copy holding the custom items received from
    // other players, online_items.hpp), for this build on this thread only.
    Built build_for_puppet(const Request& r, std::shared_ptr<const assets::CasDb> with = nullptr) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        struct Use {
            const assets::CasDb* before;
            explicit Use(const assets::CasDb* db) : before(build_db_) { if (db) build_db_ = db; }
            ~Use() { build_db_ = before; }
        } use(with.get());
        return build(r, nullptr, true);
    }
    // The finished skater for outside the set (Finish): the request built synchronously and written as <out> + .native.s3matx
    // (an empty .materials.s3matx beside it, so the shared default-part maps never land on other parts).
    bool save(const Request& r, const std::filesystem::path& out) {
        if (!ready()) return false;
        try {
            auto built = build(r, nullptr);
            assets::save_skater_model(built.model, out);
            assets::ropa::save_cloth_sidecar(built.model, out); // ==== cloth / hair ==== its ROPA parts (ropa.hpp)
            const auto base = (out.parent_path() / out.stem()).string();
            assets::save_material_maps(built.maps, base + ".native.s3matx");
            assets::save_material_maps({}, base + ".materials.s3matx");
            // ==== Custom Cosmetics ==== what its pack items were built from (custom_cosmetics_build_current: the caches rebuild on a change)
            std::vector<std::uint64_t> materials;
            for (const auto& p : r.parts) { materials.push_back(p.material); materials.push_back(p.asset); } // (a mesh wear style: its model)
            if (r.character) materials.push_back(r.character); // ==== full characters ==== its glb
            assets::save_custom_cosmetics_build_stamp(out, materials);
            return true;
        } catch (const std::exception& e) { std::cout << "CAS save failed: " << e.what() << '\n'; return false; }
    }
    // The surface of all its triangles in m2 (17 real skaters: 4.3 at most). Another player's with many times that is drawn over itself.
    static double surface(const assets::SkaterModel& m) {
        double out = 0;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            const float *a = m.vertices[m.indices[t]].position, *b = m.vertices[m.indices[t + 1]].position, *c = m.vertices[m.indices[t + 2]].position;
            const double u[3]{double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]}, v[3]{double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
            out += .5 * std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]);
        }
        return out;
    }
    // ==== moving grip ==== (user 2026-12-13: "after loading into a game after setting your griptape to a gif it doesnt actually start
    // updating, until youve actually gone into edit skater and back out") a skater played from its cached build has its grip's painted
    // video named in its maps, but only a build registers that name's painter (grip_map): this registers it without building the rest.
    // (==== item textures ==== and its moving textures', the same way: material)
    static bool plays_moving_map(const Request& r) {
        return plays_grip(r) || std::any_of(r.textures.begin(), r.textures.end(), [](const auto& t) { return any_moving(t.second); });
    }
    void register_moving_maps(const Request& r) {
        if (!ready() || !plays_moving_map(r)) return;
        const Running running(this);
        for (const auto& p : r.parts)
            if (r.textures.contains(p.slot) || (p.slot == "SkateBoard" && plays_grip(r))) try {
                const auto g = geometry(p);
                if (p.slot == "SkateBoard" && !r.grip.empty()) grip_map(r, p, *g);
                else material(r, p, *g);
            } catch (const std::exception& e) {
                std::cout << "CAS moving picture on " << p.slot << " not registered: " << e.what() << '\n';
            }
    }

    // ==== retail direct ==== the request's board parts (SkateBoard / SkateTruck / SkateWheel, slot-name order) and each one's base
    // colour, for marquee_skater.hpp marquee_board_model: the default skater's board is the stock board (tools/retail_board_export.py
    // took the same three parts of SavedRecipeFallbackMale). Throws when a part cannot be read or there is none.
    struct BoardParts { std::vector<assets::CasPartGeometry> parts; std::vector<std::pair<std::string, assets::SkateTexture>> albedo; };
    BoardParts board_parts(const Request& r) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        const Running running(this);
        auto order = r.parts;
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        BoardParts out;
        for (const auto& p : order) {
            if (!board_slot(p.slot)) continue;
            const auto g = geometry(p);
            out.parts.push_back(*g);
            try {
                out.albedo.emplace_back("Retail_" + p.slot, material(r, p, *g)->albedo);
                std::vector<assets::MaterialMap> none;
                apply_tint(r, p, *g, none, 0, &out.albedo.back().second);
            }
            catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << '\n'; }
        }
        if (out.parts.empty()) throw std::runtime_error("the skater has no board parts");
        return out;
    }
    // ==== custom pictures online ==== (user 2026-12-10: "Deck and grip pictures should be sent bro") another player's own board: its
    // board parts (board_parts, for marquee_board_model) and their banks as build() gives the player's own board (the deck, trucks and
    // wheels picked, their colours, the deck's graphic and the grip painted on), read from `with` in place of this game's database.
    // Throws when the look has no board part.
    struct PuppetBoard { BoardParts parts; std::vector<assets::MaterialMap> maps; };
    PuppetBoard board_for_puppet(const Request& r, std::shared_ptr<const assets::CasDb> with = nullptr) {
        if (!ready()) throw std::runtime_error("no Create-A-Skater data");
        const Running running(this);
        struct Use {
            const assets::CasDb* before;
            explicit Use(const assets::CasDb* db) : before(build_db_) { if (db) build_db_ = db; }
            ~Use() { build_db_ = before; }
        } use(with.get());
        PuppetBoard out;
        out.parts = board_parts(r);
        // (user 2026-12-23: "the board texture can apear skewed and missplaced on there board") on the stock board's mesh, as their own game
        // draws it (debug_viewer rebuild_live_upload gives the stock board the picked parts' maps): a marquee deck's map
        // (marquee_deck_texture), the grip and a deck graphic's placement are laid out for that mesh, not for the picked deck's own
        for (auto& part : out.parts.parts)
            if (const auto stock = stock_board_geometry(part.slot)) part = *stock;
        auto order = r.parts;
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        for (const auto& p : order) {
            if (!board_slot(p.slot)) continue;
            try {
                const auto g = geometry(p);
                const auto m = material(r, p, *g);
                const auto first = out.maps.size();
                out.maps.insert(out.maps.end(), m->maps.begin(), m->maps.end());
                apply_tint(r, p, *g, out.maps, first, nullptr);
            } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << " of a puppet's board: " << e.what() << '\n'; }
        }
        return out;
    }

    // HOST diagnostic SKATE3_CAS_READ_DELAY_MS=<ms> (and item_scroll_tests): each file a part is read from takes that much longer, as on a
    // slow or busy disk
    static inline std::atomic<int> read_delay_ms = [] { char* e = nullptr; std::size_t n = 0; const int v = _dupenv_s(&e, &n, "SKATE3_CAS_READ_DELAY_MS") == 0 && e ? std::atoi(e) : 0; std::free(e); return v; }();

    // ==== waists ==== (waist_fit_tests) builds with the shapes alone, no pictures
    static inline bool shapes_only = false;

private:
    using Geometry = std::shared_ptr<const assets::CasPartGeometry>;
    static bool board_slot(std::string_view s) { return s == "SkateBoard" || s == "SkateTruck" || s == "SkateWheel"; }
    // the stock board's part of a slot (SavedRecipeFallbackMale's: main.cpp default_board); null when the game data has none
    Geometry stock_board_geometry(const std::string& slot) {
        const std::string_view name = slot == "SkateBoard" ? "skateboard_stampable" : slot == "SkateTruck" ? "skatetruck" : "skatewheel";
        for (const auto& [id, m] : cdb()->models)
            if (m.slot == slot && m.name == name && assets::foreign_model_source(id) == assets::CosmeticSource::skate3) return geometry({slot, id, 0});
        return nullptr;
    }

    std::optional<std::vector<std::array<float, 3>>> moved(const Request& r) {
        if (busy() && !repainting_) return std::nullopt; // ==== item scrolling ==== (what the running build brings would land over it and stay)
        std::lock_guard lock(shown_mutex_);
        if (!shown_ || shown_key_ != r.key) return std::nullopt;
        std::vector<const assets::CasPartGeometry*> parts;
        for (const auto& p : shown_parts_) parts.push_back(p.get());
        assets::apply_cas_morphs(*shown_, parts, r.morphs);
        if (shown_request_) shown_request_->morphs = r.morphs; // retinted() compares against the shape on show
        std::vector<std::array<float, 3>> out(shown_->vertices.size());
        for (std::size_t i = 0; i < out.size(); ++i) out[i] = {shown_->vertices[i].position[0], shown_->vertices[i].position[1], shown_->vertices[i].position[2]};
        return out;
    }
    // follows: ==== tattoos ==== only the shape changed and it is on show (morphed()): nothing to do unless it moves an inked part
    void start(Request r, bool follows = false) {
        newer_waits_ = false;
        const bool in_place = repaints(r);
        if (follows && !in_place && ink_on_show_) return;
        job_revision_ = r.revision;
        repainting_ = in_place;
        job_ = std::async(std::launch::async, [this, in_place, r = std::move(r)] {
            give_up_after_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
            struct Clear { ~Clear() { give_up_after_.reset(); } } clear;
            if (in_place) return repainted(r); // ==== tattoos ====
            return build(r, &r);
        });
    }
    // ==== item scrolling ==== (HOST, user 2026-12-23: a list stood still on one item for seconds) between two of a build's parts or
    // pictures: given up when a newer skater is asked for and this one has already taken a quarter of a second (its files wait for a slow
    // or busy disk). What it read stays cached, and a quick build is always shown, so the skater keeps changing while a direction is
    // held. No std::exception: the per-part handlers let it through.
    struct Outdated {};
    struct NotInPlace { Request request; }; // ==== tattoos ==== a repaint that turned out to need a whole build (repainted())
    static inline thread_local std::optional<std::chrono::steady_clock::time_point> give_up_after_; // set on the worker of start()
    void outdated() const { if (newer_waits_ && give_up_after_ && std::chrono::steady_clock::now() > *give_up_after_) throw Outdated{}; }

    static void wait_for_disk() { if (const int ms = read_delay_ms; ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
    std::vector<std::uint8_t> read(const std::string& path) {
        wait_for_disk();
        auto bytes = sources_->read(path); // the base big first, then the DLC packs (dlcbig:)
        if (!bytes) throw std::runtime_error("neither createacharacter.big nor a DLC pack has " + path);
        return std::move(*bytes);
    }
    Geometry geometry(const Request::Part& p) {
        // ==== Custom Cosmetics meshes ==== (HOST) an item with its own shape: its .glb on the base model's skeleton and body shape
        // (assets::build_custom_cosmetic_geometry), cached by the item's material id (the base model's id is the retail shape's);
        // ==== mesh wear styles ==== a pack's style model: its mesh on the base model's skeleton, body shape and frames, cached by
        // the style's model id (every variant of it shares the shape)
        const auto* style = assets::custom_cosmetic_model(p.asset);
        const auto* own = style ? nullptr : assets::custom_cosmetic_by_material(p.material);
        if (own && own->mesh.empty()) own = nullptr;
        // ==== multi-select ==== the cache key also names the slot (a second ring is the same model under "Accessory_1"); a retail
        // part's key is geometry_key(p)
        // ==== body base ==== a part of another game than the body's is fitted to the body (its skull, its torso), a Skate 1 part bound
        // with Skate 3's joints of the skater's gender: those are in its key
        const auto source = skate3_mesh(p.asset) ? assets::CosmeticSource::skate3 : assets::foreign_model_source(p.asset);
        const bool marquee = is_marquee(p.asset) && !skate3_mesh(p.asset); // ==== marquee items ==== (Skate 3's, Skate 2's or Skate 1's)
        const std::string key = std::to_string(own ? p.material : p.asset) + ' ' + p.slot +
                                (p.body != assets::CosmeticSource::skate3 ? " body" + std::to_string(static_cast<int>(p.body)) : std::string()) +
                                ((source == assets::CosmeticSource::skate1 || marquee || p.slot == "OuterTorso" || (p.slot == "Pants" && other_game(p.asset))) && p.female ? " female" : ""); // (both genders: a top is fitted to the skater's gender; trousers bend as that gender's jeans)
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = geometry_.find(key); it != geometry_.end()) return it->second;
        }
        if (own || style) {
            const auto base = style ? geometry({p.slot, style->base_model, 0}) : geometry({p.slot, p.asset, own->base_material});
            std::vector<const assets::CasPartGeometry*> bones; // joints the base lacks: any part read so far (the body's)
            {
                std::lock_guard lock(cache_mutex_);
                for (const auto& [k, g] : geometry_) bones.push_back(g.get());
            }
            wait_for_disk();
            auto g = std::make_shared<assets::CasPartGeometry>(style ? assets::build_custom_cosmetic_geometry(style->mesh, style->name, *base, bones, true)
                                                                     : assets::build_custom_cosmetic_geometry(*own, *base, bones));
            // ==== cloth ==== (HOST) a pack mesh with "cloth": the game's ROPA cloth, its effect built from the mesh
            if (const auto shape = assets::custom_cosmetic_shape(p.asset, p.material); shape && shape->cloth > 0)
                assets::attach_custom_cosmetic_cloth(*g, shape->cloth_key, shape->cloth, shape->rope); // ==== props ==== a chain, a wire
            const auto& name = style ? style->name : own->name;
            const auto& mesh = style ? style->mesh : own->mesh;
            std::cout << "CUSTOM_COSMETICS \"" << name << "\": " << (style ? "its wear style's mesh " : "its own mesh ") << mesh.filename().string() << ", "
                      << g->model.vertices.size() << " vertices, " << g->model.indices.size() / 3 << " triangles, "
                      << g->model.skin->joint_names.size() << " joints, " << g->morphs.size() << " body-shape targets\n";
            std::lock_guard lock(cache_mutex_);
            return geometry_.emplace(key, std::move(g)).first->second;
        }
        const auto model = cdb()->models.find(p.asset);
        if (model == cdb()->models.end()) throw std::runtime_error("cas_db has no model " + std::to_string(p.asset));
        const auto bytes = read(assets::cas_model_path(model->second));
        // (user, 2026-12-07: "deer man of the dark woods hair crashes/softlocks the game") a part of another game or a marquee character in the
        // Hair slot may have no secondary UVs (the Deerman's balaclava has none): it gets zero ones, as Free Play's marquee build reads it,
        // instead of failing the whole skater ("Retail_Hair requires TEXCOORD_1": the saved skater fell back to the default one, Edit
        // Skater's preview never finished). Skate 3's own hair keeps the check (every retail cut has the stream).
        // (a marquee item may be one mesh of its file, or one piece of a Skate 1 outfit: assets::read_model_geometry)
        auto g = std::make_shared<assets::CasPartGeometry>(assets::read_model_geometry(bytes, model->second, p.slot, source == assets::CosmeticSource::skate3));
        if (!g->hair_blend.empty()) g->hair_tints = assets::skate1_hair_tints(bytes); // ==== marquee items ==== a Skate 1 pro's own cut
        const bool skate1_body = p.body == assets::CosmeticSource::skate1;
        // ==== body base ==== (HOST) a Skate 1 part is bound with Skate 3's joints (its own inverse binds orient the arm and forearm twist
        // joints up to 180 degrees apart, the spine and neck 0.1 - 0.2: foreign_cosmetics_tests "INFO BIND"). Each part keeps its bind-pose
        // shape and follows Skate 3's skeleton from there, whichever part's bind the skater's joint table took first (the parts are composed
        // in slot-name order: a Skate 1 body's arms come first).
        if (source == assets::CosmeticSource::skate1 && g->model.skin) {
            const auto& binds = skate3_binds(p.female);
            std::size_t rebound = 0;
            for (std::size_t j = 0; j < g->model.skin->joint_names.size() && j < g->model.skin->inverse_bind.size(); ++j) {
                std::string n = g->model.skin->joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (const auto it = binds.find(n); it != binds.end()) { g->model.skin->inverse_bind[j] = it->second; ++rebound; }
            }
            if (rebound < g->model.skin->joint_names.size())
                std::cout << "CAS Skate 1 " << p.slot << " " << model->second.name << ": " << g->model.skin->joint_names.size() - rebound
                          << " joints without a Skate 3 bind (kept their own)\n";
        }
        // ==== foreign cosmetics ==== (user, 2026-12-08: "option 3 on some hats broken", "its male option 3 black hat") Skate 2's trucker cap
        // at 45 degrees right (trucker_cap_45right_male: the Style row's Option 3 of all eleven Skate 2 truckers) is skinned to Skate 2's
        // whole head rig, 53 joints (most points on HeadEnd and Face, the rest on its eye, brow and hair joints), where every other Skate 2
        // cap hangs on Head alone (foreign_cosmetics_tests SKATE3_HAT_MESHES). On Skate 3's head those joints do not stand where Skate 2's
        // did, and the cap was pulled up out of shape with the head showing through. A cap is rigid on the head: every point of a Skate 2
        // hat goes on Head with its whole weight, its bind-pose shape kept (the other Skate 2 caps are already so: no change for them).
        if (source == assets::CosmeticSource::skate2 && p.slot == "Hat" && g->model.skin)
            if (const auto moved = assets::hat_rigid_on_head(*g); moved)
                std::cout << "CAS Skate 2 Hat " << model->second.name << ": " << moved << " points moved onto Head (the cap was skinned to Skate 2's face and hair joints)\n";
        // ==== marquee items ==== every marquee part moved from its character's skeleton onto Skate 3's of the skater's gender
        // (skate3_binds): each point by its joints' bind moves blended by its weights, then bound with Skate 3's joints. The characters'
        // bodies bind within 1 cm of Skate 3's male (foreign_cosmetics_tests SKATE3_MARQUEE_SURVEY), their face rigs 2-5 cm apart (user
        // 2026-12-02: "The cigarette offset will need moving"): Dan Drehobl's cigarette rides his lips' joints, so it now sits at the
        // skater's lips; and the skater's joint table takes a joint's bind from the first part (slot-name order: Equipment before Rostral),
        // so a prop with its character's face binds would have bent the head's lips toward his. A man's prop, ring, glasses or wrist item
        // on a woman likewise sits in her hand, not where his would be.
        // ==== marquee items ==== (2026-12-07) a mask among the props (the Deerman's balaclava): an Equipment part with a MarqueeHead
        const bool head_prop = p.slot.starts_with("Equipment") && !model->second.attribute("MarqueeHead").empty();
        // (Skate 1's binds were replaced above, as its Create-A-Skater parts' are)
        if (marquee && source != assets::CosmeticSource::skate1 && g->model.skin) marquee_rebind(*g, p.female, model->second.name, head_prop);
        // ==== marquee items ==== (user 2026-12-02: Mike's backpack "looks shiny", "a bug from retail with this backpack but fix it in
        // ours") the backpack shares Mike's arm material in marquee.big: the skin program (its part file "default_skin", the cas_db's
        // marquee_skin_light: an environment map and skin sheen) on a nylon bag (foreign_cosmetics_tests INFO MARQUEE VARIANT / MATERIAL:
        // the only prop drawn so; the other cloth props are "default_cloth"). Drawn with that cloth program instead, its gloss Skate 3's
        // cloth average (material()).
        if (marquee && p.slot.starts_with("Equipment") && g->shader_variant == "default_skin") {
            g->shader_variant = "default_cloth";
            std::cout << "CAS marquee " << p.slot << " " << model->second.name << ": drawn as cloth, not with its character's skin program\n";
        }
        // ==== marquee items ==== (user 2026-12-02: "stuff doesn't fit especially like hats") a marquee hat or cut was made over its own
        // character's head (every pro has his own head mesh): the skater's forehead came through the front of some caps, other caps' crowns
        // sat inside his head under the hat hair. Put on Skate 3's head of the skater's gender as one piece, by how the skulls differ
        // (assets::fit_marquee_headwear; moved point by point by the surface under each, as a Skate 2 top is, the caps' brims bent), a hat
        // then pushed out smoothly where it covers the skull until it leaves 5 mm there (Skate 3's tightest cap's room for the hat hair).
        // HOST diagnostic SKATE3_NO_HEAD_FIT=1: without it (A/B pictures).
        static const bool no_head_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_HEAD_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        // ==== marquee items ==== (2026-12-07) and a mask among the props (head_prop, above), as a hat, but from Skate 3's head itself: the
        // Deerman's own "head" is only the face under his balaclava (12 x 12 cm, the front alone), so fitting from it stretched the mask
        // x1.4 wide and x2 deep; from Skate 3's head it keeps its shape and is only pushed out where the skater's head would come through
        bool head_fitted = false;
        if (marquee && (p.slot == "Hat" || p.slot == "Hair" || head_prop) && p.body == assets::CosmeticSource::skate3 && !no_head_fit)
            if (const auto* made_over = marquee_head(model->second.attribute("MarqueeHead"), p.female))
                if (const auto* head = skate3_head_worn(p.female)) {
                    head_fitted = true;
                    const bool covers = p.slot == "Hat" || head_prop;
                    const auto fit = assets::fit_marquee_headwear(*g, head_prop ? *head : *made_over, *head, covers ? 0.005f : 0.f, covers ? 0.015f : 0.f);
                    if (p.slot == "Hat" && model->second.attribute("RequiresHairModelType") == "hat") assets::hat_off_skull(*g, *head); // (not a headband: worn over the hair, it tore)
                    std::cout << "CAS marquee " << p.slot << " " << model->second.name << ": onto Skate 3's " << (p.female ? "female" : "male")
                              << " head (width x" << fit.width << ", depth x" << fit.depth << ", crown " << fit.lift * 1000.f << " mm; room over the skull "
                              << fit.room_before * 1000.f << " mm -> " << fit.room_after * 1000.f << " mm; moved " << fit.shift[0] * 1000.f << " "
                              << fit.shift[1] * 1000.f << " " << fit.shift[2] * 1000.f << " mm, pushed " << fit.largest * 1000.f << " mm at most, shrunk x"
                              << fit.shrink << ", " << fit.room_median * 1000.f << " mm off the skull)\n";
                }
        // ==== foreign cosmetics ==== a Skate 1 hair / hat sits on Skate 3's (taller, wider) skull as it sat on Skate 1's (foreign_cosmetics.hpp);
        // ==== body base ==== on a Skate 1 body's head, Skate 3's and Skate 2's are brought down to its skull instead
        if (p.slot == "Hair" || p.slot == "Hat") {
            const auto* under = source == assets::CosmeticSource::skate1 && p.slot == "Hat" && !skate1_body && !head_fitted ? skate3_head_worn(p.female) : nullptr;
            if (under) {
                const auto fit = assets::fit_skate1_hat(*g, *under);
                std::cout << "CAS Skate 1 Hat " << model->second.name << ": onto Skate 3's " << (p.female ? "female" : "male") << " head (room over the skull "
                          << fit.room_before * 1000.f << " mm -> " << fit.room_after * 1000.f << " mm, " << fit.room_median * 1000.f << " mm off it)\n";
            } else if (source == assets::CosmeticSource::skate1 && !skate1_body && !head_fitted) assets::fit_skate1_headwear(*g);
            else if (source != assets::CosmeticSource::skate1 && skate1_body) assets::fit_headwear_to_skate1(*g);
        }
        // ==== body base ==== a Skate 1 body's skins take Skate 3's targets (the face sliders on the head, Body Shape on the skin) from
        // Skate 3's own of the same cut
        const bool skate1_skin = source == assets::CosmeticSource::skate1 &&
                                 (p.slot == "Rostral" || p.slot == "Arm" || p.slot == "Leg" || (p.slot == "OuterTorso" && model->second.name.find("full_torso") != std::string::npos));
        if (skate1_skin) {
            // (its skins keep the cloth program Skate 1's parts take; the profile text tints them with the skin colour's hue at one
            // brightness, CasSession record_profile_text: Skate 1's maps are pale, its own skin program tints them)
            const assets::CasPartGeometry* reference = nullptr;
            std::string reference_name;
            if (p.slot == "Rostral") reference = skate3_head(), reference_name = "head_mesh";
            else if (p.slot == "Arm") reference = arm_body(false, model->second.attribute("ArmModelType"), &reference_name);
            else if (p.slot == "Leg") reference = leg_body(model->second.attribute("LegModelType"), false, &reference_name);
            else reference = undershirt_body(false), reference_name = "the undershirt";
            const auto n = reference ? assets::transfer_all_morphs(*g, *reference) : 0;
            // Skate 3's face targets sit part-way in at the sliders' defaults (cas_morph_weight): its neutral face is made of them. Taken
            // onto Skate 1's head (its own neutral face) they would add Skate 3's on top (a pulled, puffy face): the shape at the defaults is
            // taken back out of the base, so the head is Skate 1's own until a slider moves.
            const assets::CasMorphValues neutral;
            for (const auto& t : g->morphs)
                if (const float w = assets::cas_morph_weight(t.name, neutral); w != 0.f && t.position.size() == g->model.vertices.size())
                    for (std::size_t v = 0; v < t.position.size(); ++v)
                        for (int k = 0; k < 3; ++k) g->model.vertices[v].position[k] -= w * t.position[v][k];
            std::cout << "CAS Skate 1 body " << p.slot << " " << model->second.name << ": " << n << " targets from Skate 3's " << (reference ? reference_name : "(none)") << '\n';
        }
        // ==== foreign cosmetics ==== A Skate 1 pants / belt takes Skate 3's body-shape targets (it has none Skate 3 drives: transfer_morphs),
        // so it changes with the Body Shape slider as the Skate 3 body under it does
        const bool female_part = model->second.attribute("Gender") == "female";
        // ==== waists ==== (2026-12-25) and trousers of either game that have none (Skate 2's pros'): on a fat skater the belly hung over them like a hat
        const bool shapeless = std::none_of(g->morphs.begin(), g->morphs.end(), [](const auto& t) { return t.name.starts_with("fat") || t.name.starts_with("thin"); });
        if ((assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1 && (p.slot == "Pants" || p.slot.starts_with("Belt"))) || (other_game(p.asset) && p.slot == "Pants" && shapeless)) {
            std::string pants;
            if (const auto* body = pants_body(female_part, &pants)) {
                const auto n = assets::transfer_morphs(*g, *body, pants);
                std::cout << "CAS foreign " << p.slot << " " << model->second.name << ": " << n << " body-shape targets from Skate 3's " << pants << '\n';
            }
        }
        // ==== foreign cosmetics ==== a Skate 2 / Skate 1 top fitted over Skate 3's body (assets::fit_garment): its undershirt (the InnerTorso
        // part of the top's gender, which covers the head's neck flap), the arms the top asks for and a pair of its jeans, 3 mm outside them
        // at the base shape and at each end of Body Shape on its own (user 2026-12-01: the first fit, one push outside the undershirt at its
        // fattest, "looks goofy" (a normal skater's top ballooned), and "clipping on the arms": the arm skin showed through a sleeve)
        // Then (same, "clipping on the arms") the points near the undershirt and arms take their skin weights (assets::transfer_skin_weights):
        // pushed out in the bind pose, a sleeve weighted as its own game made it still crossed the arm under it with the arms hanging.
        // ==== body base ==== on a Skate 1 body (its own flatter chest and slimmer arms) a Skate 1 top is at home and Skate 3's / Skate 2's
        // sit outside it: no fit (a Skate 1 top still takes Skate 3's body-shape targets)
        if (source != assets::CosmeticSource::skate3 && p.slot == "OuterTorso" && !skate1_skin && skate1_body && source == assets::CosmeticSource::skate1)
            if (const auto* shirt = undershirt_body(female_part)) assets::transfer_morphs(*g, *shirt, "undershirt");
        // ==== foreign cosmetics ==== first, a Skate 2 top on Skate 3's body is brought from Skate 2's body onto Skate 3's as it sat on its own
        // (assets::retarget_garment, each game's bare torso of the top's gender): Skate 2's women are broader and higher in the shoulder, and
        // pushed only outward a top kept those shoulders (user 2026-12-01: "females tshirts sit like high asf she look like she got shoulder
        // pads"); the men's bodies match, so theirs barely move. HOST diagnostic SKATE3_NO_RETARGET=1: without it (A/B captures)
        static const bool no_retarget = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_RETARGET") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (source == assets::CosmeticSource::skate2 && p.slot == "OuterTorso" && p.body == assets::CosmeticSource::skate3 && !no_retarget) {
            const auto* made_on = bare_torso_body(assets::CosmeticSource::skate2, female_part);
            const auto* worn_on = bare_torso_body(assets::CosmeticSource::skate3, female_part);
            if (made_on && worn_on) {
                const auto r = assets::retarget_garment(*g, *made_on, *worn_on);
                std::cout << "CAS foreign top " << model->second.name << ": from Skate 2's " << (female_part ? "female" : "male") << " body to Skate 3's: "
                          << r.moved << " of " << g->model.vertices.size() << " points moved, " << r.largest * 1000.f << " mm at most, "
                          << r.average * 1000.f << " mm on average\n";
            }
        }
        // ==== marquee items ==== (2026-12-24) Skate 2's / Skate 1's low-worn trousers: the belly gaped under Skate 3's shirts (and on
        // Skate 1's body, whose torso ends up to 6 cm over them, 2026-12-25)
        if (marquee && source != assets::CosmeticSource::marquee && p.slot == "Pants")
            if (const auto* reference = pants_body(p.female))
                if (const float up = assets::raise_waist(*g, *reference); up > 0.f)
                    std::cout << "CAS marquee Pants " << model->second.name << ": the waist raised " << up * 1000.f << " mm to Skate 3's\n";
        // ==== marquee items ==== (user 2026-12-02: "shorts knees clip", Jason Dill's ripped shorts) men's marquee shorts kept outside
        // Skate 3's legs of the cut they ask for, layers moving together (assets::fit_garment_layered): the knee came through the frayed
        // hem. (Cut away under the shorts instead, the shorts showed holes there: they bent inside out at the knee, see below.)
        // ==== waists ==== (2026-12-25) and Skate 2's / Skate 1's plain shorts, women's too: the thigh came through Skate 2's short pairs
        if ((marquee || other_game(p.asset)) && p.slot == "Pants" && (!female_part || other_game(p.asset)) && p.body == assets::CosmeticSource::skate3 &&
            !model->second.attribute("LegModelRequired").empty()) {
            std::string legs_name, cut = model->second.attribute("LegModelRequired");
            const auto* legs = leg_body(cut, female_part, &legs_name);
            if (!legs && other_game(p.asset) && cut.ends_with(" down")) legs = leg_body(cut.substr(0, cut.size() - 5), female_part, &legs_name); // (their databases name the women's: PartDb::add_foreign_parts)
            if (legs) {
                // (Skate 1's, wide and to the knee, with a centimetre of room more: bent, the knee came through)
                const auto roomy = assets::swollen(*legs, !marquee && source == assets::CosmeticSource::skate1 ? 0.010f : 0.f);
                const std::array<const assets::CasPartGeometry*, 1> body{&roomy};
                auto fit = marquee ? assets::fit_garment_layered(*g, body) : assets::fit_garment_layered(*g, body, 0.02f, female_part ? 0.045f : 0.02f);
                // (the layers' averaged move leaves specks of the thigh through the cloth, Skate 2's short pair and Skate 1's cargo shorts: what
                // is left is moved out again)
                for (int again = 0; !marquee && fit.base && again < (female_part ? 1 : 3); ++again) fit = assets::fit_garment_layered(*g, body, 0.02f, 0.012f);
                // (and near the legs it takes their skin weights, as a Skate 2 / Skate 1 sleeve takes the arm's: kept outside in the bind
                // pose, the shorts still bent at the knee as Dill's own did and the knee came through them, user: "This is not designed
                // rips it doesn't have any" - the mesh has no hole there: foreign_cosmetics_tests INFO MARQUEE OPEN)
                const auto reweighted = other_game(p.asset) ? assets::leg_weights(*g, *legs) : assets::transfer_skin_weights(*g, body);
                std::cout << "CAS Pants " << model->second.name << ": kept outside Skate 3's " << legs_name << " (points moved: base "
                          << fit.base << " of " << g->model.vertices.size() << "; " << reweighted << " points take the legs' skin weights)\n";
            }
        }
        // ==== marquee items ==== (user 2026-12-02: "doesnt need undershirt", Ryan Gallant's tee under his zipped hoodie) a layer its outer
        // layer hides all but its edges is dropped (assets::drop_hidden_layers) before the fit
        if (marquee && p.slot == "OuterTorso")
            if (const auto n = assets::drop_hidden_layers(*g))
                std::cout << "CAS marquee OuterTorso " << model->second.name << ": " << n << " triangles of a hidden inner layer dropped\n";
        // ==== both genders ==== (HOST, user 2026-12-16) a Skate 3 top of the other gender (Edit Skater's Both Genders filter) is fitted the same
        // way over the skater's own undershirt: the head's neck flap of the skater's gender came through a woman's top on a man
        const auto top_gender = model->second.attribute("Gender");
        const bool cross_gender = (source == assets::CosmeticSource::skate3 || marquee) && (top_gender == "male" || top_gender == "female") && female_part != p.female &&
                                  !model->second.attribute("TopType").empty(); // a garment (a bare torso has none; its callers may not name the gender)
        if ((source != assets::CosmeticSource::skate3 || cross_gender) && p.slot == "OuterTorso" && !skate1_skin && !skate1_body) {
            std::vector<const assets::CasPartGeometry*> body;
            std::string arms;
            const auto* shirt = undershirt_body(cross_gender ? p.female : female_part);
            const auto* arm = arm_body(cross_gender ? p.female : female_part, model->second.attribute("ArmModelRequired"), &arms); // (both genders: the skater's own arms)
            // ==== collars ==== (user 2026-12-25: "at the waist on a lot of the skate1 shirts it kinda bulges out under the arms") no undershirt is
            // worn under a Skate 1 top, and below the chest it is a loose tee whose hem is 2 cm wider each side than any trousers: the top
            // was pushed out over that and flared at the hips. Now over what is there: the skin that comes with the head, neck and chest, the arms,
            // and every pair of Skate 3's trousers (one pair alone let others through the back of the button-ups)
            const bool skate1_top = source == assets::CosmeticSource::skate1 && !marquee;
            assets::CasPartGeometry neck;
            // ==== sleeves ==== a long sleeve is made over Skate 1's thicker forearm: taken in to the skater's before anything else
            // (and its pros' tops: Eric's and Freeway's cuffs are open, the forearm worn under them)
            const auto arms_worn = model->second.attribute("ArmModelRequired");
            const bool long_sleeves = source == assets::CosmeticSource::skate1 && (arms_worn == "wrist" || arms_worn == "forearm");
            if (const auto* made_on = long_sleeves ? skate1_top_body().arms.get() : nullptr)
                if (const auto* worn_on = arm_body(female_part, "shoulder")) assets::take_in_sleeves(*g, *made_on, *worn_on);
            // Its Body Shape is that of Skate 3's long-sleeve tee, one smooth cloth round the chest, the back and the arms: from the nearest of the
            // chest, the arms and the trousers a heavy or thin skater's shirt had ledges at the waist, under the arms
            // (the pros' tops too: the same ledges on the Eric Shirt; and Skate 2's open tops, for their own: Skate 3's undershirt swells more, a heavy
            // skater's belly stood 5 cm out through their fronts)
            const bool over_undershirt = other_game(p.asset) && !female_part && !cross_gender && !model->second.attribute("InnerCutTypeRequired").empty();
            if (((source == assets::CosmeticSource::skate1 && !cross_gender) || over_undershirt) && skate1_top_body().tee) {
                std::erase_if(g->morphs, [](const auto& t) { return t.name.starts_with("fat"); });
                assets::transfer_morphs(*g, *skate1_top_body().tee, "tee");
                if (source == assets::CosmeticSource::skate2) std::erase_if(g->morphs, [](const auto& t) { return t.name == "thin_from_tee"; }); // (on a thin one they sit well as they are)
                else if (marquee && shirt) assets::collar_as(*g, *shirt); // (by the tee's, Eric's and Freeway's collars came off a heavy neck: found by the sleeves' session)
            }
            if (const auto* head = skate1_top ? skate3_head_worn(false) : nullptr) body.push_back(&(neck = part_between(*head, 0.f, 1.60f)));
            else if (shirt) body.push_back(shirt);
            if (arm) body.push_back(arm);
            std::string pants;
            if (skate1_top) {
                for (const auto& legs : skate1_top_body().trousers) body.push_back(legs.get());
                pants = std::to_string(skate1_top_body().trousers.size()) + " pairs of its trousers";
            } else if (const auto* legs = pants_body(cross_gender ? p.female : female_part, &pants)) body.push_back(legs);
            // HOST diagnostics (A/B captures): SKATE3_NO_FIT=1 without fit_garment, SKATE3_NO_REWEIGHT=1 without transfer_skin_weights
            static const bool no_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
            static const bool no_reweight = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_REWEIGHT") == 0 && e && *e == '1'; std::free(e); return on; }();
            if (!body.empty()) {
                // ==== marquee items ==== a marquee top carries its character's own tee inside it: fitted with its layers moving together.
                // Three of Skate 2's (and Skate 1's Haslam's) are one plain tee, where that way's averaging left the back of the jeans showing through
                const auto& top = model->second.name;
                const bool one_layer = source == assets::CosmeticSource::skate2   ? top == "ai_skater_03__shirt" || top == "ai_skater_04__shirt" || top == "ai_skater_05__shirt"
                                       : source == assets::CosmeticSource::skate1 ? top == "chris_haslam__t_shirt"
                                                                                  : false;
                const bool layered = marquee && !one_layer;
                const auto fit = no_fit ? assets::GarmentFit{}
                                        : layered ? assets::fit_garment_layered(*g, body)
                                        : marquee || source == assets::CosmeticSource::skate3 ? assets::fit_garment(*g, body)
                                                  : assets::fit_garment_collar(*g, body); // ==== collars ====
                std::vector<const assets::CasPartGeometry*> skin;
                // ==== collars ==== (a Skate 1 top bends as Skate 3's long-sleeve tee does over its trousers; the undershirt's hem let them through)
                if (const auto* like = (skate1_top || (over_undershirt && source == assets::CosmeticSource::skate1)) && skate1_top_body().tee ? skate1_top_body().tee.get() : shirt) skin.push_back(like);
                // ==== sleeves ==== (a long sleeve all the way: under it only the hand is worn, and from the middle of the forearm down it took the
                // weights of the hand's top edge, so it bent there in one place)
                const bool sleeves_as_tee = long_sleeves && skate1_top_body().tee;
                if (arm && !sleeves_as_tee) skin.push_back(arm);
                const auto on_arm = sleeves_as_tee && marquee ? assets::weight_on_arms(*g) : std::vector<float>{};
                auto reweighted = no_reweight ? std::size_t{0} : assets::transfer_skin_weights(*g, skin);
                if (!on_arm.empty() && !no_reweight) reweighted += assets::sleeves_as(*g, *skate1_top_body().tee, on_arm); // (a pro's body stays as it was)
                std::cout << (cross_gender ? "CAS both genders top " : "CAS foreign top ") << model->second.name << ": fitted over Skate 3's undershirt, " << (arms.empty() ? "no arms" : arms)
                          << ", " << (pants.empty() ? "no pants" : pants) << " (points moved: base " << fit.base << ", fat end " << fit.fat
                          << ", thin end " << fit.thin << " of " << g->model.vertices.size() << (fit.transferred ? "; body-shape targets from them" : "")
                          << "; " << reweighted << " points take the body's skin weights)\n";
            }
        }
        // ==== marquee items ==== (2026-12-24) on a Skate 1 body Skate 2's and Skate 1's marquee tops sit as they are, but the skater's trousers
        // are Skate 3's (or another item's): the jeans came through the back of a tee. Kept outside a pair of them
        if (marquee && source != assets::CosmeticSource::marquee && p.slot == "OuterTorso" && !skate1_skin && skate1_body)
            if (const auto* legs = pants_body(false)) {
                const std::array<const assets::CasPartGeometry*, 1> body{legs};
                const auto fit = assets::fit_garment(*g, body);
                std::cout << "CAS marquee OuterTorso " << model->second.name << ": kept outside the trousers on Skate 1's body (" << fit.base << " points)\n";
            }
        static const bool trace = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_TRACE") == 0 && e; std::free(e); return on; }();
        if (trace) { // diagnostic (SKATE3_CAS_TRACE=1): what a part's model and material hold
            std::ostringstream o;
            o << "CAS_TRACE " << p.slot << " model " << std::hex << p.asset << " material " << p.material << std::dec << " variant "
              << g->shader_variant << " matinst " << model->second.material_loops.size() << " character strings:";
            const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            for (auto at = text.find("character."); at != std::string_view::npos; at = text.find("character.", at + 1)) {
                auto end = at + 10;
                while (end < text.size() && ((text[end] >= 'a' && text[end] <= 'z') || (text[end] >= '0' && text[end] <= '9') || text[end] == '_')) ++end;
                o << ' ' << text.substr(at + 10, end - at - 10) << '@' << at;
            }
            for (std::size_t k = 0; k < model->second.material_loops.size(); ++k) {
                o << " | matinst " << k << ':';
                for (const auto id : model->second.material_loops[k]) {
                    o << ' ' << std::hex << id << std::dec;
                    if (const auto m = cdb()->materials.find(id); m != cdb()->materials.end()) {
                        o << '(' << m->second.shader;
                        for (const auto& [channel, tid] : m->second.textures) o << ' ' << channel;
                        o << ')';
                    }
                }
            }
            std::cout << o.str() << '\n';
        }
        std::lock_guard lock(cache_mutex_);
        return geometry_.emplace(key, std::move(g)).first->second; // (geometry_key(p) and the body's context: `key` above)
    }
    // ==== tattoos ==== (HOST, cas_surface_tattoo.hpp) the zone whose tattoos a part takes: the face's go on the head, the hands' on the skin
    // parts that can hold the hands (the arms, a bare torso, the skin a shaped top leaves bare). Skin is what the game's own cas_db says it
    // is: IsSkinned, on the material (Skate 3, Skate 2) or the model (Skate 1's, foreign_cosmetics.cpp), CasSession's is_skinned: never a
    // top with sleeves, and never a marquee character's or a pack's part (gloves, a "hands" Arm model). 0: none.
    int ink_zone(const Request::Part& p) const {
        if (is_marquee(p.asset) || assets::is_custom_cosmetic_model(p.asset) || assets::is_custom_cosmetic_material(p.material)) return 0;
        if (p.slot == "Rostral") return assets::ink_zone_face;
        if (p.slot != "Arm" && p.slot != "OuterTorso" && !p.slot.ends_with("Skin")) return 0;
        std::string skinned;
        if (const auto m = cdb()->materials.find(p.material); m != cdb()->materials.end()) skinned = m->second.attribute("IsSkinned");
        if (const auto m = cdb()->models.find(p.asset); skinned.empty() && m != cdb()->models.end()) skinned = m->second.attribute("IsSkinned");
        return skinned == "True" || skinned == "true" || skinned == "1" ? assets::ink_zone_hand : 0;
    }
    std::vector<Request::Ink> part_ink(const Request& r, const Request::Part& p) const {
        std::vector<Request::Ink> out;
        if (r.ink.empty()) return out;
        const int zone = ink_zone(p);
        std::copy_if(r.ink.begin(), r.ink.end(), std::back_inserter(out), [&](const Request::Ink& k) { return k.zone == zone; });
        return out;
    }
    // ==== tattoos ==== what the inked parts of the skater on show were made from, by slot (the last one of each only: a dragged tattoo makes
    // one after another): a build that changes other parts takes its material again, a moved tattoo is painted again from it. The set's
    // worker alone uses them (start()); other builds (another player, a saved skater) make theirs and keep nothing.
    struct InkedPart {
        std::string key;                                            // material()'s; empty once a tattoo was moved in place
        std::shared_ptr<const assets::CasPartMaterial> material;
        std::vector<Request::Ink> look;
        std::vector<assets::CasSkinInk> ink;                        // `look` with its sheets
        const assets::CasPartGeometry* geometry = nullptr;          // (geometry_'s: trim_caches() drops both together)
        std::vector<float> shape;                                   // ink_shape() it was painted on
        std::optional<assets::SkateTexture> painted_hair, overlay;  // the head's (cas_ink_chart)
        bool native = false, inked = false, coloured = false;       // it has a native bank / ink chart / colour chart
        bool on_show = false;                                       // a part of the last build
    };
    std::map<std::string, InkedPart> inked_;
    std::atomic<bool> ink_on_show_ = false; // the last build of the set finished: inked_ is the shown skater's
    // A tattoo's sheet: a picture of the player's, else the Misc material's decal (empty, and drawn nowhere, when it cannot be read). Shared
    // by every place and part that wears it (2048 x 2048, 16 MB each): the game's by the texture cache, a player's while anything holds it.
    std::map<std::string, std::weak_ptr<const assets::SkateTexture>> ink_pictures_;
    std::shared_ptr<const assets::SkateTexture> ink_sheet(const Request::Ink& k) {
        if (k.local_png.empty()) {
            if (const auto m = cdb()->materials.find(k.material); m != cdb()->materials.end())
                for (const auto& [channel, id] : m->second.textures)
                    if (channel == "decal")
                        try { return shared_texture(id, "stamp"); }
                        catch (const std::exception& e) { std::cout << "CAS_GRAPHIC face / hand tattoo unavailable: " << e.what() << '\n'; } // (not the whole head's maps with it)
            return std::make_shared<const assets::SkateTexture>();
        }
        const auto name = k.local_png + '\t' + k.file_revision;
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = ink_pictures_.find(name); it != ink_pictures_.end())
                if (auto kept = it->second.lock()) return kept;
        }
        auto picture = assets::load_local_cas_graphic(k.local_png);
        if (!picture) std::cout << "CAS_GRAPHIC face / hand tattoo unavailable: " << k.local_png << '\n';
        auto sheet = std::make_shared<const assets::SkateTexture>(picture ? assets::cas_ink_sheet(*picture) : assets::SkateTexture{}); // (at most 512 a side)
        std::lock_guard lock(cache_mutex_);
        std::erase_if(ink_pictures_, [](const auto& e) { return e.second.expired(); });
        ink_pictures_[name] = sheet;
        return sheet;
    }
    std::vector<assets::CasSkinInk> ink_sheets(const std::vector<Request::Ink>& look) {
        std::vector<assets::CasSkinInk> out;
        for (const auto& k : look) out.push_back({{{}, k.placement, k.zone, !k.local_png.empty()}, k.location, ink_sheet(k)});
        return out;
    }
    // The skin the tattoos are laid on, made once per part shape, by the address of geometry_'s or skins_'s (trim_caches() drops them all
    // together); null for a mesh that cannot be painted.
    std::map<const assets::CasPartGeometry*, std::shared_ptr<const assets::CasSurface>> ink_surfaces_;
    std::shared_ptr<const assets::CasSurface> bare_ink_surface(const assets::CasPartGeometry& g) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = ink_surfaces_.find(&g); it != ink_surfaces_.end()) return it->second;
        }
        auto s = assets::cas_ink_surface(g);
        std::lock_guard lock(cache_mutex_);
        return ink_surfaces_.emplace(&g, std::move(s)).first->second;
    }
    // that skin in the skater's own shape (the face sliders, Body Shape): where the tattoos are measured (about 1 ms, made each time)
    std::shared_ptr<const assets::CasSurface> ink_surface(const assets::CasPartGeometry& g, const assets::CasMorphValues& shape) {
        const auto bare = bare_ink_surface(g);
        return bare ? assets::cas_ink_surface(bare, g, shape) : nullptr;
    }
    static std::vector<float> ink_shape(const assets::CasPartGeometry& g, const assets::CasMorphValues& shape) { // what of a shape moves the part
        std::vector<float> out;
        for (const auto& t : g.morphs) out.push_back(assets::cas_morph_weight(t.name, shape));
        return out;
    }
    // ==== tattoos ==== (HOST) a request that only moves, turns or scales face / hand tattoos of the skater on show, changes which ones a zone
    // has, or comes after the shape on show moved an inked part (morphed()) is painted in place (repainted()): a whole build uploads the
    // skater again and shows as a hitch at every step of the sticks. Asked with no job running (inked_ is the worker's).
    bool repaints(const Request& r) {
        std::lock_guard lock(shown_mutex_);
        if (r.ink.empty() || !ink_on_show_ || !shown_ || !shown_request_) return false;
        const auto& s = *shown_request_;
        if (s.shape_key != r.shape_key || s.textures != r.textures || s.tints != r.tints || s.whole != r.whole || !(s.grip == r.grip) || s.grip_still != r.grip_still ||
            s.morphs.fat != r.morphs.fat || s.morphs.thin != r.morphs.thin || s.morphs.targets != r.morphs.targets)
            return false;
        return s.ink != r.ink || std::any_of(inked_.begin(), inked_.end(), [&](const auto& e) { return e.second.inked && e.second.shape != ink_shape(*e.second.geometry, r.morphs); });
    }
    // On the set's worker: the new charts of the parts whose tattoos or shape changed, nothing else. NotInPlace when a part's charts appear or
    // go (their maps are a build's).
    Built repainted(const Request& r) {
        Built out;
        out.key = r.key;
        out.revision = r.revision;
        auto& patches = out.repaint.emplace();
        const Running running(this);
        if (!ink_on_show_) throw NotInPlace{r}; // (its shapes were dropped since repaints(): trim_caches())
        ink_on_show_ = false; // (until every part is painted: a whole build follows one given up, repaints())
        auto parts = r.parts;
        for (const auto& [slot, sk] : r.skins) parts.push_back({slot + "Skin", sk.asset, sk.material});
        for (const auto& p : parts) {
            const auto at = inked_.find(p.slot);
            if (at == inked_.end() || !at->second.on_show) continue; // (not a part that shows)
            auto& e = at->second;
            auto look = part_ink(r, p);
            if (look.empty()) throw NotInPlace{r};
            auto shape = ink_shape(*e.geometry, r.morphs);
            if ((look == e.look && shape == e.shape) || !e.native) continue;
            const auto surface = ink_surface(*e.geometry, r.morphs);
            if (!surface) continue;
            if (look != e.look) e.ink = ink_sheets(look);
            e.look = std::move(look);
            e.shape = std::move(shape);
            e.key.clear();
            e.material.reset();
            auto chart = assets::cas_ink_chart(*surface, e.ink, e.painted_hair ? &*e.painted_hair : nullptr, e.overlay ? &*e.overlay : nullptr);
            if ((chart.ink.width != 0) != e.inked || (chart.colour.width != 0) != e.coloured) throw NotInPlace{r};
            if (!e.inked) continue;
            chart.ink.original = render::stream_image(chart.ink); // (the GPU's copies made here, not on the frame's thread)
            patches.push_back({"Retail_" + p.slot, 18, {}, std::make_shared<assets::SkateTexture>(std::move(chart.ink))});
            if (e.coloured) {
                chart.colour.original = render::stream_image(chart.colour);
                patches.push_back({"Retail_" + p.slot, 19, {}, std::make_shared<assets::SkateTexture>(std::move(chart.colour))});
            }
            patches.push_back({"Retail_" + p.slot, 4, assets::cas_ink_window_words(chart.window)});
        }
        std::lock_guard lock(shown_mutex_);
        if (!shown_request_) throw NotInPlace{r}; // (forget_shown() meanwhile)
        shown_request_->ink = r.ink;
        shown_request_->key = shown_key_ = r.key;
        ink_on_show_ = true;
        return out;
    }
    // ==== Custom Cosmetics meshes ==== the base model's shape as the part "<slot>Under" (an item's "base_under"), cached by model
    bool is_marquee(std::uint64_t asset) const { // ==== marquee items ==== a marquee character's part (Skate 3's, Skate 2's or Skate 1's)
        const auto m = cdb()->models.find(asset);
        return m != cdb()->models.end() && !m->second.attribute("Marquee").empty();
    }
    bool skate3_mesh(std::uint64_t asset) const { // ==== open shirts ==== a Skate 1 shirt's open style: Skate 3's mesh in its pictures (assets::add_open_shirts), fitted to nothing
        const auto m = cdb()->models.find(asset);
        return m != cdb()->models.end() && !m->second.attribute("Skate3Mesh").empty();
    }
    static bool other_game(std::uint64_t asset) { // a part of Skate 2 or Skate 1
        const auto from = assets::foreign_model_source(asset);
        return from == assets::CosmeticSource::skate2 || from == assets::CosmeticSource::skate1;
    }
    bool is_bare_torso(std::uint64_t asset) const { // ==== waists ==== a body's own bare torso (Skate 3's, Skate 2's or Skate 1's)
        const auto m = cdb()->models.find(asset);
        return m != cdb()->models.end() && m->second.slot == "OuterTorso" && (m->second.name.find("wholetorso") != std::string::npos || m->second.name.find("full_torso") != std::string::npos);
    }
    Geometry under_geometry(const std::string& slot, std::uint64_t asset) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = under_.find(asset); it != under_.end()) return it->second;
        }
        const auto model = cdb()->models.find(asset);
        if (model == cdb()->models.end()) throw std::runtime_error("cas_db has no model " + std::to_string(asset));
        auto g = std::make_shared<assets::CasPartGeometry>(assets::read_model_geometry(read(assets::cas_model_path(model->second)), model->second, slot + "Under"));
        std::lock_guard lock(cache_mutex_);
        return under_.emplace(asset, std::move(g)).first->second;
    }
    const assets::SkateTexture& texture(std::uint64_t id, const std::string& name) { return *shared_texture(id, name); }
    std::shared_ptr<const assets::SkateTexture> shared_texture(std::uint64_t id, const std::string& name) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = textures_.find(id); it != textures_.end()) { texture_used_[id] = cache_generation_; return it->second; }
        }
        std::shared_ptr<assets::SkateTexture> t;
        if (assets::is_custom_cosmetic_texture(id)) { // ==== Custom Cosmetics ==== (HOST) a pack item's image (custom_cosmetics.hpp)
            wait_for_disk();
            auto image = assets::load_custom_cosmetic_texture(id);
            if (!image) throw std::runtime_error("the custom cosmetic image for texture " + std::to_string(id) + " cannot be read");
            // the game's shading reads the diffuse alpha as gloss: the retail variant's (copy_custom_cosmetic_gloss), not the image's
            if (const auto* item = assets::custom_cosmetic_by_texture(id))
                if (const auto base = cdb()->materials.find(item->base_material); base != cdb()->materials.end())
                    for (const auto& [channel, retail] : base->second.textures)
                        if (channel == "diffuse" && !assets::is_custom_cosmetic_texture(retail)) {
                            assets::copy_custom_cosmetic_gloss(*image, texture(retail, name));
                            break;
                        }
            image->name = name;
            std::cout << "CUSTOM_COSMETICS " << name << ": " << image->width << " x " << image->height << '\n';
            t = std::make_shared<assets::SkateTexture>(std::move(*image));
        } else t = std::make_shared<assets::SkateTexture>(assets::decode_cas_texture(read(assets::cas_texture_path(id)), name));
        std::lock_guard lock(cache_mutex_);
        texture_used_[id] = cache_generation_;
        return textures_.emplace(id, std::move(t)).first->second;
    }
    using Tint = std::optional<std::array<std::array<float, 3>, 2>>;
    static Tint tint_of(const Request& r, const std::string& slot) {
        const auto t = r.tints.find(slot);
        return t == r.tints.end() ? Tint{} : Tint{t->second};
    }
    // ==== item textures ==== the tint left to the bank: a painted map carries the part's colour itself (its second tone stays)
    static Tint bank_tint(const Request& r, const std::string& slot) {
        auto t = tint_of(r, slot);
        if (!t || !r.textures.contains(slot)) return t;
        if (r.whole.contains(slot)) return std::nullopt;
        if (slot == "Hair") // its program multiplies the highlight (the second tone) by the map as well: the colour painted there is taken out of it
            for (std::size_t k = 0; k < 3; ++k) (*t)[1][k] /= std::max((*t)[0][k], .004f);
        (*t)[0] = {1.f, 1.f, 1.f};
        return t;
    }
    static bool base_map(const assets::MaterialMap& m) { return m.kind == 5 || m.kind == 12; } // the diffuse map, or a PBR pack item's base colour
    // ==== hex colours ==== (HOST) the words a part's tint sets: a PBR pack item's strip word 5, else its bank's (cas_part_tint_words).
    // Nothing when the part's program is unknown.
    std::optional<assets::MaterialMapPatch> tint_patch(const Request::Part& p, const assets::CasPartGeometry& g, const Tint& tint, bool whole) const {
        const auto name = "Retail_" + p.slot;
        if (const auto* item = assets::custom_cosmetic_by_material(p.material); item && item->pbr)
            return assets::MaterialMapPatch{name, 11, {{assets::pbr_strip_tint_word, tint ? assets::host_tint_word((*tint)[0]) : 0u}}};
        auto words = assets::cas_part_tint_words(g.shader_variant, tint, whole, *banks_);
        if (words.empty()) return std::nullopt;
        return assets::MaterialMapPatch{name, 4, std::move(words)};
    }
    // The part's tint on a build's copies of its maps (from maps[first]) and its approximate base colour: the cached material is
    // untinted, so a new colour costs no material build (and no copy of the item's images per colour).
    void apply_tint(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g, std::vector<assets::MaterialMap>& maps,
                    std::size_t first, assets::SkateTexture* albedo) {
        const auto tint = bank_tint(r, p.slot);
        if (p.slot == "SkateBoard" && !r.grip.empty()) // ==== griptape ==== the deck's colour is in the painted map (the bank's tint word stays off)
            if (const auto [kind, image] = grip_map(r, p, g); image) {
                for (std::size_t i = first; i < maps.size(); ++i)
                    if (maps[i].kind == kind && maps[i].material == "Retail_" + p.slot) {
                        const auto name = maps[i].texture.name;
                        maps[i].texture = *image;
                        if (!assets::is_cas_painted_video(image->name)) maps[i].texture.name = name; // ==== moving grip ==== its painter's name stays
                    }
                if (albedo && albedo->width) { const auto name = albedo->name; *albedo = *image; albedo->name = name; }
                return;
            }
        if (!tint) return;
        if (const auto patch = tint_patch(p, g, tint, r.whole.contains(p.slot)))
            for (std::size_t i = first; i < maps.size(); ++i)
                if (maps[i].kind == patch->kind && maps[i].material == patch->material) assets::patch_material_map_words(maps[i].texture, patch->words);
        if (albedo && albedo->width) assets::tint_cas_albedo(*albedo, (*tint)[0]);
    }
    // ==== griptape ==== (HOST, griptape.hpp) the deck's diffuse map (kind 5; a PBR pack deck's base colour, kind 12) with the grip's colour
    // and pictures painted on it, in the deck's colour; null without one to paint on. The last one and its texels are kept.
    std::pair<std::uint32_t, std::shared_ptr<const assets::SkateTexture>> grip_map(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g) {
        const auto m = material(r, p, g);
        const auto map = std::find_if(m->maps.begin(), m->maps.end(), base_map);
        const auto deck = map == m->maps.end() ? std::nullopt : skate3_deck();
        if (!deck || !deck->geometry) return {};
        const auto tint = tint_of(r, p.slot);
        std::ostringstream key;
        key << p.material << ' ' << m.get();
        if (tint) for (const float v : (*tint)[0]) key << ' ' << v;
        if (r.grip.colour) for (const float v : *r.grip.colour) key << " c" << v;
        for (const auto& on : r.grip.graphics) key << ' ' << assets::grip_graphic_text(on) << ' ' << on.file_revision;
        const bool plays = plays_grip(r);
        if (plays) key << " plays"; // ==== moving grip ==== (the still of a held one is another map)
        const auto worn = r.textures.find(p.slot); // ==== item textures ==== (m is painted with it)
        const auto deck_pictures = [&](std::ostringstream& out) {
            if (worn != r.textures.end())
                for (const auto& t : worn->second) out << ' ' << t.picture << ' ' << t.file_revision << ' ' << (t.placement ? assets::item_texture_placement_text(*t.placement) : std::string());
        };
        deck_pictures(key);
        std::lock_guard lock(grip_mutex_);
        if (grip_map_ && grip_key_ == key.str() && (!assets::is_cas_painted_video(grip_map_->name) || assets::cas_video_painter(grip_map_->name))) return {map->kind, grip_map_};
        const auto w = assets::grip_map_side(map->texture.width), h = assets::grip_map_side(map->texture.height);
        if (grip_texels_.width != w || grip_texels_.height != h) grip_texels_ = assets::deck_grip_texels(*deck->geometry, w, h);
        std::map<std::string, GripArt> arts; // (those on it now are kept, while a slider moves the colour under them)
        assets::GripPictures pictures;
        std::size_t film = r.grip.graphics.size(); // the one that plays: the top moving one
        std::uint32_t film_w = 0, film_h = 0;
        for (const auto& graphic : r.grip.graphics) {
            const bool own = !graphic.local_png.empty();
            const auto name = own ? graphic.local_png + ' ' + graphic.file_revision : std::to_string(graphic.material);
            auto& art = arts[name];
            if (const auto had = grip_arts_.find(name); had != grip_arts_.end()) art = had->second;
            else if (!art.levels) {
                std::vector<assets::SkateTexture> levels;
                if (own) {
                    if (const auto png = assets::load_local_cas_graphic(graphic.local_png)) {
                        levels = assets::grip_picture(*png);
                        art.width = png->width, art.height = png->height;
                    }
                } else if (const auto sm = cdb()->materials.find(graphic.material); sm != cdb()->materials.end())
                    for (const auto& [channel, id] : sm->second.textures) if (channel == "decal") { levels = assets::grip_picture(texture(id, "stamp")); break; }
                std::cout << "CAS_GRIP graphic " << name << (levels.empty() ? " unavailable\n" : " loaded\n");
                art.levels = std::make_shared<const std::vector<assets::SkateTexture>>(std::move(levels));
            }
            if (own && assets::is_local_cas_video(graphic.local_png) && art.width && art.height) film = pictures.size(), film_w = art.width, film_h = art.height;
            pictures.push_back(art.levels);
        }
        grip_arts_ = std::move(arts);
        const auto dye = bank_tint(r, p.slot);
        const auto deck_tint = dye ? std::optional((*dye)[0]) : std::nullopt;
        auto painted = assets::paint_griptape(map->texture, grip_texels_, r.grip, pictures, deck_tint);
        // ==== moving grip ==== (user 2026-12-12: "on your board both the bottom at the griptape still dont move when its a gif/video") a
        // moving picture's grip: the map is registered as a painted video (local_cas_graphics.hpp) under a name made from the look (the
        // same in every run, so the saved skater's maps find it again once the skater is built), each frame of the picture painted over
        // the deck's map as this still is
        // ==== item textures ==== a deck texture that plays goes on playing under a still grip: its frames with the grip painted over each
        // shortcut: under a moving grip it is its first frame, one map plays one picture
        const auto under = assets::is_cas_painted_video(map->texture.name) ? assets::cas_video_painter(map->texture.name) : nullptr;
        const bool grip_moves = plays && film < pictures.size();
        if (grip_moves || under) {
            std::ostringstream stable; // (key above without the material's address)
            stable << p.material << ' ' << map->kind << ' ' << map->texture.width << 'x' << map->texture.height;
            if (tint) for (const float v : (*tint)[0]) stable << ' ' << v;
            if (r.grip.colour) for (const float v : *r.grip.colour) stable << " c" << v;
            for (const auto& on : r.grip.graphics) stable << ' ' << assets::grip_graphic_text(on) << ' ' << on.file_revision;
            deck_pictures(stable);
            auto painter = std::make_shared<assets::CasVideoPainter>();
            painter->source = grip_moves ? r.grip.graphics[film].local_png : under->source;
            painter->width = grip_moves ? film_w : under->width;
            painter->height = grip_moves ? film_h : under->height;
            painter->paint = [base = map->texture, texels = grip_texels_, look = r.grip, pictures, film, deck_tint](const assets::SkateTexture& frame) {
                auto shown = pictures;
                shown[film] = std::make_shared<const std::vector<assets::SkateTexture>>(assets::grip_picture(frame));
                return assets::paint_griptape(base, texels, look, shown, deck_tint);
            };
            if (!grip_moves)
                painter->paint = [under, texels = grip_texels_, look = r.grip, pictures, deck_tint](const assets::SkateTexture& frame) {
                    return assets::paint_griptape(under->paint(frame), texels, look, pictures, deck_tint);
                };
            painted.name = painted_name("grip-", stable.str());
            std::cout << "CAS_GRIP moving picture " << painter->source << " plays on the deck as " << painted.name << '\n';
            assets::set_cas_video_painter(painted.name, std::move(painter));
        }
        grip_map_ = std::make_shared<const assets::SkateTexture>(std::move(painted));
        grip_key_ = key.str();
        return {map->kind, grip_map_};
    }
    static std::string painted_name(std::string_view what, const std::string& look) { // a painted video's name: the same look, the same name in every run
        std::uint64_t hash = 14695981039346656037ull; // FNV-1a
        for (const unsigned char c : look) hash = (hash ^ c) * 1099511628211ull;
        char hex[17];
        std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(hash));
        return std::string(assets::cas_painted_video_prefix) + std::string(what) + hex;
    }
    static bool moving_grip(const assets::GripLook& g) { // ==== moving grip ==== a picture of the player's (or another player's) that moves
        return std::any_of(g.graphics.begin(), g.graphics.end(), [](const assets::GripGraphic& on) { return !on.local_png.empty() && assets::is_local_cas_video(on.local_png); });
    }
    static bool plays_grip(const Request& r) { return moving_grip(r.grip) && !r.grip_still; } // ==== moving grip ==== (not held still)
    std::mutex grip_mutex_;
    assets::GripTexels grip_texels_;
    struct GripArt { std::shared_ptr<const std::vector<assets::SkateTexture>> levels; std::uint32_t width = 0, height = 0; }; // width x height: as loaded (a moving one's frames are played at it)
    std::map<std::string, GripArt> grip_arts_;
    std::string grip_key_;
    std::shared_ptr<const assets::SkateTexture> grip_map_;
    // ==== item textures ==== (HOST, item_texture.hpp) the part's material with the player's pictures painted on its base map, in the part's
    // colour (bank_tint keeps it off the bank). The last one of each slot is kept: a dragged colour slider makes one after another.
    struct Textured { std::shared_ptr<const assets::CasPartMaterial> plain, made; std::string key; };
    std::map<std::string, Textured> textured_;
    static bool any_placed(const std::vector<Request::Texture>& on) { return std::any_of(on.begin(), on.end(), [](const auto& t) { return t.placement.has_value(); }); }
    static bool any_moving(const std::vector<Request::Texture>& on) { return std::any_of(on.begin(), on.end(), [](const auto& t) { return assets::is_local_cas_video(t.picture); }); }
    struct Picture { std::shared_ptr<const assets::SkateTexture> sheet; std::shared_ptr<const std::vector<assets::SkateTexture>> levels; }; // levels: its grip_picture
    static constexpr std::size_t pictures_kept = 4; // shortcut: an item with more reads them again for each new colour, keep more if that is slow
    std::vector<std::pair<std::string, Picture>> pictures_; // the last ones read, the newest last
    // the part's base map in its colour with the pictures below one of them on it: the last of each size is kept, so a picture that moves
    // paints itself alone
    struct Under { std::shared_ptr<const assets::CasPartMaterial> plain; std::string key; std::shared_ptr<const assets::SkateTexture> map; assets::ItemTextureFrame front; };
    std::map<std::uint32_t, Under> pictures_under_;
    // a map with room for a placed picture's detail; a smaller one for what is painted often (moved, playing) and under the grip
    static std::uint32_t pictured_side(const Request& r, const Request::Part& p, const std::vector<Request::Texture>& on) {
        return !any_placed(on) ? 0u : r.grip_still || any_moving(on) || board_slot(p.slot) ? 1024u : 2048u;
    }
    assets::ItemTextureFrame item_front(const Request::Part& p, const assets::CasPartGeometry& g) {
        const auto stock = board_slot(p.slot) ? stock_board_geometry(p.slot) : nullptr; // (every skater rides the stock board's mesh: the front is that one's)
        return assets::item_texture_frame(stock ? *stock : g);
    }
    // one picture over the item's map, which has the item's colour already
    static assets::SkateTexture with_picture(assets::SkateTexture under, const Request::Texture& t, const Picture& picture, const assets::ItemTextureFrame& front) {
        return t.placement ? assets::place_item_texture(std::move(under), *picture.levels, *t.placement, front)
                           : assets::paint_item_texture(under, *picture.sheet, t.width, t.height, std::nullopt, false);
    }
    Under under(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g, std::size_t below,
                const std::shared_ptr<const assets::CasPartMaterial>& plain, const assets::MaterialMap& map) {
        const auto& on = r.textures.at(p.slot);
        const auto side = pictured_side(r, p, on);
        const auto tint = tint_of(r, p.slot);
        const bool whole = r.whole.contains(p.slot);
        std::ostringstream key;
        key << p.slot << ' ' << p.asset << (whole ? " whole" : "");
        if (tint) for (const float v : (*tint)[0]) key << ' ' << v;
        for (std::size_t i = 0; i < below; ++i) picture_key(key, on[i]);
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto had = pictures_under_.find(side); had != pictures_under_.end() && had->second.plain == plain && had->second.key == key.str()) return had->second;
        }
        Under made{plain, key.str(), nullptr, item_front(p, g)};
        auto painted = assets::paint_item_texture(map.texture, {}, 0, 0, tint ? std::optional((*tint)[0]) : std::nullopt, whole, side);
        for (std::size_t i = 0; i < below; ++i) painted = with_picture(std::move(painted), on[i], item_picture(p, on[i]), made.front);
        made.map = std::make_shared<const assets::SkateTexture>(std::move(painted));
        std::lock_guard lock(cache_mutex_);
        return pictures_under_[side] = std::move(made);
    }
    static void picture_key(std::ostringstream& key, const Request::Texture& t) {
        key << ' ' << t.picture << '\t' << t.file_revision << ' ' << t.width << 'x' << t.height;
        if (t.placement) key << " at " << assets::item_texture_placement_text(*t.placement);
    }
    assets::SkateTexture pictured_map(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g,
                                      const std::shared_ptr<const assets::CasPartMaterial>& plain, const assets::MaterialMap& map) {
        const auto& on = r.textures.at(p.slot);
        const auto below = under(r, p, g, on.size() - 1, plain, map);
        return with_picture(*below.map, on.back(), item_picture(p, on.back()), below.front);
    }
    Picture item_picture(const Request::Part& p, const Request::Texture& t) {
        const auto file = t.picture + '\t' + t.file_revision;
        Picture out;
        {
            std::lock_guard lock(cache_mutex_);
            for (const auto& [name, had] : pictures_) if (name == file) out = had;
        }
        if (!out.sheet) {
            auto read = assets::load_local_cas_graphic(t.picture);
            std::cout << "CAS_TEXTURE " << p.slot << (read ? " loaded " : " unavailable: ") << t.picture << '\n';
            out.sheet = std::make_shared<const assets::SkateTexture>(read ? std::move(*read) : assets::SkateTexture{}); // (none: the item in its colour)
        }
        if (t.placement && !out.levels) out.levels = std::make_shared<const std::vector<assets::SkateTexture>>(assets::grip_picture(*out.sheet));
        std::lock_guard lock(cache_mutex_);
        std::erase_if(pictures_, [&](const auto& had) { return had.first == file; });
        pictures_.emplace_back(file, out);
        if (pictures_.size() > pictures_kept) pictures_.erase(pictures_.begin());
        return out;
    }
    std::shared_ptr<const assets::CasPartMaterial> textured_material(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g, bool on_show) {
        const auto& on = r.textures.at(p.slot);
        Request bare = r;
        bare.textures.clear();
        const auto plain = material(bare, p, g, on_show);
        const auto tint = tint_of(r, p.slot);
        const auto dye = tint ? std::optional((*tint)[0]) : std::nullopt;
        const bool whole = r.whole.contains(p.slot), moving = any_moving(on), plays = moving && !r.grip_still;
        // shortcut: of several moving pictures the top one plays and the rest show their first frame, one map plays one picture
        std::size_t top = on.size() - 1;
        if (plays) while (!assets::is_local_cas_video(on[top].picture)) --top;
        std::ostringstream key; // (one picture's is as it was before an item had several: a saved skater's maps name its painter by it)
        key << p.slot << ' ' << p.asset << ' ' << p.material << ' ' << on[0].picture << '\t' << on[0].file_revision << ' ' << on[0].width << 'x' << on[0].height << (whole ? " whole" : "");
        if (dye) for (const float v : *dye) key << ' ' << v;
        if (on[0].placement) key << " at " << assets::item_texture_placement_text(*on[0].placement) << ' ' << pictured_side(r, p, on);
        for (std::size_t i = 1; i < on.size(); ++i) picture_key(key, on[i]);
        if (moving && !plays) key << " still";
        const auto name = painted_name("texture-", key.str());
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto had = textured_.find(p.slot); had != textured_.end() && had->second.plain == plain && had->second.key == key.str() &&
                                                         (!plays || assets::cas_video_painter(name))) return had->second.made;
        }
        auto made = std::make_shared<assets::CasPartMaterial>(*plain);
        const auto map = std::find_if(made->maps.begin(), made->maps.end(), base_map);
        if (map != made->maps.end()) {
            const auto below = under(r, p, g, top, plain, plain->maps[static_cast<std::size_t>(map - made->maps.begin())]);
            std::vector<std::pair<Request::Texture, Picture>> over; // the top one, and what lies on a moving one
            for (std::size_t i = top; i < on.size(); ++i) over.emplace_back(on[i], item_picture(p, on[i]));
            map->texture = *below.map;
            for (const auto& [t, picture] : over) map->texture = with_picture(std::move(map->texture), t, picture, below.front);
            if (const auto sheet = over[0].second.sheet; plays && sheet->width) { // each frame painted as this one is (as the grip's: grip_map)
                auto painter = std::make_shared<assets::CasVideoPainter>();
                painter->source = on[top].picture;
                painter->width = sheet->width;
                painter->height = sheet->height;
                painter->paint = [below, over](const assets::SkateTexture& frame) {
                    const auto& t = over[0].first;
                    auto out = t.placement ? assets::place_item_texture(*below.map, assets::grip_picture(frame), *t.placement, below.front)
                                           : assets::paint_item_texture(*below.map, frame, t.width, t.height, std::nullopt, false);
                    for (std::size_t i = 1; i < over.size(); ++i) out = with_picture(std::move(out), over[i].first, over[i].second, below.front);
                    return out;
                };
                assets::set_cas_video_painter(name, std::move(painter));
                map->texture.name = name;
            }
        }
        if (made->albedo.width) { // the approximate shading's (a hair's alpha is its cut-out there)
            made->albedo = assets::paint_item_texture(plain->albedo, {}, 0, 0, dye, whole);
            for (const auto& t : on) made->albedo = with_picture(std::move(made->albedo), t, item_picture(p, t), item_front(p, g));
        }
        std::lock_guard lock(cache_mutex_);
        textured_[p.slot] = {plain, made, key.str()};
        return made;
    }
    // on_show: ==== tattoos ==== a part of the set's own build (inked_)
    std::shared_ptr<const assets::CasPartMaterial> material(const Request& r, const Request::Part& p, const assets::CasPartGeometry& g, bool on_show = false) {
        if (r.textures.contains(p.slot)) return textured_material(r, p, g, on_show); // ==== item textures ====
        // untinted (apply_tint gives a build its part's colour)
        std::ostringstream key;
        key << p.slot << ' ' << p.material << ' ' << g.shader_variant;
        const auto stamp = r.stamps.find(p.slot);
        if (stamp != r.stamps.end()) {
            const auto& s = stamp->second;
            key << " s" << s.material << ' ' << s.zone;
            for (const float v : s.placement) key << ' ' << v;
            if (!s.local_png.empty()) key << '\t' << s.local_png << '\t' << s.file_revision;
        }
        // ==== marquee items ==== (HOST) a marquee cut in a colour picked for it: its map greyed
        const bool marquee = is_marquee(p.asset);
        const bool greyed = p.slot == "Hair" && r.whole.contains(p.slot) && marquee;
        if (greyed) key << " grey";
        const auto extras = r.tattoos.find(p.slot); // ==== tattoos ==== (HOST) the zone's other tattoos: the part's tattoo chart
        if (extras != r.tattoos.end())
            for (const auto& t : extras->second) {
                key << " t" << t.material << ' ' << t.zone;
                for (const float v : t.placement) key << ' ' << v;
                if (!t.local_png.empty()) key << '\t' << t.local_png << '\t' << t.file_revision;
            }
        // ==== face hair ==== (HOST) only the last such head is kept: a dragged colour slider makes one after another
        const bool face = p.slot == "Rostral" && !r.face.empty() && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate3;
        if (face) {
            key << " f" << r.face.style;
            for (const float v : r.face.style_colour) key << ' ' << v;
            if (r.face.brow) for (const float v : *r.face.brow) key << " b" << v;
            if (r.face.beard) for (const float v : *r.face.beard) key << " d" << v;
        }
        const auto ink = part_ink(r, p); // ==== tattoos ==== (HOST) the face / hand tattoos on it
        InkedPart* inked = nullptr;      // the set's last one of this slot
        if (on_show && !ink.empty())
            if (const auto it = inked_.find(p.slot); it != inked_.end()) inked = &it->second;
        if (!ink.empty()) {
            key << " a" << p.asset << " m";
            for (const float v : ink_shape(g, r.morphs)) key << ' ' << v;
            for (const auto& k : ink) {
                key << " i" << k.material << ' ' << k.location;
                for (const float v : k.placement) key << ' ' << v;
                if (!k.local_png.empty()) key << '\t' << k.local_png << '\t' << k.file_revision;
            }
            if (inked && inked->material && inked->key == key.str()) {
                inked->on_show = true;
                return inked->material;
            }
        } else {
            std::lock_guard lock(cache_mutex_);
            if (face && face_material_.first == key.str()) return face_material_.second;
            if (const auto it = materials_.find(key.str()); it != materials_.end()) { material_used_[it->first] = cache_generation_; return it->second; }
        }
        // ==== Custom Cosmetics PBR ==== (HOST) a pack item with its own maps: the host PBR material (map.frag's PBR branch), not a
        // translated TU3 program
        // ==== hex colours ==== (HOST) a pack item's colour multiplies its whole image on the GPU (the strip's / bank's whole-item
        // tint word, apply_tint), the program's colour mask white: the item's own colours until a colour is picked for it
        // (CasSession's profile text gives it no zone default)
        const auto* custom = assets::custom_cosmetic_by_material(p.material);
        if (custom && custom->pbr) {
            wait_for_disk();
            auto built = std::make_shared<const assets::CasPartMaterial>(assets::build_custom_cosmetic_pbr_material(*custom, p.slot));
            std::lock_guard lock(cache_mutex_);
            material_used_[key.str()] = cache_generation_;
            return materials_.emplace(key.str(), std::move(built)).first->second;
        }
        const auto m = cdb()->materials.find(p.material);
        if (m == cdb()->materials.end()) throw std::runtime_error("cas_db has no material " + std::to_string(p.material));
        assets::CasPartMaterialInput in;
        in.slot = p.slot;
        in.shader_variant = g.shader_variant;
        for (const auto& [channel, id] : m->second.textures) {
            outdated();
            in.textures.emplace_back(channel, texture(id, "Retail_" + p.slot + "_" + channel));
        }
        // (==== tattoos ==== with a face tattoo also a head without such a look: where the game's own beard is painted, there is no ink on it)
        if (face || (!ink.empty() && p.slot == "Rostral")) {
            try {
                in.face_overlay = face_hair_.apply(*cdb(), p.asset, p.material, face ? r.face : assets::FaceHairLook{}, [&](std::uint64_t id) { return texture(id, "face"); },
                                                   in.textures, ink.empty() ? nullptr : &in.painted_hair);
            }
            catch (const std::exception& e) { std::cout << "CAS face hair: " << e.what() << '\n'; }
        }
        // ==== marquee items ==== Skate 1's marquee hair has no colour map: its strand (transparency) map is one, colours and cut-out
        if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1 && p.slot == "Hair" &&
            std::none_of(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; }))
            for (std::size_t i = 0, n = in.textures.size(); i < n; ++i)
                if (in.textures[i].first == "transparency") {
                    auto colour = in.textures[i].second;
                    in.textures.emplace_back("diffuse", std::move(colour));
                    break;
                }
        if (greyed) for (auto& [channel, t] : in.textures) if (channel == "diffuse") assets::marquee_hair_to_grey(t);
        // ==== marquee items ==== a prop drawn with its character's skin material, now as cloth (geometry(): Mike's backpack): no
        // environment map, and its gloss (the cloth program reads the diffuse alpha, 255 across the skin atlas) Skate 3's cloth average
        if (g.shader_variant == "default_cloth" && m->second.shader == "marquee_skin_light") {
            std::erase_if(in.textures, [](const auto& t) { return t.first == "environment" || t.first == "blurmask"; });
            for (auto& [channel, t] : in.textures) {
                if (channel == "diffuse")
                    for (std::size_t i = 3; i < t.rgba.size(); i += 4) t.rgba[i] = 34;
                // (user 2026-12-02, the bag drawn as cloth: "it still looks off rendered ... like normals") its normal map is an RGB one
                // (INFO MARQUEE MATERIAL: mean 128 127 251, alpha 255); the cloth program reads Skate 3's packing (y in green, x in
                // alpha), so every normal leant one way: repacked as Skate 1's are
                if (channel == "normal" && t.rgba.size() >= 4) {
                    std::uint64_t blue = 0, alpha = 0;
                    for (std::size_t i = 0; i + 3 < t.rgba.size(); i += 4) blue += t.rgba[i + 2], alpha += t.rgba[i + 3];
                    const auto n = t.rgba.size() / 4;
                    if (alpha > 250 * n && blue > 200 * n) assets::skate1_normal_to_skate3(t);
                }
            }
        }
        // ==== Custom Cosmetics meshes ==== the skin a top leaves bare: the bare torso without what is painted on it (a bra)
        if (p.slot.ends_with("Skin")) assets::clean_custom_cosmetic_skin(in.textures);
        if (stamp != r.stamps.end() && !stamp->second.local_png.empty()) {
            const auto& s = stamp->second;
            if (auto texture = assets::load_local_cas_graphic(s.local_png)) {
                in.stamp = assets::CasStamp{std::move(*texture), s.placement, s.zone, true};
                std::cout << "CAS_GRAPHIC " << p.slot << " loaded " << s.local_png << '\n';
            } else std::cout << "CAS_GRAPHIC " << p.slot << " unavailable: " << s.local_png << '\n';
        } else if (stamp != r.stamps.end()) {
            const auto sm = cdb()->materials.find(stamp->second.material);
            if (sm != cdb()->materials.end())
                for (const auto& [channel, id] : sm->second.textures)
                    if (channel == "decal") { in.stamp = assets::CasStamp{texture(id, "stamp"), stamp->second.placement, stamp->second.zone}; break; }
        }
        if (extras != r.tattoos.end()) // ==== tattoos ==== (HOST) each one's sheet: a picture of the player's, else its Misc material's decal
            for (const auto& t : extras->second) {
                if (!t.local_png.empty()) {
                    if (auto picture = assets::load_local_cas_graphic(t.local_png)) in.tattoos.push_back({std::move(*picture), t.placement, t.zone, true});
                    else std::cout << "CAS_GRAPHIC " << p.slot << " tattoo unavailable: " << t.local_png << '\n';
                    continue;
                }
                if (const auto tm = cdb()->materials.find(t.material); tm != cdb()->materials.end())
                    for (const auto& [channel, id] : tm->second.textures)
                        if (channel == "decal") { in.tattoos.push_back({texture(id, "stamp"), t.placement, t.zone}); break; }
            }
        if (!ink.empty()) { // ==== tattoos ==== (HOST) the face / hand tattoos and the skin they lie on
            in.skin_ink = ink_sheets(ink);
            in.surface = ink_surface(g, r.morphs);
        }
        // ==== foreign cosmetics ==== (HOST, as skate2_skater.hpp does for a Skate 2 player's parts) a map Skate 3's effect for this
        // variant samples and the other game's material does not have (Skate 2's cloth has no specular map): a flat 1 x 1 stand-in (a dim
        // specular, a flat normal, an opaque alpha) keeps the part on its native bank, lit and shadowed like the rest
        if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1) // (its maps in Skate 3's terms: foreign_cosmetics.hpp)
            assets::skate1_maps_to_skate3(in.textures, p.slot == "Hair" ? assets::Skate1Maps::hair : assets::Skate1Maps::cloth, marquee);
        if (p.slot == "SkateBoard" && !marquee && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1)
            for (auto& [channel, t] : in.textures) assets::turn_skate1_deck(t, channel == "normal"); // (drawn on Skate 3's deck)
        // ==== marquee items ==== a Skate 1 pro's own cut: its fringe without shine, in his colours (the one picked for it: greyed, tinted later)
        if (marquee && p.slot == "Hair" && !g.hair_blend.empty())
            for (auto& [channel, t] : in.textures)
                if (channel == "diffuse") assets::paint_skate1_hair(t, g, greyed ? assets::CasPartGeometry{}.hair_tints : g.hair_tints);
        // ==== marquee items ==== a marquee deck's atlas (deck, trucks and wheels of one mesh) laid out as Skate 3's deck map for the board
        // the skater rides (Skate 3's deck mesh; assets::marquee_deck_texture), its normal map Skate 3's deck's (the atlas's is laid out for
        // the marquee mesh). The board's own trucks and wheels stay the ones picked.
        if (p.slot == "SkateBoard" && marquee)
            if (const auto deck = skate3_deck(); deck && deck->geometry)
                for (auto& [channel, t] : in.textures) {
                    if (channel == "diffuse") {
                        auto laid = assets::marquee_deck_texture(t, g, *deck->geometry);
                        laid.name = t.name;
                        t = std::move(laid);
                    } else if ((channel == "specular" || channel == "detail") && assets::foreign_model_source(p.asset) != assets::CosmeticSource::marquee && t.width > 1) {
                        // (Skate 1's boards have these on the same atlas: left as it was, its trucks and wheels lay over the graphic)
                        auto laid = assets::marquee_deck_texture(t, g, *deck->geometry);
                        laid.name = t.name;
                        t = std::move(laid);
                    } else if (channel == "normal" && deck->normal) {
                        auto normal = *deck->normal;
                        normal.name = t.name;
                        t = std::move(normal);
                    }
                }
        if (assets::foreign_model_source(p.asset) != assets::CosmeticSource::skate3) assets::fill_missing_maps(in, *banks_);
        std::shared_ptr<const assets::CasPartMaterial> built;
        try {
            built = std::make_shared<const assets::CasPartMaterial>(assets::build_cas_part_material(in, *banks_));
        } catch (const std::exception& e) {
            // ==== foreign cosmetics ==== (HOST) a part of Skate 2 / Skate 1 whose shader variant Skate 3's effects do not name (Skate 1's
            // own material classes): its diffuse map as the base colour, lit by the plain path (the approximate shading); Skate 3's parts
            // still fail as before
            if (assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate3) throw;
            const auto diffuse = std::find_if(in.textures.begin(), in.textures.end(), [](const auto& t) { return t.first == "diffuse"; });
            if (diffuse == in.textures.end()) throw;
            assets::CasPartMaterial plain;
            plain.albedo = diffuse->second;
            built = std::make_shared<const assets::CasPartMaterial>(std::move(plain));
            std::cout << "CAS material " << p.slot << " (foreign part, variant \"" << g.shader_variant << "\"): " << e.what() << " (its diffuse map as the base colour)\n";
        }
        if (!ink.empty()) { // ==== tattoos ==== only the set's, the last of each slot
            if (on_show) {
                const auto has = [&](std::uint32_t kind) { return std::any_of(built->maps.begin(), built->maps.end(), [&](const assets::MaterialMap& m) { return m.kind == kind; }); };
                inked_[p.slot] = {key.str(), built, ink, std::move(in.skin_ink), &g, ink_shape(g, r.morphs), std::move(in.painted_hair), std::move(in.face_overlay), has(4), has(18), has(19), true};
            }
            return built;
        }
        std::lock_guard lock(cache_mutex_);
        if (face) return (face_material_ = {key.str(), std::move(built)}).second;
        material_used_[key.str()] = cache_generation_;
        return materials_.emplace(key.str(), std::move(built)).first->second;
    }
    // remember: the shown skater for morphed() (only for the set's builds)
    // ==== full characters ==== (HOST, full_character.hpp) the game's default skater of a gender, composed once: the skeleton a
    // character stands on (its skin's joints and binds) and the game's front faces
    std::shared_ptr<const assets::SkaterModel> character_reference(bool female) {
        {
            std::lock_guard lock(cache_mutex_);
            if (const auto it = references_.find(female); it != references_.end()) return it->second;
        }
        std::optional<std::string> text;
        {
            static std::mutex profile_mutex; // (the host's session reads its tables: one at a time)
            std::lock_guard lock(profile_mutex);
            if (default_profile) text = default_profile(female);
        }
        if (!text) throw std::runtime_error(std::string("the game's default ") + (female ? "female" : "male") + " skater cannot be read");
        const auto d = parse(*text);
        std::vector<Geometry> held;
        std::vector<const assets::CasPartGeometry*> raw;
        for (const auto& p : d.parts) {
            if (board_slot(p.slot)) continue;
            try { held.push_back(geometry(p)); raw.push_back(held.back().get()); }
            catch (const std::exception& e) { std::cout << "FULL_CHARACTER default skater part " << p.slot << ": " << e.what() << '\n'; }
        }
        if (raw.empty()) throw std::runtime_error("the game's default skater has no parts");
        auto model = std::make_shared<const assets::SkaterModel>(assets::compose_cas_skater(raw, {}));
        std::lock_guard lock(cache_mutex_);
        return references_.emplace(female, std::move(model)).first->second;
    }
    // The skater from a character's glb (read and built once, again when the file changes); nullopt (logged) when the character is not
    // installed or cannot be built: the record's own look is built instead.
    std::optional<Built> build_character(const Request& r, const Request* remember) {
        const auto c = assets::full_character(r.character);
        if (!c) {
            std::cout << "FULL_CHARACTER 0x" << std::hex << r.character << std::dec << " is not installed: the skater's own look\n";
            return std::nullopt;
        }
        try {
            std::error_code ec;
            const auto time = skate3::io::last_write_time(c->mesh, ec);
            std::shared_ptr<const assets::FullCharacterBuild> built;
            {
                std::lock_guard lock(cache_mutex_);
                if (character_built_ && character_id_ == c->id && character_time_ == time) built = character_built_;
            }
            if (!built) {
                const auto began = std::chrono::steady_clock::now();
                const auto glb = assets::read_full_character_glb(c->mesh);
                const auto reference = character_reference(c->female);
                built = std::make_shared<const assets::FullCharacterBuild>(assets::build_full_character(glb, *reference, c->name));
                std::cout << "FULL_CHARACTER \"" << c->name << "\" built in "
                          << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
                std::lock_guard lock(cache_mutex_);
                character_built_ = built;
                character_id_ = c->id;
                character_time_ = time;
            }
            Built out{built->model, built->maps, r.key, r.revision};
            if (remember) { // nothing for morphed() / retinted(): a change rebuilds (from the cache above)
                std::lock_guard lock(shown_mutex_);
                shown_.reset();
                shown_parts_.clear();
                shown_key_ = r.key;
                shown_request_ = r;
            }
            return out;
        } catch (const std::exception& e) {
            std::cout << "FULL_CHARACTER \"" << c->name << "\" not built: " << e.what() << " (the skater's own look)\n";
            return std::nullopt;
        }
    }
    // ==== skater setups ==== one more job that reads the caches is running: trim_caches() drops nothing while there is another
    struct Running {
        CasLiveSkater* self;
        explicit Running(CasLiveSkater* s) : self(s) { std::lock_guard lock(self->cache_mutex_); ++self->builds_running_; }
        Running(const Running&) = delete;
        ~Running() { std::lock_guard lock(self->cache_mutex_); --self->builds_running_; }
    };
    Built build(const Request& r, const Request* remember, bool puppet = false) {
        const Running running(this);
        std::uint64_t generation = 0; // ==== skater setups ==== this build's number (what it uses is marked with it: trim_caches)
        {
            std::lock_guard lock(cache_mutex_);
            generation = ++cache_generation_;
        }
        if (remember) { // ==== tattoos ==== (inked_: the parts this build makes or takes again)
            ink_on_show_ = false;
            for (auto& [slot, e] : inked_) e.on_show = false;
        }
        // ==== full characters ==== the skater is the character's glb (another player's: online_items.hpp builds it)
        if (r.character && !puppet)
            if (auto c = build_character(r, remember)) {
                // the board's maps as a build of the record gives them (its banks: Retail_SkateBoard / Truck / Wheel), the board being the
                // record's own (seen 2026-12-08: without them the set's deck lost its colour once a character was picked)
                Request board = r;
                board.character = 0;
                std::erase_if(board.parts, [](const Request::Part& p) { return !board_slot(p.slot); });
                if (!board.parts.empty()) try {
                    for (auto& m : build(board, nullptr).maps)
                        if (m.material.starts_with("Retail_Skate")) c->maps.push_back(std::move(m));
                } catch (const std::exception& e) { std::cout << "FULL_CHARACTER the board's maps: " << e.what() << '\n'; }
                return std::move(*c);
            }
        const auto began = std::chrono::steady_clock::now();
        std::vector<Geometry> parts;
        std::vector<const assets::CasPartGeometry*> raw;
        std::vector<const Request::Part*> raw_part; // ==== marquee items ==== the request part of each raw one (the parts loop only)
        std::vector<assets::MaterialMap> maps;
        std::vector<std::pair<std::string, assets::SkateTexture>> albedo;
        std::vector<std::string> masked; // Retail_<slot> whose material binds an alpha map: MASK at 0.5 (glb_to_skater alphaMode)
        std::vector<std::uint8_t> ropa;  // ==== cloth / hair ==== per raw part: its material is a *_ropa effect (TU3 InitCloth)
        auto order = r.parts; // the old pipeline emitted the parts in slot-name order (its joint table follows it)
        std::sort(order.begin(), order.end(), [](const Request::Part& a, const Request::Part& b) { return a.slot < b.slot; });
        // HOST diagnostic SKATE3_CAS_SKIP_SLOT=<slot>: that slot's part left out of the built skater (what shows through a garment)
        static const std::string skip_slot = [] { char* e = nullptr; std::size_t n = 0; std::string s = _dupenv_s(&e, &n, "SKATE3_CAS_SKIP_SLOT") == 0 && e ? e : ""; std::free(e); return s; }();
        if (!skip_slot.empty()) std::erase_if(order, [](const Request::Part& p) { return p.slot == skip_slot; });
        // ==== marquee items ==== HOST diagnostic SKATE3_CAS_ONLY_SLOTS=<slot>,<slot>...: only parts of those slots built (an extra,
        // "Equipment_1", by its slot), so a small item's picture is the item alone (tools/render_skate1_icons.py --set marquee: the props,
        // rings, wrist items, the pendant and glasses)
        static const std::vector<std::string> only_slots = [] {
            char* e = nullptr; std::size_t n = 0;
            std::string s = _dupenv_s(&e, &n, "SKATE3_CAS_ONLY_SLOTS") == 0 && e ? e : "";
            std::free(e);
            std::vector<std::string> out;
            for (std::size_t at = 0; at < s.size();) {
                const auto end = std::min(s.find(',', at), s.size());
                if (end > at) out.push_back(s.substr(at, end - at));
                at = end + 1;
            }
            return out;
        }();
        if (!only_slots.empty())
            std::erase_if(order, [](const Request::Part& p) {
                const auto base = p.slot.substr(0, p.slot.find('_')); // (no slot name has an underscore of its own)
                return std::find(only_slots.begin(), only_slots.end(), base) == only_slots.end();
            });
        for (const auto& p : order) {
            outdated();
            if (board_slot(p.slot)) { // not part of the skinned skater (glb_to_skater skips Retail_Skate*), but the board draws with
                // these banks outside the set (the saved .native.s3matx carries them, as part_profiles did)
                if (puppet) continue; // ==== online ==== a puppet rides the shared board
                try {
                    const auto g = geometry(p);
                    const auto m = material(r, p, *g);
                    const auto first = maps.size();
                    maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                    apply_tint(r, p, *g, maps, first, nullptr);
                } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << '\n'; }
                continue;
            }
            // ==== foreign cosmetics ==== Skate 1's hair names its cut-out "transparency" (material(): made the "alpha" map): masked too, else
            // its cards cast whole rectangles of shadow (the shadow pass draws an unmasked part solid: blocky grey on the forehead)
            if (const auto m = cdb()->materials.find(p.material); m != cdb()->materials.end())
                for (const auto& [channel, id] : m->second.textures)
                    if (channel == "alpha" || (channel == "transparency" && assets::foreign_model_source(p.asset) == assets::CosmeticSource::skate1)) {
                        masked.push_back("Retail_" + p.slot);
                        break;
                    }
            Geometry g;
            try { g = geometry(p); }
            catch (const std::exception& e) { // (user 2026-12-17: one damaged DLC part must not lose the whole skater)
                std::cout << "CAS part " << p.slot << " (model " << std::hex << p.asset << std::dec << ") left out" << (puppet ? " of a puppet: " : ": ") << e.what() << '\n';
                continue;
            }
            outdated();
            if (!shapes_only) try {
                const auto m = material(r, p, *g, remember != nullptr);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                apply_tint(r, p, *g, maps, first, nullptr);
                // ==== Custom Cosmetics PBR ==== its maps carry the base colour (kind 12: attach_material_maps sets it), and its own
                // alpha decides the cutout: a pixel under half opacity is cut, as for a retail alpha map
                if (std::any_of(m->maps.begin(), m->maps.end(), [](const assets::MaterialMap& x) { return x.kind == 11; })) {
                    const auto name = "Retail_" + p.slot;
                    std::erase(masked, name);
                    for (std::size_t i = 3; i < m->albedo.rgba.size(); i += 4)
                        if (m->albedo.rgba[i] < 128) { masked.push_back(name); break; }
                } else {
                    albedo.emplace_back("Retail_" + p.slot, m->albedo);
                    apply_tint(r, p, *g, maps, maps.size(), &albedo.back().second);
                }
            } catch (const std::exception& e) { std::cout << "CAS material " << p.slot << ": " << e.what() << " (approximate shading)\n"; }
            const auto cm = cdb()->materials.find(p.material); // (a pack's mesh: no cloth, it has none of the game's particle data)
            const auto shape = assets::custom_cosmetic_shape(p.asset, p.material); // a pack mesh: its own cloth ("cloth"), else none
            // ==== undershirt ==== (HOST) the inner torso is never cloth (TU3's own is a plain cloth material): a T-shirt's picture
            // on it keeps it a rigid layer under the top, whatever that T-shirt's material is
            // ==== foreign cosmetics ==== a part of Skate 2 / Skate 1 is rigid: the cloth data (r2b) is Skate 3's own, none exists for them
            // ==== marquee items ==== but Skate 2's / Skate 1's marquee clothes: their effects from their own game's ropa2.big
            const auto from = assets::foreign_model_source(p.asset);
            const bool own_cloth = (from == assets::CosmeticSource::skate2 || from == assets::CosmeticSource::skate1) && is_marquee(p.asset) &&
                                   cm != cdb()->materials.end() &&
                                   (cm->second.shader.ends_with("_ropa") || cm->second.shader.find("ROPA") != std::string::npos); // (Skate 1's names)
            ropa.push_back(p.slot != "InnerTorso" && (own_cloth || skate3_mesh(p.asset) || (from == assets::CosmeticSource::skate3 &&
                           (shape ? shape->cloth > 0 && !g->coord_index.empty()
                                  : cm != cdb()->materials.end() && cm->second.shader.size() > 5 && cm->second.shader.ends_with("_ropa")))));
            if (!only_slots.empty()) g = grown_for_picture(*g, p.slot);
            raw.push_back(g.get());
            raw_part.push_back(&p);
            parts.push_back(std::move(g));
        }
        // ==== Custom Cosmetics meshes ==== (HOST, 2026-11-29: specks of skin through the user's off-shoulder) the arms worn with a
        // top that has its own mesh, without what the top covers (assets::trim_custom_cosmetic_covered): the game's arm model for a tee
        // reaches across the front of the shoulder, and a reshaped neckline let it through
        // ==== foreign cosmetics ==== (HOST, user 2026-12-01: "clipping on the arms") and with a Skate 2 / Skate 1 top: fitted outside the
        // arm in the bind pose and taking the arm's weights near it, a Skate 1 sleeve still let the top of the arm through at its back in
        // the hanging pose (its cut sits differently on the shoulder); without the arm under the sleeve nothing is left to come through
        {
            const auto top = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "OuterTorso"; });
            if (top != order.end() && !skate3_mesh(top->asset) && (assets::custom_cosmetic_shape(top->asset, top->material) ||
                                       assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate2 ||
                                       assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate1 ||
                                       is_marquee(top->asset))) { // ==== marquee items ====
                const auto garment = std::find_if(raw.begin(), raw.end(), [](const auto* g) { return g->slot == "OuterTorso"; });
                for (std::size_t i = 0; garment != raw.end() && i < raw.size(); ++i) {
                    if (raw[i]->slot != "Arm") continue;
                    const auto arm = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "Arm"; });
                    const auto key = std::to_string(arm == order.end() ? 0 : arm->asset) + ' ' + std::to_string(top->asset) + ' ' + std::to_string(top->material) +
                                     " body" + std::to_string(static_cast<int>(top->body));
                    Geometry trimmed;
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                    }
                    if (!trimmed) {
                        const bool foreign = assets::foreign_model_source(top->asset) != assets::CosmeticSource::skate3 &&
                                             assets::foreign_model_source(top->asset) != assets::CosmeticSource::custom;
                        trimmed = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*raw[i], **garment, foreign ? 0.05f : 0.015f));
                        std::cout << (foreign ? "CAS foreign top" : "CUSTOM_COSMETICS") << " Arm: " << trimmed->model.indices.size() / 3 << " of "
                                  << raw[i]->model.indices.size() / 3 << " triangles not under the top\n";
                        std::lock_guard lock(cache_mutex_);
                        arms_trimmed_.emplace(key, trimmed);
                    }
                    raw[i] = trimmed.get();
                    parts[i] = trimmed;
                }
            }
        }
        // ==== props ==== (HOST, user 2026-12-04: gloves) the arms worn with a pack wrist item that has its own mesh (gloves, a glove
        // without fingers), without what it covers: the hand under a glove would come through it as the fingers bend (and a man's hand
        // is a little bigger than the one it was made on); a fingerless glove leaves the fingers it does not cover
        {
            std::vector<const Request::Part*> wrists;
            for (const auto& q : order)
                if (q.slot.starts_with("WristItem") && assets::custom_cosmetic_shape(q.asset, q.material)) wrists.push_back(&q);
            for (std::size_t i = 0; !wrists.empty() && i < raw.size(); ++i) {
                if (raw[i]->slot != "Arm") continue;
                std::string key = "gloves " + std::to_string(reinterpret_cast<std::uintptr_t>(raw[i]));
                for (const auto* w : wrists) key += ' ' + std::to_string(w->material) + (w->female ? "f" : "m");
                Geometry trimmed;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                }
                if (!trimmed) {
                    auto cut = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    for (const auto* w : wrists) {
                        const auto glove = std::find_if(raw_part.begin(), raw_part.end(), [&](const auto* q) { return q == w; });
                        if (glove == raw_part.end()) continue;
                        const auto& g = *raw[static_cast<std::size_t>(glove - raw_part.begin())];
                        cut = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*cut, g, 0.015f));
                    }
                    std::cout << "CUSTOM_COSMETICS Arm: " << cut->model.indices.size() / 3 << " of " << raw[i]->model.indices.size() / 3
                              << " triangles not under the gloves\n";
                    trimmed = cut;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, trimmed);
                }
                raw[i] = trimmed.get();
                parts[i] = trimmed;
            }
        }
        // ==== marquee items ==== (user 2026-12-02: "clipping top of the chest", "small clipping of undershirt") the head's neck flap
        // (Skate 3's head reaches down onto the chest under a top) without what a marquee top covers: specks of it came through the collar
        // of a marquee top's own tee
        {
            const auto top = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "OuterTorso"; });
            // ==== collars ==== and under a Skate 2 / Skate 1 top (below)
            if (top != order.end() && !skate3_mesh(top->asset) && (is_marquee(top->asset) || ((assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate2 ||
                                                                   assets::foreign_model_source(top->asset) == assets::CosmeticSource::skate1) && top->body != assets::CosmeticSource::skate1))) {
                const auto garment = std::find_if(raw.begin(), raw.end(), [](const auto* g) { return g->slot == "OuterTorso"; });
                const auto head = std::find_if(order.begin(), order.end(), [](const Request::Part& q) { return q.slot == "Rostral"; });
                for (std::size_t i = 0; garment != raw.end() && i < raw.size(); ++i) {
                    if (raw[i]->slot != "Rostral") continue;
                    const auto key = "head " + std::to_string(head == order.end() ? 0 : head->asset) + ' ' + std::to_string(head == order.end() ? 0 : head->material) +
                                     ' ' + std::to_string(top->asset) + ' ' + std::to_string(top->material) + (top->female ? " female" : "");
                    Geometry trimmed;
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) trimmed = it->second;
                    }
                    if (!trimmed) {
                        if (!is_marquee(top->asset)) { // ==== collars ==== (2026-12-25) under a Skate 2 / Skate 1 top
                            auto flap = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                            std::cout << "CAS foreign top: " << assets::tuck_neck_flap(*flap, **garment) << " points of the neck put behind it\n";
                            trimmed = flap;
                        } else {
                            trimmed = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_covered(*raw[i], **garment, 0.015f));
                            std::cout << "CAS marquee Rostral: " << trimmed->model.indices.size() / 3 << " of " << raw[i]->model.indices.size() / 3
                                      << " triangles not under the top\n";
                        }
                        std::lock_guard lock(cache_mutex_);
                        arms_trimmed_.emplace(key, trimmed);
                    }
                    raw[i] = trimmed.get();
                    parts[i] = trimmed;
                }
            }
        }
        // ==== marquee items ==== (user 2026-12-02: Mike's backpack on her, the strap standing off her chest, "do the strap too") the
        // backpack fitted to what the skater wears (assets::fit_marquee_backpack): the bag in to the back, the strap wrapped on the top,
        // the undershirt under an open one and the arms; by bag + those parts
        // HOST diagnostic SKATE3_NO_BACKPACK_FIT=1: the backpack as marquee.big has it (A/B pictures)
        static const bool no_backpack_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_BACKPACK_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (raw_part.size() == raw.size() && !no_backpack_fit) {
            std::vector<const assets::CasPartGeometry*> torso;
            std::string worn;
            for (const auto want : {"OuterTorso", "InnerTorso", "Arm"}) // the top first: its body-shape targets go to the bag
                for (std::size_t i = 0; i < raw.size(); ++i)
                    if (raw[i]->slot == want) {
                        torso.push_back(raw[i]);
                        worn += ' ' + std::to_string(raw_part[i]->asset) + ':' + std::to_string(raw_part[i]->material);
                    }
            for (std::size_t i = 0; !torso.empty() && i < raw.size(); ++i) {
                const auto* req = raw_part[i];
                if (!req->slot.starts_with("Equipment") || !is_marquee(req->asset)) continue;
                const auto model = cdb()->models.find(req->asset);
                if (model == cdb()->models.end() || model->second.name.find("bag_") == std::string::npos) continue;
                const auto key = "bag " + std::to_string(req->asset) + ' ' + std::to_string(req->material) + (req->female ? " female" : "") +
                                 " body" + std::to_string(static_cast<int>(req->body)) + worn;
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const auto fit = assets::fit_marquee_backpack(*copy, torso);
                    std::cout << "CAS marquee " << req->slot << " " << model->second.name << ": on the skater as worn (strap " << fit.strap_points
                              << " points, " << fit.strap_before * 1000.f << " -> " << fit.strap_after * 1000.f << " mm off the body on median, moved "
                              << fit.largest * 1000.f << " mm at most, " << fit.reweighted << " reweighted; bag " << fit.gap_before * 1000.f << " -> "
                              << fit.gap_after * 1000.f << " mm off the back; " << fit.targets << " body-shape targets)\n";
                    fitted = copy;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            }
        }
        // ==== marquee items ==== (HOST, user 2026-12-21: "the skate 1/2 MQ hair to always go under the hat") a marquee cut under a hat
        // that asks for hat hair (CasSession's Correct keeps it: it has no hat cut) pressed in under the hat as fitted
        // (assets::fit_hair_under_hat), by hair + hat + head; Skate 1's hat cut drawn up over a cap's opening (user 2026-12-23). HOST
        // diagnostic SKATE3_NO_HAT_HAIR_FIT=1: the cut as it is (A/B pictures)
        static const bool no_hat_hair_fit = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_HAT_HAIR_FIT") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (raw_part.size() == raw.size() && !no_hat_hair_fit) {
            const auto slot_at = [&](const char* slot) {
                for (std::size_t i = 0; i < raw.size(); ++i) if (raw_part[i]->slot == slot) return static_cast<std::ptrdiff_t>(i);
                return std::ptrdiff_t{-1};
            };
            const auto hair = slot_at("Hair"), hat = slot_at("Hat"), head = slot_at("Rostral");
            const auto hat_model = hat >= 0 ? cdb()->models.find(raw_part[static_cast<std::size_t>(hat)]->asset) : cdb()->models.end();
            // (2026-12-24: and any hair under a Skate 2 / Skate 1 marquee hat: Skate 3's hat hair came through the back of their bands;
            // 2026-12-25: under every Skate 1 hat, they are cut higher and closer than the caps Skate 3's hat hair was made for)
            const auto hat_from = hat >= 0 ? assets::foreign_model_source(raw_part[static_cast<std::size_t>(hat)]->asset) : assets::CosmeticSource::skate3;
            const bool their_hat = hat >= 0 && (hat_from == assets::CosmeticSource::skate1 || is_marquee(raw_part[static_cast<std::size_t>(hat)]->asset));
            // (Skate 1's own hat cut; its marquee cuts are whole ones, pressed in as the others)
            const bool hat_cut = hair >= 0 && !is_marquee(raw_part[static_cast<std::size_t>(hair)]->asset) && assets::foreign_model_source(raw_part[static_cast<std::size_t>(hair)]->asset) == assets::CosmeticSource::skate1;
            if (hair >= 0 && hat_model != cdb()->models.end() && hat_model->second.attribute("RequiresHairModelType") == "hat" &&
                (their_hat || hat_cut || is_marquee(raw_part[static_cast<std::size_t>(hair)]->asset))) {
                const auto i = static_cast<std::size_t>(hair);
                const auto& h = *raw_part[i];
                const auto& c = *raw_part[static_cast<std::size_t>(hat)];
                const auto key = "hat hair " + std::to_string(h.asset) + ' ' + std::to_string(h.material) + ' ' + std::to_string(c.asset) + ' ' +
                                 std::to_string(c.material) + (h.female ? " female" : "") + " body" + std::to_string(static_cast<int>(h.body)) +
                                 (head >= 0 ? " head " + std::to_string(raw_part[static_cast<std::size_t>(head)]->asset) : std::string());
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    // a hat cut ends where its own game's caps do (Skate 3's at y 1.70, from the temples back), and Skate 1's and the pros' end higher: a strip of bare head
                    // was left between the hat and the hair (user 2026-12-25: "its still messing up the hair in the back"). The whole cut of the
                    // same style is pressed in instead.
                    auto from = raw[i];
                    Geometry whole;
                    if (const auto cut = cdb()->models.find(h.asset); cut != cdb()->models.end() && cut->second.attribute("HairModelType") == "hat")
                        for (const auto& [id, m] : cdb()->models) {
                            if (m.slot != "Hair" || m.attribute("HairModelType") != "full" || m.attribute("HairStyle") != cut->second.attribute("HairStyle") || m.attribute("Gender") != cut->second.attribute("Gender") ||
                                assets::foreign_model_source(id) != assets::foreign_model_source(h.asset) || std::none_of(m.material_loops.begin(), m.material_loops.end(), [&](const auto& l) { return std::find(l.begin(), l.end(), h.material) != l.end(); })) continue;
                            auto twin = h;
                            twin.asset = id;
                            whole = geometry(twin);
                            from = whole.get();
                            break;
                        }
                    auto copy = std::make_shared<assets::CasPartGeometry>(*from);
                    static const int edge = [] { char* e = nullptr; std::size_t n = 0; int v = 0; if (_dupenv_s(&e, &n, "SKATE3_HAT_HAIR_EDGE") == 0 && e && *e) v = std::atoi(e); std::free(e); return v; }(); // HOST diagnostic: the band's fade, bins (0: none in it, the cut comes out to its own shape under it)
                    const auto under = [&](bool drawn_up) { return assets::fit_hair_under_hat(*copy, *raw[static_cast<std::size_t>(hat)], head >= 0 ? raw[static_cast<std::size_t>(head)] : nullptr, 0.004f, edge, drawn_up); };
                    auto fit = under(hat_cut && !whole);
                    if (hat_cut && !whole) fit = under(false); // (drawn up over the opening, then pressed in as any other)
                    std::cout << "CAS " << (hat_cut ? "Skate 1" : "marquee") << " Hair under " << hat_model->second.name << ": " << fit.moved << " of "
                              << copy->model.vertices.size() << " points moved (" << fit.largest * 1000.f << " mm at most; outside the hat " << fit.outside_before << " -> "
                              << fit.outside_after << ", " << fit.covered_bins << " bins covered)\n";
                    fitted = copy;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            }
        }
        // ==== marquee items ==== (HOST, 2026-12-24) trousers over the shoes they are worn with, where either is a Skate 2 / Skate 1 marquee
        // item: the heels came through the hems (assets::hem_over_shoes), by trousers + shoes
        if (raw_part.size() == raw.size()) {
            std::ptrdiff_t legs = -1, feet = -1;
            for (std::size_t i = 0; i < raw.size(); ++i) {
                if (raw_part[i]->slot == "Pants") legs = static_cast<std::ptrdiff_t>(i);
                else if (raw_part[i]->slot == "Feet") feet = static_cast<std::ptrdiff_t>(i);
            }
            const auto theirs = [&](std::ptrdiff_t i) {
                const auto from = assets::foreign_model_source(raw_part[static_cast<std::size_t>(i)]->asset);
                return (from == assets::CosmeticSource::skate2 || from == assets::CosmeticSource::skate1) && is_marquee(raw_part[static_cast<std::size_t>(i)]->asset);
            };
            if (legs >= 0 && feet >= 0 && (theirs(legs) || theirs(feet))) {
                const auto i = static_cast<std::size_t>(legs);
                const auto &a = *raw_part[i], &b = *raw_part[static_cast<std::size_t>(feet)];
                const auto key = "hem " + std::to_string(a.asset) + ' ' + std::to_string(a.material) + ' ' + std::to_string(b.asset) + (a.female ? " female" : "") +
                                 " body" + std::to_string(static_cast<int>(a.body));
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const auto moved = assets::hem_over_shoes(*copy, *raw[static_cast<std::size_t>(feet)]);
                    std::cout << "CAS marquee hem: " << moved << " points of the trousers kept outside the shoes\n";
                    fitted = moved ? Geometry(copy) : parts[i]; // (as they were: the waists' results are kept by their address)
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            }
        }
        // ==== waists ==== (HOST, user 2026-12-24: "make sure all the skate 1 and 2 pants dont do that thing where they like clip on the skaters
        // waist and u can see where the bottom of the torso is", "make sure the belts also move so that they fit on the skate 1 jeans") Skate 2's /
        // Skate 1's trousers, and any on their bodies: a bare torso is tucked into them (assets::tuck_torso) and their waistband gets an
        // inside; under a top they are pressed in under it, and a top that ends above them goes on down into them. A belt lies just
        // outside the trousers, bends with them and goes under the top with them. By the shapes worn; the last few dozen results are kept
        const auto stiff_belt = [&](std::size_t i) { // (a wallet chain has cloth of its own, or is draped over the clothes below; a pack's stiff belt goes with the others)
            if (!raw_part[i]->slot.starts_with("Belt")) return false;
            const auto shape = assets::custom_cosmetic_shape(raw_part[i]->asset, raw_part[i]->material);
            return !shape || !(shape->cloth > 0.f || shape->over_clothes);
        };
        if (raw_part.size() == raw.size() && only_slots.empty()) {
            std::ptrdiff_t legs = -1, chest = -1, inner = -1, arms = -1, leg = -1, head = -1;
            std::vector<std::ptrdiff_t> belts; // ==== multi-select ==== in the order they were put on
            for (std::size_t i = 0; i < raw.size(); ++i) {
                const auto& slot = raw_part[i]->slot;
                if (slot == "Pants") legs = static_cast<std::ptrdiff_t>(i);
                else if (slot == "OuterTorso") chest = static_cast<std::ptrdiff_t>(i);
                else if (slot == "InnerTorso") inner = static_cast<std::ptrdiff_t>(i);
                else if (stiff_belt(i)) belts.push_back(static_cast<std::ptrdiff_t>(i));
                else if (slot == "Arm") arms = static_cast<std::ptrdiff_t>(i);
                else if (slot == "Leg") leg = static_cast<std::ptrdiff_t>(i);
                else if (slot == "Rostral") head = static_cast<std::ptrdiff_t>(i);
            }
            const auto pack_shape = [&](std::ptrdiff_t i) { return i >= 0 && assets::custom_cosmetic_shape(raw_part[static_cast<std::size_t>(i)]->asset, raw_part[static_cast<std::size_t>(i)]->material).has_value(); };
            const auto theirs = [&](std::ptrdiff_t i) { return i >= 0 && !pack_shape(i) && other_game(raw_part[static_cast<std::size_t>(i)]->asset) && !skate3_mesh(raw_part[static_cast<std::size_t>(i)]->asset); }; // (a pack's own mesh made from one of theirs keeps its maker's shape)
            // `change` on a copy of that part, once per what it was made from; it says how much it changed (0: the part stays as it was)
            const auto refit = [&](std::ptrdiff_t at, std::string key, std::initializer_list<std::ptrdiff_t> with, const auto& change) {
                const auto i = static_cast<std::size_t>(at);
                std::vector<Geometry> from{parts[i]};
                for (const auto w : with) from.push_back(w >= 0 ? parts[static_cast<std::size_t>(w)] : nullptr);
                for (const auto& g : from) key += ' ' + std::to_string(reinterpret_cast<std::uintptr_t>(g.get()));
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = waists_.find(key); it != waists_.end()) fitted = it->second.shape;
                }
                if (!fitted) {
                    outdated();
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const std::size_t changed = change(*copy);
                    std::cout << "CAS waist: " << key.substr(0, key.find(' ')) << ", " << changed << " points\n";
                    fitted = changed ? Geometry(copy) : parts[i];
                    std::lock_guard lock(cache_mutex_);
                    if (waists_.size() >= 96) waists_.clear();
                    fitted = waists_.emplace(key, Waist{fitted, std::move(from)}).first->second.shape;
                }
                raw[i] = fitted.get();
                parts[i] = fitted;
            };
            // ==== undershirts ==== (user 2026-12-29: "fix this", the T-shirt's picture through the Eric Shirt) the undershirt behind a Skate 2 / Skate 1 top
            // and the neck's skin behind both
            const bool pros = theirs(chest) && is_marquee(raw_part[static_cast<std::size_t>(chest)]->asset) && assets::foreign_model_source(raw_part[static_cast<std::size_t>(chest)]->asset) == assets::CosmeticSource::skate1;
            if (inner < 0 && head >= 0 && pros) refit(head, "neck", {chest}, [&](auto& g) { return assets::tuck_neck_flap(g, *raw[static_cast<std::size_t>(chest)]); }); // (heavy, it lay over the back of a Skate 1 pro's collar or hood)
            if (inner >= 0 && theirs(chest)) {
                refit(inner, "undershirt", {chest}, [&](auto& g) {
                    const auto moved = assets::tuck_undershirt(g, *raw[static_cast<std::size_t>(chest)]);
                    // (bending as a Skate 1 top does, geometry(): by its own weights it came through a heavy skater's in a crouch)
                    const auto* like = assets::foreign_model_source(raw_part[static_cast<std::size_t>(chest)]->asset) == assets::CosmeticSource::skate1 ? skate1_top_body().tee.get() : nullptr;
                    return moved + (like ? assets::transfer_skin_weights(g, std::array<const assets::CasPartGeometry*, 1>{like}) : 0);
                });
                if (head >= 0) refit(head, "neck", {chest, inner}, [&](auto& g) { return assets::tuck_neck_flap(g, *raw[static_cast<std::size_t>(chest)]) + assets::tuck_neck_flap(g, *raw[static_cast<std::size_t>(inner)]); });
                refit(inner, "undershirt_trim", {chest}, [&](auto& g) { return assets::trim_undershirt(g, *raw[static_cast<std::size_t>(chest)]); });
            }
            // what of the body meets the trousers: a bare torso, or the belly that comes with the arms under a short top
            const bool bare = chest >= 0 && !pack_shape(chest) && is_bare_torso(raw_part[static_cast<std::size_t>(chest)]->asset);
            const auto skin = bare ? chest : arms >= 0 && legs >= 0 && inner < 0 && assets::has_belly(*raw[static_cast<std::size_t>(arms)], *raw[static_cast<std::size_t>(legs)]) ? arms : -1;
            // ==== collars ==== (2026-12-25) and Skate 3's marquee skaters' wide ones under a Skate 1 top: its hem is no longer pushed out as far as they reach
            const bool wide = legs >= 0 && chest >= 0 && !theirs(legs) && is_marquee(raw_part[static_cast<std::size_t>(legs)]->asset) && !raw_part[static_cast<std::size_t>(legs)]->female &&
                              theirs(chest) && assets::foreign_model_source(raw_part[static_cast<std::size_t>(chest)]->asset) == assets::CosmeticSource::skate1 &&
                              pants_body(false) && assets::measure_garment_excess(*raw[static_cast<std::size_t>(legs)], *pants_body(false), true) < 0.06f; // (not Big Black's, 10 cm: pressed, they bulged)
            const auto* const jeans = legs >= 0 && (theirs(legs) || !belts.empty() || wide) ? pants_body(raw_part[static_cast<std::size_t>(legs)]->female) : nullptr;
            const std::array<const assets::CasPartGeometry*, 2> tops{chest >= 0 && skin < 0 ? raw[static_cast<std::size_t>(chest)] : nullptr, inner >= 0 ? raw[static_cast<std::size_t>(inner)] : nullptr};
            const bool bends = jeans && legs >= 0 && theirs(legs) && !(raw_part[static_cast<std::size_t>(legs)]->body == assets::CosmeticSource::skate1 && chest >= 0 && assets::foreign_model_source(raw_part[static_cast<std::size_t>(chest)]->asset) == assets::CosmeticSource::skate1); // (Skate 1's top or torso on its own body was made for them)
            const auto pair = legs >= 0 ? cdb()->models.find(raw_part[static_cast<std::size_t>(legs)]->asset) : cdb()->models.end();
            const bool shorts = pair != cdb()->models.end() && !pair->second.attribute("LegModelRequired").empty();
            const float bend = shorts ? 0.12f : 0.24f; // (assets::waist_weights)
            // men's shorts on a body that is neither their own nor Skate 3's: kept outside its legs as geometry() does with Skate 3's
            if (legs >= 0 && leg >= 0 && shorts && theirs(legs)) {
                const auto& worn = *raw_part[static_cast<std::size_t>(legs)];
                const auto game = assets::foreign_model_source(worn.asset);
                if (!worn.female && worn.body != assets::CosmeticSource::skate3 && worn.body != game) refit(legs, "shorts", {leg}, [&](auto& g) {
                    const auto& thigh = *raw[static_cast<std::size_t>(leg)];
                    const auto roomy = assets::swollen(thigh, game == assets::CosmeticSource::skate1 ? 0.010f : 0.f);
                    const std::array<const assets::CasPartGeometry*, 1> body{&roomy};
                    auto fit = assets::fit_garment_layered(g, body, 0.02f, 0.02f);
                    for (int again = 0; fit.base && again < 3; ++again) fit = assets::fit_garment_layered(g, body, 0.02f, 0.012f);
                    return assets::leg_weights(g, thigh) + 1;
                });
            }
            // under a pack's crop top the bare torso is a part of its own, built below (r.skins)
            Geometry crop;
            if (const auto it = r.skins.find("OuterTorso"); it != r.skins.end() && legs >= 0 && chest >= 0 && theirs(legs) && !assets::covers_waist(*raw[static_cast<std::size_t>(chest)], *raw[static_cast<std::size_t>(legs)]))
                try { crop = geometry({"OuterTorso", it->second.asset, it->second.material}); } catch (const std::exception&) {}
            const bool ours = legs >= 0 && skin >= 0 && (theirs(legs) || theirs(skin));
            if (crop) refit(legs, "waist", {}, [&](auto& g) { return (bends ? assets::waist_weights(g, *jeans, true, bend) : 0) + assets::widen_waist(g, *crop); });
            else if (legs >= 0 && skin < 0 && (theirs(legs) || wide)) refit(legs, "trousers", {chest, inner, leg}, [&](auto& g) {
                const auto* const thigh = leg >= 0 ? raw[static_cast<std::size_t>(leg)] : nullptr;
                const auto changed = (bends ? assets::waist_weights(g, *jeans, false, bend) : 0) + assets::press_under(g, tops, jeans, 0.005f, thigh);
                if (thigh && changed && !raw_part[static_cast<std::size_t>(legs)]->female && shorts) // (a large triangle pressed in at one corner cut into the thigh)
                    for (int again = 0; again < 3; ++again)
                        if (const auto fit = assets::fit_garment_layered(g, std::array<const assets::CasPartGeometry*, 1>{thigh}, 0.02f, 0.02f); !fit.base && !fit.fat && !fit.thin) break;
                return changed;
            });
            if (ours) refit(legs, "waist", {skin}, [&](auto& g) { return (bends ? assets::waist_weights(g, *jeans, true, bend) : 0) + assets::widen_waist(g, *raw[static_cast<std::size_t>(skin)]); });
            for (std::size_t k = 0; legs >= 0 && k < belts.size(); ++k) {
                const auto belt = belts[k];
                // (Skate 2's John Cardiel: his boxers are one piece of mesh with the jeans, the belt went up onto them)
                const bool raise = pair == cdb()->models.end() || pair->second.name != "john_cardiel__pants";
                refit(belt, "belt", {legs}, [&](auto& g) { return assets::belt_on(g, *raw[static_cast<std::size_t>(legs)], raise); });
                const auto over = belts.size() - 1 - k; // (3 mm further in for each belt over this one: pressed to one outline they showed through each other)
                if (skin < 0) refit(belt, "belt_under" + std::to_string(over), {chest, inner}, [&](auto& g) { return assets::press_under(g, tops, jeans, 0.002f + 0.003f * static_cast<float>(over)); });
                if (k) refit(belt, "belt_over", {belts[k - 1]}, [&](auto& g) { // ==== multi-select ==== outside the one put on before it
                    const auto fit = assets::fit_garment_layered(g, std::array<const assets::CasPartGeometry*, 1>{raw[static_cast<std::size_t>(belts[k - 1])]}, 0.04f, 0.09f); // (P: at the default its buckle crumpled over the first one's)
                    return fit.base + fit.fat + fit.thin;
                });
            }
            if (ours) refit(skin, "torso", {legs}, [&](auto& g) { return assets::tuck_torso(g, *raw[static_cast<std::size_t>(legs)]); });
            else if (legs >= 0 && chest >= 0 && inner < 0 && skin < 0 && theirs(legs) && !pack_shape(chest)) refit(chest, "hem", {legs}, [&](auto& g) { return assets::close_hem(g, *raw[static_cast<std::size_t>(legs)]); }); // (an open jacket's undershirt goes down into them)
            if (ours || (legs >= 0 && theirs(legs) && r.skins.contains("OuterTorso"))) refit(legs, "lining", {}, [&](auto& g) { return assets::line_waist(g); }); // (or a pack's short top: the belly shows)
        }
        // ==== props ==== (HOST, 2026-12-04: the earbud wire, modelled on a bare chest, went in under a T-shirt) a pack item "over_clothes"
        // moved out over the worn top and trousers (assets::drape_custom_cosmetic_over), its rope / cloth then built on the draped shape
        // (an effect of its own per outfit); cached by the item, the clothes and the gender
        {
            std::vector<const assets::CasPartGeometry*> clothes;
            std::string worn;
            for (std::size_t j = 0; j < raw.size() && j < raw_part.size(); ++j)
                if (raw[j]->slot == "OuterTorso" || raw[j]->slot == "InnerTorso" || raw[j]->slot == "Pants" || stiff_belt(j)) { // (a chain over the belt worn with it)
                    clothes.push_back(raw[j]);
                    worn += ' ' + std::to_string(raw_part[j]->asset) + ':' + std::to_string(raw_part[j]->material);
                }
            for (std::size_t i = 0; !clothes.empty() && i < raw.size() && i < raw_part.size(); ++i) {
                const auto shape = assets::custom_cosmetic_shape(raw_part[i]->asset, raw_part[i]->material);
                if (!shape || !shape->over_clothes) continue;
                const auto key = "over " + std::to_string(raw_part[i]->material) + ' ' + raw_part[i]->slot + worn + (raw_part[i]->female ? " f" : " m");
                Geometry draped;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) draped = it->second;
                }
                if (!draped) {
                    auto g = std::make_shared<assets::CasPartGeometry>(*raw[i]);
                    const auto moved = assets::drape_custom_cosmetic_over(*g, clothes);
                    if (moved && shape->cloth > 0) {
                        constexpr std::uint64_t low48 = 0x0000FFFFFFFFFFFFull;
                        const auto cloth_key = (shape->cloth_key & ~low48) | ((shape->cloth_key ^ std::hash<std::string>{}(key)) & low48);
                        assets::attach_custom_cosmetic_cloth(*g, cloth_key, shape->cloth, shape->rope);
                    }
                    std::cout << "CUSTOM_COSMETICS \"" << shape->name << "\": " << moved << " of " << g->model.vertices.size()
                              << " points moved out over the clothes\n";
                    draped = g;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, draped);
                }
                raw[i] = draped.get();
                parts[i] = draped;
            }
        }
        // ==== marquee items ==== (HOST, 2026-12-24) a Skate 2 / Skate 1 marquee cut on the head it is worn on: those games painted hair on
        // the pro's own scalp under the strands; here the skin came through them. The strands lifted off the scalp and a scalp in the cut's
        // own hair put under them (assets::lift_hair_off_scalp / add_scalp_layer), by hair + head + the hat it is pressed under.
        // HOST diagnostic SKATE3_NO_SCALP=1: without it (A/B pictures)
        static const bool no_scalp = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_NO_SCALP") == 0 && e && *e == '1'; std::free(e); return on; }();
        if (raw_part.size() == raw.size() && !no_scalp) {
            const Request::Part *hair = nullptr, *head = nullptr, *hat = nullptr;
            std::size_t at = 0, on = 0;
            for (std::size_t i = 0; i < raw.size(); ++i) {
                if (raw_part[i]->slot == "Hair") hair = raw_part[i], at = i;
                else if (raw_part[i]->slot == "Rostral") head = raw_part[i], on = i;
                else if (raw_part[i]->slot == "Hat") hat = raw_part[i];
            }
            const auto from = hair ? assets::foreign_model_source(hair->asset) : assets::CosmeticSource::skate3;
            if (hair && head && is_marquee(hair->asset) && (from == assets::CosmeticSource::skate2 || from == assets::CosmeticSource::skate1)) {
                const auto key = "scalp " + std::to_string(hair->asset) + ' ' + std::to_string(hair->material) + (hair->female ? " female" : "") + " body" +
                                 std::to_string(static_cast<int>(hair->body)) + " head " + std::to_string(head->asset) +
                                 (hat ? " hat " + std::to_string(hat->asset) + ' ' + std::to_string(hat->material) : std::string());
                Geometry fitted;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = arms_trimmed_.find(key); it != arms_trimmed_.end()) fitted = it->second;
                }
                if (!fitted) {
                    auto copy = std::make_shared<assets::CasPartGeometry>(*raw[at]);
                    const auto worn = at_defaults(*raw[on]);
                    // (pressed in under a hat it lies as far off the scalp as the hat lets it: lifted again, it came out through a tight cap's crown)
                    const auto hat_model = hat && !no_hat_hair_fit ? cdb()->models.find(hat->asset) : cdb()->models.end();
                    const bool pressed = hat_model != cdb()->models.end() && hat_model->second.attribute("RequiresHairModelType") == "hat";
                    const auto lifted = pressed ? std::size_t{0} : assets::lift_hair_off_scalp(*copy, worn);
                    std::size_t layer = 0;
                    const auto model = cdb()->models.find(hair->asset);
                    // (cornrows show the skin between their rows)
                    if (model != cdb()->models.end() && model->second.name != "ai_skater_03__hair") try {
                        const assets::SkateTexture *diffuse = nullptr, *alpha = nullptr;
                        if (const auto m = cdb()->materials.find(hair->material); m != cdb()->materials.end())
                            for (const auto& [channel, id] : m->second.textures) {
                                if (channel == "diffuse" || (channel == "transparency" && !diffuse)) diffuse = &texture(id, "Retail_Hair_" + channel);
                                else if (channel == "alpha") alpha = &texture(id, "Retail_Hair_" + channel);
                            }
                        if (const auto patch = diffuse ? assets::hair_scalp_patch(*diffuse, alpha, 0.8f) : std::nullopt) layer = assets::add_scalp_layer(*copy, *raw[on], worn, *patch);
                    } catch (const std::exception& e) { std::cout << "CAS marquee Hair: no scalp under it (" << e.what() << ")\n"; }
                    std::cout << "CAS marquee Hair " << (model != cdb()->models.end() ? model->second.name : std::string()) << ": " << lifted
                              << " points lifted off the scalp, " << layer << " triangles of scalp in its own hair under it\n";
                    fitted = copy;
                    std::lock_guard lock(cache_mutex_);
                    arms_trimmed_.emplace(key, fitted);
                }
                raw[at] = fitted.get();
                parts[at] = fitted;
            }
        }
        // ==== Custom Cosmetics meshes ==== (HOST, user 2026-11-29: "could you add the short shorts that skate 3 already has otherwise
        // lowcam is just getting flashed") an item with its own mesh and "base_under": its base model's own shape too, in the variant
        // it names, as the part "<slot>Under" in the item's colour (whole: a white variant takes it exactly)
        for (const auto& p : order) {
            const auto* item = assets::custom_cosmetic_by_material(p.material);
            if (!item || item->mesh.empty() || !item->under_material || board_slot(p.slot)) continue;
            try {
                // the base model without what comes within 2 cm of the item's mesh (assets::trim_custom_cosmetic_under), by model + item
                Geometry g;
                {
                    const auto key = std::to_string(p.asset) + ' ' + std::to_string(p.material);
                    {
                        std::lock_guard lock(cache_mutex_);
                        if (const auto it = under_trimmed_.find(key); it != under_trimmed_.end()) g = it->second;
                    }
                    if (!g) {
                        const auto base = under_geometry(p.slot, p.asset);
                        const auto garment = geometry(p);
                        g = std::make_shared<assets::CasPartGeometry>(assets::trim_custom_cosmetic_under(*base, *garment));
                        std::cout << "CUSTOM_COSMETICS \"" << item->name << "\": the base model under it, " << g->model.indices.size() / 3 << " of "
                                  << base->model.indices.size() / 3 << " triangles (not within 2 cm of its mesh)\n";
                        std::lock_guard lock(cache_mutex_);
                        under_trimmed_.emplace(key, g);
                    }
                }
                const Request::Part under{g->slot, p.asset, item->under_material};
                const auto m = material(r, under, *g);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                albedo.emplace_back("Retail_" + g->slot, m->albedo);
                if (const auto tint = tint_of(r, p.slot)) {
                    const auto words = assets::cas_part_tint_words(g->shader_variant, tint, true, *banks_);
                    for (std::size_t i = first; i < maps.size(); ++i)
                        if (maps[i].kind == 4 && maps[i].material == "Retail_" + g->slot) assets::patch_material_map_words(maps[i].texture, words);
                    assets::tint_cas_albedo(albedo.back().second, (*tint)[0]);
                }
                const auto cm = cdb()->materials.find(item->under_material);
                if (cm != cdb()->materials.end())
                    for (const auto& [channel, id] : cm->second.textures)
                        if (channel == "alpha") { masked.push_back("Retail_" + g->slot); break; }
                ropa.push_back(cm != cdb()->materials.end() && cm->second.shader.size() > 5 && cm->second.shader.ends_with("_ropa"));
                raw.push_back(g.get());
                parts.push_back(g);
            } catch (const std::exception& e) { std::cout << "CAS part " << p.slot << "Under: " << e.what() << '\n'; }
        }
        // ==== Custom Cosmetics meshes ==== (HOST) the skin a top with its own shape leaves bare: the bare torso trimmed to what no part
        // covers (assets::build_custom_cosmetic_skin), drawn with its own retail material in the arms' skin tint
        for (const auto& [slot, sk] : r.skins) {
            const auto garment = std::find_if(raw.begin(), raw.end(), [&](const auto* g) { return g->slot == slot; });
            if (garment == raw.end()) continue;
            try {
                Geometry bare = geometry({slot, sk.asset, sk.material});
                // the top's own torso skin (its "skin_mesh_file"), on the bare torso's skeleton and body shape, else the game's
                const auto worn = std::find_if(order.begin(), order.end(), [&](const auto& q) { return q.slot == slot; });
                const auto top = worn == order.end() ? std::nullopt : assets::custom_cosmetic_shape(worn->asset, worn->material);
                if (top && !top->skin_mesh.empty()) {
                    std::lock_guard lock(cache_mutex_);
                    auto& own = own_torsos_[top->skin_mesh.string() + ' ' + std::to_string(sk.material)];
                    if (!own) {
                        own = std::make_shared<assets::CasPartGeometry>(
                            assets::build_custom_cosmetic_geometry(top->skin_mesh, top->name + " (torso skin)", *bare, raw));
                        std::cout << "CUSTOM_COSMETICS \"" << top->name << "\": its own torso skin " << top->skin_mesh.filename().string() << ", "
                                  << own->model.vertices.size() << " vertices\n";
                    }
                    bare = own;
                }
                std::ostringstream key;
                key << slot << ' ' << sk.material;
                for (const auto& q : order) key << ' ' << q.asset << ':' << q.material;
                Geometry skin;
                {
                    std::lock_guard lock(cache_mutex_);
                    if (const auto it = skins_.find(key.str()); it != skins_.end()) skin = it->second;
                }
                if (!skin) {
                    std::vector<const assets::CasPartGeometry*> others;
                    for (const auto* g : raw) if (g != *garment) others.push_back(g);
                    // ==== waists ==== the belly goes into Skate 2's / Skate 1's trousers as a bare torso does (and stays under them: they do not trim it)
                    if (const auto legs = std::find_if(order.begin(), order.end(), [](const auto& q) { return q.slot == "Pants"; }); legs != order.end() && slot == "OuterTorso" && (other_game(legs->asset) || other_game(sk.asset)))
                        if (const auto trousers = std::find_if(parts.begin(), parts.end(), [](const auto& g) { return g->slot == "Pants"; }); trousers != parts.end()) {
                            const auto pair = "crop " + std::to_string(reinterpret_cast<std::uintptr_t>(bare.get())) + ' ' + std::to_string(reinterpret_cast<std::uintptr_t>(trousers->get()));
                            Geometry kept; // (by the two alone: another hat or shoes ask for it again)
                            {
                                std::lock_guard lock(cache_mutex_);
                                if (const auto it = waists_.find(pair); it != waists_.end()) kept = it->second.shape;
                            }
                            if (!kept) {
                                outdated();
                                auto tucked = std::make_shared<assets::CasPartGeometry>(*bare);
                                assets::tuck_torso(*tucked, **trousers);
                                std::lock_guard lock(cache_mutex_);
                                kept = waists_.emplace(pair, Waist{tucked, {bare, *trousers}}).first->second.shape;
                            }
                            bare = kept;
                            std::erase_if(others, [](const auto* g) { return g->slot == "Pants" || g->slot.starts_with("Belt"); });
                        }
                    skin = std::make_shared<assets::CasPartGeometry>(assets::build_custom_cosmetic_skin(*bare, **garment, others, slot));
                    std::cout << "CUSTOM_COSMETICS " << slot << ": the body's skin it leaves bare, " << skin->model.indices.size() / 3 << " of "
                              << bare->model.indices.size() / 3 << " bare-torso triangles\n";
                    std::lock_guard lock(cache_mutex_);
                    skin = skins_.emplace(key.str(), skin).first->second; // (the kept one: ink_surfaces_ goes by its address)
                }
                if (skin->model.indices.empty()) continue;
                const Request::Part skin_part{skin->slot, sk.asset, sk.material};
                const auto m = material(r, skin_part, *skin, remember != nullptr);
                const auto first = maps.size();
                maps.insert(maps.end(), m->maps.begin(), m->maps.end());
                albedo.emplace_back("Retail_" + skin->slot, m->albedo);
                if (const auto tint = tint_of(r, "Arm")) { // the skin colour (the arms', COLOURIZED_SLOT 3)
                    const auto words = assets::cas_part_tint_words(skin->shader_variant, tint, false, *banks_);
                    for (std::size_t i = first; i < maps.size(); ++i)
                        if (maps[i].kind == 4 && maps[i].material == "Retail_" + skin->slot) assets::patch_material_map_words(maps[i].texture, words);
                    assets::tint_cas_albedo(albedo.back().second, (*tint)[0]);
                }
                ropa.push_back(0);
                raw.push_back(skin.get());
                parts.push_back(skin);
            } catch (const std::exception& e) { std::cout << "CAS skin " << slot << ": " << e.what() << '\n'; }
        }
        if (puppet && raw.empty()) throw std::runtime_error("none of its parts could be read");
        if (puppet) std::fill(ropa.begin(), ropa.end(), std::uint8_t{0});
        // ==== cloth / hair ==== the cloth effects read here, on the worker: the first frame with the skater read, unpacked and parsed them
        for (std::size_t i = 0; i < raw.size() && i < ropa.size(); ++i)
            if (ropa[i] && raw[i]->model_key) assets::ropa::Store::process().effect(raw[i]->model_key);
        Built out{assets::compose_cas_skater(raw, r.morphs, {}, ropa), std::move(maps), r.key, r.revision};
        for (auto& m : out.model.materials)
            if (std::find(masked.begin(), masked.end(), m.name) != masked.end()) { m.alpha_mode = 1; m.alpha_cutoff = .5f; }
        for (auto& [name, texture] : albedo) // the approximate path's base colour (the native path reads the banks)
            for (auto& m : out.model.materials)
                if (m.name == name && texture.width) { out.model.textures.push_back(texture); m.albedo = static_cast<std::uint32_t>(out.model.textures.size()); }
        if (remember) {
            std::lock_guard lock(shown_mutex_);
            shown_ = out.model; shown_->textures.clear();
            shown_parts_ = std::move(parts);
            shown_key_ = r.key;
            shown_request_ = r; // ==== hex colours ==== what retinted() recolours from
            std::erase_if(inked_, [](const auto& e) { return !e.second.on_show; }); // ==== tattoos ====
            ink_on_show_ = true;
        }
        std::cout << "CAS_PARTS built " << raw.size() << " parts in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
        trim_caches(generation);
        return out;
    }

    // ==== skater setups ==== (user, 2026-12-11: a friend with about 20 saved skaters had items "just not showing up at all", more
    // with the Skate 1 / 2 / marquee ones) The decoded textures and the built part materials were kept for the whole process: every
    // item ever built, and every colour, stamp and tattoo placement of it again (the material key names them), each holding its full
    // maps (a tattooed part's decal sheet is 2048 x 2048 RGBA, 16 MB; a Skate 1 / 2 / marquee / pack item keeps its maps as RGBA: one
    // saved skater's .native.s3matx is 165 MB where a Skate 3 one is about 10). Swap Skater builds every saved skater it shows, so a
    // long list grew the process by gigabytes. After a build, while it is the only one running (texture() hands out references into
    // the cache), what no build since this one's start used is dropped, the least recently used first, until the two caches hold at
    // most the budget (SKATE3_CAS_CACHE_MB, default 512, 0 = no limit). A dropped item is decoded / built again when worn.
    // The part shapes (geometry_ and those fitted from them) stay up to half as much more: a pack mesh takes the joints it lacks from the
    // shapes read so far. Past it they go all at once, since some name others by their address; the skater on show keeps its own.
    // SKATE3_CAS_CACHE_LOG=1 logs the caches' size after every build.
    static std::uint64_t texture_bytes(const assets::SkateTexture& t) { return t.rgba.size() + (t.original ? t.original->data.size() : 0u); }
    static std::uint64_t material_bytes(const assets::CasPartMaterial& m) {
        std::uint64_t n = texture_bytes(m.albedo);
        for (const auto& map : m.maps) n += texture_bytes(map.texture);
        return n;
    }
    static std::uint64_t shape_bytes(const assets::CasPartGeometry& g) {
        std::uint64_t n = g.model.vertices.size() * sizeof(assets::SkateVertex) + g.model.indices.size() * sizeof(std::uint32_t);
        for (const auto& target : g.morphs) n += target.position.size() * sizeof(target.position[0]);
        return n;
    }
    static std::uint64_t cache_budget_bytes() {
        static const std::uint64_t budget = [] {
            char* e = nullptr;
            std::size_t n = 0;
            long long mb = 512;
            if (_dupenv_s(&e, &n, "SKATE3_CAS_CACHE_MB") == 0 && e && *e) mb = std::atoll(e);
            std::free(e);
            return mb <= 0 ? 0ull : static_cast<std::uint64_t>(mb) << 20;
        }();
        return budget;
    }
    void trim_caches(std::uint64_t generation) {
        static const bool log = [] { char* e = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&e, &n, "SKATE3_CAS_CACHE_LOG") == 0 && e && *e == '1'; std::free(e); return on; }();
        const auto budget = cache_budget_bytes();
        std::scoped_lock lock(shown_mutex_, cache_mutex_); // (retinted() reads the caches under the first)
        if (builds_running_ != 1) return; // another build may hold a texture() reference
        if (textured_.size() > 32) textured_.clear(); // (more than a skater has: painted again when a colour changes)
        std::uint64_t shapes = 0;
        for (const auto* kept : {&geometry_, &skins_, &own_torsos_, &under_trimmed_, &arms_trimmed_})
            for (const auto& [name, g] : *kept) shapes += g ? shape_bytes(*g) : 0;
        for (const auto& [model, g] : under_) shapes += shape_bytes(*g);
        for (const auto& [name, w] : waists_) shapes += shape_bytes(*w.shape);
        if (budget && shapes > budget / 2) {
            for (auto* kept : {&geometry_, &skins_, &own_torsos_, &under_trimmed_, &arms_trimmed_}) kept->clear();
            under_.clear();
            waists_.clear();
            ink_surfaces_.clear();
            inked_.clear();
            ink_on_show_ = false; // (the next tattoo moved builds the skater whole)
            std::cout << "CAS_CACHE dropped the part shapes (" << (shapes >> 20) << " MB): read again when worn\n";
        }
        struct Entry { std::uint64_t used, bytes; const std::string* material; std::uint64_t texture; };
        std::vector<Entry> old;
        std::uint64_t total = 0;
        for (const auto& [key, m] : materials_) {
            const auto bytes = material_bytes(*m);
            total += bytes;
            const auto used = material_used_.find(key);
            if (used == material_used_.end() || used->second < generation) old.push_back({used == material_used_.end() ? 0u : used->second, bytes, &key, 0});
        }
        for (const auto& [id, t] : textures_) {
            const auto bytes = texture_bytes(*t);
            total += bytes;
            const auto used = texture_used_.find(id);
            if (used == texture_used_.end() || used->second < generation) old.push_back({used == texture_used_.end() ? 0u : used->second, bytes, nullptr, id});
        }
        if (log) std::cout << "CAS_CACHE " << materials_.size() << " materials + " << textures_.size() << " textures = " << (total >> 20) << " MB (budget "
                           << (budget ? std::to_string(budget >> 20) + " MB" : std::string("none")) << ", " << geometry_.size() << " part shapes kept, " << (shapes >> 20) << " MB with the fitted ones)\n";
        if (!budget || total <= budget) return;
        std::sort(old.begin(), old.end(), [](const Entry& a, const Entry& b) { return a.used < b.used; });
        std::size_t materials = 0, textures = 0;
        std::uint64_t freed = 0;
        for (const auto& e : old) {
            if (total - freed <= budget) break;
            if (e.material) {
                const std::string key = *e.material; // (the map owns the string the entry points at)
                material_used_.erase(key);
                materials_.erase(key);
                ++materials;
            } else {
                texture_used_.erase(e.texture);
                textures_.erase(e.texture);
                ++textures;
            }
            freed += e.bytes;
        }
        std::cout << "CAS_CACHE dropped " << materials << " part materials and " << textures << " textures no build since the last one's start wore ("
                  << (freed >> 20) << " MB): " << ((total - freed) >> 20) << " MB kept, budget " << (budget >> 20) << " MB (SKATE3_CAS_CACHE_MB)\n";
    }

    std::shared_ptr<const assets::CasSources> sources_;
    std::shared_ptr<const assets::CasDb> db_;
    // ==== online ==== the database a puppet build on this thread reads (build_for_puppet's `with`), else db_
    static inline thread_local const assets::CasDb* build_db_ = nullptr;
    const assets::CasDb* cdb() const { return build_db_ ? build_db_ : db_.get(); }
    assets::CasBankContextPtr banks_;
    std::mutex cache_mutex_;
    // ==== multi-select ==== (HOST) a ring worn as the slot's second is the same model under another part name ("Accessory_1"): the
    // part's material is named after its slot, so a geometry is kept per model and slot
    static std::string geometry_key(const Request::Part& p) { return std::to_string(p.asset) + ' ' + p.slot; }
    std::map<std::string, Geometry> geometry_;
    // ==== full characters ==== the default skater of each gender (character_reference) and the last character built
    std::map<bool, std::shared_ptr<const assets::SkaterModel>> references_;
    std::shared_ptr<const assets::FullCharacterBuild> character_built_;
    std::uint64_t character_id_ = 0;
    std::filesystem::file_time_type character_time_{};
    std::map<std::uint64_t, std::shared_ptr<const assets::SkateTexture>> textures_;
    std::map<std::string, std::shared_ptr<const assets::CasPartMaterial>> materials_;
    // ==== skater setups ==== (trim_caches) the build each entry was last used by, the latest build's number, the builds running
    std::map<std::uint64_t, std::uint64_t> texture_used_;
    std::map<std::string, std::uint64_t> material_used_;
    std::uint64_t cache_generation_ = 0;
    int builds_running_ = 0;
    std::pair<std::string, std::shared_ptr<const assets::CasPartMaterial>> face_material_; // ==== face hair ====
    assets::FaceHairBuilder face_hair_;
    // ==== marquee items ==== Skate 3's deck "skateboard" (the deck of the board every skater rides: its map's layout is what a picked
    // deck's maps are read with) and its normal map, read once
    struct StockDeck { Geometry geometry; std::optional<assets::SkateTexture> normal; };
    std::optional<StockDeck> stock_deck_;
    bool stock_deck_tried_ = false;
    std::optional<StockDeck> skate3_deck() {
        {
            std::lock_guard lock(cache_mutex_);
            if (stock_deck_tried_) return stock_deck_;
        }
        std::optional<StockDeck> found;
        for (const auto& [id, m] : cdb()->models)
            if (m.slot == "SkateBoard" && m.name == "skateboard" && assets::foreign_model_source(id) == assets::CosmeticSource::skate3) {
                try {
                    StockDeck d;
                    const std::uint64_t material = !m.material_loops.empty() && !m.material_loops.front().empty() ? m.material_loops.front().front() : 0;
                    d.geometry = geometry({"SkateBoard", id, material});
                    if (const auto mat = cdb()->materials.find(material); mat != cdb()->materials.end())
                        for (const auto& [channel, tex] : mat->second.textures)
                            if (channel == "normal") d.normal = texture(tex, "Retail_SkateBoard_normal");
                    found = std::move(d);
                } catch (const std::exception& e) { std::cout << "CAS marquee deck: Skate 3's deck \"skateboard\" not read: " << e.what() << '\n'; }
                break;
            }
        std::lock_guard lock(cache_mutex_);
        stock_deck_tried_ = true;
        stock_deck_ = found;
        return stock_deck_;
    }
    std::map<std::string, Geometry> skins_; // ==== Custom Cosmetics meshes ==== the skin a top leaves bare, by top + skin + parts
    std::map<std::string, Geometry> own_torsos_; // a top's own torso skin mesh, by its file and the skin tone's material
    std::map<std::uint64_t, Geometry> under_; // an item's "base_under": its base model as the part "<slot>Under", by model
    std::map<std::string, Geometry> under_trimmed_; // that, without what comes within 2 cm of the item's mesh, by model + item
    std::map<std::string, Geometry> arms_trimmed_;  // the arms without what a top with its own mesh covers, by arms + top
    struct Waist { Geometry shape; std::vector<Geometry> from; }; // ==== waists ==== `from`: the shapes its key names by address, kept so that no other shape gets one of them
    std::map<std::string, Waist> waists_;                          // torsos, trousers, belts and hems fitted to one another (build())
    std::array<Geometry, 2> undershirt_body_{};      // ==== foreign cosmetics ==== Skate 3's fitted undershirt (InnerTorso), male [0] / female [1]
    std::array<bool, 2> undershirt_tried_{};
    // ==== foreign cosmetics ==== Skate 3's head (head_mesh): the scalp a Skate 1 cut's cap lies on; ==== marquee items ==== the women's
    // (female_thin_head) [1]: a marquee hat or cut on a woman is moved onto hers
    std::array<Geometry, 2> head_body_{};
    std::array<bool, 2> head_tried_{};
    // ==== foreign cosmetics ==== the Skate 3 parts above are looked up once, under this lock for the whole lookup: parts built at once
    // (pants and a belt) wait for the first lookup instead of finding it begun and empty (their geometry is cached: it must not be made
    // without them). Recursive: a lookup may take another under it.
    std::recursive_mutex reference_mutex_;
    const assets::CasPartGeometry* skate3_head(bool female = false) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (head_tried_[k]) return head_body_[k].get();
        head_tried_[k] = true;
        Geometry found;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "Rostral" || m.name != (female ? "female_thin_head" : "head_mesh") || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Rostral"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS head " << m.name << " not read: " << e.what() << '\n'; }
        }
        head_body_[k] = found;
        return found.get();
    }
    // ==== marquee items ==== Skate 3's head of that gender as a new skater wears it: its face targets at the sliders' defaults (the
    // neutral face is made of them part-way in, cas_morph_weight), the surface a marquee hat is kept outside
    std::array<Geometry, 2> head_worn_{};
    const assets::CasPartGeometry* skate3_head_worn(bool female) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (head_worn_[k]) return head_worn_[k].get();
        const auto* head = skate3_head(female);
        if (!head) return nullptr;
        head_worn_[k] = std::make_shared<assets::CasPartGeometry>(at_defaults(*head));
        return head_worn_[k].get();
    }
    static assets::CasPartGeometry at_defaults(assets::CasPartGeometry head) { // its face targets at the sliders' defaults
        const assets::CasMorphValues neutral;
        for (const auto& t : head.morphs)
            if (const float w = assets::cas_morph_weight(t.name, neutral); w != 0.f && t.position.size() == head.model.vertices.size())
                for (std::size_t v = 0; v < t.position.size(); ++v)
                    for (int a = 0; a < 3; ++a) head.model.vertices[v].position[a] += w * t.position[v][a];
        return head;
    }
    // ==== marquee items ==== a marquee character's own head (its recipe's Rostral part, the item's MarqueeHead), moved onto Skate 3's
    // skeleton of that gender as its items are (marquee_rebind): the surface its hats and hair were made over; nullptr without one
    std::map<std::string, Geometry> marquee_heads_;
    const assets::CasPartGeometry* marquee_head(const std::string& file, bool female) {
        if (file.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        const auto key = file + (female ? " female" : "");
        if (const auto it = marquee_heads_.find(key); it != marquee_heads_.end()) return it->second.get();
        Geometry found;
        try {
            const auto bytes = read(file);
            std::size_t largest = 0;
            std::shared_ptr<assets::CasPartGeometry> head;
            for (std::size_t k = 0; k < std::max<std::size_t>(1, assets::cas_part_mesh_count(bytes)); ++k) { // (Skate 1's: head and eyes)
                auto g = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(bytes, "Rostral", false, k));
                if (g->model.vertices.size() > largest) largest = g->model.vertices.size(), head = std::move(g);
            }
            if (!head) throw std::runtime_error("no mesh");
            if (head->model.skin && !file.starts_with("data/s1mq/")) marquee_rebind(*head, female, file);
            found = std::move(head);
        } catch (const std::exception& e) { std::cout << "CAS marquee head " << file << " not read: " << e.what() << '\n'; }
        marquee_heads_[key] = found;
        return found.get();
    }
    std::map<std::string, std::pair<Geometry, std::string>> leg_body_; // ==== body base ==== by gender and leg type: the part, its name
    // ==== body base ==== Skate 3's legs of that gender and LegModelType without socks (the Body Shape targets a Skate 1 leg takes); nullptr
    // without one
    const assets::CasPartGeometry* leg_body(const std::string& type, bool female, std::string* name = nullptr) {
        if (type.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        const auto key = (female ? "female " : "male ") + type;
        if (const auto it = leg_body_.find(key); it != leg_body_.end()) { if (name) *name = it->second.second; return it->second.first.get(); }
        Geometry found;
        std::string found_name;
        for (const bool bare_only : {true, false}) {
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != "Leg" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3 || m.attribute("Gender") != (female ? "female" : "male")) continue;
                if (m.attribute("LegModelType") != type) continue;
                const auto socks = m.attribute("RequiresSockStyle");
                if (bare_only && !socks.empty() && socks != "none") continue;
                try {
                    found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Leg"));
                    found_name = m.name;
                    break;
                } catch (const std::exception& e) { std::cout << "CAS legs " << m.name << " not read: " << e.what() << '\n'; }
            }
            if (found) break;
        }
        leg_body_[key] = {found, found_name};
        if (name) *name = found_name;
        return found.get();
    }
    std::array<std::optional<std::unordered_map<std::string, std::array<float, 16>>>, 2> skate3_binds_; // ==== body base ==== male [0] / female [1]
    // ==== body base ==== Skate 3's inverse bind of each joint (upper-case name) for that gender, from its own parts: the undershirt, the
    // shoulder-down arms, jeans, a head and a pair of shoes (the joints a Skate 1 part can be weighted to)
    const std::unordered_map<std::string, std::array<float, 16>>& skate3_binds(bool female) {
        std::lock_guard reference(reference_mutex_);
        auto& out = skate3_binds_[female ? 1 : 0];
        if (out) return *out;
        out.emplace();
        std::vector<const assets::CasPartGeometry*> parts{undershirt_body(female), arm_body(female, "shoulder"), pants_body(female)};
        std::vector<Geometry> read_here;
        for (const std::string slot : {"Rostral", "Feet"})
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != slot || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
                if (slot == "Rostral" && (m.attribute("Gender") == "female") != female) continue;
                try {
                    read_here.push_back(std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), slot)));
                    break;
                } catch (const std::exception&) {}
            }
        for (const auto& g : read_here) parts.push_back(g.get());
        for (const auto* part : parts) {
            if (!part || !part->model.skin) continue;
            const auto& s = *part->model.skin;
            for (std::size_t j = 0; j < s.joint_names.size() && j < s.inverse_bind.size(); ++j) {
                std::string n = s.joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                out->emplace(std::move(n), s.inverse_bind[j]);
            }
        }
        std::cout << "CAS Skate 3 joint binds (" << (female ? "female" : "male") << "): " << out->size() << " joints\n";
        return *out;
    }
    // ==== marquee items ==== (SKATE3_CAS_ONLY_SLOTS, the pictures of the small items drawn alone) the item grown about its middle to some
    // 35 cm across (at most 12 times): in the standing shot a ring is some 10 pixels, its picture that blown up to 256 (a blur). Its middle
    // is that of the points on the joint most of them follow; a piece far from it (Big Black's ring's 14 points on the head) is left out.
    static Geometry grown_for_picture(const assets::CasPartGeometry& part, const std::string& slot) {
        auto g = std::make_shared<assets::CasPartGeometry>(part);
        auto& v = g->model.vertices;
        if (v.empty()) return g;
        std::vector<int> main_joint(v.size(), -1);
        std::map<int, std::size_t> count;
        if (g->model.skin && g->model.skin->joints.size() == v.size() && g->model.skin->weights.size() == v.size())
            for (std::size_t i = 0; i < v.size(); ++i) {
                std::size_t best = 0;
                for (std::size_t k = 1; k < 4; ++k)
                    if (g->model.skin->weights[i][k] > g->model.skin->weights[i][best]) best = k;
                ++count[main_joint[i] = g->model.skin->joints[i][best]];
            }
        int main = -1;
        std::size_t most = 0;
        for (const auto& [joint, n] : count)
            if (n > most) most = n, main = joint;
        std::array<float, 3> low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
        for (std::size_t i = 0; i < v.size(); ++i)
            if (main_joint[i] == main)
                for (std::size_t a = 0; a < 3; ++a) low[a] = std::min(low[a], v[i].position[a]), high[a] = std::max(high[a], v[i].position[a]);
        std::array<float, 3> centre{};
        float extent = 0.f;
        for (std::size_t a = 0; a < 3; ++a) centre[a] = 0.5f * (low[a] + high[a]), extent = std::max(extent, high[a] - low[a]);
        const float grow = std::clamp(0.35f / std::max(extent, 1e-3f), 1.f, 12.f), reach = std::max(0.2f, 1.5f * extent);
        const auto away = [&](std::uint32_t i) {
            const float dx = v[i].position[0] - centre[0], dy = v[i].position[1] - centre[1], dz = v[i].position[2] - centre[2];
            return std::sqrt(dx * dx + dy * dy + dz * dz) > reach;
        };
        auto& indices = g->model.indices;
        std::vector<std::uint32_t> kept;
        for (std::size_t t = 0; t + 2 < indices.size(); t += 3)
            if (!away(indices[t]) && !away(indices[t + 1]) && !away(indices[t + 2])) kept.insert(kept.end(), indices.begin() + static_cast<std::ptrdiff_t>(t), indices.begin() + static_cast<std::ptrdiff_t>(t + 3));
        const auto dropped = (indices.size() - kept.size()) / 3;
        indices = std::move(kept);
        for (auto& x : v)
            for (std::size_t a = 0; a < 3; ++a) x.position[a] = centre[a] + grow * (x.position[a] - centre[a]);
        g->morphs.clear(); // (the body-shape targets' moves are the item's own size: not drawn in a picture)
        std::cout << "CAS picture " << slot << ": grown x" << grow << " about its middle (" << extent * 100.f << " cm across)"
                  << (dropped ? ", " + std::to_string(dropped) + " far triangles left out" : std::string()) << '\n';
        return g;
    }
    // ==== marquee items ==== (geometry() above) `g`, bound to its character's skeleton, moved onto Skate 3's of that gender: each point v
    // to sum_j w_j * B_j * IBc_j * v (IBc_j its own inverse bind, B_j Skate 3's bind of that joint), then Skate 3's inverse binds for its
    // joints. A joint Skate 3's parts have no bind for keeps its own (the point moves with it as it was).
    // rigid_head: (2026-12-07) a mask over the whole head (Part::head_mask, the Deerman's balaclava) moves as one piece with the Head joint and
    // is skinned to it alone: point by point by its face joints (the cigarette's way: the characters' face rigs sit 2-5 cm from Skate 3's)
    // it came out a few centimetres too high and bent, the eye holes over the brows and the mouth hole over the nose
    void marquee_rebind(assets::CasPartGeometry& g, bool female_skater, const std::string& name, bool rigid_head = false) {
        auto& skin = *g.model.skin;
        const auto& female = skate3_binds(female_skater); // (the target skeleton: the skater's gender)
        const auto apply = [](const std::array<float, 16>& m, const std::array<float, 3>& p) { // column-major, translation 12..14
            return std::array<float, 3>{m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                                        m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
        };
        const auto inverse = [](const std::array<float, 16>& m) { // an affine matrix's inverse
            const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], gg = m[2], h = m[6], i = m[10];
            const float det = a * (e * i - f * h) - b * (d * i - f * gg) + c * (d * h - e * gg);
            std::array<float, 16> out{};
            if (std::abs(det) < 1e-12f) return m;
            const float s = 1.f / det;
            const float r[3][3] = {{(e * i - f * h) * s, (c * h - b * i) * s, (b * f - c * e) * s},
                                   {(f * gg - d * i) * s, (a * i - c * gg) * s, (c * d - a * f) * s},
                                   {(d * h - e * gg) * s, (b * gg - a * h) * s, (a * e - b * d) * s}};
            for (int row = 0; row < 3; ++row) {
                for (int col = 0; col < 3; ++col) out[col * 4 + row] = r[row][col];
                out[12 + row] = -(r[row][0] * m[12] + r[row][1] * m[13] + r[row][2] * m[14]);
            }
            out[15] = 1.f;
            return out;
        };
        const auto multiply = [](const std::array<float, 16>& a, const std::array<float, 16>& b) { // column-major: a after b
            std::array<float, 16> o{};
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r)
                    for (int k = 0; k < 4; ++k) o[static_cast<std::size_t>(c * 4 + r)] += a[static_cast<std::size_t>(k * 4 + r)] * b[static_cast<std::size_t>(c * 4 + k)];
            return o;
        };
        // ==== marquee hand props ==== the `_prop` recipes' held props (phone, camera, cup, bottle, can, pen, crowbar, bolt cutter, horn) are
        // skinned to the skater rig's prop joint RIGHT_PROP, a root joint bound at the origin that the pros' own clips place in model
        // space; Skate 3's skater has no such joint (its props sat on the floor). They ride the right hand with the grip TU3's clips
        // give that joint in the hand's frame, read with `skate3_clip_bank_list PedestrianSkeletonPres.abin --hold PEDESTRIAN_RIG_TPOSE
        // RIGHTHAND RIGHTHANDPROP <clip>` (first frame, the prop channel taken as a model-space placement as the sign-up characters do,
        // research/CHALLENGE_SIGNUP_CHARACTERS.md 4): the cameras PHOT_STAND_IDLE_N_0_CYC's (Attiba's / Reda's two-hand hold), the
        // rest IP_WNDR_STNDWHORN_IDLE1_0_CYC's (Seb's one-hand horn). Columns x, y, z, translation (m).
        static constexpr std::array<float, 16> camera_grip{0.4247f, -0.9038f, -0.0458f, 0.f, 0.6996f, 0.3649f, -0.6111f, 0.f,
                                                           0.5693f, 0.2294f, 0.7875f, 0.f, 0.1033f, -0.0081f, 0.0083f, 1.f};
        static constexpr std::array<float, 16> hand_grip{0.1701f, -0.9293f, -0.3383f, 0.f, 0.3693f, 0.3756f, -0.8520f, 0.f,
                                                         0.9157f, 0.0184f, 0.4084f, 0.f, 0.0782f, -0.0069f, -0.0064f, 1.f};
        const bool camera = name.find("camera") != std::string::npos;
        std::vector<std::optional<std::array<float, 16>>> theirs(skin.joint_names.size()); // Skate 3's inverse bind of each joint (the target)
        std::vector<std::array<float, 16>> move(skin.joint_names.size());                // a joint's bind-space move: B_j * IBc_j
        std::size_t moved_joints = 0, prop_joints = 0;
        for (std::size_t j = 0; j < skin.joint_names.size() && j < skin.inverse_bind.size(); ++j) {
            std::string n = skin.joint_names[j];
            for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (const auto it = female.find(n); it != female.end()) {
                theirs[j] = it->second;
                move[j] = multiply(inverse(it->second), skin.inverse_bind[j]);
                ++moved_joints;
            } else if (const auto hand = female.find("RIGHTHAND"); n == "RIGHT_PROP" && hand != female.end()) {
                theirs[j] = hand->second;
                move[j] = multiply(inverse(hand->second), multiply(camera ? camera_grip : hand_grip, skin.inverse_bind[j]));
                skin.joint_names[j] = "RightHand"; // (the joint table merges names case-insensitively: a part with its own RightHand shares it)
                ++moved_joints, ++prop_joints;
            }
        }
        if (!moved_joints || skin.joints.size() != g.model.vertices.size() || skin.weights.size() != g.model.vertices.size()) return;
        if (rigid_head) { // every point on the Head joint, moved by its bind move alone
            std::size_t head = skin.joint_names.size();
            for (std::size_t j = 0; j < skin.joint_names.size(); ++j) {
                std::string n = skin.joint_names[j];
                for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (n == "HEAD" && theirs[j]) head = j;
            }
            if (head < skin.joint_names.size())
                for (std::size_t v = 0; v < g.model.vertices.size(); ++v) {
                    const auto h = static_cast<std::uint8_t>(head);
                    skin.joints[v] = {h, h, h, h};
                    skin.weights[v] = {1.f, 0.f, 0.f, 0.f};
                }
            else std::cout << "CAS marquee " << name << ": no Head joint, moved by its own joints\n";
        }
        const auto turn = [](const std::array<float, 16>& m, const std::array<float, 3>& d) { // a direction (no translation)
            return std::array<float, 3>{m[0] * d[0] + m[4] * d[1] + m[8] * d[2], m[1] * d[0] + m[5] * d[1] + m[9] * d[2], m[2] * d[0] + m[6] * d[1] + m[10] * d[2]};
        };
        for (std::size_t v = 0; v < g.model.vertices.size(); ++v) {
            auto& vertex = g.model.vertices[v];
            const std::array<float, 3> p{vertex.position[0], vertex.position[1], vertex.position[2]};
            // the authored frame (cas_part_geometry.cpp: normal = T, decal_uv = B.xy, the tangent_frame bytes B.z) turns with the point
            float bz = 0.f;
            std::memcpy(&bz, vertex.tangent_frame, sizeof bz);
            const std::array<float, 3> t{vertex.normal[0], vertex.normal[1], vertex.normal[2]}, b{vertex.decal_uv[0], vertex.decal_uv[1], bz};
            std::array<float, 3> sum{}, ts{}, bs{};
            float total = 0.f;
            for (int k = 0; k < 4; ++k) {
                const float w = skin.weights[v][static_cast<std::size_t>(k)];
                const auto j = skin.joints[v][static_cast<std::size_t>(k)];
                if (w <= 0.f || j >= skin.joint_names.size()) continue;
                const auto q = theirs[j] ? apply(move[j], p) : p;
                const auto tq = theirs[j] ? turn(move[j], t) : t, bq = theirs[j] ? turn(move[j], b) : b;
                for (std::size_t a = 0; a < 3; ++a) sum[a] += w * q[a], ts[a] += w * tq[a], bs[a] += w * bq[a];
                total += w;
            }
            if (total <= 0.f) continue;
            const auto length = [](const std::array<float, 3>& d) { return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); };
            const float tl = length(t), bl = length(b), tsl = length(ts), bsl = length(bs);
            for (std::size_t a = 0; a < 3; ++a) {
                vertex.position[a] = sum[a] / total;
                if (tsl > 1e-6f) vertex.normal[a] = ts[a] * tl / tsl; // (the authored lengths kept)
            }
            if (bsl > 1e-6f) {
                vertex.decal_uv[0] = bs[0] * bl / bsl, vertex.decal_uv[1] = bs[1] * bl / bsl;
                bz = bs[2] * bl / bsl;
                std::memcpy(vertex.tangent_frame, &bz, sizeof bz);
            }
        }
        for (std::size_t j = 0; j < skin.joint_names.size(); ++j)
            if (theirs[j]) skin.inverse_bind[j] = *theirs[j];
        std::cout << "CAS marquee " << name << ": moved onto Skate 3's " << (female_skater ? "female" : "male") << " skeleton (" << moved_joints << " of "
                  << skin.joint_names.size() << " joints" << (prop_joints ? camera ? "; in the right hand, the camera grip" : "; in the right hand" : "") << ")\n";
    }
    std::map<std::string, std::pair<Geometry, std::string>> arm_body_; // ==== foreign cosmetics ==== by gender + arm type: the part, its name
    // ==== foreign cosmetics ==== Skate 3's arms of that gender and ArmModelType (the arms a top's ArmModelRequired asks for: the sleeve
    // must cover their top); nullptr without one
    const assets::CasPartGeometry* arm_body(bool female, const std::string& type, std::string* name = nullptr) {
        if (type.empty()) return nullptr;
        std::lock_guard reference(reference_mutex_);
        const std::string key = (female ? "f " : "m ") + type;
        if (const auto it = arm_body_.find(key); it != arm_body_.end()) { if (name) *name = it->second.second; return it->second.first.get(); }
        Geometry found;
        std::string found_name;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "Arm" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            if ((m.attribute("Gender") == "female") != female || m.attribute("ArmModelType") != type) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Arm"));
                found_name = m.name;
                break;
            } catch (const std::exception& e) { std::cout << "CAS arms " << m.name << " not read: " << e.what() << '\n'; }
        }
        arm_body_[key] = {found, found_name};
        if (name) *name = found_name;
        return found.get();
    }
    std::array<Geometry, 2> pants_body_{};           // ==== foreign cosmetics ==== a pair of Skate 3's long pants with body-shape targets
    std::array<bool, 2> pants_tried_{};
    std::array<std::string, 2> pants_name_{};
    // ==== foreign cosmetics ==== a pair of Skate 3's long pants (no leg skin needed) of that gender that carries fat / thin targets, jeans first:
    // the body shape a Skate 1 pants / belt takes (transfer_morphs); nullptr without one
    const assets::CasPartGeometry* pants_body(bool female, std::string* name = nullptr) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (pants_tried_[k]) { if (name) *name = pants_name_[k]; return pants_body_[k].get(); }
        pants_tried_[k] = true;
        Geometry found;
        std::string found_name;
        for (const bool jeans_only : {true, false}) {
            for (const auto& [id, m] : cdb()->models) {
                if (m.slot != "Pants" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
                if ((m.attribute("Gender") == "female") != female || !m.attribute("LegModelRequired").empty()) continue;
                if (jeans_only && m.name.find("jean") == std::string::npos) continue;
                try {
                    auto g = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "Pants"));
                    if (g->morphs.empty()) continue;
                    found = g;
                    found_name = m.name;
                    break;
                } catch (const std::exception&) {}
            }
            if (found) break;
        }
        pants_body_[k] = found;
        pants_name_[k] = found_name;
        if (name) *name = found_name;
        return found.get();
    }
    // ==== collars ==== a part's triangles whose highest point is between those heights (bind pose)
    static assets::CasPartGeometry part_between(assets::CasPartGeometry part, float low, float high) {
        const auto& v = part.model.vertices;
        std::vector<std::uint32_t> kept;
        for (std::size_t t = 0; t + 2 < part.model.indices.size(); t += 3) {
            const auto* i = &part.model.indices[t];
            if (const float y = std::max({v[i[0]].position[1], v[i[1]].position[1], v[i[2]].position[1]}); y > low && y < high) kept.insert(kept.end(), i, i + 3);
        }
        part.model.indices = std::move(kept);
        return part;
    }
    // ==== collars ==== what a Skate 1 top (they are all men's) is fitted by: Skate 3's long-sleeve tee, for how a loose top swells with Body Shape
    // (nullptr without it), and the hips of every pair of Skate 3's men's trousers, what its hem hangs over
    // ==== sleeves ==== and Skate 1's own arms from the shoulder down, what its sleeves are made over
    struct Skate1TopBody { Geometry tee, arms; std::vector<Geometry> trousers; };
    std::optional<Skate1TopBody> skate1_top_body_;
    const Skate1TopBody& skate1_top_body() {
        std::lock_guard reference(reference_mutex_);
        if (skate1_top_body_) return *skate1_top_body_;
        auto& found = skate1_top_body_.emplace();
        for (const auto id : cdb()->model_order) {
            const auto m = cdb()->models.find(id);
            if (m == cdb()->models.end() || m->second.attribute("Gender") == "female") continue;
            if (!found.arms && m->second.slot == "Arm" && m->second.attribute("ArmModelType") == "shoulder" && assets::foreign_model_source(id) == assets::CosmeticSource::skate1) // ==== sleeves ====
                try { found.arms = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m->second)), "Arm"));
                } catch (const std::exception& e) { std::cout << "CAS " << m->second.name << " not read: " << e.what() << '\n'; }
            if (assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            const bool tee = m->second.slot == "OuterTorso" && m->second.name == "longsleeve_tshirt_low_hem_male";
            if (!tee && m->second.slot != "Pants") continue;
            try {
                auto g = assets::read_cas_part_geometry(read(assets::cas_model_path(m->second)), m->second.slot);
                if (tee) found.tee = std::make_shared<assets::CasPartGeometry>(std::move(g));
                else found.trousers.push_back(std::make_shared<assets::CasPartGeometry>(part_between(std::move(g), 0.75f, 9.f)));
            } catch (const std::exception& e) { std::cout << "CAS " << m->second.name << " not read: " << e.what() << '\n'; }
        }
        return found;
    }
    std::map<std::pair<int, bool>, Geometry> bare_torso_body_; // ==== foreign cosmetics ==== by game + gender
    // ==== foreign cosmetics ==== a game's bare torso of that gender, arms included (arms_female_wholetorso_female / male_arms_wholetorso_male:
    // the body its tops were made over, assets::retarget_garment); nullptr without one
    const assets::CasPartGeometry* bare_torso_body(assets::CosmeticSource source, bool female) {
        std::lock_guard reference(reference_mutex_);
        const std::pair<int, bool> key{static_cast<int>(source), female};
        if (const auto it = bare_torso_body_.find(key); it != bare_torso_body_.end()) return it->second.get();
        Geometry found;
        for (const auto id : cdb()->model_order) {
            const auto m = cdb()->models.find(id);
            if (m == cdb()->models.end() || m->second.slot != "OuterTorso" || assets::foreign_model_source(id) != source) continue;
            if ((m->second.attribute("Gender") == "female") != female || m->second.name.find("wholetorso") == std::string::npos) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m->second)), "OuterTorso"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS bare torso " << m->second.name << " not read: " << e.what() << '\n'; }
        }
        bare_torso_body_[key] = found;
        return found.get();
    }
    // ==== foreign cosmetics ==== Skate 3's InnerTorso part of that gender (the body a Skate 2 / Skate 1 top is kept outside); nullptr without one
    const assets::CasPartGeometry* undershirt_body(bool female) {
        const std::size_t k = female ? 1 : 0;
        std::lock_guard reference(reference_mutex_);
        if (undershirt_tried_[k]) return undershirt_body_[k].get();
        undershirt_tried_[k] = true;
        Geometry found;
        for (const auto& [id, m] : cdb()->models) {
            if (m.slot != "InnerTorso" || assets::foreign_model_source(id) != assets::CosmeticSource::skate3) continue;
            if ((m.attribute("Gender") == "female") != female) continue;
            try {
                found = std::make_shared<assets::CasPartGeometry>(assets::read_cas_part_geometry(read(assets::cas_model_path(m)), "InnerTorso"));
                break;
            } catch (const std::exception& e) { std::cout << "CAS undershirt body " << m.name << " not read: " << e.what() << '\n'; }
        }
        undershirt_body_[k] = found;
        return found.get();
    }
    std::atomic<bool> newer_waits_ = false; // ==== item scrolling ==== pending_ holds a request (the worker's outdated() asks)
    std::uint64_t job_revision_ = 0;
    std::optional<Request> pending_;
    bool pending_follows_ = false, repainting_ = false; // ==== tattoos ==== pending_ only follows the shape on show; the running job is a repaint
    std::mutex shown_mutex_;
    std::optional<assets::SkaterModel> shown_;
    std::vector<Geometry> shown_parts_;
    std::string shown_key_;
    std::optional<Request> shown_request_;
    std::future<Built> job_; // (last: its destructor waits for the worker, which uses the members above)
};

} // namespace skate3::viewer::host
