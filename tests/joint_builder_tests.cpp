// Joint row builder 82AE3BC8 candidate tests. Analytic oracles below are
// independent of the Rust reference (they run the built row through the
// joint pass and check the physical effect); the corpus commands feed
// tools/compare_joint_build_reference.
#include "skate3/joint_builder.hpp"
#include "../src/listing_machine.hpp"
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace skate3;
using namespace skate3::research;
unsigned checks = 0;
void require(bool ok, const char* why) { ++checks; if (!ok) throw std::runtime_error(why); }
std::uint32_t u(float x) { return std::bit_cast<std::uint32_t>(x); }
float f(std::uint32_t x) { return std::bit_cast<float>(x); }
template<std::size_t N> void put3(std::array<std::uint32_t, N>& w, unsigned at, float x, float y, float z) { w[at] = u(x); w[at + 1] = u(y); w[at + 2] = u(z); }

// Body at rest at `position`, identity orientation/basis, unit inverse mass and
// identity inverse inertia; state bit 4 (active) set when `active`.
BodyWords body(float x, float y, float z, bool active = true, std::uint32_t reaction = 0) {
    BodyWords b{};
    b[3] = u(1);                                  // quaternion (0,0,0,1)
    put3(b, 4, x, y, z); b[7] = reaction;         // +16 position, +28 reaction (opaque)
    put3(b, 16, 1, 0, 0); put3(b, 20, 0, 1, 0); put3(b, 24, 0, 0, 1); // basis columns
    put3(b, 28, 1, 0, 0); b[31] = u(1);           // +112 packed full, W inverse mass
    put3(b, 32, 1, 1, 0); b[35] = active ? 4u : 0u; // +128 packed split, W state
    return b;
}
JointBuildInputs joint(BodyWords a, BodyWords b, std::uint32_t swing_mode, std::uint32_t twist_mode) {
    JointBuildInputs in;
    in.body_a = a; in.body_b = b;
    in.frames[3] = in.frames[11] = in.frames[19] = u(1); // identity frame orientations, zero anchors
    in.parameters[14] = swing_mode; in.parameters[15] = twist_mode;
    in.context[40] = u(0.25f);                    // +160 time step
    in.joint[7] = 0xA5A5A5A5u; in.joint_address = 0x40001230u;
    return in;
}
// Relative B-A linear correction after one joint pass on resting bodies.
std::array<float, 3> close_once(const JointWords& row, JointOps ops, ReactionWords& a, ReactionWords& b) {
    std::vector<JointConstraint> rows{{row, 0, 1}};
    std::vector<ReactionWords> r{a, b};
    solve_joint_pass(rows, r, ops);
    a = r[0]; b = r[1];
    return {f(b[0]) - f(a[0]), f(b[1]) - f(a[1]), f(b[2]) - f(a[2])};
}

