#version 460
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#extension GL_KHR_shader_subgroup_quad : require
// SPDX-License-Identifier: GPL-3.0-only
// HOST (Community Edition; not TU3) ==== ray tracing ==== (research/RAY_TRACING.md) Reflections: what the shiny surface at a pixel reflects, for the
// world pass's own look-ups of a reflection (map.frag s3_host_cube, the wet ground). First which surface that is: a pane of glass in front of the
// pre-pass's surface (in no depth: the glass is drawn later), else that surface itself where its material has a reflection in the game, or where it
// is wet ground. Then one mirror ray, and what it finds as the game would draw it; where it finds nothing, the sky (ray_sky), never a cube map under it.
#include "frame_block.glsl"
#include "host_lamp_reach.glsl"
#include "ray_scene.glsl"
#include "ray_shade.glsl"
layout(set = 2, binding = 1) uniform sampler2D scene_depth;
layout(set = 2, binding = 9) uniform samplerCube ray_sky; // the sky alone, as the scene draws it: clouds, haze, exposure and all (vk_renderer.cpp record_reflection `sky`)
layout(push_constant) uniform Push {
    mat4 clip_to_world;
    vec4 camera;
    vec4 size;  // xy the picture in pixels, w the frame's exposure (map.frag pc.extra.y x .z)
    uvec4 what; // x map.frag's host_rays.x; how this pass works (vk_renderer.cpp perf_mirror_*): 1024 a 2 x 2 looks for its surface once, 2048 wet ground only where it
                // reflects, 8192 a rough surface sends one ray for 2 x 2 pixels
                // y 2: at half the picture's size, 4: Low's mean of those, and what is clear. z 1: rough surfaces alone, 2: glass and wet ground alone (vk_renderer.cpp RayQuality::mirror)
} pc;
layout(set = 2, binding = 3) uniform sampler2D source; // RAY_LAST: the quarter-size picture of the rough surfaces' rays
// ==== a quarter ==== A rough surface's 16 directions lie in a cone of 0.12: on a screen of 1440 lines 190 pixels to each side for what is as far behind the surface as the
// camera before it. One ray for 4 x 4 pixels, then, and the mean of 4 x 4 of those; the picture they meet is read as wide as a ray's share of the cone, so it is no rougher. They
// are drawn into the corner of the half-size picture, a ray in every pixel of a 2 x 2 (the rest of the picture is left at once): one in four of a 2 x 2 would hold the other three
// up. What is clear (panes, wet ground) is found at half size as before, in the last pass beside the mean (RAY_LAST), with a 2 x 2's own rays where less than OWN_UNDER
// of the 16 are of its surface: a thing of a few pixels, which had the fewest directions, has four more.
layout(constant_id = 2) const uint WAY = 9u; // the what.y this program is drawn with, so that it holds no other's code (9: any)
uint way() { return WAY == 9u ? pc.what.y : WAY; }
#define RAY_LAST (way() == 4u)
const float OWN_UNDER = 12.0;
bool quartered() { return pc.what.z == 0u; } // (Low: all of them in these two passes)
ivec2 half_place(ivec2 px) { return min(2 * px + ivec2((px.x ^ px.y) & 1, px.x & 1), ivec2(pc.size.xy) - 1); } // (another corner of its 2 x 2 for each neighbour: a post one pixel wide is met on every other line)
ivec2 quarter_place(ivec2 px) { return min(4 * px + 3, ivec2(pc.size.xy) - 1); } // (the mean of px - 2 .. px + 1 lies in the middle of px then)
// rgb the reflection (display values, as the cubes'), a the distance of the surface that shows it, 0 none. Negative: a rough surface, whose reflection is the
// mean of 4 x 4 pixels of this pass (8 x 8 with 8192, map.frag s3_read_rays; at half size ray_blur.frag's, what.y 4)
layout(location = 0) out vec4 result;

