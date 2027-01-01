#pragma once
// ==== tournament ==== HOST (Community Edition; user, 2026-12-23: "a tournement mode it should allow a pre lobby where host can either
// click a button and it will generate brackets or can do it manually with a ui onscreen where they drag the UI, host can also mark
// comentators"): the bracket over the game, for everyone in a tournament's game, in the PB overlay's dress (pb_overlay.hpp CeListKit).
//
//   the canvas    the winners' rounds over the losers', the grand final right of both; it scrolls (the pad's focus is followed, the mouse
//                 wheel and dragging the background move it). A round's head says what it plays.
//   the side      the commentators and the ones who only watch.
//   the header    where the tournament is, and the host's buttons.
//
// The host arranges it before the start: a name dragged onto another seat trades places, onto the side's lists it leaves the bracket, and
// from there onto a seat it comes back; with the pad A picks a name up and puts it down. Shuffle draws the first round. The rules and the
// matches are the server's (online/tournament.hpp): the screen only draws the state it sent and sends the host's commands.
// It also draws the line at the top of the screen while the bracket is shut (the match on, or what comes next), and a commentator's keys
// (==== spectator ==== a lobby's spectator has the same ones, without a tournament).

#include "../../viewer/examples/pb_overlay.hpp" // CeListKit

#include "skate3/online/protocol.hpp"
#include "skate3/online/spectate_cycle.hpp"
#include "skate3/online/tournament.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace skate3::viewer {

// Whom one who only watches has the view on: one of `players` that can be watched. `step`: 1 the next, -1 the one before, 0 whoever it is
// now, unless that is nobody or one who does not play, or `turn` (0: nobody's) has just begun. A player whose frames only stop for a moment stays.
inline std::uint64_t watch_among(const std::set<std::uint64_t>& players, const std::set<std::uint64_t>& watchable, std::uint64_t now, int step, std::uint64_t turn = 0) {
    std::set<std::uint64_t> pool;
    std::set_intersection(players.begin(), players.end(), watchable.begin(), watchable.end(), std::inserter(pool, pool.end()));
    if (step == 0 && pool.contains(turn)) return turn;
    if (pool.empty() || (step == 0 && now && (pool.contains(now) || !watchable.contains(now)))) return now;
    if (step >= 0) return online::next_watch(pool, now);
    const auto at = pool.lower_bound(now);
    return at == pool.begin() ? *pool.rbegin() : *std::prev(at);
}
// A commentator: one of the match's two while either can be watched, else anyone.
inline std::uint64_t commentator_watch(const online::tournament::State& state, const std::set<std::uint64_t>& watchable, std::uint64_t now, int step, std::uint64_t turn = 0) {
    std::set<std::uint64_t> two;
    if (const auto* match = state.playing())
        for (const std::uint8_t seat : match->seats)
            if (const auto* person = state.person(seat); person && watchable.contains(person->user_id)) two.insert(person->user_id);
    return watch_among(two.empty() ? watchable : two, watchable, now, step, turn);
}

class TournamentScreen {
public:
    using Kit = host::CeListKit;
    using Rgba = Kit::Rgba;
    using Box = std::array<float, 4>;
    using State = online::tournament::State;
    using Setting = online::tournament::Setting;
    using Role = online::tournament::Role;
    using Phase = online::tournament::Phase;
    using Stage = online::tournament::Stage;
    enum class Action { up, down, left, right, accept, back, options };

    struct Place { // a challenge a match can play
        std::uint8_t type = 0;
        std::uint64_t key = 0;
        std::string title, map; // map: the heading it is listed under
    };
    struct Links {
        std::function<void(online::Bytes)> send;                // one of the host's commands
        std::function<void(const char* cue)> sound;             // an FE sound cue
        std::function<std::vector<Place>()> places;             // asked as the list opens
        std::function<std::string(const Setting&)> place_title; // "1-Up: <title>", "1-Up round 2: <title>"
        std::function<int(const Setting&)> rounds;              // the rounds its 1-Up has, each with a start of its own
    } links;

    // What can be pointed at, with its box on the screen as last drawn.
    struct Spot {
        enum class Kind { seat, match, round, person, group, button, row, none } kind = Kind::none;
        int a = 0; // a first round seat, a match, a round, a person's id, a role, a Button, a list's row
        Box box{};
        bool operator==(const Spot& o) const { return kind == o.kind && a == o.a; }
    };
    using Kind = Spot::Kind;
    enum Button { shuffle, every_round, start, hold, replay, reset, close_screen };

    // Every frame, before the input: the tournament as the server sent it last (nullptr: this game is none), the seconds left of its stage,
    // this player, whether it is the host.
    void set(std::shared_ptr<const State> state, double left, std::uint64_t me, bool is_host) {
        state_ = std::move(state);
        left_ = left;
        me_ = me;
        host_ = is_host;
        if (!state_ && open_) close();
        if (!host_ && !lists_.empty()) lists_.clear();
        if (!arranging() || (held_ && !state_->person(*held_))) let_go();
    }
    bool is_open() const { return open_; }
    void open() {
        if (!state_) return;
        open_ = true;
        lists_.clear();
        let_go();
        focus_ = arranging() ? Spot{Kind::seat, 0} : Spot{Kind::match, state_->current < state_->matches.size() ? state_->current : 0};
        follow_ = true;
        cue("FE_SOUND_CORE_A_BUTTON");
    }
    void close() {
        open_ = false;
        lists_.clear();
        let_go();
        cue("FE_SOUND_CORE_B_BUTTON");
    }
    void toggle() { open_ ? close() : open(); }
    void say(std::string text) {
        message_ = std::move(text);
        message_until_ = clock_ + 5.0;
    }

    // The pad while it is open: XInput's buttons and the left stick, -1..1. A direction held repeats.
    void pad(std::uint16_t buttons, float x, float y, double dt) {
        const auto pressed = static_cast<std::uint16_t>(buttons & ~pad_before_);
        pad_before_ = open_ ? buttons : std::uint16_t{0xffff}; // (what is held as it opens is not a press)
        if (!open_) return;
        const bool on[4] = {(buttons & 1) != 0 || y > .5f, (buttons & 2) != 0 || y < -.5f, (buttons & 4) != 0 || x < -.5f, (buttons & 8) != 0 || x > .5f};
        constexpr Action move[4] = {Action::up, Action::down, Action::left, Action::right};
        for (std::size_t d = 0; d < 4; ++d) {
            if (!on[d]) {
                repeat_[d] = 0.0;
                continue;
            }
            if (repeat_[d] == 0.0) {
                input(move[d]);
                repeat_[d] = .35;
            } else if ((repeat_[d] -= dt) <= 0.0) {
                input(move[d]);
                repeat_[d] = .1;
            }
        }
        if (pressed & 0x1000) input(Action::accept);
        if (pressed & 0x4000) input(Action::options);
        if (pressed & 0x2000) input(Action::back);
        if (pressed & 0x0010) close(); // Start: no pause menu over it
    }