void analytic(JointBuildOps ops, JointOps solve) {
    {   // Opaque words: reaction pointers in arm W, Joint+28 at +76, Joint* at +204.
        const auto row = build_joint_row_candidate(joint(body(0, 0, 0, true, 0x1111u), body(0, 0, 0, true, 0x2222u), 4, 2), ops);
        require(row[3] == 0x1111u && row[7] == 0x2222u, "Arm W lanes keep each body's reaction word (vsel XYZ mask)");
        // 82AE49D8 stores Joint+28 at +76, but 82AE49E0 then stores the whole
        // +64 vector over it: the word never survives.
        require(row[19] != 0xA5A5A5A5u && row[51] == 0x40001230u, "Joint+28 store at +76 is dead; Joint address lands in +204");
        for (unsigned i = 8; i < 16; ++i) require(row[i] == 0, "Accumulators +32/+48 start cleared");
    }
    {   // Separation d along x with no allowance: one pass closes it exactly.
        const float d = 0.25f;
        const auto row = build_joint_row_candidate(joint(body(0, 0, 0), body(d, 0, 0), 4, 2), ops);
        require(f(row[40]) == d / 2 && f(row[44]) == d / 2, "Linear X limits = d / (mA + mB)");
        ReactionWords a{}, b{};
        const auto rel = close_once(row, solve, a, b);
        require(rel[0] == -d && rel[1] == 0 && rel[2] == 0, "Joint closes the separation in one iteration");
    }
    {   // Moving apart at v: the predicted separation is v*dt and is cancelled.
        auto b0 = body(0, 0, 0); b0[9] = u(2.f);    // +36 linear velocity y
        const auto row = build_joint_row_candidate(joint(body(0, 0, 0), b0, 4, 2), ops);
        ReactionWords a{}, b{};
        const auto rel = close_once(row, solve, a, b);
        require(rel[0] == 0 && rel[1] == -0.5f && rel[2] == 0, "Predicted separation v*dt is closed");
    }
    {   // Inactive body: no mass, no inertia (vsel on state bit 4), row stays finite.
        const auto row = build_joint_row_candidate(joint(body(0, 0, 0), body(0.25f, 0, 0, false), 4, 2), ops);
        for (unsigned i = 84; i < 96; ++i) require(row[i] == 0, "Inactive B inertia columns and inverse mass are zero");
        require(f(row[40]) == 0.25f, "All of the correction goes to the active body");
    }
    {   // Skipped angular modes (swing > 3, twist > 1) keep the +-FLT_MAX
        // position bounds, but the rate is still clamped by the velocity
        // allowances (+32 twist, +36 swing): zero allowance opposes the spin,
        // a huge allowance leaves it free.
        auto spinning = body(0, 0, 0); put3(spinning, 12, 0.5f, -1.f, 2.f); // +48 angular velocity
        for (const float allowance : {0.f, 1.0e30f}) {
            auto in = joint(body(0, 0, 0), spinning, 4, 2);
            in.parameters[8] = in.parameters[9] = u(allowance);
            const auto row = build_joint_row_candidate(in, ops);
            std::vector<JointConstraint> rows{{row, 0, 1}};
            std::vector<ReactionWords> r(2);
            solve_joint_pass(rows, r, solve);
            const float spin[3] = {0.5f, -1.f, 2.f};
            for (unsigned i = 0; i < 3; ++i) {
                const float rel = f(r[1][8 + i]) - f(r[0][8 + i]);
                if (allowance == 0) require(rel * spin[i] < 0, "Zero rate allowance opposes the relative spin on every axis");
                else require(rel == 0, "Unbounded rate allowance leaves rotation free");
            }
        }
    }
    JointBuildOps missing = ops; missing.vector_max = nullptr;
    bool caught = false; try { build_joint_row_candidate(joint(body(0, 0, 0), body(0, 0, 0), 0, 0), missing); } catch (const std::exception&) { caught = true; }
    require(caught, "Incomplete backend rejected");
}

