// HOST performance (research/PERFORMANCE.md): whether the solvers' inline reference lane operations may run (vmx_reference_fast.hpp).
#include "vmx_reference_fast.hpp"
#include "skate3/joint_solver.hpp"
#include <intrin.h>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string_view>

namespace skate3::research {
namespace {
bool cpu_has_fma3() {
    int r[4]{};
    __cpuid(r, 0);
    if (r[0] < 1) return false;
    __cpuid(r, 1);
    const bool fma = (r[2] >> 12) & 1, osxsave = (r[2] >> 27) & 1, avx = (r[2] >> 28) & 1;
    if (!fma || !osxsave || !avx) return false;
    return (_xgetbv(0) & 6) == 6; // the OS saves XMM and YMM state (VEX-encoded instructions usable)
}
bool cpu_has_sse41() {
    int r[4]{};
    __cpuid(r, 1);
    return ((r[2] >> 9) & 1) && ((r[2] >> 19) & 1); // SSSE3, SSE4.1
}
bool env_is(const char* name, std::string_view value) {
    char* v = nullptr;
    std::size_t n = 0;
    const bool is = _dupenv_s(&v, &n, name) == 0 && v && std::string_view(v) == value;
    std::free(v);
    return is;
}
bool start_fma3() {
    if (env_is("SKATE3_TEST_NO_FMA3", "1")) _set_FMA3_enable(0); // test aid: this processor as one without FMA3, the C library's functions too
    else if (cpu_has_fma3()) return true;
    return false;
}
std::atomic<bool>& wanted() {
    static std::atomic<bool> w{!env_is("SKATE3_SOLVER_FAST", "0")};
    return w;
}
} // namespace

bool fast::has_fma3 = start_fma3();

bool fast::active() {
    static const bool hardware = cpu_has_sse41();
    return hardware && wanted().load(std::memory_order_relaxed);
}
bool fast::reference_build(const JointBuildOps& o) {
    if (!active()) return false;
    static const FeatureOps r = reference_feature_candidate();
    const auto& x = o.feature;
    return x.vector.add == r.vector.add && x.vector.multiply == r.vector.multiply && x.vector.fused_multiply_add == r.vector.fused_multiply_add &&
           x.negative_multiply_subtract == r.negative_multiply_subtract && x.dot3 == r.dot3;
}
bool fast::add4(VectorWords& r, const VectorWords& a, const VectorWords& b) {
    const __m128i x = load(a), y = load(b);
    if (any_nan(x) || any_nan(y)) return false;
    r = store(flush4(pi(_mm_add_ps(ps(flush4(x)), ps(flush4(y))))));
    return true;
}
bool fast::sub4(VectorWords& r, const VectorWords& a, const VectorWords& b) { // a + (-b)
    const __m128i x = load(a), y = _mm_xor_si128(load(b), sign4());
    if (any_nan(x) || any_nan(y)) return false;
    r = store(flush4(pi(_mm_add_ps(ps(flush4(x)), ps(flush4(y))))));
    return true;
}
bool fast::mul4(VectorWords& r, const VectorWords& a, const VectorWords& b) {
    const __m128i x = load(a), y = load(b);
    if (any_nan(x) || any_nan(y)) return false;
    r = store(flush4(pi(_mm_mul_ps(ps(flush4(x)), ps(flush4(y))))));
    return true;
}
bool fast::madd4(VectorWords& r, const VectorWords& a, const VectorWords& b, const VectorWords& c) {
    const __m128i x = load(a), y = load(b), z = load(c);
    if (any_nan(x) || any_nan(y) || any_nan(z)) return false;
    r = store(flush4(pi(fmadd(ps(flush4(x)), ps(flush4(y)), ps(flush4(z))))));
    return true;
}
bool fast::nmsub4(VectorWords& r, const VectorWords& a, const VectorWords& b, const VectorWords& c) { // -fma(a, b, -c), signs by xor as Row
    const __m128i x = load(a), y = load(b), z = load(c);
    if (any_nan(x) || any_nan(y) || any_nan(z)) return false;
    const __m128 t = fmadd(ps(flush4(x)), ps(flush4(y)), ps(_mm_xor_si128(flush4(z), sign4())));
    r = store(flush4(_mm_xor_si128(pi(t), sign4())));
    return true;
}
std::uint32_t fast::dot3(const VectorWords& a, const VectorWords& b) { // (p0 + p1) + (p2 + 0); anything not finite, NaN operands too: 7FC00000
    const __m128i p = _mm_and_si128(flush4(pi(_mm_mul_ps(ps(flush4(load(a))), ps(flush4(load(b)))))), _mm_setr_epi32(-1, -1, -1, 0));
    const __m128 s = ps(flush4(pi(_mm_hadd_ps(ps(p), ps(p)))));
    const auto w = flush(static_cast<std::uint32_t>(_mm_cvtsi128_si32(pi(_mm_add_ss(s, _mm_movehdup_ps(s))))));
    return (w & 0x7F800000u) == 0x7F800000u ? 0x7FC00000u : w;
}
VectorWords fast::perm(const VectorWords& a, const VectorWords& b, const VectorWords& c) { // a guest byte k sits at k ^ 3 in host-order words
    const __m128i m = load(c), k = _mm_xor_si128(_mm_and_si128(m, _mm_set1_epi8(15)), _mm_set1_epi8(3));
    return store(_mm_blendv_epi8(_mm_shuffle_epi8(load(a), k), _mm_shuffle_epi8(load(b), k), _mm_slli_epi32(m, 3))); // bit 4 of a control byte: from b
}
void set_reference_fast_path(bool enabled) { wanted().store(enabled, std::memory_order_relaxed); }
bool reference_fast_path_active() { return fast::active(); }
} // namespace skate3::research

#ifndef _DLL
// ==== old processors ==== the playtest exe's std::fma on floats (hundreds of calls): the linker takes this one before the built-in C library's, which
// without FMA3 is software and many times slower. The same bits. A build on the shared C library (preset `game`) cannot replace it and keeps that one.
#pragma function(fmaf)
extern "C" float __cdecl fmaf(float a, float b, float c) { return skate3::research::fast::fmadd(a, b, c); }
#endif