    void input(Action a) {
        if (!open_ || !state_) return;
        if (!lists_.empty()) {
            List& list = lists_.back();
            const int count = static_cast<int>(list.rows.size());
            if (a == Action::up || a == Action::down) {
                const int next = std::clamp(list.selected + (a == Action::up ? -1 : 1), 0, std::max(0, count - 1));
                if (next != list.selected) cue(a == Action::up ? "FE_SOUND_CORE_NAV_UP" : "FE_SOUND_CORE_NAV_DOWN");
                list.selected = next;
                list.follow = true;
            } else if (a == Action::accept) pick(list.selected);
            else if (a == Action::back) {
                lists_.pop_back();
                cue("FE_SOUND_CORE_B_BUTTON");
            }
            return;
        }
        switch (a) {
        case Action::up: move(0.f, -1.f); break;
        case Action::down: move(0.f, 1.f); break;
        case Action::left: move(-1.f, 0.f); break;
        case Action::right: move(1.f, 0.f); break;
        case Action::accept:
            if (held_) drop(focus_);
            else if (!take(focus_)) click(focus_);
            break;
        case Action::options:
            if (!held_ && (focus_.kind == Kind::seat || focus_.kind == Kind::person)) click(focus_);
            break;
        case Action::back:
            if (held_) {
                let_go();
                cue("FE_SOUND_CORE_B_BUTTON");
            } else close();
            break;
        }
    }

    // The mouse in UI units (720 high), over last frame's boxes: a name drags, the background drags the bracket, the rest clicks.
    void mouse(std::optional<std::array<float, 2>> at, bool down, float wheel) {
        const bool pressed = down && !mouse_down_, released = !down && mouse_down_;
        mouse_down_ = down;
        const auto before = std::exchange(mouse_at_, at);
        if (!open_ || !state_ || !at) {
            if (!at && dragging_) let_go();
            return;
        }
        const Spot* under = spot_at(*at);
        if (!lists_.empty()) {
            List& list = lists_.back();
            if (wheel != 0.f) {
                list.scroll -= wheel > 0.f ? 3 : -3;
                list.follow = false;
            }
            if (under && under->kind == Kind::row && (pressed || (before && moved(*before, *at) > .5f))) list.selected = under->a;
            if (pressed && under) under->kind == Kind::row ? pick(under->a) : under->kind == Kind::button ? click(Spot(*under)) : void();
            return;
        }
        if (wheel != 0.f) {
            ((*at)[0] > canvas_[2] ? side_scroll_ : scroll_[1]) -= wheel * 60.f;
            follow_ = false;
        }
        if (pressed) {
            press_at_ = at;
            press_ = under ? *under : Spot{};
        }
        if (down && press_at_ && !dragging_ && !panning_ && moved(*press_at_, *at) > 6.f) {
            if (take(press_)) dragging_ = true;
            else if (press_.kind != Kind::button) panning_ = true;
        }
        if (down && panning_ && before) {
            scroll_[0] -= (*at)[0] - (*before)[0];
            scroll_[1] -= (*at)[1] - (*before)[1];
            follow_ = false;
        }
        if (under && under->kind != Kind::none && before && moved(*before, *at) > .5f && !panning_) focus_ = *under;
        if (released) {
            const bool clicked = press_at_ && !dragging_ && !panning_ && under && *under == press_;
            if (dragging_) drop(under ? *under : Spot{});
            else if (clicked) {
                if (held_) drop(Spot(*under)); // a name the pad picked up
                else click(Spot(*under));
            }
            dragging_ = panning_ = false;
            press_at_.reset();
        }
    }

    void update(double dt) {
        clock_ += dt;
        dt_ = static_cast<float>(dt);
        if (clock_ >= message_until_) message_.clear();
    }

    // Where the tournament is: a line and what goes with it.
    std::array<std::string, 2> headline() const {
        if (!state_) return {};
        const State& s = *state_;
        if (s.phase == Phase::Setup) {
            const auto of = [&](Role role) { return std::ranges::count(s.people, role, &online::tournament::Person::role); };
            const auto players = of(Role::Player), casters = of(Role::Commentator);
            return {"The bracket is being made", std::to_string(players) + (players == 1 ? " player" : " players") +
                                                     (casters ? ", " + std::to_string(casters) + (casters == 1 ? " commentator" : " commentators") : std::string())};
        }
        if (s.phase == Phase::Done) return {name(s.champion) + " wins the tournament", "Every match is played"};
        const auto* m = s.playing();
        if (!m) return {"The tournament is on", {}};
        const Setting& setting = s.setting(*m);
        const std::string a = name(m->seats[0]), b = name(m->seats[1]);
        const bool started = m->wins[0] || m->wins[1];
        const std::string score = a + "  " + std::to_string(m->wins[0]) + " - " + std::to_string(m->wins[1]) + "  " + b;
        std::string what = s.round_name(m->group) + (setting.best_of > 1 ? ", best of " + std::to_string(setting.best_of) : std::string()) + "   " + title_of(setting);
        if (s.stage == Stage::Playing) return {score, what};
        const std::string next = started ? score : a + " vs " + b;
        if (s.hold) return {"On hold: " + next, what};
        if (s.stage == Stage::Waiting) return {next, "Waiting for the players, " + time_text(left_) + "   " + what};
        const auto* mine = s.user(me_);
        const bool up = mine && (mine->id == m->seats[0] || mine->id == m->seats[1]);
        return {(up ? "You are up: " : "Next: ") + next + (left_ > 0. ? "  " + time_text(left_) : std::string()), what}; // (no time yet while the last game's results show)
    }

