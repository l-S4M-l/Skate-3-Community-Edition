// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "skate3/assets/apt_renderer.hpp"
#include <array>
namespace skate3::assets {
struct MissionEntryModel {
    // ==== challenge proposals ==== online_signup: the poster of a challenge proposed in an online game (FE state 41: the poster's
    // mState_Online_SignUp = 40, then mState_Online_SignUp_Timer = 41 every 240 ms, 82634D38; A accepts, B declines). Its
    // controls/challenge_info runs in mMode_Online_Signup (5): no objectives, rewards or image; the description; and for
    // Game.Online_Signup_GetCurrentMode() == 1 (accepting: another player's proposal) "Proposed by:" Game.Online_Signup_GetGamertag()
    // and "Expires in:" Game.Online_Signup_GetCurrentTime() (825A9C18: the whole seconds left). `title` is
    // SignUpPoster.Online_SignUp_GetTitle() (825C2248: the challenge's Title; ID_CROSSBAR_DOWNLOADABLE_CONTENT for one this
    // game does not have), `description` Online_SignUp_GetDescription() (825C2018: its Description; ID_DLC_REQUIRED).
    enum class View { hidden, nearby, confirmation, dmo, online_signup } view=View::hidden;
    std::string online_gamertag;int online_seconds=0;
    // ==== object dropper ==== the object HUD (the SignUpHUD's type 1 in hud2/actionoverlay2, kActionOverlayState_DMOGrab = 4): the
    // movie's InitDMOHUD reads HUDComponents.DMO_GetParams (8265D2E0) = [cannot upright, cannot reset, a session marker is placed,
    // the object is on the marker, false] (RECOVERED, side-session notes ce-object-dropper-ida-a.md).
    std::array<bool,5> dmo_params{};
    std::string title,description,family;
    std::vector<std::string> objectives;
    // ==== career story ==== the Kill It list and the challenge's standing (controls/challenge_info, session notes
    // poster-killit-report.md): HUDComponents.SignUp_GetNumObjectives(killed) / SignUp_GetObjectiveTitle(index, killed),
    // Mission.IsChallengeKillable / IsChallengeOwned / IsChallengeKilled. Killable and not owned: the two lists cross-fade
    // ("Own it:" / "Kill it:"); killable and owned: the Kill it list alone; not killable: Own it alone.
    std::vector<std::string> killed_objectives;
    bool killable=false,owned=false,killed=false;
    // Mission.AreRewardsShownForChallenge / GetBoardSalesReward(isMap, killedBlock): the board sales of the Owned and the
    // Killed block; the movie's InitRewards shows a line while its amount is > 0 and not earned yet.
    bool rewards_shown=false;std::uint32_t owned_reward=0,killed_reward=0;
    bool can_accept=false;
    // ==== career story ==== a team challenge's teammates (controls/pick_teammate + challenge_info.InitTeammates; session
    // notes pick-teammate-report.md). RECOVERED shapes: TeammateSelect.GetSelectedTeammates / GetAvailableTeammates =
    // [count, name ...] (plain names), GetNumTeammatesForChallenge = 1 or 2, GetTeamName, Mission.ShowCareerTeammates,
    // Mission.HasUnlockedEnoughTeammatesForChallenge. INFERRED: the number needed = Competitors.Count - 1 of a `Teams`
    // challenge; the teammates who come along = the first of the roster (the interactive chooser, states 30 / 22, is not
    // entered: which host event opens it and when the pick is final are not recovered).
    bool team_challenge=false;int teammate_slots=0;std::string team_name;std::vector<std::string> teammates;
    // The chooser (the poster's state 30 = controls/pick_teammate in mode 1), host-owned: `picking` shows it, `picks` are the
    // roster indices chosen so far, `pick_key` is an Apt key code to hand the movie this frame (UpdateInput). `picked` is
    // the movie's answer: the roster index of Game.OnMenuSelect(menu, value, text) (value - 1), -1 none.
    bool picking=false;std::vector<int> picks;std::uint32_t pick_key=0;int picked=-1;
    // The chooser's highlight: Mission.SetTeammateMenuIndex(isMap, index), the 0-based teammate the menu stands on, which
    // the control reports after every UpdateInput; -1: not reported since the last fill.
    int menu_index=-1;
};
// Plays the original actionoverlay2/challenge_signup movies and imported controls.
// Does not synthesize UI geometry, positions, icons, animation or button art.
class MissionEntryScreen {
public:
    using TextureLookup=std::function<const AptTextureBinding*(std::string_view)>;
    MissionEntryScreen(std::shared_ptr<const AptMovieContext> overlay,std::shared_ptr<const AptMovieContext> poster,MissionEntryModel&,TextureLookup);
    ~MissionEntryScreen();
    void update(double seconds);
    void render(std::vector<render::UiVertex>&,std::vector<render::UiBatch>&)const;
    std::vector<std::string> warnings()const;
    std::vector<std::u16string> visible_texts()const;
    // The Apt key table (CrossbarTables::apt_keys): the poster's controls compare UpdateInput's key with the globals
    // AptUp / AptDown / AptNext (controls/menu_picker, the teammate chooser's menu).
    void set_apt_keys(std::map<std::string,std::uint32_t,std::less<>> keys);
    AptPlayer* poster_player() const;
    AptPlayer* overlay_player() const;
private:
    struct Movie;
    std::unique_ptr<Movie> overlay_,poster_;
    MissionEntryModel& model_;
    MissionEntryModel::View previous_=MissionEntryModel::View::hidden;
    double online_clock_=0; // ==== challenge proposals ==== seconds since the online sign-up's timer was last written
};
}
