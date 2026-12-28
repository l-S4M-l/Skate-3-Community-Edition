// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "skate3/assets/apt_renderer.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace skate3::assets {
// The original hud2/hudcentral movie (central messages: challenge complete / failed, celebratory banners). The host
// publishes a message; this class answers the movie's HUDComponents.Central_* calls and drives SetState. States and
// the message data layout are read from the movie bytecode (private/hud-data/actions/..._hudcentral.txt, research/FTL_LEADER.md):
// SetState(4) ShowMessage(mcMessageText, Central_GetMessageData(), "center", true, Central_GetAudioHook());
// SetState(17) ShowCelebratory(Central_GetMessageData(), Central_GetAudioHook()); SetState(5) hides both.
// Message data: [0] text (an ID_ key or "#" literal), [1] colour (0 off-white, 1 red, 2 = celebratory banner; Skate 2's movie: green), [2] / [3]
// how far that banner is moved right and down.
// ==== team mode ==== the movie's own team banners (HUD2.ShowTeamCentralMessage 0x826642C8): SetState 13 / 15 ShowTeamMessage
// (mTeamMessage / mTeamAssignment), 16 ShowTeamCelebratory (mTeamWinning, the crown), 14 hides mTeamMessage; Central_GetTeamMessageData
// = [0] text, [1] the team (0 red, 1 blue: the banner's art and the logo, Game.ImageRenderer_LoadTeamLogo). It also asks
// Mission.GetTeamInfo(team) and leaves the answer unused.
// TU3 keeps three messages apart, each with its own clip and clock (its update 0x82664550, 60 a second): the plain / celebratory one, the
// modified one (HUD2.ShowModifiedCentralMessage 0x826640F0: SetState 10, mcModifiedMessage, lower on the screen; 11 after 180 updates, or
// 88 on HUD2.ClearModifiedCentralMessage) and a team's banner (14 after 120 updates).
struct HudCentralMessage {
    std::string text;            // localisation key, or "#literal"
    int colour = 0;              // HUD2.eMessageColour: 0 White, 1 Red, 2 Green
    std::string audio_hook = "kAUDIOHOOK_NONE"; // a hudcentral.kAUDIOHOOK_* name; the movie plays the matching FE sound (a modified message and a team's banner have none)
    int team = -1;               // ==== team mode ==== 0 red / 1 blue: a team banner, `colour` its HUD2.eTeamMessageType (0 Normal, 1 Assignment, 2 Winning)
    std::string logo{};          // ==== team mode ==== the image of that team's logo ("teamlogo:<asset>", `textures` finds it); "" none
    bool modified = false;       // a modified message
    bool stays = false;          // a modified message / team banner without its clock: until hide(its line)
};
class HudCentralScreen final : public AptHost {
public:
    explicit HudCentralScreen(std::shared_ptr<const AptMovieContext>);
    ~HudCentralScreen() override;
    enum class Line { plain, modified, team };       // the three messages, each on its own
    static constexpr double kModifiedSeconds = 3.0, kTeamSeconds = 2.0;
    void show(HudCentralMessage, bool celebratory); // SetState(17) when celebratory, a modified message's 10, a team banner's 13 / 15 / 16, else SetState(4)
    void hide(Line = Line::plain);                   // SetState(5), a modified message's 88, a team banner's 14; those two also end by themselves (update)
    bool showing(Line line = Line::plain) const { return shown_[static_cast<std::size_t>(line)].on; }
    // ==== demo files v2 ==== the message shown, and a count of shows (the HUD a demo keeps, demo_hud.hpp)
    const HudCentralMessage& message(Line line = Line::plain) const { return shown_[static_cast<std::size_t>(line)].message; }
    std::uint32_t serial(Line line = Line::plain) const { return shown_[static_cast<std::size_t>(line)].serial; }
    bool celebratory() const { return celebratory_; }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    AptPlayer* player() const { return player_.get(); }
    const std::set<std::string>& missing() const { return missing_; }
    std::vector<std::string> sounds;                 // Audio.PlaySound names the movie asked for, drained by the host
    std::function<const AptTextureBinding*(std::string_view)> textures; // ==== team mode ==== the logos (the host's image names)
    const AptTextureBinding* image_texture(std::string_view name) const override { const auto i = images_.find(name); return i == images_.end() ? nullptr : i->second; }
    AptValue global(std::string_view) override;
    AptValue get(const AptValue&, std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    struct Shown { HudCentralMessage message; bool on = false; double left = 0; std::uint32_t serial = 0; };
    std::array<Shown, 3> shown_; // by Line
    // Skate 2's movie (HUD Style) has neither the celebration nor the teams' banners: their texts stand in the plain clip there
    bool skate3_movie_ = false;
    Line in_plain_ = Line::plain; // whose text that clip shows: the movie asks for it while SetState runs
    std::map<std::string, const AptTextureBinding*, std::less<>> images_; // ==== team mode ==== the banners' image slots
    int next_image_ = 0;
    bool celebratory_ = false;
    double clock_{};
    std::set<std::string> missing_;
};

// The "now playing" popup: the original main/chyron movie (Sk8::FE::Chyron, FrontEndManager +0x14D8). RECOVERED
// (research/SOUND_PROGRESS.md "Music"): Chyron::Display 825E4380 calls _global.Chyron_Display(title, artist, album) and
// enters Intro unless already Showing (the timer restarts); the movie calls Audio.ChyronIntroDone -> Showing;
// FrontEndManager::Update 825D8B50 counts frame time while Showing and at 5000 ms calls _global.Chyron_PlayOutro;
// Audio.ChyronOutroDone -> Hidden. Chyron_SetVisible follows the FE dimmer.
class ChyronScreen final : public AptHost {
public:
    explicit ChyronScreen(std::shared_ptr<const AptMovieContext>);
    ~ChyronScreen() override;
    void display(const std::u16string& title, const std::u16string& artist, const std::u16string& album);
    void set_visible(bool);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    enum class State { hidden, intro, showing, outro };
    State state() const { return state_; }
    std::vector<std::string> sounds;                 // Audio.PlaySound names, drained by the host
    const std::set<std::string>& missing() const { return missing_; }
    AptPlayer* player() const { return player_.get(); }
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
    // ==== Media Controls mod ==== HOST: an album cover (a UI texture the host fills) drawn in the dark square instead of the
    // EA logo, sliding with the card; nullopt = the movie's own logo (the game's songs).
    void set_cover(std::optional<AptTextureBinding> cover) { cover_ = cover; }
    bool has_cover() const { return cover_.has_value(); }
    bool shape_override(const AptInstance&, const CustomControlDraw&) const override;
private:
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    std::optional<AptTextureBinding> cover_;
    State state_{State::hidden};
    bool visible_{true};
    double shown_ms_{}, clock_{};
    std::set<std::string> missing_;
};

// Model and host for the original hud2/hudobjective2 movie (the compact
// bottom-right challenge card shown during gameplay).
struct HudObjectiveModel {
    bool visible{};
    std::string activity_title, activity_type;
    std::vector<std::string> objectives;
    std::vector<bool> completed;
    std::vector<bool> active_rows;
    std::vector<bool> checkbox_rows;
    std::vector<int> states;      // ==== career chain ==== per row: the APT kObjective_* value (SUCCESS 1, INACTIVE 2, ACTIVE 3, DISABLED 4, FAIL 0); empty = derive
    bool skatepark_tutorial{};    // Mission.IsInSkateParkTutorial
};
class HudObjectiveScreen final : public AptHost {
public:
    explicit HudObjectiveScreen(std::shared_ptr<const AptMovieContext>);
    ~HudObjectiveScreen() override;
    void set_model(HudObjectiveModel);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    AptValue global(std::string_view) override;
    AptValue get(const AptValue&, std::string_view) override;
    std::vector<std::string> sounds;                 // Audio.PlaySound names (objective ticks), drained by the host
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    HudObjectiveModel model_;
    bool initialized_{};
    double clock_{};
    std::set<std::string> missing_;
};

// Original hud2/huddistance movie. The movie renders the text; the host only supplies
// DistanceMeter_GetData [formatted value, native red-state flag] and lifecycle states.
// `countdown`: whole seconds shown in the readout's place, in red, instead of a distance (the follow challenge's end
// countdown once the leader is in the end volume: retail shows a plain "10", "9" ... where the distance was; seen in the
// user's retail clip of Shingo's Turn, 2026-11-16. Which native feeds it was not traced: INFERRED the same movie).
struct HudDistanceModel { bool visible{}; std::optional<float> meters, max_meters; std::optional<int> countdown; };
class HudDistanceScreen final : public AptHost {
public:
    explicit HudDistanceScreen(std::shared_ptr<const AptMovieContext>);
    ~HudDistanceScreen() override;
    void set_model(HudDistanceModel);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    AptValue global(std::string_view) override;
    AptValue get(const AptValue&, std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    HudDistanceModel model_;
    std::string text_;
    bool red_{}, initialized_{};
    double clock_{};
    double since_refresh_{}; // PROVISIONAL: seconds since the last DistanceMeter text refresh
};

// ==== career chain ==== the original hud2/hudtutorial movie: the tutorial callout box a challenge's ShowTutorialCalloutHUD presentation
// event (type 20, arg2 = HAL text id) opens and HideTutorialCalloutHUD (21) closes. RECOVERED from the movie bytecode
// (private/hud-data/actions/data_fe_source_screens_hud2_hudtutorial.txt; PushByte is signed): SetState -10 AdjustHeight + visible, -20 hidden, -1 ClearTricks,
// 11 text only (HUDComponents.GetTutorialHalText -> label.text, SizePanel, "intro"), 10 text + gesture rows (FillTrickData from
// GetTutorialGesturesButtons), 13 hidden + ClearTricks. The gesture / button rows (events 54 / 56 / 57) are not decoded: text only.
class HudTutorialScreen final : public AptHost {
public:
    explicit HudTutorialScreen(std::shared_ptr<const AptMovieContext>);
    ~HudTutorialScreen() override;
    void set_text(std::optional<std::string> hal_id); // nullopt hides
    // ==== online ==== The same movie as TU3's TutorialInstructionHUD component (HUD group "onlinehuds": the lobby's "Coach Frank
    // Says" hints). RECOVERED (component update 82667A70 / 82667B58): a new text sends SetState 12 (visible + SizePanel + "intro";
    // 11 when the box is already up), "#" or its 10 s timer sends 13 (hidden + ClearTricks); the text is the HAL id
    // GetTutorialHalText returns (826611D8). No AdjustHeight (-10) on this path. nullopt hides; the caller keeps the 10 s.
    void set_instruction(std::optional<std::string> hal_id);
    // The callout's button row (state 10: FillTrickData over GetTutorialGesturesButtons = [count, gesture, button, connector, ...]):
    // glyph names of buttons.rx2 ("A", "X", "L_Bumper", "R_Trigger", "Stick_Left", "DPad_UpDown" ...). Empty = text only (state 11).
    void set_buttons(std::vector<std::string> buttons);
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    // The front end's controller glyphs ("button_<name>.Texture" from source/images/buttons/xbox360/buttons.rx2): the button item's
    // CustomButton render component draws them (apt_renderer.cpp). Set by the host (pause_menu_host.hpp fe_images).
    std::function<const AptTextureBinding*(std::string_view)> textures;
    const AptTextureBinding* image_texture(std::string_view name) const override { return textures ? textures(name) : nullptr; }
    AptValue global(std::string_view) override;
    AptValue get(const AptValue&, std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    std::optional<std::string> text_;
    std::vector<std::string> buttons_;
    double clock_{};
    std::set<std::string> missing_;
};
// Host for the original screens/challenge/killedit movie: the "KILLED IT" celebration stamp (KilledItHUD). RECOVERED from the movie's
// constants: SetState(kIntro_TopLeft / TopRight / BottomLeft / BottomRight) plays the intro (Show plays FE_SOUND_KILLEDIT_INTRO and asks
// Render.SetEffect / EnableRenderEffect for the screen effect), SetState(kOutro) leaves. The state values are read from the movie's class.
class KilledItScreen final : public AptHost {
public:
    // The challenge celebration crest: screens/challenge/killedit (HUD2 component 25 KilledItHUD, "KILLED") or
    // screens/challenge/ownthespot (component 24 OwnedItHUD, "OWNED"). Both movies run under one native class (vtable
    // 82305F38): Show 8266A520 sends SetState(0) then SetState(1) (the movie's "Start": visible, gotoAndPlay), Hide 8266A588
    // SetState(0). RECOVERED: session notes owned-emblem-report.md. `name`: the movie, for messages.
    explicit KilledItScreen(std::shared_ptr<const AptMovieContext>, std::string name = "killedit");
    ~KilledItScreen() override;
    void show();
    void hide();
    bool showing() const { return showing_; }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    std::string describe() const;                    // diagnostics: the root's frame / playing and its first children
    bool outro_complete() const { return outro_complete_; } // ScreenManager.OutroComplete since the last show (map_tutorial's end)
    std::uint32_t root_frame() const;
    std::vector<std::string> sounds;                 // Audio.PlaySound names, drained by the host
    std::vector<std::string> requests;               // Render.* / Mission.SetKilledItShakeActivation calls (not ported), drained by the host
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int value);
    std::string name_;
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    bool showing_{};
    bool outro_complete_{};
    double clock_{};
    std::set<std::string> missing_;
};
}
