// SPDX-License-Identifier: GPL-3.0-only
// ==== squeeze ==== (research/PERFORMANCE.md section 24) the arithmetic of the translated programs, by the names tools/shader_fold.py
// name_idioms gives the console's rules. The Xenos multiplies 0 by anything to 0, adds a rounding offset to every texture coordinate,
// keeps the order of every operation (`precise`) and takes the gradients of a coordinate by hand: each costs instructions and
// registers on every operation of every pixel, and none shows on a finite value.
//   SKATE3_PC_MATH   a PC GPU's arithmetic: free to fuse and reorder, built-in minimum and maximum, the sampler's own gradients
//   without it       as the console computes (the SPIR-V of the programs as they were before the names)
#ifdef SKATE3_PC_MATH
#define s3_precise
#define s3_z1(zero, x) (x)
#define s3_z2(zero, x) (x)
#define s3_z3(zero, x) (x)
#define s3_z4(zero, x) (x)
#define s3_vmax(a, b) max(a, b)
#define s3_vmin(a, b) min(a, b)
#define s3_smax(a, b) max(a, b)
#define s3_smin(a, b) min(a, b)
#define s3_texel_offset(x) 0.0
// (0 x infinity is 0 on the console, not a number here: the three functions that make an infinity from a 0 stay finite instead)
#define s3_rcp(x) (1.0 / (abs(x) < 1e-30 ? 1e-30 : (x)))
#define s3_rsq(x) inversesqrt(max(x, 1e-37))
#define s3_lg2(x) log2(max(x, 1e-37))
#define s3_whole_mask()
#else
#define s3_precise precise
#define s3_z1(zero, x) ((zero) == 0.0) ? 0.0 : x
#define s3_z2(zero, x) mix(x, vec2(0.0), equal(zero, vec2(0.0)))
#define s3_z3(zero, x) mix(x, vec3(0.0), equal(zero, vec3(0.0)))
#define s3_z4(zero, x) mix(x, vec4(0.0), equal(zero, vec4(0.0)))
#define s3_vmax(a, b) mix(b, a, greaterThanEqual(a, b))
#define s3_vmin(a, b) mix(b, a, lessThan(a, b))
#define s3_smax(a, b) (a >= b) ? a : b
#define s3_smin(a, b) (a < b) ? a : b
#define s3_texel_offset(x) x
#define s3_rcp(x) 1.0 / x
#define s3_rsq(x) inversesqrt(x)
#define s3_lg2(x) log2(x)
#define s3_whole_mask() gl_SampleMask[0] = int(4294967295u)
#endif
