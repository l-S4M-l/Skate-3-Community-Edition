#pragma once
// ==== Leaderboards ==== (HOST, Community Edition; user, 2026-12-26: "leaderboards load the records website internally ... design it so it
// follows skate 3s things") The pause menu's Leaderboards row. TU3 opened EA's leaderboard web page here; its frame is still in the
// game (main/webkit.swf) and so are the page's style sheet and pictures (miscboot.big data/webkit/Content: skate3.css's .leaderboards,
// .board-selector, .table and #tabs). The boards themselves are SKATE.RECORDS' (easkaterecords.com), drawn by those numbers and with
// those pictures, read from the player's own game at run time.
//
//   parse_record_game  the site's list of one game (GET /api/game?id=skate-3): its spots, their boards and the runs on them
//   RecordsPage        the list of spots with their record, a spot's boards, and the moves between them; draws both
//   RecordsScreen      the retail movie with the page over it
#include "skate_feed.hpp" // feed_clean, WebPageScreen; CeListKit and PbOverlay (pb_overlay.hpp)

#include "skate3/assets/crossbar_menu.hpp" // format_number
#include "skate3/replay/studio/json.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::viewer::host {

struct RecordRun {
    int rank = 0;
    std::string player, date;
    std::int64_t score = 0;
    int id = 0;        // the site's number of it
    bool demo = false; // it has a demo file there
    std::string from;  // the 1st in Overall: the spot's other boards that have it ("Classic (3 tricking)")
};
struct RecordBoard { std::string category; std::map<std::string, std::vector<RecordRun>> runs; }; // by physics ("skate-3"), best first
struct RecordSpot { std::string type, name; std::vector<RecordBoard> boards; bool community = false; }; // (community: a custom map's, the site's game "other")
struct RecordGame { std::vector<RecordSpot> spots; }; // in the site's order

// "2025-01-28" as "28 Jan 2025"; "" when it is not a date.
inline std::string record_date(std::string_view s) {
    static constexpr const char* months[12]{"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (s.size() < 10 || s[4] != '-' || s[7] != '-') return {};
    for (const std::size_t i : {0u, 1u, 2u, 3u, 5u, 6u, 8u, 9u})
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return {};
    const int month = (s[5] - '0') * 10 + s[6] - '0', day = (s[8] - '0') * 10 + s[9] - '0';
    if (month < 1 || month > 12) return {};
    return std::to_string(day) + " " + months[month - 1] + " " + std::string(s.substr(0, 4));
}

// "Aletown 1-Up (Round 2)" as {"Aletown 1-Up", "Round 2"}; a name without a round as it is. Each round of a 1-Up is a spot of its own to
// the site, which shows them as one.
inline std::pair<std::string_view, std::string_view> split_round(std::string_view name) {
    const auto at = name.rfind(" (Round ");
    if (at == std::string_view::npos || name.back() != ')') return {name, {}};
    return {name.substr(0, at), name.substr(at + 2, name.size() - at - 3)};
}

// The site's answer. A spot's boards (Overall, Classic, Vert) are one entry each there; here they are its tabs. A run without a rank is a
// player's older one. Throws on a document that is not the list.
inline RecordGame parse_record_game(std::string_view text) {
    const auto doc = replay::studio::json::parse(text);
    const auto *maps = doc.get("maps"), *runs = doc.get("runs");
    if (!maps || !maps->is_array() || !runs || !runs->is_array()) throw std::runtime_error("not a list of records");
    const auto words = [](const replay::studio::json::Value& v, std::string_view key) { return feed_clean(v.string(key).substr(0, 80)); };
    RecordGame game;
    std::map<std::pair<std::string, std::string>, std::size_t> spots;
    std::map<std::int64_t, std::pair<std::size_t, std::size_t>> boards; // the site's map id -> spot, board
    for (const auto& m : maps->a) {
        std::string type = words(m, "type"), name = words(m, "name");
        const auto [at, fresh] = spots.try_emplace({type, name}, game.spots.size());
        if (fresh) game.spots.push_back({std::move(type), std::move(name), {}, m.string("game_id") == "other"});
        auto& spot = game.spots[at->second];
        boards[static_cast<std::int64_t>(m.number("id", -1))] = {at->second, spot.boards.size()};
        spot.boards.push_back({words(m, "category"), {}});
    }
    for (const auto& r : runs->a) {
        const auto at = boards.find(static_cast<std::int64_t>(r.number("map_id", -1)));
        const int rank = static_cast<int>(std::clamp(r.number("rank", 0), 0., 1e6));
        if (at == boards.end() || rank < 1) continue;
        game.spots[at->second.first].boards[at->second.second].runs[r.string("physics")].push_back(
            {rank, words(r, "player"), record_date(r.string("date")), static_cast<std::int64_t>(std::clamp(r.number("score", 0), 0., 1e12)),
             static_cast<int>(std::clamp(r.number("id", 0), 0., 2e9)), r.boolean("demo", false)});
    }
    for (auto& spot : game.spots)
        for (auto& board : spot.boards)
            for (auto& [physics, list] : board.runs) std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.rank < b.rank; });
    // a spot's best run of all is the 1st in its Overall, from whichever board it is: the site says which there
    for (auto& spot : game.spots)
        for (auto& board : spot.boards)
            for (auto& [physics, list] : board.runs)
                for (auto& run : list) {
                    if (board.category != "Overall" || run.rank != 1) break;
                    for (const auto& other : spot.boards)
                        if (const auto at = other.runs.find(physics); &other != &board && at != other.runs.end() &&
                            std::any_of(at->second.begin(), at->second.end(), [&](const RecordRun& r) { return r.player == run.player && r.score == run.score; }))
                            run.from += (run.from.empty() ? "" : " and ") + other.category;
                }
    return game;
}