    // The line at the top of the screen while the bracket is shut.
    void render_strip(Kit& k) const {
        if (open_ || !state_) return;
        const auto lines = headline();
        const float w = std::max(k.advance(lines[0], 20.f), k.advance(lines[1], 14.f)) + 36.f, x = std::round(.5f * (k.width - w));
        k.round_box(x, 10.f, x + w, 56.f, 8.f, panel);
        centred(k, lines[0], x, x + w, 14.f, 20.f, lit, true);
        centred(k, lines[1], x, x + w, 36.f, 14.f, soft, false);
    }

    // A commentator's keys, for a few seconds after each change (not over what they show their viewers).
    void commentator_changed() { keys_until_ = clock_ + 6.0; }
    void render_commentator(Kit& k, const host::PbOverlay::ButtonPicture& button, const std::string& watched, bool free) const {
        if (open_ || clock_ >= keys_until_) return;
        const std::string title = free ? "Free camera" : watched.empty() ? "Nobody to watch yet" : "Watching " + watched;
        std::vector<std::pair<std::string, std::string>> keys{{"L_Bumper", {}}, {"R_Bumper", "Player"}, {"Y", free ? "Spectate" : "Free Camera"}};
        if (free) keys.push_back({"X", "Back to " + (watched.empty() ? std::string("the player") : watched)});
        float w = k.advance(title, 20.f) + 24.f;
        for (const auto& [letter, label] : keys) w += 28.f + (label.empty() ? 0.f : k.advance(label, 16.f) + 18.f);
        float x = std::round(.5f * (k.width - w)) + 8.f;
        k.round_box(x - 16.f, 672.f, x + w + 8.f, 706.f, 8.f, panel);
        k.text(title, x, 678.f, 20.f, lit, true);
        x += k.advance(title, 20.f) + 24.f;
        for (const auto& [letter, label] : keys) x = hint(k, button, letter, label, x, 679.f);
    }

    void render(Kit& k, const host::PbOverlay::ButtonPicture& button) {
        spots_.clear();
        if (!open_ || !state_) return;
        const State& s = *state_;
        canvas_ = {0.f, 84.f, k.width - 240.f, 676.f};
        k.quad(0.f, 0.f, k.width, 720.f, back);
        draw_bracket(k);
        // the parts round the canvas are drawn over what runs past it
        k.quad(canvas_[2], canvas_[1], k.width, canvas_[3], side);
        draw_side(k);
        k.quad(0.f, 0.f, k.width, canvas_[1], bar);
        k.quad(0.f, canvas_[1] - 1.f, k.width, canvas_[1], rule);
        k.quad(0.f, canvas_[3], k.width, 720.f, bar);
        k.quad(0.f, canvas_[3], k.width, canvas_[3] + 1.f, rule);

        // ---- the header
        float right = k.width - 20.f;
        if (host_) {
            std::vector<std::pair<Button, std::string>> buttons;
            if (s.phase == Phase::Setup) buttons = {{start, "Start"}, {every_round, "Every Round"}, {shuffle, "Shuffle"}};
            else {
                if (s.phase == Phase::Running && (s.hold || (s.stage == Stage::Break && left_ > 0.))) buttons.push_back({start, s.hold ? "Go On" : "Start Now"});
                if (s.phase == Phase::Running && !s.hold) buttons.push_back({hold, "Hold"});
                buttons.push_back({replay, "Replay Match"});
                buttons.push_back({reset, "Start Over"});
            }
            for (const auto& [what, label] : buttons) {
                const float w = k.advance(label, 18.f) + 28.f;
                const Spot spot{Kind::button, what, {right - w, 26.f, right, 58.f}};
                k.round_box(spot.box[0], spot.box[1], spot.box[2], spot.box[3], 6.f, what == start ? k.glow_tint({.10f, .42f, .78f, .95f}) : box_lit);
                centred(k, label, spot.box[0], spot.box[2], 32.f, 18.f, {1.f, 1.f, 1.f, .95f}, false);
                add(k, spot);
                right -= w + 10.f;
            }
        }
        const auto lines = headline();
        k.text("TOURNAMENT", 24.f, 10.f, 28.f, cream, true);
        k.text(k.fitted(lines[0], 20.f, right - 40.f), 24.f, 40.f, 20.f, lit, false);
        k.text(k.fitted(lines[1], 14.f, right - 40.f), 24.f, 62.f, 14.f, soft, false);

        // ---- the footer: a message or what to do, and the buttons
        std::vector<std::pair<std::string, std::string>> hints;
        const bool person = focus_.kind == Kind::person || (focus_.kind == Kind::seat && person_at(focus_.a));
        if (!lists_.empty()) hints = {{"A", "Pick"}, {"B", "Back"}};
        else if (held_) hints = {{"A", "Put Down"}, {"B", "Cancel"}};
        else {
            if (host_ && person && can_take(focus_)) hints.push_back({"A", "Pick Up"});
            if (host_ && person) hints.push_back({"X", "Role"});
            if (host_ && (focus_.kind == Kind::match || focus_.kind == Kind::round)) hints.push_back({"A", "Change"});
            if (focus_.kind == Kind::button) hints.push_back({"A", "Pick"});
            hints.push_back({"B", "Close"});
        }
        float total = 0.f;
        for (const auto& [letter, label] : hints) total += 28.f + k.advance(label, 16.f) + 18.f;
        float x = k.width - 16.f - total;
        const std::string help = !message_.empty() ? message_
                                 : arranging()     ? "Drag a name to another seat to trade places, or to the right to make them a commentator. A round's head sets what it plays."
                                                   : "";
        k.text(k.fitted(help, 15.f, x - 48.f), 24.f, 690.f, 15.f, message_.empty() ? soft : lit, false);
        for (const auto& [letter, label] : hints) {
            const float from = x;
            x = hint(k, button, letter, label, x, 687.f);
            if (letter == "B") spots_.push_back({Kind::button, close_screen, {from - 4.f, 682.f, x - 12.f, 712.f}});
        }

        if (held_ && lists_.empty()) { // the name being moved, at the cursor or over the seat under the focus
            const auto* spot = find(focus_);
            const auto at = dragging_ && mouse_at_ ? *mouse_at_ : spot ? std::array{.5f * (spot->box[0] + spot->box[2]) + 12.f, spot->box[1] - 8.f} : std::array{0.f, 0.f};
            const std::string text = k.fitted(name(*held_), 17.f, 170.f);
            const float w = k.advance(text, 17.f) + 24.f;
            k.round_box(at[0] - .5f * w, at[1] - 13.f, at[0] + .5f * w, at[1] + 13.f, 6.f, k.glow_tint({.10f, .42f, .78f, .97f}));
            centred(k, text, at[0] - .5f * w, at[0] + .5f * w, at[1] - 9.f, 17.f, {1.f, 1.f, 1.f, 1.f}, false);
        }
        if (!lists_.empty()) draw_list(k);
    }

