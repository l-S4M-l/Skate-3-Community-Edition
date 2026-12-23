#pragma once
// HOST performance (research/PERFORMANCE.md): inline forms of reference_vmx_math.cpp's lane operations for the solver passes.
// The reference backend reaches every VMX lane through a function pointer and the CRT's fmaf; these do the same IEEE single
// operations on the same (flushed) operands in the same order, so each lane's bits are identical:
// - add / multiply: flush(vf(a) op vf(b)); IEEE add and multiply are commutative for non-NaN operands.
// - fused / nmsub: flush(fma(vf(a), vf(b), vf(c))) and flush(-fma(vf(a), vf(b), -vf(c))); the FMA3 instruction rounds a fused
//   multiply-add exactly as IEEE 754 requires, as does the CRT's fmaf (checked: 125M cases, research/PERFORMANCE.md).
// - min / max: (flush(a) < flush(b)) ? flush(a) : flush(b) is SSE minps(flush(a), flush(b)) lane for lane (NaN -> second).
// Any NaN operand of an arithmetic op goes to the backend's own function (NaN payload rules depend on instruction forms).
// Without FMA3 (or with the fast path switched off) the solvers keep the per-lane backend calls.
#include "skate3/joint_builder.hpp"
#include <immintrin.h>
#include <bit>
#include <cmath>
#include <cstdint>

namespace skate3::research::fast {
// True when the CPU has FMA3 + AVX with OS-saved YMM state and the fast path is not switched off (SKATE3_SOLVER_FAST=0 or
// set_reference_fast_path(false)). vmx_reference_fast.cpp.
bool active();

inline float f(std::uint32_t w) { return std::bit_cast<float>(w); }
inline std::uint32_t u(float x) { return std::bit_cast<std::uint32_t>(x); }
inline std::uint32_t flush(std::uint32_t w) { return (w & 0x7F800000u) == 0 ? w & 0x80000000u : w; }
inline float vf(std::uint32_t w) { return f(flush(w)); }
inline bool nan(float x) { return (u(x) & 0x7FFFFFFFu) > 0x7F800000u; }
inline float fma3(float a, float b, float c) { return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(a), _mm_set_ss(b), _mm_set_ss(c))); }

// One lane (scalar). `B` is the backend (Binary32Ops + negative_multiply_subtract) for NaN operands.
template <class B> struct Scalar {
    const B& b;
    float add(float x, float y) const { return nan(x) || nan(y) ? b.vector.add(x, y) : f(flush(u(vf(u(x)) + vf(u(y))))); }
    float multiply(float x, float y) const { return nan(x) || nan(y) ? b.vector.multiply(x, y) : f(flush(u(vf(u(x)) * vf(u(y))))); }
    float fused(float x, float y, float z) const {
        return nan(x) || nan(y) || nan(z) ? b.vector.fused_multiply_add(x, y, z) : f(flush(u(fma3(vf(u(x)), vf(u(y)), vf(u(z))))));
    }
    float nmsub(float x, float y, float z) const {
        return nan(x) || nan(y) || nan(z) ? b.negative_multiply_subtract(x, y, z) : f(flush(u(-fma3(vf(u(x)), vf(u(y)), -vf(u(z))))));
    }
};

// Four lanes. Words in, words out (VectorWords = std::array<std::uint32_t, 4>).
inline __m128i load(const VectorWords& v) { return _mm_loadu_si128(reinterpret_cast<const __m128i*>(v.data())); }
inline VectorWords store(__m128i x) { VectorWords r; _mm_storeu_si128(reinterpret_cast<__m128i*>(r.data()), x); return r; }
inline __m128i flush4(__m128i w) { // lanes with a zero exponent keep only their sign
    const __m128i zero_exponent = _mm_cmpeq_epi32(_mm_and_si128(w, _mm_set1_epi32(0x7F800000)), _mm_setzero_si128());
    return _mm_andnot_si128(_mm_and_si128(zero_exponent, _mm_set1_epi32(0x7FFFFFFF)), w);
}
inline bool any_nan(__m128i w) { // |lane| > +inf as integers
    return _mm_movemask_epi8(_mm_cmpgt_epi32(_mm_and_si128(w, _mm_set1_epi32(0x7FFFFFFF)), _mm_set1_epi32(0x7F800000))) != 0;
}
inline __m128i sign4() { return _mm_set1_epi32(static_cast<int>(0x80000000u)); }
inline __m128 ps(__m128i x) { return _mm_castsi128_ps(x); }
inline __m128i pi(__m128 x) { return _mm_castps_si128(x); }

