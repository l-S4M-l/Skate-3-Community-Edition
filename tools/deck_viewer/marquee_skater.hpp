#pragma once
// ==== Free Play characters ==== a marquee skater (the pros, Cuz / Seb / Shingo and the other unlockable characters) built from the
// game's data/content/marquee.big at run time, the way TU3 builds a character from its components and the way Edit Skater already
// builds the player (cas_live_skater.hpp):
//   - the recipe data/content/recipe/marquee/<recipe>.xml ("Skate Character Recipe v6.0", the cas_db schema: <mat> variants with
//     their channel textures, <comp> parts with their LOD 0 model and material variant) read by assets::parse_cas_db;
//   - each part's model data/content/marquee/model/<recipe>/<Slot>/0x<arena>.rx2 (assets::read_cas_part_geometry) and its textures
//     data/content/marquee/texture/0x<id>.rx2 (assets::decode_cas_texture);
//   - each part's native bank from its RX2's character.<variant> (VLT material_character effect + m_params) and its own textures
//     (assets::build_cas_part_material), so a pro's skin, trousers and shoes are his own, not the default skater's slot maps.
// Replaces the converted private/npcs/pros_f bundles and the private/npcs/native-inputs material sidecars (tools/cas/
// convert_fingers.py, export_pro_materials.py). The result is a runtime cache (AGENTS.md: caches built from the retail files at run
// time are fine): <dir>/<recipe>.s3skater + .native.s3matx + an empty .materials.s3matx, rebuilt when marquee.big changes.
// ==== Skate 1 / 2 pros ==== (assets/foreign_pros.hpp) a recipe of theirs ("s2_mike_carroll", "s1_ip_eric") is built the same way from that
// game's own marquee.big, its maps and joints put in Skate 3's terms (research/SKATE1_SKATE2_PROS.md).
// PROVISIONAL: modulate colours white (no recipe colour record recovered; tools/cas/export_pro_materials.py did the same); no CAS
// morphs (a marquee part's morph targets are not applied; TU3's CASMorph runs on Create-A-Skater records).
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/bc_encode.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/foreign_pros.hpp"
#include "skate3/assets/ropa.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/skater_model.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <span>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace skate3::viewer::host {

struct MarqueeSkater {
    assets::SkaterModel model;                    // the composed skater (S3SKTR06), board parts left out
    std::vector<assets::MaterialMap> maps;        // the native banks of every part, Retail_<slot> (board parts too)
    std::vector<assets::CasPartGeometry> board;   // the SkateBoard / SkateTruck / SkateWheel parts as the recipe has them
    std::vector<std::pair<std::string, assets::SkateTexture>> board_albedo; // Retail_<slot> -> its diffuse (approximate path)
    std::size_t parts = 0, banks = 0;
    std::vector<std::string> notes;               // a part / channel that fell back
};

// The seven board bodies in the physical skater's order (the stock retail board's, tools/cas/export_pro_boards.py bindings).
inline constexpr std::array<const char*, 7> kMarqueeBoardBones{"right_wheelfront", "left_wheelfront", "right_wheelback", "left_wheelback",
                                                              "truck_front", "truck_back", "skateboard_root"};

