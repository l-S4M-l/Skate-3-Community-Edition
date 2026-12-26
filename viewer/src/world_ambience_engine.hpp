#pragma once
#include "ambience_pcm.hpp"
#include "skate3/io/long_path.hpp"
#include "world_ambience_assets.hpp"
#include "world_ambience_state.hpp"
#include "mixmap_runtime.hpp"
#include "skate3/assets/big_archive.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <future>
#include <iostream>
#include <memory>
namespace skate3::viewer::audio {
// Bed path only. Optional authored AEMS transition layer/shared buses are still open.
class WorldAmbienceEngine {
    std::shared_ptr<const skate3::assets::AttribDatabase> db_; // shared_attrib_database (research/PERFORMANCE.md)
    std::filesystem::path region_root_, decoded_;
    std::string map_;
    AudioRegions regions_;
    std::unordered_map<std::uint64_t,WorldAmbienceZone> zones_;
    WorldAmbienceState state_;
    MixMapRuntime mixmap_;
    std::unique_ptr<AmbiencePcmVoice> voice_;
    float base_gain_,user_gain_{1.f};
    // With the audio engine the bed reads the game's one MixMap (BoardRollingAudio's), not this private copy: the
    // owner writes `mixer_input()` to the Ambience object's input 0 and hands back its outputs 0 (level), 2 (pitch)
    // and 3 (low-pass). TU3's ducks (music VU, pause, NIS, reverb type) and the SFX slider then reach the bed.
    bool shared_{};
    std::int32_t input_{},shared_level_{},shared_pitch_{4096},shared_filter_{25000};
    // ==== retail direct ==== the beds from the player's own data/audio (ambienceresident.big headers, ambience.big streams), decoded
    // on a worker when a zone's bed starts (eaac_decode.hpp; ~1 s for a 2-minute 5-channel bed) instead of the converted WAVs; the two
    // last beds stay decoded, so crossing back to the zone just left does not decode it again.
    // ==== bed delay ==== (user 2026-12-25: the beds "take about a second or half second to load in") The bed plays from its first decoded
    // part while the rest follows, as the consoles stream it; it was silent until the whole of it was decoded.
    std::filesystem::path retail_audio_;
    std::shared_ptr<const skate3::assets::BigArchive> resident_,streams_;
    static constexpr std::size_t kFirstPart=9600; // HOST: 0.2 s, a few ms to decode, which then keeps some 50 times ahead of the voice
    struct Decoding {
        std::string stem;
        std::future<std::shared_ptr<const AmbiencePcm>> first; // null: not decodable
        std::shared_ptr<const AmbiencePcm> pcm;                // once `first` was taken
        std::future<void> task;
    };
    std::atomic_bool stop_{}; // the map is left: the decodes in flight end at once
    std::vector<Decoding> pending_; // in flight (a dropped std::async future would wait)
    std::deque<std::pair<std::string,std::shared_ptr<const AmbiencePcm>>> recent_;
    static void decode_retail(const skate3::assets::BigArchive& resident,const skate3::assets::BigArchive& streams,const std::string& stem,
                              const std::atomic_bool& stop,std::promise<std::shared_ptr<const AmbiencePcm>> first) {
        const auto began=std::chrono::steady_clock::now();
        const auto seconds=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count();};
        std::shared_ptr<AmbiencePcm> pcm;
        double started=0.;bool given=false;
        const auto give=[&]{if(!given){given=true;started=seconds();first.set_value(pcm);}};
        std::string why;
        try{
            const auto* header=resident.find(stem+".snr");const auto* body=streams.find(stem+".sns");
            if(!header||!body) why="not in ambienceresident.big / ambience.big";
            else {
                decode_eaac_runs(resident.read(*header),std::make_shared<const std::vector<std::uint8_t>>(streams.read(*body)),
                    [&](const EaacPcm& format){pcm=std::make_shared<AmbiencePcm>(AmbiencePcm::open(format));},
                    [&](const std::vector<std::span<float>>& channels,std::size_t n){
                        pcm->append(channels,n);
                        if(pcm->has(kFirstPart)) give();
                        return !stop.load(std::memory_order_relaxed);
                    },&why);
                if(pcm&&pcm->has(1)) {pcm->finish();give();}
                else if(why.empty()) why="nothing decoded";
            }
        }catch(const std::exception& e){why=e.what();}
        if(!given) {pcm=nullptr;give();}
        if(!why.empty()) std::cout<<"WORLD_AMBIENCE bed "<<stem<<" not decoded: "<<why<<'\n';
        else std::cout<<"WORLD_AMBIENCE bed "<<stem<<" decoded from the retail files: "<<pcm->frames()<<" frames"<<(pcm->looped?", looped":"")
                      <<" (playing after "<<started<<" s, whole after "<<seconds()<<" s)\n";
    }
    void start_bed(const std::string& stem) {
        if(retail_audio_.empty()){voice_=std::make_unique<AmbiencePcmVoice>(AmbiencePcm::load(decoded_/(stem+".wav")));return;}
        for(const auto& [kept,pcm]:recent_)if(kept==stem){voice_=std::make_unique<AmbiencePcmVoice>(pcm);return;}
        for(const auto& decoding:pending_)if(decoding.stem==stem){if(decoding.pcm)voice_=std::make_unique<AmbiencePcmVoice>(decoding.pcm);return;}
        std::promise<std::shared_ptr<const AmbiencePcm>> first;
        auto& decoding=pending_.emplace_back();decoding.stem=stem;decoding.first=first.get_future();
        decoding.task=std::async(std::launch::async,[resident=resident_,streams=streams_,stem,&stop=stop_,first=std::move(first)]() mutable {
            decode_retail(*resident,*streams,stem,stop,std::move(first));});
    }
    void adopt_decoded() {
        for(auto it=pending_.begin();it!=pending_.end();){
            if(it->first.valid()&&it->first.wait_for(std::chrono::seconds(0))==std::future_status::ready){
                it->pcm=it->first.get();
                if(it->pcm){
                    recent_.emplace_front(it->stem,it->pcm);
                    while(recent_.size()>2)recent_.pop_back();
                    const auto zone=zones_.find(state_.current);
                    if(zone!=zones_.end()&&zone->second.stem==it->stem&&!voice_)voice_=std::make_unique<AmbiencePcmVoice>(it->pcm);
                }
            }
            if(!it->first.valid()&&it->task.wait_for(std::chrono::seconds(0))==std::future_status::ready)it=pending_.erase(it);
            else ++it;
        }
    }
    static MixMapRuntime load_mixmap(const std::filesystem::path& path) {
        skate3::io::ifstream f(path,std::ios::binary);
        if(!f) throw std::runtime_error("Missing ambience MixMap");
        std::vector<std::uint8_t> bytes=skate3::io::read_rest(f);
        return MixMapRuntime::from_bytes(bytes);
    }
public:
    // `retail_audio`: the game's data/audio folder: the beds come from its ambienceresident.big / ambience.big (`decoded` unused).
    WorldAmbienceEngine(const std::filesystem::path& db,const std::filesystem::path& mixmap,
                        std::filesystem::path regions,std::filesystem::path decoded,float gain,std::filesystem::path retail_audio={})
        :db_(skate3::assets::shared_attrib_database(db)),region_root_(std::move(regions)),
         decoded_(std::move(decoded)),mixmap_(load_mixmap(mixmap)),base_gain_(std::clamp(std::isfinite(gain)?gain:0.f,0.f,1.f)),
         retail_audio_(std::move(retail_audio)) {
        if(!retail_audio_.empty()){
            resident_=std::make_shared<const skate3::assets::BigArchive>(retail_audio_/"ambienceresident.big");
            streams_=std::make_shared<const skate3::assets::BigArchive>(retail_audio_/"ambience.big");
        }
        for(std::size_t i=1;i<=4;++i) mixmap_.set_input(mixmap_keys::master,i,32767);
        for(const auto id:{1u,2u,5u}) mixmap_.set_input(mixmap_keys::obj(0,1,0),id,32767);
        mixmap_.set_input(mixmap_keys::obj(0,5,0),5,32767);
    }
    ~WorldAmbienceEngine() {stop_=true;}
    // ==== old city ambience ==== the zones of Skate 1's or Skate 2's city, `map`, instead of a region pack and Skate 3's rows (the
    // constructor's `retail_audio` is that game's data/audio then). The game runs on Skate 3's MixMap (`mixmap`), whose Ambience level is
    // 11 dB down where Skate 1's own file has it open, so the zones are raised by the old file's level over Skate 3's, both with the
    // Master's four volumes open and nothing ducking (its other inputs at rest).
    void use_old_city(std::string map,OldCityAmbience city,const std::filesystem::path& mixmap,bool skate1) {
        const auto open_level=[](MixMapRuntime mixer,std::uint32_t master) {
            for(std::size_t i=1;i<=4;++i) mixer.set_input(master,i,32767);
            for(int frame=0;frame<60;++frame) mixer.tick(1.f/60.f);
            return static_cast<float>(mixer.level(mixmap_keys::ambience,0));
        };
        // RECOVERED from the files: Skate 1's Master is object 3 of slot 0 (its inputs 2 and 4 open the Ambience object), Skate 2's 2 as Skate 3's
        const float old_level=open_level(load_mixmap(retail_audio_/(skate1?"mixmapstreet.mxb":"mixmapsk8.mxb")),skate1?mixmap_keys::obj(0,3):mixmap_keys::master);
        const float level=open_level(load_mixmap(mixmap),mixmap_keys::master);
        if(!(old_level>0.f) || !(level>0.f)) throw std::runtime_error("No Ambience level in a MixMap");
        for(auto& [key,zone]:city.zones) zone.volume*=old_level/level;
        voice_.reset();state_={};regions_=std::move(city.regions);zones_=std::move(city.zones);map_=std::move(map);
    }
    void update(const std::string& map,float x,float z,float dt) {
        if(map!=map_) {
            auto regions=AudioRegions::load(region_root_/(map+".s3argn"));
            auto zones=load_world_ambience_zones(*db_,regions);
            voice_.reset();state_={};regions_=std::move(regions);zones_=std::move(zones);map_=map;
        }
        const auto desired=regions_.key(x,z).value_or(0);
        const auto old=zones_.find(state_.current);
        const float fade_in=old==zones_.end()?1.f:old->second.fade_in;
        const float fade_out=old==zones_.end()?1.f:old->second.fade_out;
        const auto change=state_.process(desired,dt,fade_in,fade_out,false);
        if(change.stop_bed) voice_.reset();
        const auto zone=zones_.find(state_.current);
        if(change.start_bed && zone!=zones_.end()) start_bed(zone->second.stem);
        adopt_decoded();
        input_=state_.input(
            zone==zones_.end()?1.f:zone->second.fade_in,zone==zones_.end()?1.f:zone->second.fade_out);
        if(shared_) return;
        mixmap_.set_input(mixmap_keys::ambience,0,input_);
        mixmap_.tick(dt);
    }
    void use_shared_mixer() { shared_=true; }
    std::int32_t mixer_input() const { return input_; }
    void set_shared_outputs(std::int32_t level,std::int32_t pitch,std::int32_t filter) {
        shared_level_=level;shared_pitch_=pitch;shared_filter_=filter;
    }
    void render(std::array<float,kAmbienceSamples>& out) {
        const auto zone=zones_.find(state_.current);
        if(!voice_ || zone==zones_.end()) return;
        constexpr auto key=mixmap_keys::ambience;
        const auto level=shared_?shared_level_:mixmap_.level(key,0);
        const auto pitch=shared_?shared_pitch_:mixmap_.pitch_4096(key,2);
        const auto filter=shared_?shared_filter_:mixmap_.filter_hz(key,3);
        const float gain=static_cast<float>(level)*(1.f/32767.f)*zone->second.volume;
        voice_->render(out,static_cast<float>(pitch)*(1.f/4096.f),
                       gain,static_cast<float>(filter),base_gain_*user_gain_);
    }
    void set_user_gain(float gain) { user_gain_ = std::clamp(std::isfinite(gain) ? gain : 0.f, 0.f, 1.f); }
    std::uint64_t current_zone() const {return state_.current;}
    AmbiencePhase phase() const {return state_.phase;}
};
}
