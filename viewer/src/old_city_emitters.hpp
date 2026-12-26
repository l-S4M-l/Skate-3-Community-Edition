// ==== old city emitters ==== The placed and the now-and-then sounds of Skate 1's and Skate 2's city (birds, dogs, transformers, a church
// bell, boat horns), for WorldEmitters (world_emitters.hpp), which plays them as it plays Skate 3's. RECOVERED from the two games' files and
// default.xex; the evidence is research/AUDIO_CORE_PORT.md "The placed sounds of Skate 1's and Skate 2's city".
//  * The banks are the game's own data/audio/emitters.big and emitters2.big, on an AEMS registry of their own beside the engine's: all three
//    games call the class c_emitter (interface CRC 0x35B2), and a posted object starts a module in every loaded bank of its class.
//  * Skate 1 has no send to the reverb and gives the level as the class's first word, 32767 as the second; Skate 2 is as Skate 3, but its
//    MixMap leaves the send at 0.
#pragma once

#include "aems_flip_audio.hpp"
#include "mixmap_runtime.hpp"
#include "world_ambience_assets.hpp"

#include <chrono>
#include <future>

namespace skate3::viewer::audio {

// The painter's layer 16 names the set of now-and-then sounds at a place (Skate 1 0x822BCA24, Skate 2 0x8242ACAC), as layer 15 the ambience.
// Those of the two palettes (Skate 1 0x820C4640, Skate 2 0x820882B0) with a row in the game's aud_wp_emitters:
inline constexpr std::array<OldAmbienceName, 28> kSkate1EmitterNames{{
    {0x31,"old_town"}, {0x32,"urban_res"}, {0x36,"entertainment"}, {0x37,"entertainment_waterfront"}, {0x39,"financial"},
    {0x3A,"financial_alley"}, {0x3B,"financial_collisium"}, {0x3C,"financial_entertainment"}, {0x3D,"financial_library_ext"},
    {0x3E,"financial_library_int"}, {0x3F,"financial_parkade"}, {0x40,"industrial"}, {0x41,"industrial_waterfront"}, {0x42,"megapark"},
    {0x43,"old_town_financial"}, {0x44,"old_town_waterfront"}, {0x45,"oldtown_indust"}, {0x46,"spillway"}, {0x47,"spillway_waterfront"},
    {0x48,"suburb_north"}, {0x49,"suburb_urbres"}, {0x4A,"suburbs"}, {0x4B,"suburbs_parkade"}, {0x4D,"subway_hallway"}, {0x4E,"urb_artgal"},
    {0x4F,"urb_tunnel"}, {0x50,"urbres_north"}, {0x51,"urbres_oldtown"}}};
inline constexpr std::array<OldAmbienceName, 36> kSkate2EmitterNames{{
    {0x32,"e_back_alley_pete"}, {0x37,"e_dt_interiors"}, {0x46,"e_spillway"}, {0x5B,"e_dt_main"}, {0x67,"e_projects_below"},
    {0xD2,"e_urban_res"}, {0xD3,"e_dt_courtyard"}, {0xD4,"e_svm_north"}, {0xD5,"e_svm_south"}, {0xD6,"e_wf_main"}, {0xD7,"e_wf_shore"},
    {0xD8,"e_x_games"}, {0xD9,"e_soho"}, {0xDA,"e_soho_alley"}, {0xDB,"e_dt_parks"}, {0xDC,"e_old_town"}, {0xDD,"e_ot_courtyard"},
    {0xE0,"e_wf_main2"}, {0xE1,"e_soho_classic"}, {0xE4,"e_dt_matrix"}, {0xE5,"e_projects_main"}, {0xE7,"t_dt_soho"}, {0xE8,"t_dt_parks"},
    {0xE9,"t_dt_matrix"}, {0xEA,"t_dt_wf"}, {0xEB,"t_dt_projects"}, {0xEC,"t_wf_ot"}, {0xED,"t_ot_projects"}, {0xEE,"t_projects_soho"},
    {0xEF,"t_ur_bap"}, {0xF0,"t_ur_svm_n"}, {0xF1,"t_soho_svm_s"}, {0xF2,"e_wf_skatepark"}, {0xF3,"e_svm_vistas"}, {0xF4,"t_projects_ur"},
    {0x121,"t_ur_soho"}}};

// One loaded city, from load_old_city_emitters (world_emitters.hpp).
class OldCityBanks {
    static constexpr std::uint32_t kTimer = 0x4F4C4443; // "OLDC"
    using Bytes = std::shared_ptr<const std::vector<std::uint8_t>>;
    std::vector<skate3::assets::BigArchive> archives_;
    std::unique_ptr<rwac::aems::Aems> aems_;
    rwac::aems::ClassObject utility_;
    std::map<std::string, std::optional<std::int32_t>> loaded_; // by stem; nullopt = the disc has no such bank
    std::map<std::string, std::future<Bytes>> reading_;