// The page's pictures (Content/images/<name>), nullopt when the game's file has none: the page is drawn in flat shapes then.
using RecordArt = std::function<std::optional<assets::AptTextureBinding>(std::string_view name)>;
inline constexpr std::array<std::string_view, 20> kRecordArt{
    "Tabs/tab_selected_left.png", "Tabs/tab_selected_fill.png", "Tabs/tab_selected_right.png", "Tabs/tab_unselected_left.png", "Tabs/tab_unselected_fill.png",
    "Tabs/tab_unselected_right.png", "Tabs/tab_spacer.png", "Backers/normal_holder.png", "Backers/item_backer_small.png", "Backers/player_row_left.png",
    "Backers/player_row_mid.png", "Backers/player_row_right.png", "Leaderboards/icon_records.png", "arrow_backer_prev.png", "arrow_backer_next.png",
    "selector_small.png", "selector_small1.png", "selector_small2.png", "selector_small3.png", "selector_small4.png"};

class RecordsPage {
public:
    struct Tab { const char *id, *title, *physics; }; // the site's games; physics: the ones a spot of that game is skated on there
    static constexpr std::array<Tab, 4> kGames{{{"skate-3", "Skate 3", "skate-3"}, {"skate-2", "Skate 2", "skate-2"}, {"skate-1", "Skate 1", "skate-1"}, {"skate-it", "Skate It", "skate-3"}}};
    // Skate 3's physics are one a difficulty there (user, 2026-12-27: "Add them"), in X's order and the site's words; "skate-3" is Easy
    static constexpr std::array<std::array<const char*, 2>, 3> kSkate3{{{"skate-3", "Skate 3 Easy"}, {"skate-3-normal", "Skate 3 Normal"}, {"skate-3-hardcore", "Skate 3 Hardcore"}}};
    static constexpr int kRows = 10; // (the retail page's: ten 34 px rows)

    std::function<std::string()> player; // the name whose run the bottom row shows (the online name)
    // ==== demos ==== (user, 2026-12-26: "allow a user to download a demo if it exists, and then ... compare against") what the host has of
    // a run's demo: the tag on its row and what A does with it (both null: none), A pressed on it, and a line of news in the footer
    struct Demo { const char *tag = nullptr, *prompt = nullptr; };
    std::function<Demo(const RecordSpot&, const RecordRun&)> demo;
    std::function<void(const RecordSpot&, const RecordRun&)> pick_demo;
    std::string note;
    const RecordRun* lit_run() const { // on a board
        const auto* list = board_open_ && spot() ? runs(*spot(), category_) : nullptr;
        return list && static_cast<std::size_t>(run_) < list->size() ? &(*list)[static_cast<std::size_t>(run_)] : nullptr;
    }

    const char* game() const { return kGames[tab_].id; } // the open tab's: the host gives show() that game's list
    // Each frame while the page is up: the open tab's list, or (nullptr) why there is none yet.
    void show(std::shared_ptr<const RecordGame> list, std::string message) {
        message_ = std::move(message);
        if (list != list_) { list_ = std::move(list); relist(); }
    }
    void open() { board_open_ = false; }

