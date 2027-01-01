// ==== grown plants ==== HOST: a plant's vertex (visual_material_flags::host_plant). One model a kind, drawn many times: gl_InstanceIndex names a record of 16
// words behind the world bank's rows (vk_renderer.cpp upload_visual_map, VisualMapData::host_plant_records):
//   0-2 root, 3 scale, 4 yaw (cos, sin), 5 seed, 6 D0 (m), 7 its model's pivots (words from this record), 8 height, 9 the ground's normal (x, z),
//   10 range (m), 11 kind | has a far version << 8 | order << 16, 12-13 the lawn's uv, 14 the lawn's light uv, 15 the lawn's material;
//   a patch's of the leafy layer on one of the game's own hedges (11 & 512; & 2048 on top of it, & 4096 strands that hang free; viewer/src/hedge_faces.hpp): 12 to -a, +a, -b, +b where the hedge
//   bends away under it (2 cm, 4 bits) and how sharply (.55 / m, 4 bits), 13 how much it leans, 14 its baked light, 15 that light's share .25 m to the four sides (128 = as here)
//   not a lawn's: 12 how much of the sun the buildings and hills leave it at 10, 40, 70 and 100 % of its height (unorm4x8), 13 how much the baked light gives the ground at its foot
// The vertex: normal = (direction, foot offset xy, foot offset z + leaf or bark) packed, light uv = (limb + 256 x side branch, order), decal uv = (openness,
// phase), frame = the sun through the crown, a + b . direction (a blade: half its width across).
// One function for the depth pre-pass, the world pass (map.vert) and the shadow casters (plant_caster.vert): all three put a vertex at the same place.
//
// Distance: nothing is swapped. Beyond D0 a share f = (D0 / distance)^1.6 of the cards stays: a card shrinks to its foot over the last 38 % of its
// time, the others grow, so the crown stays as full. Twigs shrink to their axis. The renderer draws only the part of the list still there.
// Wind: turns only, never a push, so no length changes: the trunk bends from its root, each limb and side branch turns on its own fork at the pace of
// its length, each leaf card on its twig. Gusts are a field that travels over the ground; everything runs on the world's clock.
layout(set = 0, binding = 25, std430) readonly buffer PlantRecords { uint plant_words[]; };
const uint HOST_PLANT_LEAF = 1u, HOST_PLANT_BARK = 2u, HOST_PLANT_GRASS = 3u;
const uint PLANT_TREE = 0u, PLANT_BUSH = 1u, PLANT_SMALL = 2u, PLANT_LAWN = 3u, PLANT_TALL = 4u;
const vec2 host_wind_way = vec2(0.894427, 0.447214); // the Weather mod's drops fall this way (vk_renderer.cpp, d.wind)
struct HostPlantVertex { vec3 position, normal; vec2 uv, light_uv, decal_uv; vec4 frame; uint material; };
float plant_real(uint at) { return uintBitsToFloat(plant_words[at]); }
float plant_hash(vec2 p) { vec3 q = fract(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float plant_noise(vec2 p) {
    const vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(plant_hash(i), plant_hash(i + vec2(1, 0)), u.x), mix(plant_hash(i + vec2(0, 1)), plant_hash(i + vec2(1, 1)), u.x), u.y);
}
float plant_gust(vec2 p, float t) { // 0..1: gusts about 20 m long with smaller ones in them, travelling at 6 to 7 m/s, and lulls between
    const vec2 q = vec2(dot(p, host_wind_way), dot(p, vec2(-host_wind_way.y, host_wind_way.x)));
    return smoothstep(0.24, 0.80, 0.64 * plant_noise(vec2(q.x * 0.048 - t * 0.31, q.y * 0.031 + 7.0)) + 0.36 * plant_noise(vec2(q.x * 0.17 - t * 1.02, q.y * 0.12 + t * 0.05)));
}
vec3 plant_turn(vec3 v, vec3 w) { // v turned about w by |w| radians
    const float a2 = dot(w, w);
    if (a2 < 1e-10) return v;
    const float a = sqrt(a2); const vec3 k = w / a;
    return v * cos(a) + cross(k, v) * sin(a) + k * (dot(k, v) * (1.0 - cos(a)));
}
vec3 plant_yaw(vec3 v, vec2 cs) { return vec3(v.x * cs.x + v.z * cs.y, v.y, -v.x * cs.y + v.z * cs.x); }
vec3 plant_swing(uint row, vec3 root, float scale, vec2 cs, float seed, vec3 way, float t, float strength) { // how far a limb has turned on its fork
    const vec3 pivot = vec3(plant_real(row), plant_real(row + 1u), plant_real(row + 2u)), dir = vec3(plant_real(row + 5u), 0.0, plant_real(row + 6u));
    const float phase = fract(plant_real(row + 3u) + seed) * 6.28318, reach = plant_real(row + 4u) * scale;
    const float gust = plant_gust(root.xz + plant_yaw(pivot, cs).xz * scale, t - 0.25 * phase), pace = clamp(8.0 / sqrt(max(reach, 0.12)), 3.0, 14.0) * t + phase;
    const float nod = 0.64 * sin(pace) + 0.36 * sin(pace * 1.618 + phase * 2.7), sweep = 0.6 * sin(pace * 0.79 + phase * 4.9) + 0.4 * sin(pace * 1.37 + phase);
    return (cross(vec3(0, 1, 0), way) * (0.008 + 0.046 * gust) + cross(dir, way) * (0.008 + 0.066 * gust) + cross(dir, vec3(0, 1, 0)) * (nod * (0.010 + 0.042 * gust)) + vec3(0, 1, 0) * (sweep * (0.008 + 0.038 * gust)))
           * (mix(1.5, 0.75, clamp(reach / 5.0, 0.0, 1.0)) * strength);
}
vec3 plant_bend(float u, float h, uint way) { // round a hedge's edge or its curve: how far along, how far down, how much of the height is left. Flat at first, then an arc, straight on past 97 degrees
    const float b = float(way & 15u) * 0.02, k = max(float(way >> 4 & 15u) * 0.55, 1e-3), past = max(abs(u) - b, 0.0), g = min(k * past, 1.7), on = past - g / k;
    return vec3(sign(u) * (min(abs(u), b) + sin(g) / k + on * cos(g) + h * sin(g)), (1.0 - cos(g)) / k + on * sin(g), cos(g));
}
float plant_bent(float u, uint way) { return float(way >> 4 & 15u) * 0.55 * max(abs(u) - float(way & 15u) * 0.02, 0.0); } // (radians)
float plant_share = 1.0; // of D0 (a shadow tile's: plant_caster.vert)
vec4 plant_reach = vec4(1.0, 1.0, 0.0, 0.0); // (the frame block's)
float plant_most = 2.0;
bool plant_own_leaves = false; // (the near shadow maps: a plant casts with its own leaves however far, never with its far version: the change was seen on what stands in its shade)
bool plant_casts = false; // (there a tree's picture is turned to the sun, not to the eye)
uint plant_at(uint instance) { return ((instance & 0x40000000u) != 0u ? plant_words[instance & 0x3FFFFFFFu] : instance) * 16u; }
vec3 plant_root(uint at) { return vec3(plant_real(at), plant_real(at + 1u), plant_real(at + 2u)); }
HostPlantVertex host_plant_vertex(uint instance, vec3 p, uvec3 packed_, vec2 uv, vec2 light_uv, vec2 decal_uv, vec4 frame, uint material, vec3 eye, float t, float strength, vec3 sun) {
    const uint at = plant_at(instance), kinds = plant_words[at + 11u], kind = kinds & 255u;
    const vec3 root = plant_root(at);
    const float scale = plant_real(at + 3u), seed = plant_real(at + 5u), tall = max(plant_real(at + 8u), 0.01);
    const vec2 cs = normalize(unpackSnorm2x16(plant_words[at + 4u])), tilt = unpackSnorm2x16(plant_words[at + 9u]), far_packed = unpackSnorm2x16(packed_.z), oct = unpackSnorm2x16(packed_.x);
    const bool leaf = far_packed.y > 0.0, blade = kind == PLANT_LAWN || kind == PLANT_TALL;
    vec3 off = vec3(unpackSnorm2x16(packed_.y), far_packed.x) * (light_uv.y > 1.5 ? 16.0 : 2.0), foot = p - off; // (a far stand-in's cards are metres wide)
    const vec2 spot = foot.xz;
    vec3 n = vec3(oct, 1.0 - abs(oct.x) - abs(oct.y));
    if (n.z < 0.0) n.xy = (1.0 - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    n = normalize(n);
    // ---- the distance
    const float away = distance(eye, root), times = plant_reach.x, order = float(kinds >> 16) / 65535.0, fades = 1.0 - 0.5 * order;
    const float range = plant_real(at + 10u) * ((kinds & 1024u) == 0u || times <= 1.0 ? times * fades : max(fades, min(times * fades, plant_reach.y / sqrt(max(order, 1e-4))))); // (1024: of the growing cover. vk_renderer.hpp PlantReach)
    const float woody = min(times, plant_most), later = kind == PLANT_TREE && !plant_casts ? max(1.0, sqrt(woody)) : 1.0; // (a tree keeps its leaves as far out as the setting says, but gets lighter sooner: whole as far out it would cost the square)
    const float d0 = plant_real(at + 6u) * plant_share * (plant_casts ? 1.0 : kind <= PLANT_BUSH && (kinds & 512u) == 0u ? woody / later : times <= 1.0 ? times : min(min(clamp(1.886 * plant_reach.y, 1.0, times), sqrt(times)), max(plant_most * (2.0 / 3.0), 1.0))), stay = clamp(pow(d0 / max(away, 0.1), 1.6), kind == PLANT_SMALL ? 0.35 : 0.03, 1.0); // (choose_plants, choose_standing in vk_renderer.cpp: the same numbers)
    const bool far_card = light_uv.y > 1.5; // of a plant's far version (NAME_far in the pack), which takes over between 3 and 3.6 x D0 (a tree's: 3.5 and 4.1)
    const bool picture = light_uv.y > 2.5;  // a tree's far version: pictures of the whole tree from 4 sides and their backs, one of them shown (two while they change)
    float here = clamp((1.6 * stay - light_uv.y) / (0.6 * stay), 0.0, 1.0);
    if (plant_own_leaves) here = far_card ? 0.0 : here;
    else if ((kinds & 256u) != 0u) { const float over = clamp((away - (kind == PLANT_TREE ? 3.5 * later : 3.0) * d0) / (0.6 * d0), 0.0, 1.0); here = far_card ? min(2.0 * over, 1.0) : here * min(2.0 - 2.0 * over, 1.0); } // (first the far version comes in over the leaves, then the leaves go behind it: never a gap between them)
    const float behind = (kinds & 6656u) == 512u && !plant_casts ? smoothstep(-0.38, -0.16, dot(eye - root, vec3(cs.x, 0.0, -cs.y)) / max(away, 0.01)) : 1.0; // (a patch flat on a wall, seen from behind it: some walls have no back, and it hung in the air)
    const float whole = range <= 0.0 ? behind : behind * (1.0 - smoothstep(0.80, 1.0, away / range));
    float share = 1.0, shown = 1.0; // of the pixels, not of its size: map.frag leaves the others out
    if (picture) {
        const vec3 from = plant_casts ? sun : eye - root;
        const vec2 to = normalize(plant_yaw(vec3(from.x, 0.0, from.z), vec2(cs.x, -cs.y)).xz + vec2(1e-5, 0.0));
        const float front = dot(n.xz, to), turn = atan((n.z * to.x - n.x * to.y) * sign(front), abs(front)); // from this side's own direction, or its back's
        shown = clamp(0.5 + (0.3927 - abs(turn)) / 0.16, 0.0, 1.0);
        share = here; here = plant_casts ? step(0.5, share) * step(0.5, shown) : step(1e-4, share * shown);
        off.xz = vec2(off.x * cos(turn) + off.z * sin(turn), -off.x * sin(turn) + off.z * cos(turn));
        n = vec3(to.x, 0.0, to.y);
    }
    if (here * whole == 0.0 && (leaf || far_card || kind >= PLANT_SMALL)) { // a card that is gone has no size: no wind to work out for it
        HostPlantVertex gone;
        gone.position = root; gone.normal = vec3(0, 1, 0); gone.uv = gone.light_uv = gone.decal_uv = vec2(0.0); gone.frame = vec4(1.0); gone.material = kind == PLANT_LAWN ? plant_words[at + 15u] : material;
        return gone;
    }
    const float grow = far_card ? 1.0 : min(pow(stay, blade ? -0.5 : kind == PLANT_TREE ? -0.35 : -0.30), blade ? 3.6 : (kinds & 512u) != 0u ? 1.4 : 2.8); // (a hedge's own face stands behind its leaves) (cards lie over each other: at 1 / sqrt a crown would swell)
    if (blade) off = (off + frame.xyz * ((kind == PLANT_LAWN ? 0.008 : 0.005) * (grow - 1.0))) * here;
    else if (kind == PLANT_SMALL) { off *= here * grow; foot *= grow; } // (a flower as a whole: its head stays on its stalk)
    else off *= leaf ? here * grow : here;
    off *= whole; foot *= whole;
    // ---- the wind, in the model's own directions
    const vec3 way = plant_yaw(vec3(host_wind_way.x, 0.0, host_wind_way.y), vec2(cs.x, -cs.y)), lean = cross(vec3(0, 1, 0), way);
    const float phase = (decal_uv.y + seed) * 6.28318;
    // (what nobody sees any more is not worked out: a limb's own swing goes still between 55 and 80 m, a leaf's flutter between 30 and 45; the plant as a whole sways on)
    const float limbs = strength * (1.0 - smoothstep(55.0, 80.0, away)), flutter = strength * (1.0 - smoothstep(30.0, 45.0, away));
    if (blade) {
        const float gust = plant_gust(root.xz + plant_yaw(foot, cs).xz * scale, t), up = kind == PLANT_LAWN ? decal_uv.x : (decal_uv.x - 0.45) / 0.55;
        const float ripple = sin(t * (6.5 + 5.0 * fract(decal_uv.y * 7.13)) + phase * 3.0);
        off = plant_turn(off, (lean * (0.04 + 0.44 * gust + (0.03 + 0.09 * gust) * ripple) + way * (0.07 * ripple * (0.4 + gust))) * ((0.5 + 0.5 * up) * 0.75 * min(strength, 2.0) * (kind == PLANT_LAWN ? 0.70 : 1.0)));
    } else {
        const uint limb = uint(light_uv.x + 0.5), main_ = limb & 255u, side = limb >> 8, table = uint(int(at) + int(plant_words[at + 7u]));
        if (side != 0u && limbs > 0.0) {
            const uint row = table + (side - 1u) * 8u; const vec3 pivot = vec3(plant_real(row), plant_real(row + 1u), plant_real(row + 2u)), w = plant_swing(row, root, scale, cs, seed, way, t, limbs);
            foot = pivot + plant_turn(foot - pivot, w); off = plant_turn(off, w); n = plant_turn(n, w);
        }
        if (main_ != 0u && limbs > 0.0) {
            const uint row = table + (main_ - 1u) * 8u; const vec3 pivot = vec3(plant_real(row), plant_real(row + 1u), plant_real(row + 2u)), w = plant_swing(row, root, scale, cs, seed, way, t, limbs);
            foot = pivot + plant_turn(foot - pivot, w); off = plant_turn(off, w); n = plant_turn(n, w);
        }
        const float gust = plant_gust(root.xz + (leaf ? plant_yaw(foot, cs).xz * scale : vec2(0.0)), t);
        if (leaf && !far_card && kind != PLANT_SMALL && flutter > 0.0) { // a leaf card flaps and twists on its twig, now more, now less
            const float pace = t * (9.0 + 7.0 * fract(decal_uv.y * 5.7)) + phase, often = 0.35 + 0.65 * plant_noise(vec2(t * 0.55, decal_uv.y * 91.0)), amount = flutter * often * (0.020 + 0.095 * gust);
            // (one axis for the whole card, from what its corners share: their foot and phase. An axis a corner folds the card: that looked like warping)
            const vec2 outward = normalize(foot.xz + 0.15 * vec2(cos(phase * 5.0), sin(phase * 5.0)) + vec2(1e-4, 0.0));
            const vec3 w = vec3(-outward.y, 0.0, outward.x) * (amount * sin(pace)) + vec3(0.92 * outward.x, 0.39, 0.92 * outward.y) * (amount * 1.3 * sin(pace * 1.31 + phase * 3.1));
            off = plant_turn(off, w); n = plant_turn(n, w);
        }
        // the whole plant from its root: a big trunk hardly, a flower's stalk a lot
        const float h = clamp((foot.y + (leaf && kind != PLANT_SMALL ? 0.0 : off.y)) * scale / tall, 0.0, 1.2), soft = kind == PLANT_TREE ? 0.55 * clamp(11.0 / tall, 0.5, 1.6) : kind == PLANT_BUSH ? 0.8 : 5.5;
        const float own = t * clamp(9.0 / sqrt(tall), 1.6, 9.0) + seed * 6.28318, root_gust = kind == PLANT_SMALL ? gust : plant_gust(root.xz, t);
        const vec3 w = (lean * (0.010 + 0.052 * root_gust + 0.022 * sin(own) * (0.4 + root_gust)) + way * (0.016 * sin(own * 0.93 + 1.7) * (0.4 + root_gust))) * (soft * strength * pow(h, 1.25));
        foot = plant_turn(foot, w); off = plant_turn(off, w); n = plant_turn(n, w);
    }
    // ---- into the world
    HostPlantVertex o;
    const vec3 stand = plant_yaw(foot, cs) * scale;
    const vec3 reach_ = plant_yaw(off, cs) * scale;
    o.position = root + stand + reach_;
    o.position.y -= dot(tilt, far_card ? stand.xz + reach_.xz : stand.xz) / sqrt(max(1.0 - dot(tilt, tilt), 0.05)); // (every stalk on the slope, not in the air; a far card, metres wide, along it)
    o.normal = plant_yaw(n, cs);
    o.uv = uv * (!leaf && decal_uv.y > 0.5 ? max(floor(scale + 0.5), 1.0) : 1.0); o.material = material; // (bark that wraps round a trunk, phase 1: twice round one grown twice as big, or it is stretched)
    if (kind == PLANT_LAWN) {
        o.uv = vec2(plant_real(at + 12u), plant_real(at + 13u)) + uv + spot * 0.4; // (each blade from its own spot of the lawn's picture)
        o.material = plant_words[at + 15u];
        o.normal = vec3(tilt.x, sqrt(max(1.0 - dot(tilt, tilt), 0.05)), tilt.y);
        o.light_uv = unpackUnorm2x16(plant_words[at + 14u]); o.decal_uv = vec2(fract(decal_uv.y + seed), 0.11 * decal_uv.x); o.frame = vec4(1, 0, 0, 1);
        return o;
    }
    const vec4 through = kind == PLANT_TALL ? vec4(0.62, 0.0, 0.38, 0.0) : frame;
    o.light_uv = vec2(decal_uv.x, clamp(through.x + dot(through.yzw, plant_yaw(sun, vec2(cs.x, -cs.y))), 0.0, 1.0));
    o.decal_uv = vec2(fract(phase * 2.31), away);
    // its own shade of green: a little from plant to plant, a little from twig to twig
    const float a = fract(seed * 7.77) - 0.5, b = leaf && !picture ? fract(phase * 1.73) - 0.5 : 0.0;
    if (picture) { o.light_uv = vec2(fract(decal_uv.y * 2.0 + 0.01) > 0.4 ? -shown : shown, share); o.decal_uv.x = seed; } // (every other side takes the other half of the pixels)
    const vec4 sunny = unpackUnorm4x8(plant_words[at + 12u]);
    const float up_at = clamp((stand.y / tall - 0.1) / 0.3, 0.0, 2.999); const uint below = uint(up_at);
    o.frame = vec4(vec3(1.0) + a * vec3(0.20, 0.10, -0.06) + b * vec3(0.24, 0.13, 0.04), mix(sunny[below], sunny[below + 1u], fract(up_at)));
    if ((kinds & 512u) != 0u) { // the leafy layer: laid round the hedge it grows on, in that hedge's own baked light (map.frag on_hedge)
        const bool top = (kinds & 2048u) != 0u; const uint ways = plant_words[at + 12u]; const vec3 low = foot * scale; const vec2 at_ = top ? low.xz : low.zy;
        const uvec2 way = uvec2(at_.x < 0.0 ? ways & 255u : ways >> 8 & 255u, at_.y < 0.0 ? ways >> 16 & 255u : ways >> 24);
        const float bent = max(plant_bent(at_.x, way.x), plant_bent(at_.y, way.y)); // (what would stand round the corner is left to that side's own patches)
        const vec3 q = low + off * (scale * (1.0 - 0.35 * smoothstep(0.3, 0.9, bent)) * (1.0 - smoothstep(1.2, 1.6, bent)));
        const vec2 u = top ? q.xz : q.zy; float h = top ? q.y : q.x;
        const vec3 A = plant_bend(u.x, h, u.x < 0.0 ? ways & 255u : ways >> 8 & 255u), B = plant_bend(u.y, h, u.y < 0.0 ? ways >> 16 & 255u : ways >> 24);
        h = h * A.z * B.z - A.y - B.y - dot(vec2(A.x, B.x), unpackSnorm2x16(plant_words[at + 13u]) * 1.25);
        o.position = root + plant_yaw(top ? vec3(A.x, h, B.x) : vec3(h, B.x, A.x), cs);
        const vec4 beside = unpackUnorm4x8(plant_words[at + 15u]) * (255.0 / 128.0) - 1.0; const vec2 s = clamp(u * 4.0, -1.4, 1.4);
        const uint how = plant_words[at + 14u] >> 24; const vec3 baked = unpackUnorm4x8(plant_words[at + 14u]).rgb * (how == 255u ? 1.0 : 2.0); // (254 Skate 2, 253 Skate 1: halved)
        const float luma = dot(baked * baked, vec3(0.2126, 0.7152, 0.0722)) * (how == 255u ? 1.0 : how == 254u ? 0.33 : 0.2); // (on Skate 3's scale: sunlit .45)
        const float round_ = max(1.0 + (s.x < 0.0 ? beside.x : beside.y) * abs(s.x), 0.1) * max(1.0 + (s.y < 0.0 ? beside.z : beside.w) * abs(s.y), 0.1); // (a ball's shaded side, a corner's other face, the dark foot)
        o.light_uv = vec2(decal_uv.x * round_ * (1.0 + 1.7 * (o.light_uv.y - 0.5) * smoothstep(0.15, 0.45, luma)), luma); // (each mat of leaves turned to the sun or away from it, where there is sun)
        o.frame = vec4((vec3(1.0) + a * vec3(0.10, 0.06, -0.03) + b * vec3(0.15, 0.08, 0.02)) * baked * (vec3(1.0) + vec3(0.19, 0.0, -0.08) * clamp((round_ - 1.0) / 0.6, 0.0, 1.0)), how == 255u ? -2.0 : -3.0); // (out of the shade the light is warmer)
        return o;
    }
    { const vec3 tone = unpackUnorm4x8(plant_words[at + 15u]).rgb * (255.0 / 128.0); o.frame.rgb *= leaf ? tone : vec3(tone.g); } // (grown_plants.hpp `tone`)
    if (kind == PLANT_TREE && !leaf && !far_card) o.frame.rgb *= mix(0.55, 1.0, smoothstep(-0.1, 0.7, stand.y + reach_.y)); // (the foot of a trunk is in the shade of what lies round it: without it a trunk on bare rock looked cut off)
    if (kind != PLANT_TREE) { // low growth stands close: its feet get little light, its tips all of it (its own shade is too fine for the shadow maps)
        const float up = (stand.y + reach_.y) / tall;
        o.frame.rgb *= kind == PLANT_BUSH ? mix(0.55, 1.05, smoothstep(0.0, 0.65, up)) : mix(0.34, 1.08, smoothstep(0.0, 0.80, up));
        if (far_card) o.frame.rgb *= kind == PLANT_SMALL ? 1.10 : 1.18; // (their pictures carry their own shade already)
        if (kind == PLANT_BUSH) {
            if (far_card) o.normal = normalize(o.normal + 0.5 * normalize(vec3(eye.x - root.x, 1e-4, eye.z - root.z))); // (a sunny side and a shaded one, as its leaves have)
            else o.frame.rgb *= 1.0 + 0.30 * (1.0 - stay); // (the outer cards go with the distance: those that stay stand for them, else it grows dark from 25 m on)
        }
        o.frame.rgb *= 1.0 + min(plant_real(at + 13u), 0.0); // (ground darker than open shade: grown_plants.hpp BakedSun::sun)
    }
    if (kind != PLANT_TREE) o.frame.w = -0.001 - min(o.frame.w, max(plant_real(at + 13u), 0.0)); // (below zero: a low plant has no more sun than the ground it stands on, map.frag host_plant_light)
    return o;
}