    // Tests: what is focused and held, and the boxes drawn.
    const Spot& focus() const { return focus_; }
    std::optional<std::uint8_t> held() const { return held_; }
    const std::vector<Spot>& spots() const { return spots_; }
    std::vector<std::string> list_rows() const {
        std::vector<std::string> out;
        if (!lists_.empty())
            for (const auto& row : lists_.back().rows) out.push_back(row.first);
        return out;
    }

private:
    // the game's list colours, as the PB overlay's
    static constexpr Rgba ink{.30f, .42f, .53f, 1.f}, lit{.439f, .733f, 1.f, 1.f}, soft{.55f, .66f, .76f, 1.f}, cream{.86f, .83f, .74f, 1.f};
    static constexpr Rgba back{.02f, .03f, .045f, .93f}, canvas{.036f, .048f, .066f, 1.f}, bar{.03f, .045f, .065f, 1.f}, side{.026f, .038f, .055f, 1.f}, panel{.035f, .05f, .07f, .78f};
    static constexpr Rgba rule{.44f, .74f, 1.f, .22f}, box_fill{.07f, .1f, .135f, 1.f}, box_lit{.11f, .17f, .23f, 1.f};
    static constexpr float column = 172.f, gap = 28.f, strip_h = 15.f, seat_h = 21.f, match_h = strip_h + 2.f * seat_h, pitch = match_h + 14.f, head_h = 42.f;

    struct List { // a list over the screen: what a match plays, a person's role, a question
        std::string title;
        std::vector<std::pair<std::string, std::string>> rows; // a label and what it is now
        std::function<void(int)> pick;
        int selected = 0, scroll = 0;
        bool follow = true;
    };