const float RAY_SOFT = 0.03; // how wide a rough surface's ray reads the picture it meets, a metre a metre (0.002, a pixel's: as sharp as before, each of the 16 a speck of it)

vec3 tone(vec3 x) { // map.frag tone_out
    const vec3 t = clamp(1.0 - x, 0.0, 1.0);
    return clamp(sqrt(max((max(x * 0.25 + 0.75, vec3(1.0)) - t * t) * 0.5, vec3(0.0))) * 1.41, 0.0, 1.0);
}

// The fog and the weather's haze over what is reflected, by its own distance (map.frag host_fog_amount, host_fog_colour)
vec3 veiled(vec3 shown, vec3 direction, float distance) {
    const int mode = int(s3_frame.host_atmos.x);
    float clear = 1.0;
    if (mode > 0) {
        const bool look = s3_frame.host_fog_look.w > 0.0;
        const float most = mode == 1 ? 0.6 : mode == 2 ? 0.75 : 0.88, density = look ? s3_frame.host_fog_look.x : 1.0;
        clear = 1.0 - (1.0 - pow(1.0 - most, density)) * (1.0 - exp(-max(distance - (look ? s3_frame.host_fog_look.y : 60.0), 0.0) / (mode == 1 ? 400.0 : mode == 2 ? 200.0 : 100.0) * density));
    }
    if (s3_frame.host_weather_haze.y > 0.0)
        clear *= 1.0 - s3_frame.host_weather_haze.y * (1.0 - exp(-max(distance - s3_frame.host_weather_haze.z, 0.0) / s3_frame.host_weather_haze.x));
    if (clear >= 1.0) return shown;
    vec3 fog = vec3(0.62, 0.66, 0.72);
    if (s3_frame.host_sky.x != 0.0) fog = tone(ray_sky_diffuse(normalize(vec3(direction.x, 0.6 * length(direction.xz) + 1e-3, direction.z))) / 3.14159265 * s3_frame.host_sky.z);
    if (s3_frame.host_fog_look.w > 0.0) {
        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        if (s3_frame.host_fog_tint.w > 0.0) fog = s3_frame.host_fog_tint.rgb * (dot(fog, luma) / max(dot(s3_frame.host_fog_tint.rgb, luma), 1e-4));
        fog = clamp(fog * s3_frame.host_fog_look.z, 0.0, 1.0);
    }
    return mix(mix(fog, s3_frame.host_weather_fog.rgb, s3_frame.host_weather_fog.w), shown, clear);
}

layout(set = 0, binding = 6) uniform sampler shadow_point_sampler; // map.frag's

