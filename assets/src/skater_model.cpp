#include "skate3/assets/skater_model.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/io/long_path.hpp"
#include <fstream>
#include <limits>
#include <stdexcept>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <numeric>
#include <type_traits>

namespace skate3::assets {
namespace {
class Reader {
public:
    explicit Reader(const std::filesystem::path& path) : in_(path, std::ios::binary) {
        if (!in_) throw std::runtime_error("skater bundle: cannot open " + path.string());
        in_.seekg(0, std::ios::end);
        const auto end = in_.tellg();
        if (end < 0) throw std::runtime_error("skater bundle: cannot determine file size");
        remaining_ = static_cast<std::uint64_t>(end);
        in_.seekg(0, std::ios::beg);
    }
    void bytes(void* dst, std::size_t n) {
        if (n > remaining_) throw std::runtime_error("skater bundle: truncated input");
        in_.read(static_cast<char*>(dst), static_cast<std::streamsize>(n));
        if (!in_) throw std::runtime_error("skater bundle: read failed");
        remaining_ -= n;
    }
    template <class T> T scalar() {
        T v{};
        bytes(&v, sizeof v);
        return v;
    }
    std::string string() {
        const auto n = scalar<std::uint16_t>();
        std::string s(n, '\0');
        bytes(s.data(), s.size());
        return s;
    }
    std::uint64_t remaining() const { return remaining_; }
private:
    skate3::io::ifstream in_;
    std::uint64_t remaining_{};
};

template <class T> void limit_count(std::uint32_t count, std::uint64_t max_bytes, const char* label) {
    if (count > max_bytes / sizeof(T)) throw std::runtime_error(std::string("skater bundle: invalid ") + label + " count");
}
} // namespace

SkaterModel load_skater_model(const std::filesystem::path& path) {
    Reader r(path);
    char magic[8]{};
    r.bytes(magic, sizeof magic);
    const std::string_view version(magic, sizeof magic);
    // V6 is the retail RX2 skin (joint palette, inverse binds, finger bones); V7 is
    // the V3 rigid board with V5's authored full-float T/B vertex layout.
    const bool weighted_board = version == "S3SKTR09";
    const bool native_rigid = weighted_board || version == "S3SKTR10";
    const bool retail_skin = version == "S3SKTR06";
    const bool rig = native_rigid || version == "S3SKTR03" || version == "S3SKTR07";
    const bool native_frames = native_rigid || version == "S3SKTR05" || retail_skin || version == "S3SKTR07";
    const bool skinned = weighted_board || version == "S3SKTR04" || version == "S3SKTR05" || retail_skin;
    const bool rigid = rig || version == "S3SKTR02";
    if (!rigid && !skinned && version != "S3SKTR01") throw std::runtime_error("skater bundle: bad magic/version");
    const auto vertex_count = r.scalar<std::uint32_t>();
    const auto index_count = r.scalar<std::uint32_t>();
    const auto material_count = r.scalar<std::uint32_t>();
    const auto texture_count = r.scalar<std::uint32_t>();
    limit_count<SkateVertex>(vertex_count, r.remaining(), "vertex");
    SkaterModel out;
    out.native_frames=native_frames;
    out.vertices.resize(vertex_count);
    for (auto& v : out.vertices) r.bytes(&v, sizeof v);
    limit_count<std::uint32_t>(index_count, r.remaining(), "index");
    out.indices.resize(index_count);
    for (auto& i : out.indices) i = r.scalar<std::uint32_t>();
    if (material_count > 65535u) throw std::runtime_error("skater bundle: too many materials");
    out.materials.reserve(material_count);
    for (std::uint32_t i = 0; i < material_count; ++i) {
        SkaterMaterial m;
        m.name = r.string();
        m.albedo = r.scalar<std::uint32_t>();
        m.alpha_mode = r.scalar<std::uint32_t>();
        m.alpha_cutoff = r.scalar<float>();
        m.native_frame=native_frames;
        out.materials.push_back(std::move(m));
    }
    if (texture_count > 65535u) throw std::runtime_error("skater bundle: too many textures");
    out.textures.reserve(texture_count);
    for (std::uint32_t i = 0; i < texture_count; ++i) {
        SkateTexture t;
        t.name = r.string();
        t.width = r.scalar<std::uint32_t>();
        t.height = r.scalar<std::uint32_t>();
        const auto byte_count = r.scalar<std::uint32_t>();
        const auto pixels = static_cast<std::uint64_t>(t.width) * t.height;
        if (!t.width || !t.height || pixels > std::numeric_limits<std::uint32_t>::max() / 4u ||
            pixels * 4u != byte_count || byte_count > r.remaining())
            throw std::runtime_error("skater bundle: invalid texture dimensions");
        t.rgba.resize(byte_count);
        r.bytes(t.rgba.data(), t.rgba.size());
        out.textures.push_back(std::move(t));
    }
    if (rigid) {
        out.rigid_bodies.resize(vertex_count);
        r.bytes(out.rigid_bodies.data(), out.rigid_bodies.size());
        for (auto body : out.rigid_bodies)
            if (body >= 7) throw std::runtime_error("skater bundle: rigid body outside board");
    }
    if (rig) {
        auto& data = out.board_rig.emplace();
        for (auto& matrix : data.bind) for (auto& v : matrix) {
            v = r.scalar<float>();
            if (!std::isfinite(v)) throw std::runtime_error("skater bundle: non-finite bind matrix");
        }
        for (auto& v : data.settings) {
            v = r.scalar<float>();
            if (!std::isfinite(v) || v < 0.f) throw std::runtime_error("skater bundle: invalid pose setting");
        }
    }
    if (skinned) {
        auto& skin = out.skin.emplace();
        const auto joint_count = r.scalar<std::uint32_t>();
        if(weighted_board && joint_count!=7u)throw std::runtime_error("skater bundle: weighted board needs seven joints");
        if (!joint_count || joint_count > 256u) throw std::runtime_error("skater bundle: invalid joint count");
        for (std::uint32_t j = 0; j < joint_count; ++j) {
            skin.joint_names.push_back(r.string());
            const auto parent = r.scalar<std::int32_t>();
            if (parent < -1 || parent >= static_cast<std::int32_t>(joint_count)) throw std::runtime_error("skater bundle: joint parent out of range");
            skin.joint_parents.push_back(parent);
        }
        if (retail_skin) {
            skin.inverse_bind.resize(joint_count);
            for (auto& matrix : skin.inverse_bind)
                for (float& lane : matrix) {
                    lane = r.scalar<float>();
                    if (!std::isfinite(lane)) throw std::runtime_error("skater bundle: non-finite inverse bind matrix");
                }
        }
        skin.joints.resize(vertex_count);
        skin.weights.resize(vertex_count);
        for (std::uint32_t i = 0; i < vertex_count; ++i) {
            r.bytes(skin.joints[i].data(), 4);
            float sum = 0.f;
            for (auto& w : skin.weights[i]) { w = r.scalar<float>(); if (!std::isfinite(w) || w < 0.f) throw std::runtime_error("skater bundle: invalid skin weight"); sum += w; }
            if (std::abs(sum - 1.f) > 1e-3f) throw std::runtime_error("skater bundle: skin weights are not normalized");
            for (const auto j : skin.joints[i]) if (j >= joint_count) throw std::runtime_error("skater bundle: skin joint out of range");
        }
        // ==== full characters ==== (full_character.hpp) the skeleton of its own: per joint driven (0 / 1) and its rest position
        if (retail_skin && r.remaining() >= 8) {
            char chunk[8]{};
            r.bytes(chunk, sizeof chunk);
            if (std::memcmp(chunk, "S3RST01", 8) != 0) throw std::runtime_error("skater bundle: trailing data");
            skin.rest.resize(joint_count);
            skin.driven.resize(joint_count);
            for (std::uint32_t j = 0; j < joint_count; ++j) {
                skin.driven[j] = r.scalar<std::uint8_t>();
                if (skin.driven[j] > 1) throw std::runtime_error("skater bundle: bad driven flag");
                for (auto& c : skin.rest[j]) {
                    c = r.scalar<float>();
                    if (!std::isfinite(c) || std::abs(c) > 100.f) throw std::runtime_error("skater bundle: bad rest position");
                }
            }
        }
    }
    if (r.remaining()) throw std::runtime_error("skater bundle: trailing data");
    for (const auto i : out.indices)
        if (i >= out.vertices.size()) throw std::runtime_error("skater bundle: index outside vertex array");
    for (const auto& v : out.vertices)
        if (!v.material || v.material > out.materials.size()) throw std::runtime_error("skater bundle: vertex material out of range");
    for (const auto& m : out.materials)
        if (m.albedo > out.textures.size() || m.alpha_mode > 2u) throw std::runtime_error("skater bundle: material reference out of range");
    if(native_frames)for(const auto& v:out.vertices){
        float bz;std::memcpy(&bz,v.tangent_frame,sizeof bz);
        for(float t:v.normal)if(!std::isfinite(t))throw std::runtime_error("skater bundle: nonfinite authored tangent");
        if(!std::isfinite(v.decal_uv[0])||!std::isfinite(v.decal_uv[1])||!std::isfinite(bz))throw std::runtime_error("skater bundle: nonfinite authored binormal");
    }
    return out;
}

// ==== mirrored world ====
namespace {
// The joint on the other side of each joint ("LeftArm" / "RightArm", "right_wheelfront" / "left_wheelfront"), itself for one in the middle.
std::vector<std::uint8_t> other_side(const SkaterModel::Skin& skin) {
    std::vector<std::string> names = skin.joint_names;
    for (auto& n : names) for (auto& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const auto find = [&](const std::string& n) { return static_cast<std::size_t>(std::find(names.begin(), names.end(), n) - names.begin()); };
    std::vector<std::uint8_t> out(names.size());
    for (std::size_t j = 0; j < names.size(); ++j) {
        out[j] = static_cast<std::uint8_t>(j);
        auto name = names[j];
        const auto left = name.find("left"), right = name.find("right");
        if (left != std::string::npos) name.replace(left, 4, "right");
        else if (right != std::string::npos) name.replace(right, 5, "left");
        else continue;
        // An added bone without a twin stays, on its parent's other side. A game joint the skin lacks (some hold RightUpLegHlp alone):
        // the joint its name starts with (LeftUpLeg).
        if (find(name) == names.size() && !skin.driven.empty() && !skin.driven[j]) continue;
        while (!name.empty() && find(name) == names.size()) name.pop_back();
        if (!name.empty()) out[j] = static_cast<std::uint8_t>(find(name));
    }
    return out;
}
} // namespace
void mirror_model(SkaterModel& m) {
    const auto flip = [](std::int8_t& v) { v = static_cast<std::int8_t>(v == -128 ? 127 : -v); };
    for (auto& v : m.vertices) {
        v.position[0] = -v.position[0];
        v.normal[0] = -v.normal[0];
        if (m.native_frames) v.decal_uv[0] = -v.decal_uv[0]; // normal holds the authored T, decal_uv B.xy (SkaterModel::native_frames)
        else { flip(v.tangent_frame[0]); flip(v.tangent_frame[3]); }
    }
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) std::swap(m.indices[t + 1], m.indices[t + 2]);
    for (auto& s : m.materials) s.mirrored_frame = s.native_frame && !s.mirrored_frame;
    for (auto& body : m.rigid_bodies) if (body < 4) body ^= 1u; // the board's wheels: 0 / 1 front, 2 / 3 back
    for (auto& part : m.cloth) for (auto& n : part.normal) n[0] = -n[0];
    if (!m.skin) return;
    auto& skin = *m.skin;
    const auto other = other_side(skin);
    for (auto& joints : skin.joints) for (auto& j : joints) if (j < other.size()) j = other[j];
    if (skin.rest.size() != other.size() || skin.driven.size() != other.size() || skin.joint_parents.size() != other.size()) return;
    const auto rest = skin.rest; // ==== full characters ==== a skeleton of its own: its bones change sides too
    const auto driven = skin.driven;
    const auto parents = skin.joint_parents;
    for (std::size_t j = 0; j < other.size(); ++j) {
        skin.rest[other[j]] = {-rest[j][0], rest[j][1], rest[j][2]};
        skin.driven[other[j]] = driven[j];
        skin.joint_parents[other[j]] = parents[j] < 0 ? -1 : other[static_cast<std::size_t>(parents[j])];
    }
}

std::vector<MaterialMap> load_material_maps(const std::filesystem::path& path) {
    Reader r(path);
    char magic[8]{};
    r.bytes(magic, sizeof magic);
    const bool video = std::string_view(magic, sizeof magic) == "S3MATX02";
    if (!video && std::string_view(magic, sizeof magic) != "S3MATX01") throw std::runtime_error("material maps: bad magic");
    const auto count = r.scalar<std::uint32_t>();
    if (count > 4096u) throw std::runtime_error("material maps: too many entries");
    std::vector<MaterialMap> out(count);
    for (auto& m : out) {
        m.material = r.string();
        auto reference = video ? r.string() : std::string{};
        m.kind = r.scalar<std::uint32_t>();
        m.texture.name = m.material + (m.kind == 1 || m.kind == 13 ? "_normal" : m.kind == 2 ? "_specular" : m.kind == 12 ? "_base"
                                       : m.kind == 14 ? "_orm" : m.kind == 15 ? "_emissive" : "_params");
        if ((m.kind == 9 && is_local_cas_video(reference)) || is_cas_painted_video(reference)) m.texture.name = std::move(reference); // ==== moving grip ====
        m.texture.width = r.scalar<std::uint32_t>();
        m.texture.height = r.scalar<std::uint32_t>();
        const auto bytes = r.scalar<std::uint32_t>();
        if ((m.kind < 1 || m.kind > material_map_kind_max) || !m.texture.width || !m.texture.height ||
            static_cast<std::uint64_t>(m.texture.width) * m.texture.height * 4u != bytes || bytes > r.remaining())
            throw std::runtime_error("material maps: invalid entry");
        m.texture.rgba.resize(bytes);
        r.bytes(m.texture.rgba.data(), bytes);
    }
    if (r.remaining()) throw std::runtime_error("material maps: trailing data");
    return out;
}

std::uint32_t host_tint_word(const std::array<float, 3>& rgb) {
    std::uint32_t w = 0xFF000000u; // A 255: on
    for (unsigned k = 0; k < 3; ++k)
        w |= static_cast<std::uint32_t>(std::lround(std::clamp(rgb[k], 0.f, 1.f) * 255.f)) << (8 * k);
    return w;
}
bool patch_material_map_words(SkateTexture& t, const std::vector<std::pair<std::uint32_t, std::uint32_t>>& words) {
    for (const auto& [word, value] : words) {
        if (t.height != 1 || word >= t.width || std::size_t(word) * 4 + 4 > t.rgba.size()) return false;
        for (unsigned b = 0; b < 4; ++b) t.rgba[std::size_t(word) * 4 + b] = static_cast<std::uint8_t>(value >> (8 * b));
    }
    return true;
}

template <class Maps> static void attach_maps(SkaterModel& model, Maps& maps);
void attach_material_maps(SkaterModel& model, const std::vector<MaterialMap>& maps) { attach_maps(model, maps); }
void take_material_maps(SkaterModel& model, std::vector<MaterialMap>& maps) { attach_maps(model, maps); }
bool worn_material(std::string_view name) {
    static constexpr std::string_view worn[] = {"OuterTorso", "InnerTorso", "Pants", "Underwear", "Feet", "Sock", "Hat", "Belt", "WristItem",
                                                "Equipment", "Accessory", "Jewellery"};
    return name.starts_with("Retail_") && !name.ends_with("Skin") &&
           std::any_of(std::begin(worn), std::end(worn), [&](std::string_view w) { return name.substr(7).starts_with(w); });
}
// SkaterMaterial::one_sided. A sheet (triangles that share corners) of worn cloth that is an inside itself, a jacket's lining or the strip behind a
// hem, or has one of its own, a closed shell, was not made to be seen from behind: its back came through the outside where the cloth moves (a pack's
// skirt) or out under the hem (a white line, Mark Appleyard's tee). Such a sheet moves to a copy of its material. Told by how far it faces away from the
// joints it hangs on, over its area: outer cloth by a limb's radius, 2 cm and more; these not even 1 cm.
static void find_insides(SkaterModel& model) {
    if (!model.skin || model.skin->inverse_bind.size() != model.skin->joint_names.size() || model.skin->joints.size() != model.vertices.size()) return;
    const auto& skin = *model.skin;
    using V3 = std::array<float, 3>;
    std::vector<V3> joint(skin.inverse_bind.size()); // where each stands in the bind pose
    for (std::size_t j = 0; j < joint.size(); ++j)
        for (std::size_t k = 0; k < 3; ++k) {
            const auto& m = skin.inverse_bind[j];
            joint[j][k] = -(m[4 * k] * m[12] + m[4 * k + 1] * m[13] + m[4 * k + 2] * m[14]);
        }
    std::vector<std::uint32_t> sheet(model.vertices.size());
    std::iota(sheet.begin(), sheet.end(), 0u);
    const auto root = [&](std::uint32_t v) { while (sheet[v] != v) v = sheet[v] = sheet[sheet[v]]; return v; };
    for (std::size_t i = 0; i < model.indices.size(); ++i) sheet[root(model.indices[i])] = root(model.indices[i - i % 3]);
    std::vector<double> area(model.vertices.size()), away(model.vertices.size()); // of each sheet, at its root
    for (std::size_t t = 0; t + 2 < model.indices.size(); t += 3) {
        const std::uint32_t* corner = &model.indices[t];
        V3 out{}, e, f; // from the joints to the triangle's middle, times three
        for (std::size_t k = 0; k < 3; ++k) {
            for (std::size_t c = 0; c < 3; ++c) {
                out[k] += model.vertices[corner[c]].position[k];
                for (std::size_t w = 0; w < 4; ++w) out[k] -= skin.weights[corner[c]][w] * joint[skin.joints[corner[c]][w]][k];
            }
            e[k] = model.vertices[corner[1]].position[k] - model.vertices[corner[0]].position[k];
            f[k] = model.vertices[corner[2]].position[k] - model.vertices[corner[0]].position[k];
        }
        const V3 n{e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
        area[root(corner[0])] += std::hypot(n[0], n[1], n[2]);
        away[root(corner[0])] += (out[0] * n[0] + out[1] * n[1] + out[2] * n[2]) / 3.f;
    }
    const auto inside = [&](std::uint32_t v) { const auto r = root(v); return away[r] < .01 * area[r]; };
    std::vector<bool> outer(model.materials.size() + 1); // the material has other cloth too
    for (std::uint32_t v = 0; v < model.vertices.size(); ++v) if (!inside(v)) outer.at(model.vertices[v].material) = true;
    std::vector<std::uint32_t> copy(model.materials.size() + 1);
    for (std::uint32_t v = 0; v < model.vertices.size(); ++v) {
        auto& m = model.vertices[v].material;
        if (!m || !worn_material(model.materials[m - 1].name) || !inside(v)) continue;
        if (!copy[m]) {
            if (outer[m]) model.materials.push_back(model.materials[m - 1]);
            copy[m] = outer[m] ? static_cast<std::uint32_t>(model.materials.size()) : m;
            model.materials[copy[m] - 1].one_sided = true;
        }
        m = copy[m];
    }
    std::vector<std::uint32_t> order; // the insides first, in one draw: a pack's belt goes in and out a thousand times
    order.reserve(model.indices.size());
    for (const bool first : {true, false})
        for (std::size_t t = 0; t + 2 < model.indices.size(); t += 3)
            if (const auto m = model.vertices[model.indices[t]].material; (m && model.materials[m - 1].one_sided) == first)
                order.insert(order.end(), {model.indices[t], model.indices[t + 1], model.indices[t + 2]});
    model.indices = std::move(order);
}
template <class Maps> static void attach_maps(SkaterModel& model, Maps& maps) { // Maps: const (copies) or not (moves) std::vector<MaterialMap>
    for (auto& material : model.materials) {
        material.dynamic_lit = true;
        std::array<std::uint32_t,6> native_textures{material.albedo,0,0,0,0,0};
        std::uint32_t pbr_strip=0,pbr_emissive=0; // ==== Custom Cosmetics PBR ==== kinds 11..15
        std::uint32_t tattoo_chart=0,tattoo_colour=0; // ==== tattoos ==== kinds 16 / 17
        std::uint32_t skin_ink=0,skin_ink_colour=0; // ==== face / hand tattoos ==== kinds 18 / 19
        for (auto& m : maps) {
            if (m.material != material.name) continue;
            if (m.kind < 1 || m.kind > material_map_kind_max) continue;
            if constexpr (std::is_const_v<Maps>) model.textures.push_back(m.texture);
            else model.textures.push_back(std::move(m.texture));
            const auto id=static_cast<std::uint32_t>(model.textures.size());
            if(m.kind<=3)(m.kind == 1 ? material.normal : m.kind == 2 ? material.specular : material.params)=id;
            else if(m.kind==4)material.native_params=id;
            else if(m.kind<=10)native_textures[m.kind-5]=id;
            else if(m.kind==11)pbr_strip=id;
            else if(m.kind==12)material.albedo=id;
            else if(m.kind==13)material.normal=id;
            else if(m.kind==14)material.specular=id;
            else if(m.kind==15)pbr_emissive=id;
            else if(m.kind==16)tattoo_chart=id;
            else if(m.kind==17)tattoo_colour=id;
            else if(m.kind==18)skin_ink=id;
            else if(m.kind==19)skin_ink_colour=id;
        }
        if(pbr_strip){ // the PBR strip: word 2 = the emissive map, word 3 = the strip itself (the shader rebases word 2 by them)
            auto& strip=model.textures[pbr_strip-1];
            const auto get=[&](unsigned word){std::uint32_t value=0;for(unsigned byte=0;byte<4;++byte)value|=std::uint32_t(strip.rgba[word*4+byte])<<(byte*8);return value;};
            if(strip.height!=1||strip.width!=pbr_strip_words||strip.rgba.size()!=pbr_strip_words*4u||get(0)!=pbr_strip_magic)
                throw std::runtime_error("Invalid custom cosmetic PBR strip");
            const auto put=[&](unsigned word,std::uint32_t value){for(unsigned byte=0;byte<4;++byte)strip.rgba[word*4+byte]=static_cast<std::uint8_t>(value>>(byte*8));};
            put(2,pbr_emissive);put(3,pbr_strip);
            material.params=pbr_strip;material.host_pbr=true;material.native_params=0;
        }
        if(material.native_params){auto& profile=model.textures[material.native_params-1];
            if(profile.height!=1||profile.width!=1064||profile.rgba.size()!=1064u*4u)throw std::runtime_error("Native character input profile truncated");
            const auto get=[&](unsigned word){std::uint32_t value=0;for(unsigned byte=0;byte<4;++byte)value|=std::uint32_t(profile.rgba[word*4+byte])<<(byte*8);return value;};
            if(get(8)!=0x53334e31u||get(7)==0u||get(9)!=15u||(get(10)&~63u)||get(11)>1u)throw std::runtime_error("Invalid native character input profile");
            material.hair_passes=get(11)==1u;
            // TU3 cac_alpha (the Glasses parts' "character.alpha" effect) draws its default pass with its own blend state 8307DE98:
            // SrcAlpha / InvSrcAlpha on colour and alpha (Sk8ProgramStateFactory 82CF5A10, RB_BLENDCONTROL 0x07060706), depth test +
            // write 8307DDAC, cull CW (research/CHARACTER_BLEND.md). Every other character effect is opaque (8307DE80); hair has its
            // own passes. Bank word 7 = generate_character_shader.program_id("cac_alpha_defaultPS") (SHA-256 first word, LE).
            // Not the 0.5 alpha-map cutoff the old pipeline's glb_to_skater gave every part with an alpha map.
            if(get(7)==3829058586u){material.alpha_mode=2;material.blend_depth_write=true;}
            for(unsigned i=0;i<6;++i)if((get(10)&(1u<<i))&&(native_textures[i]==0u||native_textures[i]>model.textures.size()))throw std::runtime_error("Missing native character texture");
            const auto put=[&](unsigned word,std::uint32_t value){for(unsigned byte=0;byte<4;++byte)profile.rgba[word*4+byte]=static_cast<std::uint8_t>(value>>(byte*8));};
            for(unsigned i=0;i<6;++i)put(i,native_textures[i]);
            put(6,material.native_params);
            put(15,tattoo_chart);put(19,tattoo_colour); // ==== tattoos ==== native_bank_tattoo_word / _colour_word (cas_parts.hpp), 0 = none
            put(26,skin_ink);put(27,skin_ink_colour); // ==== face / hand tattoos ==== native_bank_ink_word / _colour_word, 0 = none (the window, 28 .. 31, is the bank's own)
        }
    }
    find_insides(model); // (after the maps: a copy names the same textures)
    if(model.native_frames) return; // original T/B streams must not be overwritten by UV reconstruction
    // Per-vertex tangents from triangle UV derivatives, Gram-Schmidt against the
    // normal; w = handedness. Stored as signed bytes (the vertex tangent frame).
    std::vector<std::array<float, 3>> tangent(model.vertices.size()), bitangent(model.vertices.size());
    for (std::size_t t = 0; t + 2 < model.indices.size(); t += 3) {
        const auto& a = model.vertices[model.indices[t]];
        const auto& b = model.vertices[model.indices[t + 1]];
        const auto& c = model.vertices[model.indices[t + 2]];
        float e1[3], e2[3];
        for (unsigned k = 0; k < 3; ++k) { e1[k] = b.position[k] - a.position[k]; e2[k] = c.position[k] - a.position[k]; }
        const float du1 = b.uv[0] - a.uv[0], dv1 = b.uv[1] - a.uv[1], du2 = c.uv[0] - a.uv[0], dv2 = c.uv[1] - a.uv[1];
        const float det = du1 * dv2 - du2 * dv1;
        if (std::abs(det) < 1e-12f) continue;
        const float r = 1.f / det;
        for (unsigned v = 0; v < 3; ++v) {
            const auto index = model.indices[t + v];
            for (unsigned k = 0; k < 3; ++k) {
                tangent[index][k] += (e1[k] * dv2 - e2[k] * dv1) * r;
                bitangent[index][k] += (e2[k] * du1 - e1[k] * du2) * r;
            }
        }
    }
    for (std::size_t i = 0; i < model.vertices.size(); ++i) {
        auto& v = model.vertices[i];
        const float* n = v.normal;
        auto& tg = tangent[i];
        const float d = tg[0] * n[0] + tg[1] * n[1] + tg[2] * n[2];
        for (unsigned k = 0; k < 3; ++k) tg[k] -= n[k] * d;
        const float length = std::sqrt(tg[0] * tg[0] + tg[1] * tg[1] + tg[2] * tg[2]);
        if (!(length > 1e-8f)) { v.tangent_frame[0] = v.tangent_frame[1] = v.tangent_frame[2] = v.tangent_frame[3] = 0; continue; }
        const float cx = n[1] * tg[2] - n[2] * tg[1], cy = n[2] * tg[0] - n[0] * tg[2], cz = n[0] * tg[1] - n[1] * tg[0];
        const auto& bt = bitangent[i];
        const float w = cx * bt[0] + cy * bt[1] + cz * bt[2] < 0.f ? -1.f : 1.f;
        for (unsigned k = 0; k < 3; ++k) v.tangent_frame[k] = static_cast<std::int8_t>(std::lround(tg[k] / length * 127.f));
        v.tangent_frame[3] = static_cast<std::int8_t>(w * 127.f);
    }
}

} // namespace skate3::assets
