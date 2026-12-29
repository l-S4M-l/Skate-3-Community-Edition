// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== HOST: the animation graphs and the clips' root motion a skater of a PhysicsSet runs on
// (research/SKATE2_PHYSICS.md section 1).
#pragma once
#include "skate3/anim/input/intentions.hpp"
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
#include <vector>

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

// read(name) = a file of data/big/<archive> of the player's own Skate 1 copy; nothing when the copy has none.
inline auto skate1_archive(const char* archive) {
    const auto data = assets::find_skate1_data();
    if (!data) throw std::runtime_error("Skate 1 physics needs your own copy of Skate 1. Set its folder or disc image in the settings.");
    return [big = std::make_shared<const assets::BigArchive>(*data / "big" / archive)](const std::string& name) -> std::optional<std::vector<std::uint8_t>> {
        const auto* entry = big->find(name);
        if (!entry) return std::nullopt;
        return big->read(*entry);
    };
}

// The text of a file in data/state (graphs and flicks) of the player's own Skate 1; nothing when the copy has none.
inline anim::graph::ReadGraphText skate1_states() {
    return [read = skate1_archive("miscload.big")](const std::string& name) -> std::optional<std::string> {
        const auto bytes = read("data/state/" + name);
        if (!bytes) return std::nullopt;
        return std::string(bytes->begin(), bytes->end());
    };
}

// use(), and what goes wrong in it as one sentence for the player.
template <class Use>
auto from_skate1(Use use) {
    try {
        return use();
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Your copy of Skate 1 is damaged or incomplete (") + e.what() + ").");
    }
}

// skate3: StockGraphs::load(asset_root). skate2 and skate1: that game's states on the board, read from the player's own copy.
// Throws std::runtime_error with one sentence for the player when the copy is missing or damaged.
inline anim::StockGraphs load_set_graphs(PhysicsSet set, const std::filesystem::path& asset_root) {
    if (set == PhysicsSet::skate3) return anim::StockGraphs::load(asset_root);
    if (set == PhysicsSet::skate1) {
        const auto read = skate1_states();
        return from_skate1([&] { return anim::StockGraphs::load(asset_root, read); });
    }
    return with_skate2_archive("miscload.big", [&](const auto& read) {
        return anim::StockGraphs::load(asset_root, read("data/state/ActionGraph_OnBoard.stategraph"), read("data/state/MotionGraph_OnBoard.stategraph"));
    });
}

// The root's keys in a clip of Skate 1 (codec word 3, Vector_ExtractPackedN 82260218): plain frames, one after another. A part starts with a
// 64 bit bone mask each for scale, rotation and translation; the word at +24 has the bones less one (bits 1..6) and the bytes of a frame
// (bits 7..24), the one at +28 where the frames start. The first bone moves by three floats. No root scales or turns: such a key is refused.
inline std::vector<std::vector<anim::SqtWords>> skate1_root_keys(const anim::abin::Reader& record, std::size_t part, std::size_t frames) {
    const auto head = record.words<8>(part);
    if ((head[6] & 0x7Eu) != 0 || ((head[0] | head[2]) & 1u) != 0) throw std::runtime_error("unknown root");
    const std::uint32_t one = std::bit_cast<std::uint32_t>(1.f);
    std::vector<std::vector<anim::SqtWords>> keys(frames, {anim::SqtWords{one, one, one, 0, 0, 0, one, 0, 0, 0}});
    if ((head[4] & 1u) != 0)
        for (std::size_t f = 0; f < frames; ++f)
            std::ranges::copy(record.words<3>(part + head[7] + f * (head[6] >> 7 & 0x3FFFFu)), keys[f][0].begin() + 7);
    return keys;
}