    // ---- the moves; true when something moved
    bool move(int rows) {
        int& at = board_open_ ? run_ : row_;
        const int to = std::clamp(at + rows, 0, std::max(0, count() - 1));
        return std::exchange(at, to) != to;
    }
    void scroll_to(int top) { // the scroll bar; the lit row stays among the ten
        (board_open_ ? run_scroll_ : row_scroll_) = top;
        int& at = board_open_ ? run_ : row_;
        at = std::clamp(at, top, top + kRows - 1);
    }
    bool turn(int by) { // left / right: the kind of spot in the list, the next spot on a board
        if (board_open_) {
            if (rows_.size() < 2) return false;
            const std::string category = board() ? board()->category : std::string();
            row_ = wrapped(row_ + by, static_cast<int>(rows_.size()));
            if (round_ >= rounds()) round_ = 0;
            open_board(category);
            return true;
        }
        if (types_.size() < 2) return false;
        type_ = wrapped(type_ + by, static_cast<int>(types_.size()));
        row_ = round_ = 0;
        relist();
        return true;
    }
    bool step_tab(int by) { // LB / RB: the game in the list, the board's category on a board
        if (board_open_) {
            const auto shown = categories();
            if (shown.size() < 2) return false;
            const auto at = std::find(shown.begin(), shown.end(), category_) - shown.begin();
            category_ = shown[static_cast<std::size_t>(wrapped(static_cast<int>(at) + by, static_cast<int>(shown.size())))];
            run_ = 0;
            return true;
        }
        tab_ = static_cast<std::size_t>(wrapped(static_cast<int>(tab_) + by, static_cast<int>(kGames.size())));
        type_ = row_ = physics_ = round_ = 0;
        list_.reset();
        relist();
        return true;
    }
    bool select() {
        if (const auto* run = lit_run(); run && demo && demo(*spot(), *run).prompt) {
            if (pick_demo) pick_demo(*spot(), *run);
            return true;
        }
        if (board_open_ || rows_.empty()) return false;
        board_open_ = true;
        if (round_ >= rounds()) round_ = 0;
        category_ = run_ = 0;
        return true;
    }
    bool back() { return std::exchange(board_open_, false); } // true: from a board to the list; false: the page closes
    bool next_physics() {
        if (physics_list_.size() < 2) return false;
        physics_ = wrapped(physics_ + 1, static_cast<int>(physics_list_.size()));
        if (const auto shown = categories(); !shown.empty() && std::find(shown.begin(), shown.end(), category_) == shown.end()) category_ = shown.front();
        run_ = 0;
        return true;
    }
    // ==== rounds ==== (user, 2026-12-27: "list the 1ups how the website does where like pressing a button will switch rounds") Y: the
    // next round of the open 1-Up, on the same board; in the list the round whose records it shows
    bool next_round() {
        if (rounds() < 2) return false;
        const std::string category = board_open_ ? board()->category : std::string();
        round_ = wrapped(round_ + 1, rounds());
        if (board_open_) open_board(category);
        return true;
    }

    // Test aid and tests: what the page shows.
    std::string describe() const {
        if (!list_) return std::string(kGames[tab_].title) + " | " + message_;
        std::string out = std::string(kGames[tab_].title) + " | " + (types_.empty() ? std::string("-") : type_title(types_[static_cast<std::size_t>(type_)])) + " | " + physics_title();
        if (!spot()) return out + " | nothing";
        out += " | " + spot()->name + " " + std::to_string(row_ + 1) + "/" + std::to_string(rows_.size());
        if (board_open_) out += " | " + board()->category + " | " + std::to_string(count()) + " runs at " + std::to_string(run_ + 1);
        if (const auto* list = runs(*spot(), board_open_ ? category_ : 0); list && !list->empty()) out += " | #1 " + list->front().player + " " + number(list->front().score);
        if (const auto* run = lit_run(); run && demo && demo(*spot(), *run).prompt) out += std::string(" | A ") + demo(*spot(), *run).prompt;
        if (!note.empty()) out += " | " + note;
        return out;
    }

    // What the mouse can use, as last drawn (menu_mouse.hpp's part names): UI units; `button` a prompt's picture.
    struct Part { std::string path; std::uint32_t frame; std::array<float, 4> box; std::string button; };
    const std::vector<Part>& parts() const { return parts_; }
    const ListBar& bar() const { return bar_; }