float wx_hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); } // map.frag's three
float wx_noise(vec2 p) {
    const vec2 i = floor(p), f = fract(p), u = f * f * (3.0 - 2.0 * f);
    return mix(mix(wx_hash(i), wx_hash(i + vec2(1.0, 0.0)), u.x), mix(wx_hash(i + vec2(0.0, 1.0)), wx_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float wx_fbm(vec2 p) {
    float sum = 0.0, amplitude = 0.5;
    for (int i = 0; i < 4; ++i) sum += amplitude * wx_noise(p), p = mat2(1.6, 1.2, -1.2, 1.6) * p + vec2(17.3, -9.1), amplitude *= 0.5;
    return sum / 0.9375;
}
// Whether map.frag's wet ground can reflect at p (its `film`, a little wider: its normal is the smooth one, and it looks beside its own pixel)
bool reflects_wet(vec3 p, vec3 n) {
    const float wet = s3_frame.host_weather_ground.y, amount = clamp(s3_frame.host_weather_extra.w, 0.0, 1.0);
    if (n.y <= 0.7 || (wet <= 0.35 && amount <= 0.0)) return false; // (a film under 0.35 does not reflect)
    if (wet <= 0.35) { // After Rain: puddles alone, in the high places of their field (map.frag `stands`, `margin`)
        const float field = wx_fbm(p.xz * 0.16) + 0.25 * wx_noise(p.xz * 1.3);
        // (its margin's outer four tenths are damp and show nothing: they sent half of all these rays)
        if (n.y < 0.9 || field < 0.75 + 0.2 * pow(1.0 - amount, 1.5) - 0.6 * (0.05 + 0.05 * amount)) return false;
    }
    const vec4 o = s3_frame.host_weather_occl; // under a roof it is dry: where nothing round p, as far as map.frag host_weather_open looks (3.25 cells), is open
    const vec2 uv = (p.xz - o.xy) * o.z;
    if (o.w == 0.0 || (s3_frame.host_weather_parts.x & 32u) != 0u || any(lessThanEqual(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return true;
    const float cell = 1.0 / float(textureSize(sampler2D(host_weather_occlusion, shadow_point_sampler), 0).x);
    const float over = s3_frame.host_weather_occl_depth.x - p.y - 0.3;
    for (int k = 0; k < 5; ++k) { // (the middle and the four corners of 7 x 7)
        const vec2 at = k == 4 ? vec2(0.0) : 2.5 * vec2((k & 1) * 2 - 1, (k & 2) - 1);
        if (any(greaterThan(s3_frame.host_weather_occl_depth.y * textureGather(sampler2D(host_weather_occlusion, shadow_point_sampler), uv + cell * at), vec4(over)))) return true;
    }
    return false;
}

// What is under a pixel, seen from the camera: 0 nothing the rays know, 1 a pane of glass, 2 a surface, 3 one with a reflection in the game, 4 the sky; which triangle, where
// on it, and its corners round the camera
struct Under { uint what, geometry, primitive; float distance; vec2 at; vec3 a, ab, ac, normal; };
bool looked(inout Under u, vec3 from, vec3 view, float farthest, uint mask) { // (ray_shade.glsl ray_find's search, without the look of it)
    rayQueryEXT q;
    rayQueryInitializeEXT(q, ray_world, gl_RayFlagsNoneEXT, mask, from, 0.0, view, farthest);
    while (rayQueryProceedEXT(q))
        if (ray_solid(rayQueryGetIntersectionInstanceCustomIndexEXT(q, false) + rayQueryGetIntersectionGeometryIndexEXT(q, false),
                      rayQueryGetIntersectionPrimitiveIndexEXT(q, false), rayQueryGetIntersectionBarycentricsEXT(q, false), 2.0))
            rayQueryConfirmIntersectionEXT(q);
    if (rayQueryGetIntersectionTypeEXT(q, true) == gl_RayQueryCommittedIntersectionNoneEXT) return false;
    u.geometry = rayQueryGetIntersectionInstanceCustomIndexEXT(q, true) + rayQueryGetIntersectionGeometryIndexEXT(q, true);
    u.primitive = rayQueryGetIntersectionPrimitiveIndexEXT(q, true);
    u.distance = rayQueryGetIntersectionTEXT(q, true);
    u.at = rayQueryGetIntersectionBarycentricsEXT(q, true);
    const RayGeometry g = ray_geometry[u.geometry];
    RayWords indices = RayWords(g.indices), vertices = RayWords(g.vertices);
    const uint i = 3u * u.primitive;
    const uvec3 v = uvec3(indices.w[i], indices.w[i + 1u], indices.w[i + 2u]) * 14u;
    const vec3 a = uintBitsToFloat(uvec3(vertices.w[v.x], vertices.w[v.x + 1u], vertices.w[v.x + 2u]));
    u.a = a - pc.camera.xyz;
    u.ab = uintBitsToFloat(uvec3(vertices.w[v.y], vertices.w[v.y + 1u], vertices.w[v.y + 2u])) - a;
    u.ac = uintBitsToFloat(uvec3(vertices.w[v.z], vertices.w[v.z + 1u], vertices.w[v.z + 2u])) - a;
    const vec3 across = cross(u.ab, u.ac);
    u.normal = across / max(length(across), 1e-9);
    if (dot(u.normal, view) > 0.0) u.normal = -u.normal;
    u.what = mask == RAY_GLASS ? 1u : materials[3u * vertices.w[v.z + 10u] + 2u].y != 0u ? 3u : 2u;
    return true;
}
bool wet_ground() { return s3_frame.host_weather_ground.y > 0.0 || s3_frame.host_weather_extra.w > 0.0; }
Under under(vec3 view, float depth, float far, float slope, bool panes, bool solid) {
    Under u;
    u.what = depth > 1e-6 ? 0u : 4u, u.geometry = u.primitive = 0u, u.distance = 0.0, u.at = vec2(0.0), u.a = u.ab = u.ac = u.normal = vec3(0.0);
    // a pane, then the pre-pass's own surface, by a ray that starts just before it. (One search in the program for both: each has its own code and registers in every pixel's.)
    const float back = 0.02 + 0.004 * far + min(slope, 0.5 * far); // (4x: the depth is the pixel's first sample's)
    const int last = depth > 1e-6 && solid ? 2 : 1;
    for (int k = panes ? 0 : 1; k < last; ++k) {
        const float from = k == 0 ? 0.0 : far - back;
        if (looked(u, pc.camera.xyz + view * from, view, k == 0 ? far : 2.0 * back, k == 0 ? RAY_GLASS : RAY_STILL)) { u.distance += from; break; }
    }
    return u;
}

// What a ray finds, in the screen's own numbers
vec3 reflected(vec3 from, vec3 mirrored, float farthest, uint mask, float spread) {
    const RayHit there = ray_find(from, mirrored, farthest, mask, spread);
    // (under the horizon, past the map's edge or over the sea, which no ray meets: the horizon's, as map.frag ocean_sky; the dome is dark there)
    if (!there.found) return textureLod(ray_sky, vec3(mirrored.x, max(mirrored.y, 0.0175 * length(mirrored.xz)), mirrored.z), 0.0).rgb;
    if (there.glow > 0.0) return veiled(tone(there.colour * there.glow * pc.size.w), mirrored, there.distance);
    vec3 light = ray_lamp_light(there.place, there.normal);
    const vec3 baked = s3_frame.host_light.x == 0.0 ? ray_baked(there) : vec3(-1.0);
    if (baked.x >= 0.0) light += baked * ((ray_own_sky() ? host_sky_level() : 1.0) * mix(1.0, s3_frame.host_weather_light.z, s3_frame.host_weather.y)); // without Dynamic Lighting: the lightmap's light, the sun in it
    else {
        light += ray_sky_light(there.normal) * ray_baked_open(there);
        const vec3 sun = ray_sun_direction();
        const float facing = dot(there.normal, sun);
        const vec3 direct = ray_sun_light() * max(facing, 0.0);
        // (no ray for a sun under a fiftieth of the other light there: a low or a night sky's, a wall it grazes)
        if (any(greaterThan(direct, 0.02 * light)) && !ray_blocked(there.place, sun, 0.0, 2000.0, RAY_ALL, 2.0)) light += direct;
    }
    if ((there.flags & 8192u) != 0u) light /= ray_foreign_scale(there); // ==== skate 1 / skate 2 worlds ==== they are drawn at their own games' brightness
    light *= there.piece; // ==== city layer ====
    light *= 1.0 + 2.2 * s3_frame.host_weather.w; // ==== weather ==== the lightning's
    // what the world's own programs make of the same light: their overlays, details and terms dim the bare picture x light, each by its own amount. HOST, measured
    // (SKATE3_RAYS=272 beside the picture itself, University by day and by night): sunlit ground 0.35, trees 0.43, walls 0.29 .. 0.48, the median pixel 0.6.
    const float shown = 0.45;
    return veiled(tone(there.colour * light * (pc.size.w * shown)), mirrored, there.distance);
}

// The rough surfaces' mean round a pixel of the half-size picture: the 4 x 4 of the quarter-size one round its 2 x 2, as far as they lie on its plane. a how many of the 16 do.
// The four pixels of the 2 x 2 share the reads; where none of the 16 is rough, one look each.
float on_plane(float away, ivec2 at, ivec2 own, float depth, vec2 slope) { // (away: below 0, ray_mirror.frag's distance. In this projection a plane's depth is straight across the screen)
    // (at 4x `depth` is the pixel's first sample's, 0.125 and 0.375 of a pixel from the middle that `away` is of: ground far off, seen flat, would be on no plane of its own)
    const float off = abs(-1.0 / (away * pc.clip_to_world[2].w) - (depth + dot(slope, vec2(at - own)))) - 0.4 * (abs(slope.x) + abs(slope.y));
    return clamp(2.0 - 100.0 * max(off, 0.0) / depth, 0.0, 1.0);
}
vec4 gathered(ivec2 px, ivec2 own, float depth, vec2 slope) {
    const ivec2 start = (px >> 1) - 2, last = (ivec2(pc.size.xy) + 3) / 4 - 1;
    const int lane = (px.x & 1) + 2 * (px.y & 1);
    bool rough = any(lessThan(textureGather(source, vec2(start + 2 * ivec2(lane & 1, lane >> 1) + 1) / vec2(textureSize(source, 0)), 3), vec4(0.0)));
    const bool across = subgroupQuadSwapHorizontal(rough), down = subgroupQuadSwapVertical(rough), opposite = subgroupQuadSwapDiagonal(rough);
    vec4 sum = vec4(0.0);
    if (!(rough || across || down || opposite)) return sum;
    for (int y = 0; y < 4; ++y) {
        const vec4 mine = texelFetch(source, clamp(start + ivec2(lane, y), ivec2(0), last), 0);
        const vec4 four[4] = vec4[4](subgroupQuadBroadcast(mine, 0u), subgroupQuadBroadcast(mine, 1u), subgroupQuadBroadcast(mine, 2u), subgroupQuadBroadcast(mine, 3u));
        for (int x = 0; x < 4; ++x)
            if (four[x].a < 0.0) sum += vec4(four[x].rgb, 1.0) * on_plane(four[x].a, quarter_place(clamp(start + ivec2(x, y), ivec2(0), last)), own, depth, slope);
    }
    return sum;
}

void main() {
    result = vec4(0.0);
    const ivec2 px = ivec2(gl_FragCoord.xy);
    const bool rays = !RAY_LAST && way() == 2u && quartered(); // one ray for 4 x 4 pixels, in the corner (whole 2 x 2 of it)
    if (rays && any(greaterThanEqual(px, (ivec2(pc.size.xy) + 7) / 8 * 2))) return;
    const uint only = rays ? 1u : pc.what.z;
    const ivec2 at = rays ? quarter_place(px) : RAY_LAST || way() == 2u ? half_place(px) : px;
    const float depth = texelFetch(scene_depth, at, 0).r;
    const vec4 h = pc.clip_to_world * vec4((vec2(at) + 0.5) / pc.size.xy * 2.0 - 1.0, max(depth, 1e-6), 1.0);
    const float along = 1.0 / h.w;                // the pixel's distance along the view, as gl_FragCoord.w has it
    const float far = min(length(h.xyz) * along, 400.0);
    const float apart = rays ? 0.25 : RAY_LAST || way() == 2u ? 0.5 : 1.0, slope = apart * fwidth(far);
    const vec3 view = normalize(h.xyz), right = apart * dFdx(view), down = apart * dFdy(view);
    vec4 sum = vec4(0.0);
    bool few = false;
    vec2 tilt = vec2(0.0); // how much a plane's depth changes in a pixel, toward the neighbour nearer in depth (ray_smooth.frag: two looks for five depths)
    if (RAY_LAST) {
        const vec2 full = 1.0 / vec2(textureSize(scene_depth, 0));
        const vec4 before = textureGather(scene_depth, vec2(at) * full), after = textureGather(scene_depth, vec2(at + 1) * full);
        const vec2 on = mix(after.zx - before.y, vec2(1e9), equal(at + 1, ivec2(pc.size.xy))), back = mix(before.y - before.xz, vec2(1e9), equal(at, ivec2(0)));
        tilt = mix(on, back, lessThan(abs(back), abs(on)));
        sum = gathered(px, at, max(depth, 1e-6), tilt);
        few = depth > 1e-6 && sum.a < OWN_UNDER;
        const bool across = subgroupQuadSwapHorizontal(few), below = subgroupQuadSwapVertical(few), opposite = subgroupQuadSwapDiagonal(few);
        few = few || across || below || opposite;
    }
    const bool panes = only != 1u, solid = (only != 2u && (!RAY_LAST || few)) || wet_ground();
    const bool itself = (pc.what.x & 256u) != 0u; // (256, SKATE3_RAYS alone: every surface as a mirror would show it, beside the real picture)
    const bool share = (pc.what.x & 1024u) != 0u, quarter = (pc.what.x & 8192u) != 0u;
    // The top left pixel of a 2 x 2 looks for its surface; the others ask whether their own line of sight meets the same triangle where their own depth is, and look for
    // themselves where it does not. (The city's triangles are far larger than four pixels. A pane whose edge misses that pixel has no ray in the others: map.frag takes the ones beside them.)
    const bool corner = ((px.x | px.y) & 1) == 0;
    bool lone = false; // (8192) the top left pixel's ray is not of this surface: a thing narrower than two pixels may have none, so this pixel sends its own (map.frag s3_read_rays)
    Under u;
    u.what = u.geometry = u.primitive = 0u, u.distance = 0.0, u.at = vec2(0.0), u.a = u.ab = u.ac = u.normal = vec3(0.0);
    bool search = corner || !share;
    float beside = -1.0; // (8192) how far the top left pixel's rough surface is
    for (int turn = share ? 0 : 1; turn < 2; ++turn) {
        if (search) u = under(view, depth, far, slope, panes, solid);
        if (turn == 1) break;
        Under t;
        t.what = subgroupQuadBroadcast(u.what, 0u), t.geometry = subgroupQuadBroadcast(u.geometry, 0u), t.primitive = subgroupQuadBroadcast(u.primitive, 0u);
        t.a = subgroupQuadBroadcast(u.a, 0u), t.ab = subgroupQuadBroadcast(u.ab, 0u), t.ac = subgroupQuadBroadcast(u.ac, 0u), t.normal = subgroupQuadBroadcast(u.normal, 0u);
        search = false;
        if (corner) continue;
        const vec3 p = cross(view, t.ac), q = cross(t.ab, t.a);
        const float d = dot(t.ab, p);
        t.at = vec2(-dot(t.a, p), dot(view, q)) / d;
        t.distance = dot(t.ac, q) / d;
        const bool meets = abs(d) > 1e-12 && t.at.x >= 0.0 && t.at.y >= 0.0 && t.at.x + t.at.y <= 1.0;
        // (how far the triangle runs away in half a pixel, not how far the depth does: at an edge that is another thing's)
        const float half_step = 0.5 * t.distance * (abs(dot(t.normal, right)) + abs(dot(t.normal, down))) / max(abs(dot(t.normal, view)), 1e-4);
        bool same = t.what == 4u ? depth <= 1e-6 : !solid && t.what == 0u ? depth > 1e-6 : t.what == 1u ? meets && t.distance > 0.0 && t.distance < far
                                                 : t.what != 0u && meets && depth > 1e-6 && abs(t.distance - far) <= 0.01 + 0.002 * far + min(half_step, 0.25 * far);
        if (same && (t.what & 2u) != 0u && ray_geometry[t.geometry].cuts != uvec2(0u)) same = ray_solid(t.geometry, t.primitive, t.at, 2.0); // (a leaf's holes)
        beside = t.what == 3u ? t.distance : -1.0;
        u = t; // (kept where it is the same: else the second turn's search goes over it)
        search = !same;
    }
    if (quarter && !corner && search) lone = beside < 0.0 || abs(beside - u.distance) > 0.02 * u.distance + 0.02;
    if (!RAY_LAST && (u.what == 0u || u.what == 4u)) return;
    const vec3 surface = pc.camera.xyz + view * u.distance;
    const bool wet = (u.what & 2u) != 0u && ((pc.what.x & 2048u) != 0u ? reflects_wet(surface, u.normal) : u.normal.y > 0.7 && wet_ground());
    const bool rough = u.what == 3u && !wet && !itself;
    bool send = u.what == 1u || wet || rough || (itself && (u.what & 2u) != 0u);
    if (only == (rough ? 2u : 1u)) send = false; // (the other pass's)
    if (rough && (quarter && !corner && !lone)) send = false; // (map.frag s3_read_rays takes the mean of 4 x 4 of these)
    if (RAY_LAST && rough && !few) send = false; // (the mean has it)
    if (!RAY_LAST && !send) return;
    vec3 mirrored = reflect(view, u.normal);
    if (rough && !lone) { // (a lone one's stands for itself, by the middle of the cone: it must not change from pixel to pixel)
        // Stone, asphalt, tiles are no mirrors (user, 2026-12-29: the kerb showed the cafe's awning as clear as glass): one of 16 directions in a cone of
        // 0.12 round the mirror's, another for each pixel of 4 x 4 (each 2 x 2 of 8 x 8), so their mean has no noise. What touches the surface stays clear, what is far off is soft.
        const uvec2 cell = (quarter ? uvec2(px) >> 1u : uvec2(px)) & 3u;
        const float k = float(cell.x + 4u * cell.y), turn = 2.39996 * k, wide = 0.12 * sqrt((k + 0.5) / 16.0);
        const vec3 side = normalize(cross(mirrored, abs(mirrored.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
        mirrored += (side * cos(turn) + cross(side, mirrored) * sin(turn)) * wide;
        mirrored = normalize(mirrored + u.normal * max(0.01 - dot(mirrored, u.normal), 0.0)); // (never into the surface)
    }
    vec4 seen = vec4(0.0);
    if (send) seen = vec4(reflected(itself ? pc.camera.xyz : surface + u.normal * (0.004 + (u.what == 1u ? 0.001 * u.distance : 0.0)), itself ? view : mirrored,
                                    itself ? 1.001 * u.distance + 0.01 : 300.0, !itself ? RAY_ALL : u.what == 1u ? RAY_GLASS : RAY_STILL, itself ? 0.0005 : rough ? RAY_SOFT : 0.002),
                          (rough ? -1.0 : 1.0) * u.distance / length(h.xyz));
    result = seen;
    if (!RAY_LAST) return;
    if (few) { // the 2 x 2's own rays beside what there is of the 16
        const vec4 four[4] = vec4[4](subgroupQuadBroadcast(seen, 0u), subgroupQuadBroadcast(seen, 1u), subgroupQuadBroadcast(seen, 2u), subgroupQuadBroadcast(seen, 3u));
        for (int k = 0; k < 4; ++k)
            if (four[k].a < 0.0) sum += vec4(four[k].rgb, 1.0) * on_plane(four[k].a, half_place((px & ~1) + ivec2(k & 1, k >> 1)), at, max(depth, 1e-6), tilt);
    }
    if (result.a > 0.0 || u.what == 1u || u.what == 4u || wet || (few && u.what != 3u) || sum.a <= 0.0) return;
    result = vec4(sum.rgb / sum.a, -along);
}