    static float moved(const std::array<float, 2>& a, const std::array<float, 2>& b) { return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]); }
    static bool inside(const Box& b, const std::array<float, 2>& p) { return p[0] >= b[0] && p[0] <= b[2] && p[1] >= b[1] && p[1] <= b[3]; }
    static std::string time_text(double seconds) {
        const int s = static_cast<int>(std::ceil(std::max(0.0, seconds)));
        char out[16];
        std::snprintf(out, sizeof out, "%d:%02d", s / 60 % 100, s % 60);
        return out;
    }
    static void centred(Kit& k, const std::string& text, float x0, float x1, float y, float size, const Rgba& c, bool shadow) {
        k.text(text, .5f * (x0 + x1 - k.advance(text, size)), y, size, c, shadow);
    }
    static float hint(Kit& k, const host::PbOverlay::ButtonPicture& button, const std::string& letter, const std::string& label, float x, float y) {
        x += host::PbOverlay::draw_button(k, button, letter, x, y, 20.f) + 6.f;
        if (label.empty()) return x;
        k.text(label, x, y + 2.f, 16.f, cream, true);
        return x + k.advance(label, 16.f) + 18.f;
    }
    void cue(const char* name) const { if (links.sound) links.sound(name); }
    void send(online::Bytes command) const {
        if (links.send) links.send(std::move(command));
        cue("FE_SOUND_CORE_A_BUTTON");
    }
    std::string name(std::uint8_t id) const {
        const auto* p = state_ ? state_->person(id) : nullptr;
        return !p ? std::string("?") : p->user_id ? p->name : p->name + " (left)";
    }
    std::string title_of(const Setting& setting) const {
        return !setting.challenge_key ? std::string("Nothing picked") : links.place_title ? links.place_title(setting) : std::string();
    }
    std::string what_of(const Setting& setting) const { // (the place last: a narrow box cuts the end)
        return (setting.best_of > 1 ? "Best of " + std::to_string(setting.best_of) + ", " : std::string()) + title_of(setting);
    }

    // ---- who can be moved, and where to
    bool arranging() const { return host_ && state_ && state_->phase == Phase::Setup; }
    const online::tournament::Person* person_at(int seat) const {
        return state_ && seat >= 0 && static_cast<std::size_t>(seat) < state_->seeds.size() ? state_->person(state_->seeds[static_cast<std::size_t>(seat)]) : nullptr;
    }
    bool can_take(const Spot& spot) const { return arranging() && (spot.kind == Kind::seat ? person_at(spot.a) != nullptr : spot.kind == Kind::person); }
    bool take(const Spot& spot) {
        if (!can_take(spot)) return false;
        held_seat_ = spot.kind == Kind::seat ? spot.a : -1;
        held_ = spot.kind == Kind::seat ? person_at(spot.a)->id : static_cast<std::uint8_t>(spot.a);
        cue("FE_SOUND_CORE_NAV_UP");
        return true;
    }
    void let_go() {
        held_.reset();
        held_seat_ = -1;
        dragging_ = false;
    }
    void drop(const Spot& on) {
        const auto* person = held_ ? state_->person(*held_) : nullptr;
        const int from = held_seat_;
        let_go();
        if (!person) return;
        std::optional<Role> role;
        if (on.kind == Kind::group) role = static_cast<Role>(on.a);
        else if (on.kind == Kind::person) {
            if (const auto* there = state_->person(static_cast<std::uint8_t>(on.a))) role = there->role; // (they may have left)
        } else if (on.kind == Kind::seat && from < 0) role = Role::Player; // (the server seats them)
        if (role && *role != person->role) send(online::tournament::set_role(person->user_id, *role));
        else if (on.kind == Kind::seat && from >= 0 && on.a != from) send(online::tournament::swap(static_cast<std::uint8_t>(from), static_cast<std::uint8_t>(on.a)));
        else cue("FE_SOUND_CORE_B_BUTTON");
    }

    // ---- what a click does
    void click(const Spot spot) {
        if (spot.kind == Kind::button && spot.a == close_screen) {
            input(Action::back);
            return;
        }
        if (!host_ || !state_) return;
        const State& s = *state_;
        switch (spot.kind) {
        case Kind::seat:
            if (const auto* p = person_at(spot.a)) roles(*p);
            break;
        case Kind::person:
            if (const auto* p = s.person(static_cast<std::uint8_t>(spot.a))) roles(*p);
            break;
        case Kind::round: {
            const auto group = static_cast<std::uint8_t>(spot.a);
            settings(s.round_name(group), s.settings[group], [this, group](const Setting& to) { send(online::tournament::round(group, to)); });
            break;
        }
        case Kind::match: {
            const auto index = static_cast<std::uint8_t>(spot.a);
            if (index >= s.matches.size()) return;
            const auto& m = s.matches[index];
            std::vector<std::pair<std::string, std::function<void()>>> more;
            if (m.setting) more.push_back({"Play what its round plays", [this, index] { send(online::tournament::match(index, std::nullopt)); }});
            if (s.current == index && s.phase == Phase::Running) {
                for (std::uint8_t side_of = 0; side_of < 2; ++side_of)
                    more.push_back({"Give it to " + name(m.seats[side_of]), [this, index, side_of] { send(online::tournament::award(index, side_of)); }});
            }
            settings("Match " + std::to_string(index + 1), s.setting(m), [this, index](const Setting& to) { send(online::tournament::match(index, to)); }, std::move(more));
            break;
        }
        case Kind::button:
            switch (spot.a) {
            case shuffle: send(online::tournament::shuffle()); break;
            case every_round:
                settings("Every Round", s.settings[0], [this](const Setting& to) { send(online::tournament::round(online::tournament::EVERY_GROUP, to)); });
                break;
            case start: send(online::tournament::start()); break;
            case hold: send(online::tournament::hold()); break;
            case replay: ask("Play that match again from its first game?", online::tournament::replay()); break;
            case reset: ask("Start over? Every result is lost.", online::tournament::reset()); break;
            default: break;
            }
            break;
        default: break;
        }
    }
    void push(List list) {
        lists_.push_back(std::move(list));
        cue("FE_SOUND_CORE_A_BUTTON");
    }
    void pick(int row) {
        if (lists_.empty() || row < 0 || static_cast<std::size_t>(row) >= lists_.back().rows.size()) return;
        lists_.back().selected = row;
        const auto pick_row = lists_.back().pick; // (a copy: it can open another list, or shut them all)
        pick_row(row);
    }
    void ask(std::string question, online::Bytes command) {
        push({std::move(question), {{"No", {}}, {"Yes", {}}}, [this, command = std::move(command)](int row) {
                  lists_.clear();
                  if (row == 1) send(command);
                  else cue("FE_SOUND_CORE_B_BUTTON");
              }});
    }
    void roles(const online::tournament::Person& person) {
        if (!person.user_id) return;
        std::vector<std::pair<std::string, std::string>> rows{{"Player", {}}, {"Commentator", {}}, {"Watcher", {}}};
        rows[static_cast<std::size_t>(person.role)].second = "now";
        push({person.name, std::move(rows), [this, user = person.user_id, now = person.role](int row) {
                  lists_.clear();
                  if (static_cast<Role>(row) == now) return;
                  if (state_->phase != Phase::Setup && (now == Role::Player || row == 0)) say("The players are set until the tournament starts over");
                  else send(online::tournament::set_role(user, static_cast<Role>(row)));
              }, static_cast<int>(person.role)});
    }
    // What a round or a match plays: its place (the game, the map, the challenge), how many games, a 1-Up's rounds, and what else there is to
    // do with it.
    using Done = std::function<void(const Setting&)>;
    void settings(std::string title, const Setting now, Done done, std::vector<std::pair<std::string, std::function<void()>>> more = {}) {
        std::vector<std::pair<std::string, std::string>> rows{{"Game and Place", title_of(now)}, {"Best Of", std::to_string(now.best_of)}};
        const int rounds = now.challenge_type == online::challenge::ONE_UP && links.rounds ? std::min(links.rounds(now), static_cast<int>(online::option::MAX_ROUND_LOCK)) : 0;
        if (rounds > 1) rows.push_back({"1-Up Rounds", round_label(now.round_lock)});
        for (const auto& [label, act] : more) rows.push_back({label, {}});
        push({std::move(title), std::move(rows), [this, now, rounds, done = std::move(done), more = std::move(more)](int row) {
                  if (row == 0) pick_game(now, done);
                  else if (row == 1)
                      push({"Best Of", {{"1", {}}, {"3", {}}, {"5", {}}, {"7", {}}}, [this, now, done](int games) {
                                Setting to = now;
                                to.best_of = static_cast<std::uint8_t>(2 * games + 1);
                                lists_.clear();
                                done(to);
                            }, now.best_of / 2});
                  else if (rounds > 1 && row == 2) {
                      std::vector<std::pair<std::string, std::string>> round_rows;
                      for (int n = 0; n <= rounds; ++n) round_rows.push_back({round_label(n), {}});
                      push({"1-Up Rounds", std::move(round_rows), [this, now, done](int locked) {
                                Setting to = now;
                                to.round_lock = static_cast<std::uint8_t>(locked);
                                lists_.clear();
                                done(to);
                            }, std::min<int>(now.round_lock, rounds)});
                  } else {
                      const auto act = more[static_cast<std::size_t>(row - (rounds > 1 ? 3 : 2))].second;
                      lists_.clear();
                      act();
                  }
              }});
    }
    static std::string round_label(int round) { return round ? "Round " + std::to_string(round) + " Only" : std::string("All Rounds"); }
    void pick_game(const Setting& now, const Done& done) {
        auto places = std::make_shared<std::vector<Place>>(links.places ? links.places() : std::vector<Place>());
        std::ranges::sort(*places, [](const Place& a, const Place& b) { return std::tie(a.map, a.title) < std::tie(b.map, b.title); });
        static constexpr std::array<std::pair<std::uint8_t, const char*>, 2> games{{{online::challenge::ONE_UP, "1-Up"}, {online::challenge::OWN_THE_SPOT, "Spot Battle"}}};
        std::vector<std::pair<std::string, std::string>> rows;
        for (const auto& [type, label] : games) rows.push_back({label, std::to_string(std::ranges::count(*places, type, &Place::type)) + " places"});
        push({"Game", std::move(rows), [this, places, now, done](int game) {
                  const std::uint8_t type = games[static_cast<std::size_t>(game)].first;
                  std::map<std::string, int> maps;
                  for (const Place& p : *places)
                      if (p.type == type) ++maps[p.map];
                  if (maps.empty()) return;
                  std::vector<std::pair<std::string, std::string>> map_rows;
                  for (const auto& [map, count] : maps) map_rows.push_back({map, std::to_string(count)});
                  push({"Map", map_rows, [this, places, now, done, type, map_rows](int at) {
                            auto here = std::make_shared<std::vector<Place>>();
                            for (const Place& p : *places)
                                if (p.type == type && p.map == map_rows[static_cast<std::size_t>(at)].first) here->push_back(p);
                            std::vector<std::pair<std::string, std::string>> place_rows;
                            for (const Place& p : *here) place_rows.push_back({p.title, {}});
                            push({map_rows[static_cast<std::size_t>(at)].first, std::move(place_rows), [this, here, now, done](int chosen) {
                                      const Place& p = (*here)[static_cast<std::size_t>(chosen)];
                                      const Setting to{p.type, p.key, now.best_of};
                                      lists_.clear();
                                      done(to);
                                  }});
                        }});
              }, now.challenge_type == games[1].first ? 1 : 0});
    }

    // ---- the pad's focus: the nearest box that way
    const Spot* find(const Spot& spot) const {
        const auto at = std::ranges::find(spots_, spot);
        return at == spots_.end() ? nullptr : &*at;
    }
    const Spot* spot_at(const std::array<float, 2>& p) const { // the last drawn is on top; the canvas's only where it shows
        for (auto it = spots_.rbegin(); it != spots_.rend(); ++it) {
            const bool on_canvas = it->kind == Kind::seat || it->kind == Kind::match || it->kind == Kind::round;
            if (inside(it->box, p) && (!on_canvas || inside(canvas_, p))) return &*it;
        }
        return nullptr;
    }
    void move(float dx, float dy) {
        const Spot* from = find(focus_);
        const Spot* best = nullptr;
        float nearest = 1e9f;
        const auto centre = [](const Box& b) { return std::array{.5f * (b[0] + b[2]), .5f * (b[1] + b[3])}; };
        for (const Spot& spot : spots_) {
            if (spot.kind == Kind::row || spot == focus_ || (spot.kind == Kind::button && spot.a == close_screen)) continue;
            if (held_ && spot.kind != Kind::seat && spot.kind != Kind::person && spot.kind != Kind::group) continue;
            if (!from) { // (what had it is gone)
                best = &spot;
                break;
            }
            const auto a = centre(from->box), b = centre(spot.box);
            const float along = (b[0] - a[0]) * dx + (b[1] - a[1]) * dy, across = std::abs((b[0] - a[0]) * dy) + std::abs((b[1] - a[1]) * dx);
            if (along < 4.f) continue;
            const float hi_edge = along + 2.5f * across;
            if (hi_edge < nearest) {
                nearest = hi_edge;
                best = &spot;
            }
        }
        if (!best) return;
        focus_ = *best;
        follow_ = true;
        cue(dy < 0.f || dx < 0.f ? "FE_SOUND_CORE_NAV_UP" : "FE_SOUND_CORE_NAV_DOWN");
    }
    void add(Kit& k, const Spot& spot) {
        spots_.push_back(spot);
        if (spot == focus_ && lists_.empty()) k.highlight_frame(spot.box[0] - 1.f, spot.box[1] - 1.f, spot.box[2] + 1.f, spot.box[3] + 1.f, 6.f);
    }

    // ---- the bracket
    void draw_bracket(Kit& k) {
        const State& s = *state_;
        namespace t = online::tournament;
        std::array<int, t::GROUPS> count{};
        for (const auto& m : s.matches) ++count[m.group];
        const float upper = static_cast<float>(count[0]) * pitch, lower = static_cast<float>(count[t::LOSERS]) * pitch;
        const float top[2] = {16.f, 16.f + head_h + 10.f + upper + 22.f}; // the winners' heads, the losers'
        int columns = 1;
        for (std::uint8_t g = 0; g < t::GRAND_FINAL; ++g)
            if (count[g]) columns = std::max(columns, (g < t::LOSERS ? g : g - t::LOSERS) + 1);
        const auto column_of = [&](std::uint8_t g) { return g == t::GRAND_FINAL ? columns : g < t::LOSERS ? static_cast<int>(g) : g - t::LOSERS; };
        const auto x_of = [&](std::uint8_t g) { return 24.f + static_cast<float>(column_of(g)) * (column + gap); };
        const float tall = top[1] + (lower > 0.f ? head_h + 10.f + lower : 0.f) + 20.f, wide = 24.f + static_cast<float>(columns + 1) * (column + gap);
        // each match's place: a round's matches spread over the height of its side's first round
        std::vector<std::array<float, 2>> at;
        std::array<int, t::GROUPS> placed{};
        for (const auto& m : s.matches) {
            const bool losers = m.group >= t::LOSERS && m.group < t::GRAND_FINAL;
            const float n = static_cast<float>(placed[m.group]++), of = static_cast<float>(count[m.group]);
            const float y = m.group == t::GRAND_FINAL ? .5f * upper + n * (pitch + 12.f) : (n + .5f) * (losers ? lower : upper) / of;
            at.push_back({x_of(m.group), top[losers] + head_h + 10.f + y - .5f * match_h});
        }
        // the scroll: the focus in view after the pad moved it, never past the bracket
        const float view_w = canvas_[2] - canvas_[0], view_h = canvas_[3] - canvas_[1];
        if (follow_ && !panning_) {
            std::optional<Box> want;
            const auto match_box = [&](std::size_t m, float from, float to) { return Box{at[m][0], at[m][1] + from, at[m][0] + column, at[m][1] + to}; };
            if (focus_.kind == Kind::match && static_cast<std::size_t>(focus_.a) < at.size()) want = match_box(static_cast<std::size_t>(focus_.a), 0.f, match_h);
            if (focus_.kind == Kind::seat && static_cast<std::size_t>(focus_.a / 2) < at.size()) want = match_box(static_cast<std::size_t>(focus_.a / 2), 0.f, match_h);
            if (focus_.kind == Kind::round) {
                const float x = x_of(static_cast<std::uint8_t>(focus_.a));
                want = Box{x, scroll_[1] + head_h + 20.f, x + column, scroll_[1] + head_h + 20.f}; // (a head is in view already)
            }
            if (want)
                for (std::size_t axis = 0; axis < 2; ++axis) {
                    const float view = axis ? view_h : view_w, lo_edge = (*want)[axis] - (axis ? head_h + 20.f : 40.f), hi_edge = (*want)[axis + 2] + 40.f - view;
                    const float to = std::clamp(scroll_[axis], std::min(hi_edge, lo_edge), std::max(hi_edge, lo_edge));
                    scroll_[axis] += (to - scroll_[axis]) * std::min(1.f, 14.f * dt_);
                }
        }
        scroll_[0] = std::clamp(scroll_[0], 0.f, std::max(0.f, wide - view_w));
        scroll_[1] = std::clamp(scroll_[1], 0.f, std::max(0.f, tall - view_h));
        const float ox = canvas_[0] - scroll_[0], oy = canvas_[1] - scroll_[1];
        const auto shows = [&](const Box& b) { return b[2] > canvas_[0] && b[0] < canvas_[2] && b[3] > canvas_[1] && b[1] < canvas_[3]; };

        // ---- the lines: a match's winner goes to the next round's match beside it
        placed = {};
        std::array<int, t::GROUPS> first{};
        first.fill(-1);
        for (std::size_t i = 0; i < s.matches.size(); ++i)
            if (first[s.matches[i].group] < 0) first[s.matches[i].group] = static_cast<int>(i);
        for (std::size_t i = 0; i < s.matches.size(); ++i) {
            const std::uint8_t g = s.matches[i].group;
            const int n = placed[g]++;
            if (g == t::GRAND_FINAL) continue;
            const std::uint8_t last = g < t::LOSERS ? t::LOSERS : t::GRAND_FINAL;
            const bool final_of_side = g + 1 == last || !count[g + 1];
            const int to = first[final_of_side ? t::GRAND_FINAL : g + 1] + (final_of_side ? 0 : count[g + 1] == count[g] ? n : n / 2);
            if (to < 0 || static_cast<std::size_t>(to) >= at.size()) continue;
            const float x0 = ox + at[i][0] + column, y0 = oy + at[i][1] + strip_h + seat_h, x1 = ox + at[static_cast<std::size_t>(to)][0],
                        y1 = oy + at[static_cast<std::size_t>(to)][1] + strip_h + seat_h, bend = x1 - .5f * gap;
            const Rgba line{.44f, .74f, 1.f, s.matches[i].winner == t::NONE ? .22f : .5f};
            if (y0 > canvas_[1] - 2.f && y0 < canvas_[3]) k.quad(x0, y0 - .75f, bend, y0 + .75f, line);
            k.quad(bend - .75f, std::clamp(std::min(y0, y1), canvas_[1], canvas_[3]), bend + .75f, std::clamp(std::max(y0, y1), canvas_[1], canvas_[3]), line);
            if (y1 > canvas_[1] - 2.f && y1 < canvas_[3]) k.quad(bend, y1 - .75f, x1, y1 + .75f, line);
        }
        // ---- the matches
        for (std::size_t i = 0; i < s.matches.size(); ++i) {
            const auto& m = s.matches[i];
            const float x = ox + at[i][0], y = oy + at[i][1];
            const Box box{x, y, x + column, y + match_h};
            const bool on = s.current == i, seats_apart = arranging() && m.group == 0;
            const bool passed = s.walkover(m) && !seats_apart;
            const float alpha = passed ? .45f : 1.f;
            if (shows(box)) {
                if (on) k.round_box(x - 2.f, y - 2.f, x + column + 2.f, y + match_h + 2.f, 7.f, k.glow_tint({.15f, .55f, 1.f, .9f}));
                k.round_box(x, y, x + column, y + match_h, 6.f, {box_fill[0], box_fill[1], box_fill[2], alpha});
                const std::string number = m.group == t::GRAND_FINAL && static_cast<int>(i) > first[t::GRAND_FINAL] ? "IF THE LOSERS' SIDE WINS" : on ? "NOW" : "MATCH " + std::to_string(i + 1);
                k.text(number, x + 8.f, y + 2.f, 12.f, on ? lit : Rgba{ink[0], ink[1], ink[2], alpha}, false);
                const std::string own = m.forfeit ? "forfeit" : m.setting ? what_of(*m.setting) : std::string();
                if (const float room = column - 24.f - k.advance(number, 12.f); !own.empty() && room > 20.f) {
                    const std::string fits = k.fitted(own, 12.f, room);
                    k.text(fits, x + column - 8.f - k.advance(fits, 12.f), y + 2.f, 12.f, m.forfeit ? soft : lit, false);
                }
                for (std::size_t side_of = 0; side_of < 2; ++side_of) {
                    const float sy = y + strip_h + static_cast<float>(side_of) * seat_h;
                    k.quad(x + 1.f, sy, x + column - 1.f, sy + 1.f, {rule[0], rule[1], rule[2], .12f * alpha});
                    const std::uint8_t id = m.seats[side_of];
                    const auto* p = s.person(id);
                    const bool won = m.winner == side_of, lost = m.winner != t::NONE && !won, held = held_ && p && p->id == *held_;
                    const std::string text = p ? name(id) : id == t::NONE ? (seats_apart ? "Empty" : "-") : std::string();
                    Rgba c = !p || lost || held ? ink : won ? lit : p->user_id == me_ ? cream : Rgba{.78f, .85f, .92f, 1.f};
                    c[3] = alpha;
                    k.text(k.fitted(text, 16.f, column - 40.f), x + 8.f, sy + 2.f, 16.f, c, false);
                    if (p && (m.wins[0] || m.wins[1] || m.winner != t::NONE || on)) {
                        const std::string wins = std::to_string(m.wins[side_of]);
                        k.text(wins, x + column - 10.f - k.advance(wins, 16.f), sy + 2.f, 16.f, c, false);
                    }
                }
            }
            if (!seats_apart) add(k, {Kind::match, static_cast<int>(i), box});
            else {
                add(k, {Kind::match, static_cast<int>(i), {x, y, x + column, y + strip_h}});
                for (int seat = 0; seat < 2; ++seat) {
                    const float sy = y + strip_h + static_cast<float>(seat) * seat_h;
                    add(k, {Kind::seat, static_cast<int>(2 * i) + seat, {x, sy, x + column, sy + seat_h}});
                }
            }
        }
        // ---- the rounds' heads: over their matches, at the canvas' top while those scroll under it
        for (std::uint8_t g = 0; g < t::GROUPS; ++g) {
            if (!count[g]) continue;
            const bool losers = g >= t::LOSERS && g < t::GRAND_FINAL;
            const float x = ox + x_of(g), own = oy + top[losers], y = std::min(std::max(own, canvas_[1] + 8.f), oy + (losers ? tall : top[1]) - head_h - 8.f);
            const Spot spot{Kind::round, g, {x, y, x + column, y + head_h}};
            if (shows(spot.box)) {
                if (y > own) k.quad(x - 4.f, y - 8.f, x + column + 4.f, y + head_h + 4.f, canvas); // (the matches under it)
                k.round_box(x, y, x + column, y + head_h, 6.f, box_lit);
                k.text(k.fitted(s.round_name(g), 17.f, column - 16.f), x + 8.f, y + 4.f, 17.f, cream, false);
                k.text(k.fitted(what_of(s.settings[g]), 13.f, column - 16.f), x + 8.f, y + 24.f, 13.f, s.settings[g].challenge_key ? soft : Rgba{.95f, .55f, .35f, 1.f}, false);
            }
            add(k, spot);
        }
    }

    // ---- the commentators and the watchers
    void draw_side(Kit& k) {
        const State& s = *state_;
        const float x = canvas_[2] + 14.f, x1 = k.width - 14.f;
        float y = canvas_[1] + 14.f - side_scroll_;
        for (const Role role : {Role::Commentator, Role::Watcher}) {
            const float from = y;
            float at = y + 34.f;
            std::vector<Spot> people;
            for (const auto& p : s.people) {
                if (p.role != role) continue;
                people.push_back({Kind::person, p.id, {x + 6.f, at, x1 - 6.f, at + 24.f}});
                at += 27.f;
            }
            if (people.empty()) at += 26.f;
            y = at + 8.f;
            k.round_box(x, from, x1, y, 7.f, box_fill);
            k.text(role == Role::Commentator ? "COMMENTATORS" : "WATCHING", x + 10.f, from + 9.f, 16.f, cream, false);
            add(k, {Kind::group, static_cast<int>(role), {x, from, x1, people.empty() ? y : from + 32.f}});
            if (people.empty()) k.text(arranging() ? "Drag a name here" : "Nobody", x + 10.f, from + 36.f, 14.f, ink, false);
            for (const Spot& spot : people) {
                k.round_box(spot.box[0], spot.box[1], spot.box[2], spot.box[3], 5.f, box_lit);
                const auto id = static_cast<std::uint8_t>(spot.a);
                k.text(k.fitted(name(id), 16.f, spot.box[2] - spot.box[0] - 16.f), spot.box[0] + 8.f, spot.box[1] + 3.f, 16.f,
                       held_ && *held_ == id ? ink : s.person(id)->user_id == me_ ? cream : Rgba{.78f, .85f, .92f, 1.f}, false);
                add(k, spot);
            }
            y += 12.f;
        }
        side_scroll_ = std::clamp(side_scroll_, 0.f, std::max(0.f, y + side_scroll_ - canvas_[3]));
    }

    void draw_list(Kit& k) {
        List& list = lists_.back();
        constexpr float w = 460.f, row_h = 32.f;
        constexpr int most = 14;
        const int count = static_cast<int>(list.rows.size()), shown = std::min(count, most);
        const float h = 58.f + static_cast<float>(shown) * row_h, x = std::round(.5f * (k.width - w)), y = std::round(.5f * (720.f - h));
        if (list.follow) list.scroll = std::clamp(list.scroll, list.selected - shown + 1, list.selected);
        list.scroll = std::clamp(list.scroll, 0, std::max(0, count - shown));
        k.quad(0.f, 0.f, k.width, 720.f, {0.f, 0.f, 0.f, .45f});
        std::erase_if(spots_, [](const Spot& s) { return s.kind != Kind::button || s.a != close_screen; });
        k.round_box(x - 1.f, y - 1.f, x + w + 1.f, y + h + 1.f, 11.f, {.44f, .74f, 1.f, .5f});
        k.round_box(x, y, x + w, y + h, 10.f, {.03f, .045f, .06f, .98f});
        k.text(k.fitted(list.title, 22.f, w - 90.f), x + 18.f, y + 13.f, 22.f, cream, true);
        if (count > shown) {
            const std::string of = std::to_string(list.selected + 1) + " / " + std::to_string(count);
            k.text(of, x + w - 18.f - k.advance(of, 14.f), y + 19.f, 14.f, soft, false);
        }
        const std::size_t rows_vertex = k.v.size(), rows_batch = k.b.size();
        for (int line = 0; line < shown; ++line) {
            const int i = list.scroll + line;
            const auto& [label, now] = list.rows[static_cast<std::size_t>(i)];
            const float ry = y + 48.f + static_cast<float>(line) * row_h;
            const bool on = i == list.selected;
            if (on) k.round_box(x + 8.f, ry, x + w - 8.f, ry + row_h - 2.f, 6.f, box_lit);
            const float label_w = std::min(k.advance(label, 18.f), w - 60.f);
            k.text(k.fitted(label, 18.f, w - 60.f), x + 20.f, ry + 6.f, 18.f, on ? lit : soft, false);
            if (!now.empty()) {
                const std::string fits = k.fitted(now, 15.f, w - 60.f - label_w);
                k.text(fits, x + w - 20.f - k.advance(fits, 15.f), ry + 8.f, 15.f, on ? lit : ink, false);
            }
            spots_.push_back({Kind::row, i, {x + 8.f, ry, x + w - 8.f, ry + row_h - 2.f}});
        }
        k.glide(list_glide_, rows_vertex, rows_batch, row_h * static_cast<float>(list.scroll), y + 47.f, y + 48.f + row_h * static_cast<float>(shown),
                std::hash<std::string>{}(list.title));
    }

    std::shared_ptr<const State> state_;
    double left_ = 0.0, clock_ = 0.0, message_until_ = 0.0, keys_until_ = 0.0;
    float dt_ = 0.f;
    std::uint64_t me_ = 0;
    bool host_ = false, open_ = false;
    std::string message_;
    std::vector<List> lists_;
    assets::ListGlide list_glide_;
    Spot focus_;
    std::vector<Spot> spots_;
    std::optional<std::uint8_t> held_; // the person being moved
    int held_seat_ = -1;               // from this seat (-1: from the side's lists)
    std::array<float, 2> scroll_{};
    float side_scroll_ = 0.f;
    bool follow_ = false;
    Box canvas_{0.f, 84.f, 1040.f, 676.f};
    // the pad and the mouse
    std::uint16_t pad_before_ = 0xffff;
    std::array<double, 4> repeat_{};
    std::optional<std::array<float, 2>> mouse_at_, press_at_;
    Spot press_;
    bool mouse_down_ = false, dragging_ = false, panning_ = false;
};

} // namespace skate3::viewer
