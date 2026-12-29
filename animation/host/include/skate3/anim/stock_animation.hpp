#pragma once
// Stock-bank bridge between the data and playback modules: authored tree
// construction (skate-game graph_host/motion_animation/tree_builder.rs) and a
// FrameSource over the lazily decoded bank frames (animation_pose.rs).
#include "skate3/anim/animation_banks.hpp"
#include "skate3/anim/animation_frames.hpp"
#include "skate3/anim/animation_metadata.hpp"
#include "skate3/anim/blend_pose.hpp"
#include "skate3/anim/playback.hpp"
#include "skate3/anim/pose_evaluator.hpp"
#include "skate3/physics_set.hpp"
#include <filesystem>
#include <memory>
#include <mutex>
#include <string_view>
#include <thread>

namespace skate3::anim {

// Builds the authored tree for `name`. Selector 82D1B9B4..BAD8 resolves the
// first matching construction value at creation; a missing key/value selects
// its first authored child (authored data, not a host default). A top-level
// name held by no bank throws MissingAnimation (GetAnimTree null, VERIFIED).
PlaybackTree build_stock_tree(const AnimationMetadata& metadata, const std::string& name,
                              std::span<const std::pair<AttributeName, AttributeName>> construction);

// ==== trick packs ==== HOST (docs/MODDING.md "Trick packs"): every clip of `tree` that has a twin "<tag>_<clip>" in `metadata` (a trick pack's
// bank) plays the twin instead. The twin has the clip's frame count, events and hand poses (the pack's converter copies them), so
// only the pose changes.
void use_twin_clips(PlaybackTree& tree, std::string_view tag, const AnimationMetadata& metadata);

// ==== skate 1 / 2 physics ==== What a name of an older game's clip or tree starts with (no name of the banks has a colon).
inline constexpr std::string_view kOlderClips = "2:";
// An animation bank file, and its name for messages.
struct BankFile {
    std::vector<std::uint8_t> bytes;
    std::string name;
};

// Both stock skater banks (OnBoard, OffBoard), their merged metadata and frames.
// Also the clips' authored blend-pose streams (Clip::EvalBlendPose 82D26010).
class StockAnimation : public FrameSource, public BlendPoseSource {
public:
    explicit StockAnimation(const std::filesystem::path& asset_root);
    // HOST performance (research/PERFORMANCE.md): one StockAnimation per asset root while any user holds it (the player's graph and
    // the AI skaters' GraphAssets loaded the same banks twice). Read-only to its users; clip() and the caches are thread-safe.
    static std::shared_ptr<const StockAnimation> shared(const std::filesystem::path& asset_root);
    const AnimationMetadata& metadata() const { return metadata_; }
    const AnimationFrames& frames() const { return *frames_; }
    // skate2: a name Skate 2's OnBoard bank has is that bank's tree (add_older first), any other the stock one.
    TreeFactory tree_factory(PhysicsSet set = PhysicsSet::skate3) const;
    // ==== skate 1 / 2 physics ==== HOST: Skate 2's two banks beside the stock ones, from the player's own copy. Both games have clips of one
    // name with other motion, so its trees and clips go by kOlderClips + name; the stock names stay what they are. The first call decides: a
    // later one keeps the banks. Throws when one is damaged or has other bones.
    void add_older(BankFile on_board, BankFile off_board) const;
    bool has_older() const;

    const ClipSamples& clip(const std::string& name) const override;
    // HOST performance (research/PERFORMANCE.md): prepares every clip on a low-priority worker. A clip's first use decoded it
    // (VBR) and copied it on the frame it first played, up to ~3 ms; clip() stays usable meanwhile and returns the same samples.
    void start_warming() const;
    const std::vector<SqtWords>& named_pose(const std::string& name) const override;
    std::span<const std::int32_t> parents() const override { return frames_->parents; }
    std::span<const std::int32_t> mirror_indices() const override { return frames_->mirror_indices; }
    bool has_trajectory() const override { return frames_->has_trajectory; }
    bool root_on_board(const std::string& clip) const override; // all but the OffBoard bank's and the hippy jump's
    const std::vector<BlendPoseTrack>& blend_pose_tracks(const std::string& clip) const override;

private:
    explicit StockAnimation(AnimationBanks banks);
    const StockAnimation* older(std::string_view name) const; // the older game's clips for a name of theirs, otherwise null
    PlaybackTree older_tree(const StockAnimation& source, const std::string& name, std::span<const std::pair<AttributeName, AttributeName>> construction) const;
    std::unique_ptr<AnimationBanks> banks_;
    std::unique_ptr<AnimationFrames> frames_;
    AnimationMetadata metadata_;
    mutable std::mutex mutex_;
    mutable std::map<std::string, ClipSamples, std::less<>> samples_;   // by upper-case clip name (the banks' lookup is case-blind)
    mutable std::map<std::string, const ClipSamples*, std::less<>> by_name_; // each name as asked -> its samples_ entry
    mutable std::map<std::string, std::vector<BlendPoseTrack>, std::less<>> tracks_;
    mutable std::unique_ptr<const StockAnimation> older_;
    mutable bool warming_ = false;
    // start_warming's worker: declared last, so it is stopped and joined before anything it reads goes away.
    mutable std::jthread warmer_;
};

} // namespace skate3::anim