// --- differential corpus (SK3JBD01): joint[8], address, frames[20],
// parameters[16], body A[44], body B[44], context[44] in; row[96] out ---
constexpr unsigned in_words = 8 + 1 + 20 + 16 + 44 * 3;
struct Rng { std::uint32_t s; std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float unit() { return static_cast<float>(next() >> 8) / 16777216.f; } };
void put(std::vector<std::uint8_t>& b, std::uint32_t w) { for (int i = 3; i >= 0; --i) b.push_back(static_cast<std::uint8_t>(w >> (8 * i))); }
std::uint32_t get(const std::vector<std::uint8_t>& b, std::size_t at) {
    return (std::uint32_t(b[at]) << 24) | (std::uint32_t(b[at + 1]) << 16) | (std::uint32_t(b[at + 2]) << 8) | b[at + 3];
}
std::vector<std::uint8_t> header(const char* magic, std::uint32_t n) {
    std::vector<std::uint8_t> b(magic, magic + 8);
    for (unsigned i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>(n >> (8 * i)));
    return b;
}
float value(Rng& r) {
    switch (r.next() % 4) {
    case 0: return static_cast<float>(static_cast<int>(r.next() % 33) - 16) * 0.125f;
    case 1: return (r.unit() - 0.5f) * 4.f;
    case 2: return 0.f;
    default: return f((r.next() & 0x807FFFFF) | ((120u + r.next() % 10) << 23));
    }
}
// Unit quaternion (x,y,z,w) when `unit`, raw values otherwise.
void quaternion(Rng& r, std::uint32_t* w, bool unit) {
    float q[4]; for (auto& x : q) x = value(r);
    if (unit) {
        float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        if (n == 0) { q[3] = 1; n = 1; }
        for (auto& x : q) x /= n;
    }
    for (unsigned i = 0; i < 4; ++i) w[i] = u(q[i]);
}
// Host rotation matrix columns of a unit quaternion (corpus input only).
void basis_of(const std::uint32_t* q, std::uint32_t* b) {
    const double x = f(q[0]), y = f(q[1]), z = f(q[2]), w = f(q[3]);
    const double m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
                            {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
                            {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
    for (unsigned c = 0; c < 3; ++c) for (unsigned k = 0; k < 3; ++k) b[4 * c + k] = u(static_cast<float>(m[c][k]));
}
// Even cases are "physical" (every quaternion unit, body basis consistent with
// its orientation, positive inertia); odd cases are raw words. The kind is
// recorded in Joint+0, which 82AE3BC8 never reads.
std::vector<std::uint8_t> corpus() {
    Rng r{0x3BC8u}; constexpr std::uint32_t n = 4096; auto out = header("SK3JBD01", n);
    for (std::uint32_t c = 0; c < n; ++c) {
        const bool physical = c % 2 == 0;
        std::array<std::uint32_t, in_words> w{};
        for (unsigned i = 0; i < 8; ++i) w[i] = r.next();          // Joint+0..+31 (only +28 read)
        w[0] = physical ? 0u : 1u;
        w[8] = r.next();                                            // opaque Joint*
        std::uint32_t* frames = &w[9];
        for (unsigned i = 0; i < 20; ++i) frames[i] = u(value(r));
        quaternion(r, frames, physical || r.next() % 2); quaternion(r, frames + 8, physical || r.next() % 2);
        quaternion(r, frames + 16, physical || r.next() % 2);
        std::uint32_t* p = &w[29];
        for (unsigned i = 0; i < 14; ++i) p[i] = u(std::fabs(value(r)));
        p[12] = u(value(r)); p[13] = u(value(r));                   // thresholds may be negative
        p[14] = r.next() % 6; p[15] = r.next() % 4;                 // swing 0..5, twist 0..3 (incl. skip paths)
        for (unsigned body = 0; body < 2; ++body) {
            std::uint32_t* b = &w[45 + 44 * body];
            for (unsigned i = 0; i < 44; ++i) b[i] = u(value(r));
            quaternion(r, b, physical || r.next() % 2);
            if (physical) {
                basis_of(b, b + 16);
                for (unsigned i : {28u, 29u, 30u, 32u, 33u, 34u}) b[i] = u(std::fabs(f(b[i])) + (i == 28 || i == 32 || i == 33 ? 0.5f : 0.f));
            }
            b[7] = r.next();                                        // +28 reaction pointer (opaque)
            b[35] = (r.next() % 4 ? 4u : 0u) | (r.next() & ~4u & 0xFFu); // +140 state
            b[31] = u(std::fabs(value(r)));                         // +124 inverse mass
        }
        std::uint32_t* ctx = &w[133];
        for (unsigned i = 0; i < 44; ++i) ctx[i] = r.next();
        ctx[40] = r.next() % 2 ? u(1.f / 60.f) : u(std::fabs(value(r)) + 0.0078125f);
        for (auto x : w) put(out, x);
    }
    return out;
}
std::vector<std::uint8_t> evaluate(const std::vector<std::uint8_t>& in, JointBuildOps ops) {
    if (in.size() < 12 || std::memcmp(in.data(), "SK3JBD01", 8) != 0) throw std::runtime_error("Bad joint build corpus header");
    const std::uint32_t n = in[8] | (in[9] << 8) | (in[10] << 16) | (std::uint32_t(in[11]) << 24);
    if (in.size() != 12 + std::size_t(n) * in_words * 4) throw std::runtime_error("Bad joint build corpus length");
    auto out = header("SK3JBO01", n);
    for (std::uint32_t c = 0; c < n; ++c) {
        std::array<std::uint32_t, in_words> w;
        for (unsigned i = 0; i < in_words; ++i) w[i] = get(in, 12 + (std::size_t(c) * in_words + i) * 4);
        JointBuildInputs x;
        std::copy_n(w.begin(), 8, x.joint.begin()); x.joint_address = w[8];
        std::copy_n(w.begin() + 9, 20, x.frames.begin()); std::copy_n(w.begin() + 29, 16, x.parameters.begin());
        std::copy_n(w.begin() + 45, 44, x.body_a.begin()); std::copy_n(w.begin() + 89, 44, x.body_b.begin());
        std::copy_n(w.begin() + 133, 44, x.context.begin());
        for (auto word : build_joint_row_candidate(x, ops)) put(out, word);
    }
    return out;
}
std::vector<std::uint8_t> read_file(const std::string& p) {
    std::ifstream file(p, std::ios::binary); if (!file) throw std::runtime_error("Cannot read " + p);
    return {std::istreambuf_iterator<char>(file), {}};
}
void write_new(const std::string& p, const std::vector<std::uint8_t>& bytes) {
    if (std::filesystem::exists(p)) throw std::runtime_error("Refusing existing output file");
    std::ofstream file(p, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}
} // namespace

// ==== old processors ==== the multiply-add for processors without FMA3 against the instruction: random bits, near cancellations and ties, every
// pair and triple of the special values.
void once_rounded_identical() {
    std::mt19937_64 g(0x0FFA3ull);
    const std::array<std::uint32_t, 18> special{0, 0x80000000u, 1, 0x80000001u, 0x007FFFFFu, 0x807FFFFFu, 0x00800000u, 0x80800000u, 0x3F800000u,
                                                0xBF800000u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x7F800000u, 0xFF800000u, 0x7FC00000u, 0x33800000u, 0xB3800000u, 0x3F800001u};
    const auto same = [&](const VectorWords& a, const VectorWords& b, const VectorWords& c) {
        const auto x = fast::ps(fast::load(a)), y = fast::ps(fast::load(b)), z = fast::ps(fast::load(c));
        const auto want = fast::store(fast::pi(_mm_fmadd_ps(x, y, z))), got = fast::store(fast::pi(fast::once_rounded(x, y, z)));
        for (std::size_t k = 0; k < 4; ++k)
            if (want[k] != got[k] && !(fast::nan(f(want[k])) && fast::nan(f(got[k])))) return false;
        return true;
    };
    for (const auto a : special) for (const auto b : special) for (const auto c : special)
        require(same({a, b, c, a}, {b, c, a, c}, {c, a, b, b}), "once_rounded: special values");
    for (int trial = 0; trial < 3000000; ++trial) {
        VectorWords a{}, b{}, c{};
        for (std::size_t k = 0; k < 4; ++k) {
            const auto v = g(), n = g();
            a[k] = static_cast<std::uint32_t>(v); b[k] = static_cast<std::uint32_t>(v >> 32); c[k] = static_cast<std::uint32_t>(n);
            if (k == 0) continue;                                                              // any bits
            a[k] = (a[k] & 0x80FFFFFFu) | 0x3F000000u; b[k] = (b[k] & 0x807FFFFFu) | 0x3F800000u;
            if (k < 3) c[k] = u(-f(a[k]) * f(b[k])) + static_cast<std::uint32_t>(n >> 60) - 8u; // all but cancels
            else c[k] = (c[k] & 0x807FFFFFu) | (static_cast<std::uint32_t>(90 + (n >> 32) % 64) << 23);
        }
        require(same(a, b, c), "once_rounded: the instruction's bits");
    }
    std::cout << "the multiply-add without FMA3 has the instruction's bits\n";
}

// HOST performance (research/PERFORMANCE.md 24): the builders' four-lane operations must give the same words as the per-lane backend calls: each
// operation on random vectors (normal values, zeros, denormals, infinities, NaNs), then whole joint and drive rows.
void fast_path_identical() {
    if (!reference_fast_path_active()) { std::cout << "fast path unavailable (no SSE4.1): identity check skipped\n"; return; }
    std::mt19937_64 g(0x82AE1AE8ull);
    const auto word = [&](unsigned special_per_1000) -> std::uint32_t {
        const auto r = static_cast<std::uint32_t>(g());
        if (g() % 1000 < special_per_1000) {
            switch (g() % 6) {
            case 0: return r & 0x807FFFFFu;                       // denormal / zero
            case 1: return r & 0x80000000u;                       // signed zero
            case 2: return (r & 0x80000000u) | 0x7F800000u;       // infinity
            case 3: return 0x7F800000u | (r & 0x807FFFFFu) | 1u;  // NaN
            case 4: return 0x00800000u | (r & 0x807FFFFFu);       // smallest normals
            default: return r;                                    // any bits
            }
        }
        return (r & 0x807FFFFFu) | ((112u + (r >> 9) % 30u) << 23); // 2^-15 .. 2^14
    };
    const auto ops = reference_joint_build_candidate();
    listing::Machine fast{ops}, slow{ops};
    slow.simd = false;
    require(fast.simd, "the reference backend takes the four-lane operations");
    for (int trial = 0; trial < 300000; ++trial) {
        const unsigned special = trial % 3 == 0 ? 0u : trial % 3 == 1 ? 50u : 500u;
        VectorWords a{}, b{}, c{};
        for (auto* v : {&a, &b, &c}) for (auto& w : *v) w = word(special);
        if (trial % 5 == 1) { b = {u(1), u(1), u(-1), u(-1)}; c = a; }  // a product that cancels exactly: the zero's sign
        if (trial % 5 == 2) b = a;
        if (trial % 5 == 3) c = VectorWords{0, 0x80000000u, 0, 0x80000000u}; // + 0 and - 0
        require(fast.add(a, b) == slow.add(a, b) && fast.add(a, c) == slow.add(a, c), "four-lane add");
        require(fast.sub(a, b) == slow.sub(a, b) && fast.sub(c, a) == slow.sub(c, a), "four-lane sub");
        require(fast.mul(a, b) == slow.mul(a, b), "four-lane mul");
        require(fast.madd(a, b, c) == slow.madd(a, b, c), "four-lane madd");
        require(fast.nmsub(a, b, c) == slow.nmsub(a, b, c), "four-lane nmsub");
        require(fast.dot3(a, b) == slow.dot3(a, b) && fast.dot3(a, c) == slow.dot3(a, c), "four-lane dot3");
        require(fast.perm(a, b, c) == slow.perm(a, b, c), "four-lane perm");
    }
    for (int trial = 0; trial < 20000; ++trial) {
        const unsigned special = trial % 3 == 0 ? 0u : trial % 3 == 1 ? 10u : 200u;
        const auto fill = [&](auto&... arrays) { ([&] { for (auto& w : arrays) w = word(special); }(), ...); };
        JointBuildInputs j;
        fill(j.joint, j.frames, j.parameters, j.body_a, j.body_b, j.context);
        j.parameters[14] = static_cast<std::uint32_t>(g() % 6); j.parameters[15] = static_cast<std::uint32_t>(g() % 6);
        DriveBuildInputs d;
        fill(d.drive, d.frames, d.parameters, d.body_a, d.body_b, d.context);
        d.parameters[3] = static_cast<std::uint32_t>(g() % 5); d.parameters[7] = static_cast<std::uint32_t>(g() % 5);
        set_reference_fast_path(false);
        const auto joint_slow = build_joint_row_candidate(j, ops); const auto drive_slow = build_drive_row_candidate(d, ops);
        set_reference_fast_path(true);
        require(build_joint_row_candidate(j, ops) == joint_slow, "joint row words identical");
        require(build_drive_row_candidate(d, ops) == drive_slow, "drive row words identical");
    }
    std::cout << "four-lane builder operations and rows identical to the per-lane backend\n";
}

int main(int argc, char** argv) {
    try {
        const std::string mode = argc > 1 ? argv[1] : "";
        if (mode == "--export-corpus" && argc == 3) { write_new(argv[2], corpus()); return 0; }
        if (mode == "--evaluate-corpus" && argc == 4) { write_new(argv[3], evaluate(read_file(argv[2]), reference_joint_build_candidate())); return 0; }
        if (mode == "--evaluate-corpus-rust-policy" && argc == 4) { write_new(argv[3], evaluate(read_file(argv[2]), rust_policy_joint_build_candidate())); return 0; }
        if (argc != 1) { std::cerr << "Usage: skate3_joint_build_tests [--export-corpus NEW | --evaluate-corpus[-rust-policy] IN NEW]\n"; return 2; }
        analytic(reference_joint_build_candidate(), reference_joint_candidate());
        analytic(rust_policy_joint_build_candidate(), rust_policy_joint_candidate());
        if (!fast::has_fma3) std::cout << "no FMA3: the C library's own fmaf differs in NaNs and signs of zero, identity checks skipped\n";
        else {
            once_rounded_identical();
            fast_path_identical();
            fast::has_fma3 = false; // as on a processor without FMA3
            fast_path_identical();
        }
        std::cout << "PASS " << checks << " joint-build checks (synthetic; not Xbox captures)\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
}
