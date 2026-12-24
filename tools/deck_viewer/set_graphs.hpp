// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== HOST: the animation graphs and the clips' root motion a skater of a PhysicsSet runs on
// (research/SKATE2_PHYSICS.md section 1).
#pragma once
#include "skate3/anim/skater_animation.hpp"
#include "skate3/anim/vbr.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/physics_set.hpp"

#include <algorithm>
#include <bit>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace skate3::viewer {

// use(read), read(name) = a file of data/big/<archive> of the player's own Skate 2 copy. Throws std::runtime_error with one sentence
// for the player when the copy is missing or damaged.
template <class Use>
auto with_skate2_archive(const char* archive, Use use) {
    const auto data = assets::find_skate2_data();
    if (!data) throw std::runtime_error("Skate 2 physics needs your own copy of Skate 2. Set its folder or disc image in the settings.");
    try {
        const assets::Skate2Big big(*data / "big" / archive);
        return use([&](const char* name) {
            auto bytes = big.read(name);
            if (!bytes) throw std::runtime_error(std::string("no ") + name);
            return std::move(*bytes);
        });
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Your copy of Skate 2 is damaged or incomplete (") + e.what() + ").");
    }
}

// The text of a file in data/state (graphs and flicks) of the player's own Skate 1; nothing when the copy has none.
inline anim::graph::ReadGraphText skate1_states() {
    const auto data = assets::find_skate1_data();
    if (!data) throw std::runtime_error("Skate 1 physics needs your own copy of Skate 1. Set its folder or disc image in the settings.");
    return [misc = std::make_shared<const assets::BigArchive>(*data / "big" / "miscload.big")](const std::string& name) -> std::optional<std::string> {
        const auto* entry = misc->find("data/state/" + name);
        if (!entry) return std::nullopt;
        const auto bytes = misc->read(*entry);
        return std::string(bytes.begin(), bytes.end());
    };
}

// skate3: StockGraphs::load(asset_root). skate2 and skate1: that game's states on the board, read from the player's own copy.
// Throws std::runtime_error with one sentence for the player when the copy is missing or damaged.
inline anim::StockGraphs load_set_graphs(PhysicsSet set, const std::filesystem::path& asset_root) {
    if (set == PhysicsSet::skate3) return anim::StockGraphs::load(asset_root);
    if (set == PhysicsSet::skate1) {
        const auto read = skate1_states();
        try {
            return anim::StockGraphs::load(asset_root, read);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Your copy of Skate 1 is damaged or incomplete (") + e.what() + ").");
        }
    }
    return with_skate2_archive("miscload.big", [&](const auto& read) {
        return anim::StockGraphs::load(asset_root, read("data/state/ActionGraph_OnBoard.stategraph"), read("data/state/MotionGraph_OnBoard.stategraph"));
    });
}

// The root motion of the on-board clips (PoseEvaluator::roots). skate2: Skate 2's own for every clip of the same length in both games;
// it packed them coarser, and the foot's push takes its speed straight from the root's step (S2 8299098C..90A38), so the same push gains
// speed along another curve. The poses stay Skate 3's. Else null: Skate 1's push reads the root too (82673780), but its clips are packed in a
// way nothing here decodes yet (codec 3; OPEN in research/SKATE1_PHYSICS.md).
inline std::shared_ptr<const anim::ClipRoots> load_set_roots(PhysicsSet set, const anim::AnimationMetadata& stock) {
    if (set != PhysicsSet::skate2) return nullptr;
    return with_skate2_archive("anim.big", [&](const auto& read) {
        const auto bank = anim::abin::Bank::parse(read("data/anim/OnBoard.abin"));
        auto roots = std::make_shared<anim::ClipRoots>();
        for (const auto& record : bank.records()) {
            const auto* clip = std::get_if<anim::abin::Clip>(&record.data);
            const auto same = stock.clips().find(record.header.name);
            if (!clip || clip->channel_animation() || clip->parts.empty() || !clip->parts[0].part || same == stock.clips().end()) continue;
            const auto& now = same->second.back();
            if (clip->fps_bits != now.fps_bits || clip->frame_count_bits != now.frames_bits || clip->base_speed_bits != now.base_speed_bits) continue;
            const auto& part = *clip->parts[0].part;
            if (record.header.codec() != anim::abin::Codec::vbr || part.channel_count != 1) throw std::runtime_error("unknown root in " + record.header.name);
            anim::VbrDecoder decoder(bank.bytes(), part.offset, part.compression_header_relative, part.compressed_data_relative);
            anim::ClipSamples samples{.fps_bits = clip->fps_bits, .channel_weights = {std::bit_cast<std::uint32_t>(1.f)},
                                      .loop_rotation_bits = clip->loop_rotation_words};
            std::copy_n(clip->loop_translation_words.begin(), 3, samples.loop_translation_bits.begin());
            for (std::size_t f = 0; f < decoder.frame_count(); ++f) samples.frames.push_back(decoder.decode_frame(f));
            roots->insert_or_assign(record.header.name, std::move(samples)); // the later record of a name wins, as in the bank
        }
        return std::shared_ptr<const anim::ClipRoots>(std::move(roots));
    });
}

} // namespace skate3::viewer