    void render(CeListKit& k, const PbOverlay::ButtonPicture& button, const RecordArt& art) {
        using Rgba = CeListKit::Rgba;
        // skate3.css: h1 white 28, .leaderboards #0c1622, .board-selector #b0dfff 24, .table .header #455b6d 14, .table p #5d778c 16
        // (a: 18), .row:hover white with a #37a5ff glow, .footer #a6babf 18, the lit tab #91e0ef, the others #546063, rules #3d6c9c
        constexpr Rgba white{1.f, 1.f, 1.f, 1.f}, page_fill{.047f, .086f, .133f, 1.f}, title_ink{.690f, .875f, 1.f, 1.f}, head_ink{.271f, .357f, .427f, 1.f};
        constexpr Rgba ink{.365f, .467f, .549f, 1.f}, glow{.216f, .647f, 1.f, .95f}, own_ink{.651f, .729f, .749f, 1.f}, tab_lit{.569f, .878f, .937f, 1.f};
        constexpr Rgba tab_ink{.329f, .376f, .388f, 1.f}, rule{.239f, .424f, .612f, 1.f};
        constexpr float panel_w = 810.f, y0 = 54.f;
        parts_.clear();
        const float x0 = std::round(.5f * (k.width - panel_w)), x1 = x0 + panel_w;
        k.quad(x0 - 20.f, 0.f, x1 + 20.f, 720.f, {0.f, 0.f, 0.f, 1.f}); // #container
        const auto centred = [&](const std::string& s, float cx, float top, float size, const Rgba& c) { k.text(s, cx - .5f * k.advance(s, size), top, size, c, true); };
        const auto right = [&](const std::string& s, float rx, float top, float size, const Rgba& c, bool lit = false) {
            const float at = rx - k.advance(s, size);
            if (lit) k.glow_text(s, at, top, size, glow);
            k.text(s, at, top, size, c, true);
        };
        // `x` across the picture (0..1), its top `h` px only
        const auto strip = [&](std::string_view name, float ax, float ay, float bx, float h, const Rgba& flat) {
            if (const auto t = art(name)) k.quad(ax, ay, bx, ay + h, white, t->slot, {0.f, 0.f, 1.f, h / static_cast<float>(std::max(1u, t->height))});
            else k.quad(ax, ay, bx, ay + h, flat);
        };

        k.text("Leaderboards", x0, y0 + 4.f, 30.f, white, true);
        right("easkaterecords.com", x1, y0 + 12.f, 20.f, tab_lit);

        // ---- #tabs: LB, the tabs, RB
        constexpr float tabs_h = 32.f;
        const float ty = y0 + 44.f;
        std::vector<std::string> tabs;
        std::size_t lit_tab = tab_;
        if (board_open_) for (const int c : categories()) { if (c == category_) lit_tab = tabs.size(); tabs.push_back(spot()->boards[static_cast<std::size_t>(c)].category); }
        else for (const auto& g : kGames) tabs.emplace_back(g.title);
        strip("Tabs/tab_spacer.png", x0, ty, x1, tabs_h, {0.f, 0.f, 0.f, 1.f});
        if (tabs.size() > 1) {
            PbOverlay::draw_button(k, button, "L_Bumper", x0 + 2.f, ty + 5.f, 20.f);
            PbOverlay::draw_button(k, button, "R_Bumper", x1 - 34.f, ty + 5.f, 20.f);
        }
        // as wide as each other; where a name does not fit, each as wide as its name, and smaller words when all are too many (Megapark: seven)
        const float tabs_n = static_cast<float>(tabs.size()), tabs_w = panel_w - 80.f - 8.f * (tabs_n - 1.f) - 16.f * tabs_n; // (less gaps and rims)
        float tab_size = 18.f, words_w = 0.f, widest = 0.f;
        const auto measure = [&] {
            words_w = widest = 0.f;
            for (const auto& t : tabs) { const float w = k.advance(t, tab_size); words_w += w; widest = std::max(widest, w); }
        };
        measure();
        const bool even = widest <= tabs_w / tabs_n;
        while (words_w > tabs_w && tab_size > 12.f) { tab_size -= .5f; measure(); }
        float tab_x = x0 + 40.f;
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            const bool lit = i == lit_tab;
            const float ax = tab_x, bx = ax + 16.f + (even ? tabs_w / tabs_n : k.advance(tabs[i], tab_size) + (tabs_w - words_w) / tabs_n);
            tab_x = bx + 8.f;
            const std::string set = lit ? "Tabs/tab_selected_" : "Tabs/tab_unselected_";
            const Rgba flat = lit ? Rgba{.114f, .184f, .282f, 1.f} : Rgba{.07f, .11f, .16f, 1.f};
            strip(set + "left.png", ax, ty, ax + 8.f, tabs_h, flat);
            strip(set + "fill.png", ax + 8.f, ty, bx - 8.f, tabs_h, flat);
            strip(set + "right.png", bx - 8.f, ty, bx, tabs_h, flat);
            centred(tabs[i], .5f * (ax + bx), ty + 16.f - .5f * tab_size, tab_size, lit ? tab_lit : tab_ink);
            const std::string path = "tab" + std::to_string(i);
            parts_.push_back({path, 1, {ax, ty, bx, ty + tabs_h}, {}});
            if (lit) parts_.push_back({path + ".mSelected", 1, {ax, ty, bx, ty + tabs_h}, {}});
        }

        // ---- .leaderboards
        const float py0 = ty + tabs_h, py1 = y0 + 574.f, lx = x0 + 20.f, rx = x1 - 20.f;
        k.quad(x0, py0, x1, py1, page_fill);

        // the board selector: what the list shows, or the spot whose board is open
        const float sy = py0 + 8.f, sh = 66.f;
        nine(k, art("Backers/normal_holder.png"), lx, sy, rx, sy + sh, 17.f, {.19f, .25f, .34f, 1.f});
        const bool turns = board_open_ ? rows_.size() > 1 : types_.size() > 1;
        if (turns) {
            const auto arrow = [&](const char* name, const char* path, float ax) {
                if (const auto t = art(name)) k.quad(ax, sy + .5f * sh - 11.f, ax + 22.f, sy + .5f * sh + 11.f, white, t->slot);
                parts_.push_back({path, 1, {ax - 6.f, sy + 14.f, ax + 28.f, sy + sh - 14.f}, {}});
            };
            arrow("arrow_backer_prev.png", "mArrowleft", lx + 16.f);
            arrow("arrow_backer_next.png", "mArrowright", rx - 38.f);
        }
        if (const auto t = art("Leaderboards/icon_records.png")) k.quad(lx + 46.f, sy + .5f * sh - 23.f, lx + 92.f, sy + .5f * sh + 23.f, white, t->slot);
        const std::string physics = physics_title();
        const std::string head = board_open_ ? std::string(split_round(spot()->name).first) : types_.empty() ? std::string("SKATE.RECORDS") : type_title(types_[static_cast<std::size_t>(type_)]);
        const int rounds_n = rounds();
        k.text(k.fitted(head, 26.f, 410.f), lx + 104.f, sy + .5f * sh - (rounds_n > 1 ? 26.f : 15.f), 26.f, title_ink, true);
        float round_x = lx + 104.f;
        for (int i = 0; rounds_n > 1 && i < rounds_n; ++i) {
            const std::string s = "Round " + std::to_string(i + 1);
            k.text(s, round_x, sy + .5f * sh + 6.f, 16.f, i == round_ ? tab_lit : ink, true);
            round_x += k.advance(s, 16.f) + 18.f;
        }
        right(physics, rx - 46.f, sy + .5f * sh - 9.f, 16.f, ink);

