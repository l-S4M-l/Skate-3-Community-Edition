#pragma once
// ==== skate 1 / 2 physics ==== Skate 2's deck. CreateTriangleDeck (S2 82983EA0) makes it of a box, two side rails and the ten triangles
// of nose and tail. Skate 3 (82C09290 -> 82C0A3E0) adds two balls of 3.5 cm radius, 2 cm under the deck and 23.5 cm out. Every other
// number of the deck is the same in both games.
// How it meets the ground: Skate 3 thins the contacts of one flat patch to four (82779EB0) and keeps a contact at a corner where an
// outer edge meets an inner one (82AD2E00). Skate 2 has neither (82653028, 82655058, 8292D550).
#include "skate3/deck_lab.hpp"
#include "skate3/skater_body.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <vector>
namespace skate3::research {
// The deck's inertia words from its solids: each one's moments, moved to its place and summed (82AE7058, S2 8293E9xx), then about the
// centre of mass (82AE7508) for the deck's mass (82AE7770). In double, so good to float rounding; the deck is mirrored left and right.
inline void set_deck_inertia(DeckProfile& p) {
    const auto number = [](std::uint32_t w) { return static_cast<double>(std::bit_cast<float>(w)); };
    const auto word = [](double v) { return std::bit_cast<std::uint32_t>(static_cast<float>(v)); };
    const auto q = reference_query_candidate();
    double volume = 0, first[3]{}, second[3][3]{};
    for (const auto& child : p.children) {
        const auto& w = child.local.words;
        double at[3]{number(w[0]), number(w[1]), number(w[2])};
        PrimitiveMoments m;
        if (child.local.type() == GpType::box) m = box_moments({w[28], w[29], w[30]}, w[32], q);
        else if (child.local.type() != GpType::triangle)
            m = sphere_capsule_moments(w[32], w[28], child.local.type() == GpType::capsule, q); // the rails lie along the deck
        else { // a triangle weighs as the box around it
            std::array<std::uint32_t, 3> half{};
            for (std::size_t i = 0; i < 3; ++i) {
                const auto [low, high] = std::minmax({number(w[i]), number(w[8 + i]), number(w[12 + i])});
                half[i] = word((high - low) * .5 + number(w[32]));
                at[i] = (high + low) * .5;
            }
            m = box_moments(half, 0u, q);
        }
        const double v = number(m.volume), sum = (number(m.moments[0]) + number(m.moments[1]) + number(m.moments[2])) * .5;
        volume += v;
        for (std::size_t i = 0; i < 3; ++i) {
            first[i] += v * at[i];
            second[i][i] += v * (sum - number(m.moments[i]));
            for (std::size_t j = 0; j < 3; ++j) second[i][j] += v * at[i] * at[j];
        }
    }
    const auto about = [&](std::size_t i, std::size_t j) { return second[i][j] / volume - first[i] * first[j] / (volume * volume); };
    const double x = about(0, 0), y = about(1, 1), z = about(2, 2), yz = about(1, 2);
    const double half = (z - y) * .5, root = std::copysign(std::hypot(half, yz), half), mean = x + (y + z) * .5;
    const double inertia[3]{y + z, mean + root, mean - root}, inverse_mass = number(p.inertia[4]);
    for (std::size_t i = 0; i < 3; ++i) p.inertia[i] = word(inverse_mass / inertia[i]);
    p.inertia[5] = word(std::max({inertia[0], inertia[1], inertia[2]}) / inverse_mass);
}
inline DeckProfile skate2_deck(DeckProfile p) {
    std::erase_if(p.children, [](const DeckChildInput& c) { return c.local.type() == GpType::sphere; });
    set_deck_inertia(p);
    p.thins_ground_contacts = p.bends_disabled_corners = false;
    return p;
}
}