// A solver row with every value in a register (joint_solver.cpp's joint / drive rows, contact_solver.cpp's contact rows).
namespace kernel {
// +0 the compiler cannot see as a constant: with a literal zero vector MSVC folds 0 + x to x and fma(a, b, 0) to a * b, which is
// wrong for a -0 operand / product (IEEE: +0 + -0 = +0). Caught by fast_path_identical (skate3_joint_tests).
inline __m128 opaque_zero() {
    static volatile int zero_bits = 0;
    return _mm_castsi128_ps(_mm_set1_epi32(zero_bits));
}
struct Row {
    __m128i nan = _mm_setzero_si128();
    __m128 zero = opaque_zero();
    static __m128 flush(__m128 x) { return ps(flush4(pi(x))); }
    void note(__m128 x) { nan = _mm_or_si128(nan, _mm_cmpgt_epi32(_mm_and_si128(pi(x), _mm_set1_epi32(0x7FFFFFFF)), _mm_set1_epi32(0x7F800000))); }
    __m128 raw(const std::uint32_t* w) { const __m128 x = _mm_loadu_ps(reinterpret_cast<const float*>(w)); note(x); return x; }
    __m128 load(const std::uint32_t* w) { return flush(raw(w)); }
    __m128 add(__m128 a, __m128 b) { const __m128 r = flush(_mm_add_ps(a, b)); note(r); return r; }
    // Sign flips as integer xor (as SimdOp): a float negation next to an FMA may be folded into vfnmadd / vfmsub by the compiler,
    // and -round(a*b - c) is -0 where round(-a*b + c) is +0 on an exact cancellation.
    static __m128 negate(__m128 x) { return ps(_mm_xor_si128(pi(x), sign4())); }
    __m128 sub(__m128 a, __m128 b) { return add(a, negate(b)); } // add(a, -b)
    __m128 madd(__m128 a, __m128 b, __m128 c) { const __m128 r = flush(_mm_fmadd_ps(a, b, c)); note(r); return r; }
    __m128 nmsub(__m128 a, __m128 b, __m128 c) { // -fma(a, b, -c)
        const __m128 r = flush(negate(_mm_fmadd_ps(a, b, negate(c))));
        note(r);
        return r;
    }
    // (a < b) ? a : b and (a > b) ? a : b on flushed words, as an explicit compare + blend: MSVC may swap the operands of
    // _mm_min_ps / _mm_max_ps as if they commuted, and for +-0 or NaN the operand order decides the result.
    static __m128 min(__m128 a, __m128 b) { return _mm_blendv_ps(b, a, _mm_cmplt_ps(a, b)); }
    static __m128 max(__m128 a, __m128 b) { return _mm_blendv_ps(b, a, _mm_cmpgt_ps(a, b)); }
    bool clean() const { return _mm_movemask_epi8(nan) == 0; }
};
inline __m128 zxy(__m128 v) { return _mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 1, 0, 2)); } // {z, x, y, w}
inline __m128 yzx(__m128 v) { return _mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 0, 2, 1)); } // {y, z, x, w}
template <int L> __m128 splat(__m128 v) { return _mm_shuffle_ps(v, v, _MM_SHUFFLE(L, L, L, L)); }
inline void store(std::uint32_t* w, __m128 v) { _mm_storeu_ps(reinterpret_cast<float*>(w), v); }
} // namespace kernel

// The transcribed builders' operations (listing_machine.hpp) on four lanes at once. Not inline, so that no operand is a constant to
// the compiler (see opaque_zero). False: a NaN operand, `r` untouched; the caller goes through the backend lane by lane.
bool reference_build(const JointBuildOps& o); // the reference backend, and active()
bool add4(VectorWords& r, const VectorWords& a, const VectorWords& b);
bool sub4(VectorWords& r, const VectorWords& a, const VectorWords& b);
bool mul4(VectorWords& r, const VectorWords& a, const VectorWords& b);
bool madd4(VectorWords& r, const VectorWords& a, const VectorWords& b, const VectorWords& c);
bool nmsub4(VectorWords& r, const VectorWords& a, const VectorWords& b, const VectorWords& c);
std::uint32_t dot3(const VectorWords& a, const VectorWords& b);
VectorWords perm(const VectorWords& a, const VectorWords& b, const VectorWords& c);
} // namespace skate3::research::fast