        // ---- the table: ten rows, the lit one with the retail selector's four frames
        const float hy = sy + sh + 6.f, ry = hy + 20.f, foot_y = py1 - 50.f;
        constexpr float row_h = 34.f;
        const int n = count(), at = board_open_ ? run_ : row_;
        int& scroll = board_open_ ? run_scroll_ : row_scroll_;
        scroll = std::clamp(scroll, std::max(0, at - kRows + 1), at);
        scroll = std::clamp(scroll, 0, std::max(0, n - kRows));
        // the columns: a spot, its record's holder, the score | the rank, the player, the score, the date
        const float name_x = board_open_ ? lx + 76.f : lx, name_x1 = lx + 440.f, score_x = board_open_ ? lx + 590.f : rx - 24.f;
        if (n > 0) {
            if (board_open_) {
                centred("Rank", lx + 38.f, hy, 14.f, head_ink);
                k.text("Name", name_x + 20.f, hy, 14.f, head_ink, false);
                right("Date", rx - 24.f, hy, 14.f, head_ink);
            } else {
                k.text("Spot", name_x + 20.f, hy, 14.f, head_ink, false);
                k.text("Record Holder", name_x1 + 16.f, hy, 14.f, head_ink, false);
            }
            right("Score", score_x, hy, 14.f, head_ink);
        }
        const std::size_t rows_vertex = k.v.size(), rows_batch = k.b.size();
        for (int i = 0; i < std::min(kRows, n - scroll); ++i) {
            const int row = scroll + i;
            const bool lit = row == at;
            const float y = ry + row_h * static_cast<float>(i), text_y = y + 8.f;
            const Rgba c = lit ? white : ink;
            nine(k, art("Backers/item_backer_small.png"), name_x, y, name_x1, y + row_h, 8.f, {.06f, .10f, .15f, 1.f});
            if (lit) {
                static constexpr std::array<std::string_view, 6> frames{"selector_small.png", "selector_small1.png", "selector_small2.png", "selector_small3.png", "selector_small4.png", "selector_small2.png"};
                const auto tick = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() / 90;
                auto selector = art(frames[static_cast<std::size_t>(tick % static_cast<long long>(frames.size()))]);
                if (selector) selector->slot |= k.glow_flags; // (HUD Colours: the glow swatch)
                nine(k, selector, name_x, y, name_x1, y + row_h, 8.f, {.11f, .33f, .5f, 1.f});
            }
            const auto words = [&](const std::string& s, float x, float size, float room) {
                const std::string cut = k.fitted(s, size, room);
                if (lit) k.glow_text(cut, x, text_y, size, glow);
                k.text(cut, x, text_y, size, c, true);
            };
            if (board_open_) {
                const auto& r = (*runs(*spot(), category_))[static_cast<std::size_t>(row)];
                centred(std::to_string(r.rank), lx + 38.f, text_y, 18.f, c);
                float room = name_x1 - name_x - 40.f;
                if (const char* tag = demo ? demo(*spot(), r).tag : nullptr) { // the PB list's tags: blue, and orange for the one compared against
                    const bool against = std::string_view(tag) == "COMPARE";
                    const float w = k.advance(tag, 13.f) + 14.f, tx = name_x1 - 14.f - w;
                    k.round_box(tx, y + 7.f, tx + w, y + row_h - 7.f, 4.f, against ? Rgba{1.f, .6f, .2f, .9f} : k.glow_tint({.12f, .4f, .7f, .85f}));
                    k.text(tag, tx + 7.f, y + 9.f, 13.f, against ? Rgba{.07f, .09f, .12f, 1.f} : white, true);
                    room -= w + 4.f;
                }
                words(r.player, name_x + 20.f, 18.f, room);
                if (const float used = k.advance(r.player, 18.f) + 10.f; !r.from.empty() && used < room) // (the site's orange)
                    k.text(k.fitted("From " + r.from, 14.f, room - used), name_x + 20.f + used, text_y + 3.f, 14.f, {.96f, .49f, .16f, 1.f}, true);
                right(number(r.score), score_x, text_y, 18.f, c, lit);
                right(r.date, rx - 24.f, text_y + 1.f, 16.f, c);
            } else {
                words(std::string(split_round(list_->spots[rows_[static_cast<std::size_t>(row)].front()].name).first), name_x + 20.f, 18.f, name_x1 - name_x - 40.f);
                const auto* s = spot(row);
                if (const auto* list = s ? runs(*s, 0) : nullptr; list && !list->empty()) {
                    words(list->front().player, name_x1 + 16.f, 16.f, 180.f);
                    right(number(list->front().score), score_x, text_y, 18.f, c, lit);
                } else words(s ? "-" : "No Round " + std::to_string(round_ + 1), name_x1 + 16.f, 16.f, 180.f);
            }
            const std::string path = "Item" + std::to_string(i);
            const std::array<float, 4> box{lx, y, rx - 12.f, y + row_h};
            parts_.push_back({path, 1, box, {}});
            parts_.push_back({path + ".mText", lit ? 5u : 19u, box, {}});
        }
        const std::string glide_key = game() + std::to_string(type_) + ' ' + std::to_string(physics_) + (board_open_ ? head + std::to_string(round_) + ' ' + std::to_string(category_) : "");
        k.glide(glide_, rows_vertex, rows_batch, row_h * static_cast<float>(scroll), ry, ry + row_h * kRows, std::hash<std::string>{}(glide_key));
        bar_ = {};
        if (n > kRows) { // where the ten are in the list
            const float h = row_h * kRows, thumb = std::max(24.f, h * kRows / static_cast<float>(n));
            const float ay = thumb_.follow(ry + (h - thumb) * static_cast<float>(scroll) / static_cast<float>(n - kRows));
            k.quad(rx - 5.f, ry, rx, ry + h, {1.f, 1.f, 1.f, .08f});
            k.quad(rx - 5.f, ay, rx, ay + thumb, rule);
            bar_ = {{rx - 5.f, ry, rx, ry + h}, {rx - 5.f, ay, rx, ay + thumb}, n, kRows, scroll};
        }
        if (n == 0) {
            const std::string why = !list_ ? message_ : board_open_ ? "No runs on this board yet." : "SKATE.RECORDS has no spots here.";
            float y = ry + .5f * row_h * kRows - 30.f;
            for (const auto& line : ChatBox::wrap(k, why, 520.f, 20.f)) { centred(line, .5f * (lx + rx), y, 20.f, own_ink); y += 28.f; }
        }