    const skate3::assets::BigEntry* find(const std::string& member, const skate3::assets::BigArchive*& in) const {
        for (const auto& archive : archives_)
            if (const auto* entry = archive.find(member); entry && entry->stored_size) { in = &archive; return entry; }
        return nullptr;
    }

public:
    // `audio`: that game's data/audio. Throws when its interface or its utility bank is missing.
    explicit OldCityBanks(const std::filesystem::path& audio) {
        for (const auto* name : {"emitters.big", "emitters2.big"}) archives_.emplace_back(audio / name, false);
        const auto read = [&](const char* member) {
            const skate3::assets::BigArchive* in = nullptr;
            const auto* entry = find(member, in);
            if (!entry) throw std::runtime_error(std::string("No ") + member + " in " + audio.string());
            return in->read(*entry);
        };
        const auto interface_file = read("Sk8_Emitters_Project.csi");
        auto utility = std::make_shared<const std::vector<std::uint8_t>>(read("emitter_utility.abk"));
        auto& engine = rwac::AudioEngine::get();
        auto guard = engine.lock();
        aems_ = std::make_unique<rwac::aems::Aems>(engine.master_sub_mix);
        aems_->timer_id = kTimer;
        if (!aems_->subscribe_interface("Sk8_Emitters_Project.csi", interface_file) || !aems_->add_module_bank(engine.core, "emitter_utility.abk", std::move(utility)))
            throw std::runtime_error("The emitters' interface or utility bank does not read: " + audio.string());
        utility_ = aems_->create_object("c_emitter_utility", std::vector<std::int32_t>(28, 0)); // counts the takes of the banks with several
        engine.set_timer_client(kTimer, [aems = aems_.get()](rwac::AudioCore& core, float period) { aems->timer_update(core, period); });
    }
    // Every object of the city is released before (its patches hold a reference to the registry).
    ~OldCityBanks() {
        auto& engine = rwac::AudioEngine::get();
        auto guard = engine.lock();
        for (std::size_t i = 0; i < aems_->banks.size(); ++i) if (aems_->banks[i]) aems_->begin_remove_module_bank(engine.core, aems_->banks[i]->handle);
        aems_->timer_update(engine.core, static_cast<float>(rwac::FRAME_SAMPLES) / static_cast<float>(rwac::SAMPLE_RATE)); // (the removals run here)
        engine.clear_timer_client(kTimer);
    }
    OldCityBanks(const OldCityBanks&) = delete;
    OldCityBanks& operator=(const OldCityBanks&) = delete;