// A marquee board (the recipe's SkateBoard part: deck, trucks and wheels in one mesh on seven named RX2 bones, with authored blends
// between them) as the viewer's weighted articulated board (S3SKTR09): positions and bind frames relative to skateboard_root, each
// vertex's four RX2 weights on the seven bodies (rigid_bodies = the heaviest, compatibility only), the stock board's four physics
// settings (tilt scalar / max / wobble, displacement max: global, not per character). Throws when a vertex leans on another bone.
inline assets::SkaterModel marquee_board_model(std::span<const assets::CasPartGeometry> parts,
                                               std::span<const std::pair<std::string, assets::SkateTexture>> albedo,
                                               const std::array<float, 4>& settings) {
    const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    const auto invert = [](const std::array<float, 16>& m) { // affine (rotation + translation), column-major
        std::array<float, 16> r{};
        for (unsigned c = 0; c < 3; ++c) for (unsigned k = 0; k < 3; ++k) r[c * 4 + k] = m[k * 4 + c];
        for (unsigned k = 0; k < 3; ++k) r[12 + k] = -(r[k] * m[12] + r[4 + k] * m[13] + r[8 + k] * m[14]);
        r[15] = 1.f;
        return r;
    };
    assets::SkaterModel out;
    out.native_frames = true;
    auto& rig = out.board_rig.emplace();
    rig.settings = settings;
    std::array<bool, 7> have{};
    std::optional<std::array<float, 3>> root;
    for (const auto& g : parts) // skateboard_root's bind position: the origin of every board frame
        if (g.model.skin) for (std::size_t j = 0; j < g.model.skin->joint_names.size(); ++j)
            if (lower(g.model.skin->joint_names[j]) == "skateboard_root" && !root) {
                const auto b = invert(g.model.skin->inverse_bind[j]);
                root = std::array<float, 3>{b[12], b[13], b[14]};
            }
    if (!root) throw std::runtime_error("marquee board: no skateboard_root bone");
    for (const auto& g : parts) // the root's frame first: a body the board has no bone for falls back to it below
        if (g.model.skin) for (std::size_t j = 0; j < g.model.skin->joint_names.size(); ++j)
            if (lower(g.model.skin->joint_names[j]) == "skateboard_root") { auto b = invert(g.model.skin->inverse_bind[j]); for (unsigned a = 0; a < 3; ++a) b[12 + a] -= (*root)[a]; rig.bind[6] = b; }
    auto& skin = out.skin.emplace();
    for (const auto* n : kMarqueeBoardBones) { skin.joint_names.emplace_back(n); skin.joint_parents.push_back(-1); }
    for (const auto& g : parts) {
        if (!g.model.skin) throw std::runtime_error("marquee board: " + g.slot + " has no RX2 skin");
        const auto& s = *g.model.skin;
        std::vector<int> body(s.joint_names.size(), -1);
        for (std::size_t j = 0; j < s.joint_names.size(); ++j)
            for (std::size_t k = 0; k < kMarqueeBoardBones.size(); ++k)
                if (lower(s.joint_names[j]) == kMarqueeBoardBones[k]) {
                    body[j] = static_cast<int>(k);
                    if (!have[k]) { auto b = invert(s.inverse_bind[j]); for (unsigned a = 0; a < 3; ++a) b[12 + a] -= (*root)[a]; rig.bind[k] = b; have[k] = true; }
                }
        out.materials.push_back({"Retail_" + g.slot, 0, 0, .5f});
        out.materials.back().native_frame = true;
        for (const auto& [name, texture] : albedo)
            if (name == "Retail_" + g.slot && texture.width) { out.textures.push_back(texture); out.materials.back().albedo = static_cast<std::uint32_t>(out.textures.size()); }
        const auto base = static_cast<std::uint32_t>(out.vertices.size());
        for (std::size_t i = 0; i < g.model.vertices.size(); ++i) {
            auto v = g.model.vertices[i];
            for (unsigned a = 0; a < 3; ++a) v.position[a] -= (*root)[a];
            v.material = static_cast<std::uint32_t>(out.materials.size());
            out.vertices.push_back(v);
            std::array<std::uint8_t, 4> joints{};
            std::array<float, 4> weights{};
            float sum = 0.f, best = -1.f;
            std::uint8_t owner = 6;
            for (unsigned k = 0; k < 4; ++k) {
                const float w = s.weights[i][k];
                if (w <= 0.f) continue;
                const int b = body[s.joints[i][k]];
                if (b < 0) throw std::runtime_error("marquee board: a vertex leans on " + s.joint_names[s.joints[i][k]]);
                joints[k] = static_cast<std::uint8_t>(b);
                weights[k] = w;
                sum += w;
                if (w > best) { best = w; owner = static_cast<std::uint8_t>(b); }
            }
            if (!(sum > 0.f)) throw std::runtime_error("marquee board: a vertex without weights");
            for (auto& w : weights) w /= sum;
            skin.joints.push_back(joints);
            skin.weights.push_back(weights);
            out.rigid_bodies.push_back(owner);
        }
        for (const auto i : g.model.indices) out.indices.push_back(i + base);
    }
    // A one-piece board (the Deerman's: only Skateboard_Root) has no truck / wheel bones: those bodies take the root frame (no
    // vertex is on them, so nothing is drawn with it).
    for (std::size_t k = 0; k + 1 < have.size(); ++k)
        if (!have[k]) rig.bind[k] = rig.bind[6];
    return out;
}

