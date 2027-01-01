// SPDX-License-Identifier: GPL-3.0-only
// ==== clouds ==== (HOST) how much cloud is where: the march's, and the shadow's on the ground.
// The noise's tiles divide 14400 m, the wind's way in one turn of the clock (vk_renderer.cpp fill_clouds), so the clock's wrap is not seen; everything that moves with
// the clock below goes whole tiles (or whole turns) in its 1200 s for the same reason.
float gale = length(c.layer.zw) / 12.0; // 0 still, 1 a breeze, 2 windy, 4 stormy
vec3 air(vec3 at) { // moved with the wind, the tops leaning ahead
    const float h = clamp((at.y - c.layer.x) / (c.layer.y - c.layer.x), 0.0, 1.0), lean = h * (0.4 + 0.6 * h) * (120.0 + 180.0 * min(gale, 2.0));
    return vec3(at.x - c.layer.z * c.camera.w - lean, at.y, at.z - c.layer.w * c.camera.w);
}
// The air does not travel as one piece: a slow whirl, 1500 m from wave to wave, carries each place round a circle of its own (a curl: it neither squeezes nor
// thins the cloud), so billows roll and neighbours drift apart. Whole waves in 14400 m, whole turns in 1200 s.
vec3 whirl(vec3 p) {
    const float turns = 5.0 + 17.0 * min(gale, 1.0) + 9.0 * max(gale - 1.0, 0.0);
    const float a = 6.2831853 * (dot(p, vec3(7.0, 4.0, 5.0)) / 14400.0 - turns * c.camera.w / 1200.0);
    return min(28.0 + 22.0 * gale, 65.0) * (cos(a) * vec3(0.581, 0.0, -0.814) + sin(a) * vec3(-0.343, 0.907, -0.245));
}
// How much of the sky is cloud here, and where in its life it is. Besides the wide patches of the sky each cloud has an age, 0..1 in 86 s (14 lives a
// turn), older downwind and other from cloud to cloud: it swells, gaps open along the borders of cells some 400 m wide that turn slowly, the
// pieces go off from its middle, and they are eaten away. What age changes is the same at 1 and at 0 and is taken back while no cloud is there.
struct Sky { float cover; vec3 moved, whirled; float old; }; // moved: how far (m) this air has gone from its cloud's middle; whirled: and in the whirl
float height(vec3 at) { return (at.y - c.layer.x) / (c.layer.y - c.layer.x); }
float torn_at(Sky s) { return min(0.10 + 0.03 * gale, 0.20) + 0.10 * s.old; } // how deep the lumps cut: an old one is torn to shreds
float body(vec3 still, float h, Sky s) { // the big billows alone, over 0 inside
    // flat below, round above; an old one sinks in
    const float shape = smoothstep(0.0, 0.07, h) * (1.0 - mix(0.80, 0.95, s.old) * smoothstep(0.2, 1.0, h));
    // each size of billow has its own way: the smaller, the faster it rises and the further it runs ahead of the wind
    const vec3 p = still - s.moved + s.whirled - vec3(c.layer.z / 6.0, 3.0 + 1.5 * gale, c.layer.w / 6.0) * c.camera.w;
    return texture(cloud_noise, p / vec3(2400.0, 1800.0, 2400.0)).r - (1.0 - s.cover * shape) + (torn_at(s) - 0.08 + 0.15 * s.old) * 0.5; // (what the lumps take is given back, or the sky would clear)
}
Sky sky_at(vec3 at) {
    const float whole = 6.2831853 / 14400.0; // the waves below go whole times into the widest tile
    const vec3 p = air(at);
    const float patches = texture(cloud_noise, vec3(p.x / 14400.0, 0.37, p.z / 14400.0)).r - 0.5;
    // the clouds' middles: the tops of three waves some 1300 m long, bent by the patches
    const vec3 way_x = vec3(10.0, -8.0, -2.0), way_z = vec3(4.0, 8.0, -11.0);
    const vec3 wave = (p.x * way_x + p.z * way_z) * whole + vec3(0.3, 2.1, 4.4) + patches * 3.0;
    const float middle = dot(cos(wave), vec3(1.0 / 3.0));
    const float age = fract(c.camera.w * 14.0 / 1200.0 + p.x / 7200.0 + 0.28 * sin((p.x * 2.0 + p.z * 4.0) * whole + 1.0) + 0.28 * sin((p.x * 4.0 - p.z * 3.0) * whole + 3.0));
    const float alive = smoothstep(0.04, 0.36, age) * (1.0 - smoothstep(0.64, 0.99, age));
    const float back = 1.0 - smoothstep(0.0, 0.10, age), torn = smoothstep(0.28, 0.66, age) + back;
    const float hold = min((1.0 - c.look.x) * 1.45, 1.0); // a closed sky does not come and go
    // (the lift makes up for the times without cloud: fitted so that each setting covers as much sky as without the lives)
    const float full = c.look.x + max(0.42 - 3.6 * (c.look.x - 0.52) * (c.look.x - 0.52), 0.0) + (1.0 - abs(2.0 * c.look.x - 1.0)) * (patches * 0.5 + middle * 0.6);
    Sky s = Sky(clamp(full * (1.0 - hold * (1.0 - alive)), 0.0, 1.0), vec3(0.0), vec3(0.0), smoothstep(0.50, 0.95, age) + back);
    if (s.cover <= 0.0) return s;
    const vec3 turn = sin(wave) * (torn * 95.0 / 16.0);
    s.moved = vec3(dot(turn, way_x), 0.0, dot(turn, way_z));
    s.whirled = whirl(p);
    if (torn <= 0.0) return s;
    if (body(p, height(at), s) <= 0.0) { s.cover = 0.0; return s; } // (no cloud even without the gaps: most of the sky ends here)
    const vec2 cells = texture(cloud_noise, vec3((p.x - s.moved.x) / 4800.0, c.camera.w / 400.0 + at.y / 4800.0, (p.z - s.moved.z) / 4800.0)).ba;
    // their borders are ragged, and the raggedness blows along them
    const vec2 rag = texture(cloud_noise, (p - vec3(s.moved.x + c.layer.z * c.camera.w / 1.5, (4.0 + 2.0 * gale) * c.camera.w, s.moved.z + c.layer.w * c.camera.w / 1.5)) / 1200.0).gb - 0.5;
    const float wide = 0.76 * torn, gap = (1.0 - smoothstep(wide - 0.24, wide + 0.10, dot(cells, vec2(0.75, 0.25)) + dot(rag, vec2(0.34, 0.30)))) * torn;
    s.cover = clamp(full * (1.0 - hold * (1.0 - alive * (1.0 - gap))), 0.0, 1.0);
    return s;
}
float density(vec3 at, Sky s, bool fine) { // at: world
    const float h = height(at);
    if (h <= 0.0 || h >= 1.0 || s.cover <= 0.0) return 0.0;
    const vec3 still = air(at);
    float d = body(still, h, s);
    if (d <= 0.0) return 0.0;
    if (!fine) return min(d * 5.0, 1.0);
    // a young one's edges are crisp, an old one's eaten further in
    d /= mix(0.9, 1.3, s.old);
    // the edges eaten away: lumps, then puffs, then wisps (upside down near the flat bottom, where they trail); they are not drawn out with the pieces.
    // The thin parts hang back in the wind: what cuts them is drawn out on a cloud's far side and pressed together on its near one
    const float time = c.camera.w, rise = gale * time;
    const vec2 wind = c.layer.zw * time;
    vec3 p = still - s.moved * 0.4 + s.whirled * 0.5;
    p.xz -= c.layer.zw * (50.0 / 12.0 / max(1.0, gale * 0.6)) * (1.0 - smoothstep(0.0, 0.45, d));
    const vec3 lump = (p - vec3(wind.x / 1.5, 4.0 * time + 2.0 * rise, wind.y / 1.5)) / 800.0;
    const vec3 puff = (p - vec3(wind.x, 4.0 * time + 3.0 * rise, wind.y)) / 300.0;
    const vec3 wisp = (p - vec3(wind.x * 1.25, 6.0 * time + 3.0 * rise, wind.y * 1.25)) / 90.0;
    float eaten = (1.0 - texture(cloud_noise, lump).r) * torn_at(s);
    if (d <= eaten) return 0.0;
    const float puffs = dot(texture(cloud_noise, puff).gba, vec3(0.55, 0.3, 0.15));
    eaten += mix(puffs, 1.0 - puffs, smoothstep(0.03, 0.07, h)) * mix(0.18, 0.28, s.old); // (a quick turn: halfway through it the puffs cancel out and an edge is bare)
    if (d <= eaten) return 0.0;
    eaten += (1.0 - texture(cloud_noise, wisp).g) * mix(0.07, 0.12, s.old);
    // where the cover is running out what is left is thin: a cloud frays away instead of only getting smaller
    return clamp((d - eaten) * mix(7.2, 6.5, s.old), 0.0, 1.0) * mix(0.3, 1.0, smoothstep(0.08, 0.4, s.cover));
}