    rwac::aems::Aems& aems() { return *aems_; }
    std::size_t loaded() const { return static_cast<std::size_t>(std::ranges::count_if(loaded_, [](const auto& b) { return b.second.has_value(); })); }
    enum class State : std::uint8_t { reading, ready, missing };
    // Asks for a bank: the disc is read beside the game (the old games load it so too), and the bank joins the registry on a later call.
    State want(const std::string& stem) {
        if (const auto it = loaded_.find(stem); it != loaded_.end()) return it->second ? State::ready : State::missing;
        if (const auto it = reading_.find(stem); it != reading_.end()) {
            if (it->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return State::reading;
            std::optional<std::int32_t> handle;
            try {
                auto bytes = it->second.get();
                auto& engine = rwac::AudioEngine::get();
                auto guard = engine.lock();
                handle = aems_->add_module_bank(engine.core, stem + ".abk", std::move(bytes));
            } catch (const std::exception& e) { std::cout << "WORLD_EMITTERS bank " << stem << " unavailable: " << e.what() << '\n'; }
            reading_.erase(it);
            loaded_[stem] = handle;
            return handle ? State::ready : State::missing;
        }
        const skate3::assets::BigArchive* in = nullptr;
        const auto* entry = find(stem + ".abk", in);
        if (!entry) { loaded_[stem] = std::nullopt; return State::missing; }
        reading_.emplace(stem, std::async(std::launch::async, [in, entry] { return std::make_shared<const std::vector<std::uint8_t>>(in->read(*entry)); }));
        return State::reading;
    }
    // Lets every other bank go once nothing plays from it any more: like the old games, only what is near is in memory.
    void keep_only(const std::vector<std::string>& stems) {
        auto& engine = rwac::AudioEngine::get();
        std::unique_lock<std::mutex> guard;
        for (auto it = loaded_.begin(); it != loaded_.end();) {
            if (!it->second || std::ranges::find(stems, it->first) != stems.end()) { ++it; continue; }
            if (!guard) guard = engine.lock();
            const auto bank = std::ranges::find_if(aems_->banks, [&](const auto& b) { return b && b->handle == *it->second; });
            if (bank != aems_->banks.end() && std::ranges::any_of((*bank)->modules, [](const auto& m) { return !m.instances.empty(); })) { ++it; continue; }
            aems_->begin_remove_module_bank(engine.core, *it->second);
            it = loaded_.erase(it);
        }
    }
};

// How much louder the old game's MixMap has its placed and its now-and-then sounds than Skate 3's (`mixmap`), on which the game runs: the
// Emitter object's outputs 4 and 2 with the Master's volumes open, as WorldAmbienceEngine::use_old_city weighs the beds.
struct OldCityEmitterGains { float placed{1.f}, random{1.f}; };
inline OldCityEmitterGains old_city_emitter_gains(const std::filesystem::path& audio, const std::filesystem::path& mixmap, bool skate1) {
    const auto open = [](const std::filesystem::path& path, std::uint32_t master) {
        skate3::io::ifstream f(path, std::ios::binary);
        if (!f) throw std::runtime_error("No MixMap " + path.string());
        const std::vector<std::uint8_t> bytes = skate3::io::read_rest(f);
        auto mixer = MixMapRuntime::from_bytes(bytes);
        for (std::size_t i = 1; i <= 4; ++i) mixer.set_input(master, i, 32767);
        mixer.set_input(mixmap_keys::ctl(6, 0, 0), 15, 1);
        for (int frame = 0; frame < 60; ++frame) mixer.tick(1.f / 60.f);
        const std::array<float, 2> out{static_cast<float>(mixer.level(mixmap_keys::emitter(0), 4)), static_cast<float>(mixer.level(mixmap_keys::emitter(0), 2))};
        if (!(out[0] > 0.f) || !(out[1] > 0.f)) throw std::runtime_error("No Emitter level in " + path.string());
        return out;
    };
    const auto old = open(audio / (skate1 ? "mixmapstreet.mxb" : "mixmapsk8.mxb"), skate1 ? mixmap_keys::obj(0, 3) : mixmap_keys::master);
    const auto now = open(mixmap, mixmap_keys::master);
    return {old[0] / now[0], old[1] / now[1]};
}

} // namespace skate3::viewer::audio
