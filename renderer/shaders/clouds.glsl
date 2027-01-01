// SPDX-License-Identifier: GPL-3.0-only
// ==== clouds ==== (HOST, Community Edition; not TU3) what the Clouds pack's shaders share. Positions are metres round the camera.
layout(binding = 0) uniform sampler2D cloud_colour; // march: the last frame's; draw: this one's. rgb the light (premultiplied), a the cover
layout(binding = 1) uniform sampler2D cloud_place;  // r how far away the cloud is (0: none), g how many frames are in it
layout(binding = 2) uniform sampler3D cloud_noise;  // tools/clouds/make_noise.py
layout(binding = 3, std140) uniform Clouds {
    mat4 to_world;    // clip -> world round the camera
    mat4 to_clip;     // its inverse
    mat4 last_clip;   // the last frame's to_clip
    vec4 camera;      // world; w the clock (s, 0..1200)
    vec4 last_camera; // world; w seconds since then
    vec4 sun;         // unit, toward it; w the sky's light level 0..1
    vec4 look;        // x cover 0..1, y steps, z the frame's number, w 1: the last frame's picture can be used
    vec4 layer;       // x bottom, y top (world height), zw the wind (m/s along x and z, whole tiles in the clock's 1200 s)
    vec4 size;        // xy the march's size in pixels, zw the picture's
    vec4 storm;       // rgb the Weather mod's cloud colour, w how much of the sky is its (0: a fair day)
    vec4 flash;       // xyz toward the lightning, w its light now
    vec4 ground;      // the shadow map: xy its middle (world x / z where a sun ray meets height 0), z its half size (m), w how strong
    vec4 map;         // this game's look: x how light the clouds' shaded side is, y how far away the shadows are lost in the haze (m), zw the hue of the map's own sky, red and blue against green (its clouds take it when it is dark; 0: a custom sky)
} c;
vec2 sun_slope() { return c.sun.xz / max(c.sun.y, 0.3); } // (a low sun's shadows are kept from running off for kilometres)
const float reach = 15000.0; // metres; the sky takes over toward it