// S3SKTR09 (assets/src/skater_model.cpp's weighted board): header, vertices, indices, materials, textures, rigid bodies, the rig
// (seven binds, four settings), then the seven-joint skin (names, parents) and each vertex's four joints and weights.
inline void save_marquee_board(const assets::SkaterModel& m, const std::filesystem::path& path) {
    if (!m.board_rig || !m.skin || m.skin->joint_names.size() != 7 || m.rigid_bodies.size() != m.vertices.size() ||
        m.skin->joints.size() != m.vertices.size() || m.skin->weights.size() != m.vertices.size())
        throw std::runtime_error("S3SKTR09: incomplete weighted board");
    skate3::io::ofstream out(path, std::ios::binary);
    const auto bytes = [&](const void* p, std::size_t n) { out.write(static_cast<const char*>(p), static_cast<std::streamsize>(n)); };
    const auto scalar = [&](auto v) { bytes(&v, sizeof v); };
    const auto string = [&](const std::string& s) { scalar(static_cast<std::uint16_t>(s.size())); bytes(s.data(), s.size()); };
    bytes("S3SKTR09", 8);
    for (const auto n : {m.vertices.size(), m.indices.size(), m.materials.size(), m.textures.size()}) scalar(static_cast<std::uint32_t>(n));
    bytes(m.vertices.data(), m.vertices.size() * sizeof(assets::SkateVertex));
    bytes(m.indices.data(), m.indices.size() * 4);
    for (const auto& mat : m.materials) string(mat.name), scalar(mat.albedo), scalar(mat.alpha_mode), scalar(mat.alpha_cutoff);
    for (const auto& t : m.textures) string(t.name), scalar(t.width), scalar(t.height), scalar(static_cast<std::uint32_t>(t.rgba.size())), bytes(t.rgba.data(), t.rgba.size());
    bytes(m.rigid_bodies.data(), m.rigid_bodies.size());
    for (const auto& b : m.board_rig->bind) bytes(b.data(), b.size() * 4);
    bytes(m.board_rig->settings.data(), m.board_rig->settings.size() * 4);
    scalar(static_cast<std::uint32_t>(m.skin->joint_names.size()));
    for (std::size_t j = 0; j < m.skin->joint_names.size(); ++j) string(m.skin->joint_names[j]), scalar(m.skin->joint_parents[j]);
    for (std::size_t i = 0; i < m.vertices.size(); ++i) bytes(m.skin->joints[i].data(), 4), bytes(m.skin->weights[i].data(), 16);
    if (!out) throw std::runtime_error("S3SKTR09: cannot write " + path.string());
}

inline bool marquee_board_slot(std::string_view s) { return s == "SkateBoard" || s == "SkateTruck" || s == "SkateWheel"; }

inline std::string marquee_id_path(std::string_view folder, std::uint64_t id) {
    char hex[24];
    std::snprintf(hex, sizeof hex, "0x%016llx", static_cast<unsigned long long>(id));
    return std::string(folder) + hex + ".rx2";
}

// ==== Skate 1 / 2 pros ==== Skate 3's inverse bind of each joint (upper-case name), from the parts of its own Mike Carroll: every pro of
// Skate 3 binds the body's joints alike, and each has every joint a Skate 1 character uses (measured over all 72 and 44).
inline std::unordered_map<std::string, std::array<float, 16>> skate3_marquee_binds(const assets::BigArchive& skate3) {
    const std::string name = "mike_carroll";
    const auto* recipe = skate3.find("data/content/recipe/marquee/" + name + ".xml");
    if (!recipe) throw std::runtime_error("Skate 3's marquee.big has no " + name + " to take the joints from");
    const auto xml = skate3.read(*recipe);
    const auto db = assets::parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
    std::unordered_map<std::string, std::array<float, 16>> out;
    for (const auto asset : db.model_order) {
        const auto& m = db.models.at(asset);
        const auto* part = m.lod0_arena && !marquee_board_slot(m.slot) ? skate3.find(marquee_id_path("data/content/marquee/model/" + name + "/" + m.slot + "/", m.lod0_arena)) : nullptr;
        if (!part) continue;
        const auto skin = assets::read_rx2_model_skin(skate3.read(*part));
        for (std::size_t j = 0; j < skin.bones.size(); ++j) {
            auto joint = skin.bones[j];
            for (auto& c : joint) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            out.emplace(std::move(joint), skin.inverse_bind[j]);
        }
    }
    return out;
}