        // ---- .footer: the player's own run on the lit spot
        const float mid0 = lx + 200.f, mid1 = rx - 200.f;
        strip("Backers/player_row_left.png", lx, foot_y, mid0, 50.f, {.13f, .18f, .25f, 1.f});
        strip("Backers/player_row_mid.png", mid0, foot_y, mid1, 50.f, {.13f, .18f, .25f, 1.f});
        strip("Backers/player_row_right.png", mid1, foot_y, rx, 50.f, {.13f, .18f, .25f, 1.f});
        if (const std::string own = player ? player() : std::string(); !own.empty()) {
            const RecordRun* mine = nullptr;
            if (spot()) if (const auto* list = runs(*spot(), board_open_ ? category_ : 0))
                for (const auto& r : *list) if (same_name(r.player, own)) { mine = &r; break; }
            centred(mine ? std::to_string(mine->rank) : std::string("-"), lx + 38.f, foot_y + 18.f, 18.f, own_ink);
            k.text(k.fitted(own, 18.f, 340.f), lx + 96.f, foot_y + 18.f, 18.f, own_ink, true);
            if (mine) right(number(mine->score), score_x, foot_y + 18.f, 18.f, own_ink);
            else if (spot()) right("No run here yet", rx - 24.f, foot_y + 19.f, 16.f, ink);
            if (mine && board_open_) right(mine->date, rx - 24.f, foot_y + 19.f, 16.f, own_ink);
        }

        // ---- #footer
        k.quad(x0, py1, x1, py1 + 3.f, rule);
        float bx = x1;
        int prompt = 0;
        const auto hint = [&](const char* letter, const std::string& label) { // from the right
            const float by = py1 + 11.f, tx = bx - k.advance(label, 20.f);
            float wide = 26.f;
            if (const auto pic = button ? button(letter) : std::nullopt)
                wide = 26.f * (pic->second[2] - pic->second[0]) * static_cast<float>(pic->first.width) / std::max(1e-3f, (pic->second[3] - pic->second[1]) * static_cast<float>(pic->first.height));
            PbOverlay::draw_button(k, button, letter, tx - 8.f - wide, by, 26.f);
            k.text(label, tx, by + 3.f, 20.f, white, true);
            parts_.push_back({"mButton" + std::to_string(prompt++), 1, {tx - 8.f - wide, by, bx, by + 26.f}, letter});
            bx = tx - 8.f - wide - 24.f;
        };
        hint("B", "Back");
        if (physics_list_.size() > 1) hint("X", physics_title(1));
        if (rounds_n > 1) hint("Y", "Round " + std::to_string(wrapped(round_ + 1, rounds_n) + 1));
        const auto* run = lit_run();
        if (const char* what = run && demo ? demo(*spot(), *run).prompt : nullptr) hint("A", what);
        if (!board_open_ && n > 0) hint("A", "Select");
        if (!note.empty()) k.text(k.fitted(note, 16.f, bx - x0), x0, py1 + 16.f, 16.f, title_ink, true);
    }

