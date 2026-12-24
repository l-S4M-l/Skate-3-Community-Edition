// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "skate3/assets/apt_renderer.hpp"
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace skate3::assets {
// The HUD movies of an online game that Party Play does not host (S.K.A.T.E.'s trick panel is hud_abd.hpp; the letters,
// the DPO bar and Hall of Meat's score are hud_party.hpp): the vote on a run, the online event log and the proposal bar.

// The original hud2/hudonlinevoting movie: the vote on another player's run (component OnlineVotingHUD), with the four face
// buttons and the vote now chosen.
// RECOVERED (movie bytecode, *_hudonlinevoting.txt; the Skate 2 port's turn_hud.rs for the component, side-session notes
// online-voting-hud.md): the screen reads no data and calls no native but ScreenManager.OnLoaded. SetState 1 Show(true) (plays
// "hudintro", which makes the root visible), 2 Show(false) (plays "hudoutro", which hides it), 3 + score the vote: BAD 0
// "weak", OK 1 "ok", GOOD 2 "sweet", SICK 3 "gnarly". Skate 3's movie words them Fail, Whatevs, Tight and Sick and puts
// them on the pad's diamond at A, B, X and Y (seen: score 0 lights the bottom label, 2 the left one). The component sends
// 1 on show and then, for a dirty vote, 3 + score;
// every StartVoting resets the vote to OK and marks it dirty, so a show is followed by 4.
class HudVotingScreen final : public AptHost {
public:
    explicit HudVotingScreen(std::shared_ptr<const AptMovieContext>);
    ~HudVotingScreen() override;
    void show(bool on);       // a vote starts (the local vote back to OK) / ends
    void set_vote(int score); // the local player's vote, 0 BAD .. 3 SICK
    std::function<const AptTextureBinding*(std::string_view)> textures; // the four buttons' glyphs ("button_A_hud.Texture" ...)
    const AptTextureBinding* image_texture(std::string_view name) const override { return textures ? textures(name) : nullptr; }
    bool showing() const { return shown_; }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    bool shown_{}, used_{};
    int vote_ = 1;
    double clock_{};
    std::set<std::string> missing_;
};

// The original hud2/hud_online_eventlog2 movie (template HUD2_OnlineEventLog, HUD component onlineeventlog of the "onlinehuds"
// group, up for the whole online state): the five lines of online notices at the top left, FE::OnlineEventLog.
// RECOVERED (movie bytecode, private/hud-data/actions/*_hud_online_eventlog2.txt): the constructor moves mScreen by
// Screen_EdgeOffset, registers (ScreenManager.OnLoaded), keeps mcEventLog.mcEventLine0..4 and runs Refresh. Refresh reads
// EventLog.GetNumEntries() and EventLog.GetLogEntries() = [text0, state0, text1, state1, ...]: state 0 plays that line's
// "intro", 1 its "outro", anything else stops it on "shown"; the line's mcEventLine.labelEventLine gets the text (autoSize
// "left") and the lines past the entries hide theirs. SetState 1 Refresh, 2 Show(true), 3 Show(false).
// The log (the Skate 2 port's event_log.rs, Skate 2's FE::OnlineEventLog: AddEvent 0x82619AF0, Update 0x82639BD8; TU3's own is
// not traced, the movie is the same): a new line starts in its intro and a full log drops its oldest; each FE update (60 Hz) a
// line's timer counts: shown from 20, its outro from 1180, gone at 1200. A change of the lines is one Refresh.
class HudEventLogScreen final : public AptHost {
public:
    static constexpr std::size_t kLines = 5; // NUM_LOG_ENTRIES
    explicit HudEventLogScreen(std::shared_ptr<const AptMovieContext>);
    ~HudEventLogScreen() override;
    void add(std::string text); // AddEvent: the line as shown ("#" literal or an ID_ key)
    void clear();               // Clear (the game left, the connection lost)
    std::size_t lines() const { return entries_.size(); }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    // HOST test aid: each line's labelEventLine as the movie holds it (text, shown or hidden), then the natives and globals the
    // movie asked for that this port does not answer
    std::string describe();
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    struct Entry { std::string text; unsigned timer = 0; int state = 0; }; // eEventLogState: 0 intro, 1 outro, 2 shown
    void refresh();
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    std::vector<Entry> entries_; // oldest first
    bool dirty_ = false;
    double clock_{}, log_clock_{};
    std::set<std::string> missing_;
};

// ==== challenge proposals ==== The original hud2/hud_freeskateactivity_overlay movie (HUD component freeskateactivity_overlay,
// the one element of the HUD group "onlinefreeskateactivityoverlay"): the bar of the proposal open in an online game, at the
// top left with its time left, and for a player who may still sign up the D-pad up prompt in the middle of the screen.
// RECOVERED (movie bytecode; the component's vtable 82305EB8): SetState 1 shows the prompt (mSignup, which the root's
// "fa_intro" fades in) and the bar (mProposed); 5 the bar alone; 2 plays "fa_outro" and hides the bar; 3 puts
// HUDComponents.FreeskateActivityOverlay_GetData() into both labels (826634D8: the component's text id, which 8266A008 sets to
// ID_ONLINE_OVERLAY_CHALLENGE_PROPOSED for a challenge and ID_CHALLENGE_FREESKATEACTIVITY_ACTIVITYPROPOSED for an activity);
// 4 writes FreeskateActivityOverlay_GetTime() (82663538: the whole seconds left) into both timers as ":07". The component's
// Show (82669B30) sends 1 when the local player may sign up (its mode 1: another player's proposal) and 5 otherwise, its Update
// (82669C70) sends 3 once and then 4 every 240 ms, its Hide (82666FF0) sends 2.
// HOST: the prompt goes once the local player has voted, by the movie's own UpdateHiddenMovieClips(false), and the bar stays
// until the proposal ends. TU3 kept the prompt, and a second sign-up, to the end: its accept was not final.
class HudProposalScreen final : public AptHost {
public:
    explicit HudProposalScreen(std::shared_ptr<const AptMovieContext>);
    ~HudProposalScreen() override;
    void show(std::string text, bool sign_up); // the bar comes up: `text` its line (an ID_ key or "#" literal), `sign_up` the prompt
    void set_sign_up(bool sign_up);            // the prompt of a bar that is up
    void set_seconds(int seconds);             // the whole seconds left
    void hide();                               // the bar leaves
    bool showing() const { return shown_; }
    std::function<const AptTextureBinding*(std::string_view)> textures; // the prompt's D-pad glyph ("button_DPad_Up_hud.Texture")
    const AptTextureBinding* image_texture(std::string_view name) const override { return textures ? textures(name) : nullptr; }
    void update(double seconds);
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const;
    const std::set<std::string>& missing() const { return missing_; }
    AptValue global(std::string_view) override;
    AptValue invoke(const AptValue&, std::string_view, std::span<const AptValue>) override;
private:
    void state(int);
    std::shared_ptr<const AptMovieContext> movie_;
    std::unique_ptr<AptPlayer> player_;
    AptValue screen_;
    std::string text_;
    int seconds_ = 0;
    bool shown_{}, used_{}, sign_up_{};
    double clock_{}, timer_clock_{};
    std::set<std::string> missing_;
};
}