// The recipe built in memory. Throws when the recipe is missing or no part can be read. `category`: the recipe folder and content
// root, "marquee" (marquee.big) or "livingworld" (livingworld.big: pedestrians and the cutscene props, zprop_*; TU3
// Character::GetRecipeFileName 82C21F40 builds data/content/recipe/<category>/<name>, the same composite-asset layout).
// ==== Skate 1 / 2 pros ==== `marquee`: his own game's archive, `skate3`: Skate 3's marquee.big (a Skate 1 pro's joints).
inline MarqueeSkater build_marquee_skater(const assets::BigArchive& marquee, std::string_view recipe, const assets::CasBankContext& banks,
                                          std::string_view category = "marquee", const assets::BigArchive* skate3 = nullptr) {
    const std::string root = "data/content/" + std::string(category) + "/";
    const auto* pro = category == "marquee" ? assets::find_foreign_pro(recipe) : nullptr;
    const bool skate1 = pro && pro->game() == assets::CosmeticSource::skate1;
    if (pro) recipe = pro->source_recipe();
    if (skate1 && !skate3) throw std::runtime_error("no Skate 3 marquee.big to take a Skate 1 pro's joints from");
    const auto binds = skate1 ? skate3_marquee_binds(*skate3) : std::unordered_map<std::string, std::array<float, 16>>{};
    // his game's cloth effects, as its items in Edit Skater have them (nullptr: rigid clothes)
    const auto sources = pro ? assets::cas_sources() : nullptr;
    const assets::ForeignCas* own_game = nullptr;
    if (sources) for (const auto& f : sources->foreign) if (f.marquee && f.source == pro->game()) own_game = &f;
    const auto read = [&](const std::string& path) {
        const auto* entry = marquee.find(path);
        if (!entry) throw std::runtime_error(std::string(category) + ".big has no " + path);
        return marquee.read(*entry);
    };
    const auto xml = read("data/content/recipe/" + std::string(category) + "/" + std::string(recipe) + ".xml");
    const auto db = assets::parse_cas_db(std::string_view(reinterpret_cast<const char*>(xml.data()), xml.size()));
    MarqueeSkater out;
    std::vector<assets::CasPartGeometry> parts;
    std::vector<std::uint8_t> ropa; // ==== cloth / hair ==== per part: its material is a *_ropa effect (TU3 InitCloth)
    std::vector<std::pair<std::string, assets::SkateTexture>> albedo;
    std::vector<std::string> masked; // Retail_<slot> whose material binds an alpha map: MASK at 0.5 (as CasLiveSkater)
    std::vector<std::pair<std::string, std::string>> types; // ==== living world ==== Retail_<slot> -> its recipe material type
    std::vector<std::string> slots; // ==== Skate 1 / 2 pros ==== the slot names taken
    auto order = db.model_order;     // slot-name order, as Edit Skater composes (the joint table follows it)
    std::stable_sort(order.begin(), order.end(), [&](std::uint64_t a, std::uint64_t b) { return db.models.at(a).slot < db.models.at(b).slot; });
    for (const auto asset : order) {
        const auto& model = db.models.at(asset);
        if (!model.lod0_arena) continue;
        const std::string folder = root + "model/" + std::string(recipe) + "/" + model.slot + "/";
        std::vector<std::uint8_t> rx2;
        try { rx2 = read(marquee_id_path(folder, model.lod0_arena)); }
        catch (const std::exception& e) { out.notes.push_back(model.slot + ": " + e.what()); continue; }
        // ==== classic worlds ==== a part of several meshes (a Skate 1 car body: two) is read mesh by mesh, each its own part
        // ("<Slot>_<n>" after the first) with the n-th <matinst>'s first material (the last <matinst>'s when it has fewer)
        // (==== Skate 1 / 2 pros ==== and a Skate 1 pro's outfit: the clothes, and the bare arms and neck in them)
        const std::size_t meshes = category == "marquee" && !skate1 ? 1 : std::max<std::size_t>(1, assets::cas_part_mesh_count(rx2));
        for (std::size_t mesh = 0; mesh < meshes; ++mesh) {
        auto m = model;
        const assets::CasDbMaterial* material = nullptr;
        const auto& loop = m.material_loops; // one per <matinst>: mesh n takes the n-th
        if (!loop.empty() && !loop[std::min(mesh, loop.size() - 1)].empty())
            if (const auto it = db.materials.find(loop[std::min(mesh, loop.size() - 1)].front()); it != db.materials.end()) material = &it->second;
        bool hair = false, skin = false;
        if (pro) { // (his slots in Skate 3's words, each once: a part's maps go by its slot's name)
            const auto has = [&](std::string_view channel) { return material && std::any_of(material->textures.begin(), material->textures.end(), [&](const auto& t) { return t.first == channel; }); };
            if (skate1 && m.slot == "Equipment") m.slot = "SkateBoard"; // (Skate 1's props are the skateboard alone)
            hair = skate1 && m.slot == "Hair" && has("transparency");
            if (skate1 && m.slot == "Hair" && !hair) m.slot = "Hat"; // a cap among the hair: it has a colour picture and no cut-out
            if (m.slot == "Hat" && m.name.find("wristband") != std::string::npos) m.slot = "WristItem"; // (Skate 2's Cole; a hat is drawn on its own)
            skin = material && !marquee_board_slot(m.slot) && (material->shader.find("skin") != std::string::npos || material->shader.find("Skin") != std::string::npos);
            const auto slot = m.slot;
            for (int n = 1; std::find(slots.begin(), slots.end(), m.slot) != slots.end(); ++n) m.slot = slot + "_" + std::to_string(n);
            slots.push_back(m.slot);
        } else if (mesh) m.slot += "_" + std::to_string(mesh);
        assets::CasPartGeometry g;
        try { g = assets::read_cas_part_geometry(rx2, hair ? std::string_view("Hair") : std::string_view(m.slot), false, meshes > 1 ? std::optional<std::size_t>(mesh) : std::nullopt); }
        catch (const std::exception& e) { out.notes.push_back(m.slot + ": " + e.what()); continue; }
        g.morphs.clear();
        bool cloth = material && material->shader.size() > 5 && material->shader.ends_with("_ropa");
        if (pro) {
            g.slot = m.slot;
            for (auto& mat : g.model.materials) mat.name = "Retail_" + m.slot;
            if (hair) g.shader_variant = "default_hair"; // the programs Skate 3's own pros are drawn with
            else if (skate1 && skin) g.shader_variant = "default_skin";
            else if (!skate1 && m.slot == "SkateBoard") g.shader_variant = "default_skateboard"; // (Skate 2 draws the same material as skin)
            // Skate 1's skeleton stands otherwise in the same body (its twist and right hand joints turned half round, the shoulders 3 cm
            // lower): the mesh stays as it is and hangs on Skate 3's joints
            for (std::size_t j = 0; skate1 && !marquee_board_slot(m.slot) && j < g.model.skin->joint_names.size(); ++j) {
                auto joint = g.model.skin->joint_names[j];
                for (auto& c : joint) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (const auto bind = binds.find(joint); bind != binds.end()) g.model.skin->inverse_bind[j] = bind->second;
                else out.notes.push_back(m.slot + ": Skate 3 has no joint " + joint);
            }
            // his cloth is his own game's (ropa2.big): a part whose effect is not there stays rigid, never on Skate 3's of the same id
            cloth = cloth || (material && material->shader.find("ROPA") != std::string::npos);
            if (cloth && own_game) assets::marquee_cloth_key(*own_game, rx2, g);
            cloth = cloth && own_game && own_game->cloth_keys.contains(g.model_key);
        }
        if (material) types.emplace_back("Retail_" + m.slot, material->shader);
        if (material) {
            assets::CasPartMaterialInput in;
            in.slot = m.slot;
            in.shader_variant = g.shader_variant;
            const assets::SkateTexture* diffuse = nullptr;
            for (const auto& [channel, id] : material->textures) {
                if (channel != "diffuse" && channel != "normal" && channel != "specular" && channel != "alpha" && channel != "decal" && channel != "decal2" &&
                    !(hair && channel == "transparency")) continue;
                const auto* entry = marquee.find(marquee_id_path(root + "texture/", id));
                if (!entry) { out.notes.push_back(m.slot + " " + channel + ": texture not in " + std::string(category) + ".big"); continue; }
                in.textures.emplace_back(channel, assets::decode_cas_texture(marquee.read(*entry), "Retail_" + m.slot + "_" + channel));
                if (channel == "alpha") masked.push_back("Retail_" + m.slot);
            }
            if (pro) { // ==== Skate 1 / 2 pros ==== his maps in Skate 3's terms (foreign_cosmetics.hpp)
                if (skate1) assets::skate1_maps_to_skate3(in.textures, hair ? assets::Skate1Maps::hair : skin ? assets::Skate1Maps::skin : assets::Skate1Maps::cloth, true);
                else if (skin && g.shader_variant == "default_skin") assets::skate2_skin_to_skate3(in.textures);
                if (hair) {
                    masked.push_back("Retail_" + m.slot);
                    for (auto& [channel, texture] : in.textures) if (channel == "diffuse") assets::paint_skate1_hair(texture, g, assets::skate1_hair_tints(rx2));
                }
                assets::fill_missing_maps(in, banks);
            }
            for (const auto& [channel, texture] : in.textures) if (channel == "diffuse") diffuse = &texture;
            auto& base_colour = marquee_board_slot(m.slot) ? out.board_albedo : albedo;
            try {
                auto built = assets::build_cas_part_material(in, banks);
                out.maps.insert(out.maps.end(), built.maps.begin(), built.maps.end());
                // ==== Skate 1 / 2 pros ==== the approximate path's copy at Skate 3's size (a Skate 1 outfit is 1024 across, twice in memory)
                while (pro && built.albedo.width > 512 && built.albedo.height > 1) {
                    std::uint32_t w = 0, h = 0;
                    built.albedo.rgba = assets::bc::half(built.albedo.rgba.data(), built.albedo.width, built.albedo.height, w, h);
                    built.albedo.width = w, built.albedo.height = h;
                }
                base_colour.emplace_back("Retail_" + m.slot, std::move(built.albedo));
                ++out.banks;
            } catch (const std::exception& e) {
                out.notes.push_back(m.slot + ": " + e.what() + " (approximate shading)");
                if (diffuse) base_colour.emplace_back("Retail_" + m.slot, *diffuse); // the part's own diffuse, never white
            }
        } else out.notes.push_back(m.slot + ": no material variant");
        if (marquee_board_slot(m.slot)) out.board.push_back(std::move(g));
        else {
            parts.push_back(std::move(g));
            ropa.push_back(cloth);
        }
        }
    }
    if (parts.empty()) {
        std::string why; // each part's own reason
        for (const auto& n : out.notes) why += (why.empty() ? " (" : "; ") + n;
        throw std::runtime_error(std::string(category) + " recipe " + std::string(recipe) + ": no part model could be read" + (why.empty() ? "" : why + ")"));
    }
    std::vector<const assets::CasPartGeometry*> raw;
    for (const auto& p : parts) raw.push_back(&p);
    out.model = assets::compose_cas_skater(raw, assets::CasMorphValues{}, {}, ropa);
    out.parts = parts.size();
    // ==== Skate 1 / 2 pros ==== Skate 2's hair rig (Rattray's and Hsu's long hair) is not in Skate 3's skeleton: a joint with no ancestor
    // would stay where the physics skater is, so it rides on the head
    if (pro) {
        auto& skin = *out.model.skin;
        const auto head = std::find(skin.joint_names.begin(), skin.joint_names.end(), "Head");
        for (std::size_t j = 0; head != skin.joint_names.end() && j < skin.joint_names.size(); ++j)
            if (skin.joint_parents[j] < 0 && skin.joint_names[j].find("Hair") != std::string::npos)
                skin.joint_parents[j] = static_cast<std::int32_t>(head - skin.joint_names.begin());
    }
    for (auto& mat : out.model.materials)
        if (std::find(masked.begin(), masked.end(), mat.name) != masked.end()) { mat.alpha_mode = 1; mat.alpha_cutoff = .5f; }
    for (auto& [name, texture] : albedo) // the approximate path's base colour (the native path reads the banks)
        for (auto& mat : out.model.materials)
            if (mat.name == name && texture.width) { out.model.textures.push_back(texture); mat.albedo = static_cast<std::uint32_t>(out.model.textures.size()); }
    // ==== living world ==== a pedestrian / vehicle part carries its recipe material type in its name, "Retail_<Slot>:<type>" (the
    // converted bundles' "<Slot>:<type>", tools/livingworld/convert_peds.py), so the viewer colourises the clothes and paint
    // (debug_viewer: ":pedestrian_high_stamp", ":vehicle_chassis") and their banks still match; vehicle glass blends (alpha mode 2,
    // convert_vehicles.py: the glass diffuse is flat grey with opaque alpha). A marquee pro's names are unchanged.
    if (category != "marquee")
        for (const auto& [name, type] : types) {
            if (type.empty()) continue;
            for (auto& mat : out.model.materials)
                if (mat.name == name) { mat.name += ":" + type; if (type == "vehicle_glass") mat.alpha_mode = 2; }
            for (auto& map : out.maps)
                if (map.material == name) map.material += ":" + type;
        }
    return out;
}