private:
    static int wrapped(int i, int n) { return (i % n + n) % n; }
    static bool same_name(std::string_view a, std::string_view b) {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
    }
    static std::string number(std::int64_t n) {
        std::string out;
        for (const char16_t c : assets::format_number(n)) out += static_cast<char>(c); // (digits and commas)
        return out;
    }
    // the site's kinds of spot in the game's words
    static std::string type_title(const std::string& type) {
        if (type == "Revert" || type == "Spot") return "Spot Battles";
        if (type == "Session") return "Session Spots";
        return type == "1-UP" ? "1-Up" : type;
    }
    std::string physics_title(int after = 0) const { // "skate-2" -> "Skate 2 Physics"; Skate 3's by difficulty
        const std::string id = physics_list_.empty() ? std::string(kGames[tab_].physics) : physics_list_[static_cast<std::size_t>(wrapped(physics_ + after, static_cast<int>(physics_list_.size())))];
        for (const auto& [physics, title] : kSkate3) if (id == physics) return title;
        return "Skate " + id.substr(std::min<std::size_t>(6, id.size())) + " Physics";
    }
    const RecordSpot* spot(int row) const { // the chosen round of a 1-Up; null when it has no such round
        const auto at = static_cast<std::size_t>(row), round = static_cast<std::size_t>(round_);
        return list_ && at < rows_.size() && round < rows_[at].size() ? &list_->spots[rows_[at][round]] : nullptr;
    }
    const RecordSpot* spot() const { return spot(row_); }
    int rounds() const { // of the open spot (1: it has none), in the list the most any has
        std::size_t most = 0;
        for (std::size_t i = 0; i < rows_.size(); ++i) if (!board_open_ || i == static_cast<std::size_t>(row_)) most = std::max(most, rows_[i].size());
        return static_cast<int>(most);
    }
    void open_board(const std::string& category) { // of the spot or round turned to: the same one when it has it
        category_ = run_ = 0;
        for (const int i : categories()) if (spot()->boards[static_cast<std::size_t>(i)].category == category) category_ = i;
    }
    const RecordBoard* board() const { return spot() ? &spot()->boards[static_cast<std::size_t>(category_)] : nullptr; }
    // The open spot's boards on the chosen physics, as the site has them (2026-12-29): Overall on every physics; the others not on Normal and
    // Hardcore, and a Skate 1 / 2 spot's and (2027-01-02) a community map's on Easy only, but for Old School: Skate 2's only. A spot without an
    // Overall (Rock Blocks) has all on all.
    // shortcut: the site's rule written out here, ask its /api/maps?game=&physics= when it changes again
    std::vector<int> categories() const {
        std::vector<int> out;
        if (!spot()) return out;
        const auto& boards = spot()->boards;
        const std::string_view id = game(), physics = physics_list_.empty() ? std::string_view("skate-3") : std::string_view(physics_list_[static_cast<std::size_t>(physics_)]);
        const bool easy_only = id == "skate-1" || id == "skate-2" || spot()->community, no_overall = boards.front().category != "Overall"; // (the site lists it first)
        for (std::size_t i = 0; i < boards.size(); ++i) {
            const auto& c = boards[i].category;
            if (no_overall || c == "Overall" || (easy_only ? physics == (c == "Old School" ? "skate-2" : "skate-3") : !physics.starts_with("skate-3-"))) out.push_back(static_cast<int>(i));
        }
        return out;
    }
    const std::vector<RecordRun>* runs(const RecordSpot& s, int category) const {
        if (static_cast<std::size_t>(category) >= s.boards.size() || physics_list_.empty()) return nullptr;
        const auto& by = s.boards[static_cast<std::size_t>(category)].runs;
        const auto at = by.find(physics_list_[static_cast<std::size_t>(physics_)]);
        return at == by.end() ? nullptr : &at->second;
    }
    int count() const {
        if (!board_open_) return static_cast<int>(rows_.size());
        const auto* list = spot() ? runs(*spot(), category_) : nullptr;
        return list ? static_cast<int>(list->size()) : 0;
    }
    void relist() { // the open tab's kinds of spot, the ones of the chosen kind, and the physics it has runs on
        types_.clear();
        rows_.clear();
        physics_list_.clear();
        const auto add = [&](const std::string& physics) {
            const auto push = [&](const std::string& id) { if (std::find(physics_list_.begin(), physics_list_.end(), id) == physics_list_.end()) physics_list_.push_back(id); };
            if (physics.starts_with("skate-3")) for (const auto& difficulty : kSkate3) push(difficulty[0]); // (all three, also one without a run yet)
            push(physics);
        };
        add(kGames[tab_].physics);
        if (list_) {
            for (const auto& s : list_->spots) {
                if (std::find(types_.begin(), types_.end(), s.type) == types_.end()) types_.push_back(s.type);
                for (const auto& b : s.boards)
                    for (const auto& [physics, list] : b.runs) add(physics);
            }
            type_ = std::clamp(type_, 0, std::max(0, static_cast<int>(types_.size()) - 1));
            for (std::size_t i = 0; i < list_->spots.size(); ++i) {
                if (list_->spots[i].type != types_[static_cast<std::size_t>(type_)]) continue;
                const auto title = split_round(list_->spots[i].name).first;
                const auto row = std::find_if(rows_.begin(), rows_.end(), [&](const auto& r) { return split_round(list_->spots[r.front()].name).first == title; });
                if (row == rows_.end()) rows_.push_back({i});
                else row->push_back(i);
            }
            for (auto& row : rows_) std::sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return list_->spots[a].name < list_->spots[b].name; });
        }
        physics_ = std::clamp(physics_, 0, static_cast<int>(physics_list_.size()) - 1);
        row_ = std::clamp(row_, 0, std::max(0, static_cast<int>(rows_.size()) - 1));
        round_ = std::clamp(round_, 0, std::max(0, rounds() - 1));
        if (!spot()) board_open_ = false;
        category_ = spot() ? std::clamp(category_, 0, static_cast<int>(spot()->boards.size()) - 1) : 0;
        run_ = std::clamp(run_, 0, std::max(0, count() - 1));
    }
    // a CSS border-image: `edge` px of the picture's rim keep their size, the rest stretches
    static void nine(CeListKit& k, const std::optional<assets::AptTextureBinding>& t, float x0, float y0, float x1, float y1, float edge, const CeListKit::Rgba& flat) {
        if (!t || !t->width || !t->height) { k.quad(x0 + 3.f, y0 + 3.f, x1 - 3.f, y1 - 3.f, flat); return; }
        const float u = edge / static_cast<float>(t->width), v = edge / static_cast<float>(t->height);
        const std::array<float, 4> xs{x0, x0 + edge, x1 - edge, x1}, ys{y0, y0 + edge, y1 - edge, y1}, us{0.f, u, 1.f - u, 1.f}, vs{0.f, v, 1.f - v, 1.f};
        for (std::size_t r = 0; r < 3; ++r)
            for (std::size_t c = 0; c < 3; ++c) k.quad(xs[c], ys[r], xs[c + 1], ys[r + 1], {1.f, 1.f, 1.f, 1.f}, t->slot, {us[c], vs[r], us[c + 1], vs[r + 1]});
    }

    std::shared_ptr<const RecordGame> list_;
    std::string message_ = "Loading ...";
    std::size_t tab_ = 0;
    bool board_open_ = false;
    ListBar bar_;
    assets::ListGlide glide_, thumb_;
    int type_ = 0, row_ = 0, row_scroll_ = 0;         // the list
    int category_ = 0, run_ = 0, run_scroll_ = 0;     // the open board
    int physics_ = 0, round_ = 0;
    std::vector<std::string> types_, physics_list_{kGames[0].physics};
    std::vector<std::vector<std::size_t>> rows_; // the list's spots (RecordGame::spots), a 1-Up's rounds in one row
    std::vector<Part> parts_;
};