// The root motion of the on-board clips (PoseEvaluator::roots): the older game's own for every clip of the same length in both games. The
// foot's push takes its speed straight from the root's step (S2 8299098C..90A38, S1 82673780), and each game packed the same animation another
// way (Skate 2 coarser than Skate 3, Skate 1 not at all), so the same push gains speed along another curve. The poses stay Skate 3's.
inline std::shared_ptr<const anim::ClipRoots> load_set_roots(PhysicsSet set, const anim::AnimationMetadata& stock) {
    if (set == PhysicsSet::skate3) return nullptr;
    const auto collect = [&](std::vector<std::uint8_t> bytes) {
        const auto bank = anim::abin::Bank::parse(std::move(bytes));
        auto roots = std::make_shared<anim::ClipRoots>();
        if (set == PhysicsSet::skate1) roots->sampling = anim::KeySampling::Decoded; // it blends every two frames
        else roots->raised = .089f; // the board's height in RIG_TPOSE: 1,768 of the 1,778 riding clips both games have, not the hippy jump's and no off-board clip
        for (const auto& record : bank.records()) {
            const auto* clip = std::get_if<anim::abin::Clip>(&record.data);
            const auto same = stock.clips().find(record.header.name);
            if (!clip || clip->channel_animation() || clip->parts.empty() || !clip->parts[0].part || same == stock.clips().end()) continue;
            const auto& now = same->second.back();
            if (clip->fps_bits != now.fps_bits || clip->frame_count_bits != now.frames_bits || clip->base_speed_bits != now.base_speed_bits) continue;
            const auto& part = *clip->parts[0].part;
            anim::ClipSamples samples{.fps_bits = clip->fps_bits, .channel_weights = {std::bit_cast<std::uint32_t>(1.f)},
                                      .loop_rotation_bits = clip->loop_rotation_words};
            std::copy_n(clip->loop_translation_words.begin(), 3, samples.loop_translation_bits.begin());
            if (record.header.codec_word == 3u) {
                samples.frames = skate1_root_keys(anim::abin::Reader(bank.bytes()).bounded(record.header.range()), part.offset,
                                                  static_cast<std::size_t>(std::bit_cast<float>(clip->frame_count_bits)));
            } else if (record.header.codec() == anim::abin::Codec::vbr && part.channel_count == 1) {
                anim::VbrDecoder decoder(bank.bytes(), part.offset, part.compression_header_relative, part.compressed_data_relative);
                for (std::size_t f = 0; f < decoder.frame_count(); ++f) samples.frames.push_back(decoder.decode_frame(f));
            } else throw std::runtime_error("unknown root in " + record.header.name);
            roots->clips.insert_or_assign(record.header.name, std::move(samples)); // the later record of a name wins, as in the bank
        }
        return std::shared_ptr<const anim::ClipRoots>(std::move(roots));
    };
    if (set == PhysicsSet::skate1) {
        const auto read = skate1_archive("anim.big");
        return from_skate1([&] {
            auto bytes = read("data/anim/animationDB.abin");
            if (!bytes) throw std::runtime_error("no data/anim/animationDB.abin");
            return collect(std::move(*bytes));
        });
    }
    return with_skate2_archive("anim.big", [&](const auto& read) { return collect(read("data/anim/OnBoard.abin")); });
}

// Skate 2's own clips beside the stock ones, under anim::kOlderClips + name (StockAnimation::add_older). Throws as load_set_graphs does.
inline void add_skate2_clips(const anim::StockAnimation& source) {
    if (source.has_older()) return;
    with_skate2_archive("anim.big", [&](const auto& read) {
        source.add_older({read("data/anim/OnBoard.abin"), "Skate 2 OnBoard.abin"}, {read("data/anim/OffBoard.abin"), "Skate 2 OffBoard.abin"});
    });
}
// The clips the set plays beside or instead of the stock ones. Throws as load_set_graphs does.
inline void add_set_clips(PhysicsSet set, const anim::StockAnimation& source) {
    if (set == PhysicsSet::skate2) add_skate2_clips(source);
}

} // namespace skate3::viewer