// The cached skater for `recipe`: <dir>/<recipe>.s3skater (+ .native.s3matx, an empty .materials.s3matx so the shared default-part
// maps never land on it, .board.s3skater = his own board when the recipe has one and `board_settings` is given, and .key = what it
// was built from). Built when missing or when marquee.big changed. nullopt (logged) when the build fails. `banks` is only called
// when a build is needed. ==== Skate 1 / 2 pros ==== `skate3_big`: Skate 3's marquee.big, for one of theirs (`marquee_big` is his game's).
template <class Banks>
std::optional<std::filesystem::path> marquee_skater_cached(const std::string& recipe, const std::filesystem::path& marquee_big, Banks&& banks,
                                                           const std::filesystem::path& dir, const std::optional<std::array<float, 4>>& board_settings,
                                                           std::string_view category = "marquee", const std::filesystem::path& skate3_big = {}) {
    std::error_code ec;
    const auto model = dir / (recipe + ".s3skater");
    const auto base = (dir / recipe).string();
    std::ostringstream key;
    key << "marquee_skater 3\n" << std::filesystem::absolute(marquee_big, ec).string() << '\n' << skate3::io::file_size(marquee_big, ec) << '\n'
        << skate3::io::last_write_time(marquee_big, ec).time_since_epoch().count() << '\n' << (board_settings ? "board\n" : "no board\n");
    if (category != "marquee") key << category << " typed\n"; // (a marquee build's key is unchanged: its caches stay valid; typed: material names carry the recipe type)
    const auto* pro = category == "marquee" ? assets::find_foreign_pro(recipe) : nullptr;
    if (pro) key << "foreign pro 2\n";
    {
        skate3::io::ifstream in(base + ".key", std::ios::binary);
        std::stringstream had;
        had << in.rdbuf();
        if (in && had.str() == key.str() && skate3::io::exists(model, ec) && skate3::io::exists(base + ".native.s3matx", ec) &&
            skate3::io::exists(base + ".materials.s3matx", ec) && assets::ropa::cloth_sidecar_current(model)) // ==== cloth / hair ====
            return model;
    }
    try {
        const auto began = std::chrono::steady_clock::now();
        const assets::CasBankContext* context = banks();
        if (!context) throw std::runtime_error("no native bank inputs (db.big + shaders_final.big)");
        const assets::BigArchive big(marquee_big, !pro);
        std::optional<assets::BigArchive> skate3;
        if (pro && !skate3_big.empty()) skate3.emplace(skate3_big);
        const auto built = build_marquee_skater(big, recipe, *context, category, skate3 ? &*skate3 : nullptr);
        skate3::io::create_directories(dir, ec);
        assets::save_skater_model(built.model, model);
        assets::ropa::save_cloth_sidecar(built.model, model); // ==== cloth / hair ==== its ROPA parts (ropa.hpp)
        assets::save_material_maps(built.maps, base + ".native.s3matx");
        assets::save_material_maps({}, base + ".materials.s3matx");
        skate3::io::remove(base + ".board.s3skater", ec);
        std::string board = "no board";
        if (!built.board.empty() && board_settings) try {
            const auto b = marquee_board_model(built.board, built.board_albedo, *board_settings);
            save_marquee_board(b, base + ".board.s3skater");
            board = "board " + std::to_string(b.vertices.size()) + " vertices on 7 bodies";
        } catch (const std::exception& e) { board = std::string("board not built: ") + e.what(); skate3::io::remove(base + ".board.s3skater", ec); }
        skate3::io::ofstream(base + ".key", std::ios::binary) << key.str();
        std::cout << "MARQUEE_SKATER " << recipe << " built from " << marquee_big.string() << ": " << built.parts << " parts, "
                  << built.model.skin->joint_names.size() << " joints, " << built.banks << " native banks, " << board << " in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms";
        for (const auto& n : built.notes) std::cout << " | " << n;
        std::cout << '\n';
        return model;
    } catch (const std::exception& e) {
        std::cout << "MARQUEE_SKATER " << recipe << " not built: " << e.what() << '\n';
        return std::nullopt;
    }
}

} // namespace skate3::viewer::host