class RecordsScreen final : public WebPageScreen {
public:
    explicit RecordsScreen(std::shared_ptr<const assets::AptMovieContext> movie) : WebPageScreen(std::move(movie), "Leaderboards", false) {}
    RecordsPage page;

protected:
    void on_open() override {
        page.open();
        WebPageScreen::on_open();
    }
    bool on_input(assets::FeInput in) override {
        using assets::FeInput;
        const auto cue = [&](bool moved, const char* sound) { if (moved) play_sound(sound); };
        switch (in) {
        case FeInput::back: play_sound("FE_SOUND_CORE_B_BUTTON"); return !page.back();
        case FeInput::select: cue(page.select(), "FE_SOUND_CORE_A_BUTTON"); break;
        case FeInput::option: cue(page.next_physics(), "FE_SOUND_CORE_A_BUTTON"); break;
        case FeInput::legend: cue(page.next_round(), "FE_SOUND_CORE_A_BUTTON"); break;
        case FeInput::up: cue(page.move(-1), "FE_SOUND_CORE_NAV_UP"); break;
        case FeInput::down: cue(page.move(1), "FE_SOUND_CORE_NAV_DOWN"); break;
        case FeInput::left: cue(page.turn(-1), "FE_SOUND_CORE_NAV_UP"); break;
        case FeInput::right: cue(page.turn(1), "FE_SOUND_CORE_NAV_DOWN"); break;
        case FeInput::tab_previous: cue(page.step_tab(-1), "FE_SOUND_CORE_NAV_UP"); break;
        case FeInput::tab_next: cue(page.step_tab(1), "FE_SOUND_CORE_NAV_DOWN"); break;
        default: break;
        }
        return false;
    }
};

} // namespace skate3::viewer::host
