#pragma once
// ==== mouse ==== (HOST, Community Edition; user 2026-12-17: "make every UI mouse and keyboard navigatable", then "naw let the mouse
// actually select items too") The game's own menus (APT movies) by the mouse, from where their named parts drew last frame
// (assets::apt_drawn, PauseMenuHost::menu_mouse):
//   lists    siblings <name><n> that carry the menus' highlight label (.mText or .mTitle, controls/menu_part_text_hilite: frames 1-9
//            lit, 10-19 not): a menu_picker's mItemGroup.Item<n>, the crossbar's mColumn.mSubcat<n>, Game Settings' mContent.mItem<n>.
//            Over another row the highlight moves there (up / down presses; left / right for a row of them); a click on a row selects
//            it (after the highlight has got there). Edit Skaters' teammate cards (player_<n>): the lit one plays another frame.
//            Edit Skater's thumbnail grids (mThumbnails.mThumb<n>, user 2026-12-17 "i should be able to click here and it select it"):
//            the tile's picture; the highlight moves by rows and columns.
//            Edit Skater's colour swatches (<row>.item<n>, controls/highlight_color.apt): the lit one plays another frame; they only
//            move (left / right; over another row's swatches, to that row first), as A there is the screen's Accept.
//   tabs     siblings tab<n> / cat<n>; the lit one draws its mSelected / mIconSelected. A click steps to it (tab_next / tab_previous;
//            the crossbar's categories with left / right).
//   prompts  a button legend's mButton<n> / mText<n> (controls/button_menu): a click presses the button its picture shows.
//   arrows   a value's mArrowleft / mArrowright (controls/menu_part_arrow): a click is left / right.
//   bars     a list's scroll bar (controls/scrollbar.apt, user 2026-12-30: "you cant click a scrollbar to move"): dragged by its thumb,
//            a click on the track brings the thumb there. The wheel over a list with a bar, or over the bar, scrolls the list by a row a
//            notch; the highlight, which the list carries along at its edge, comes back under the cursor after the last notch.
// Anywhere else the wheel steps the highlight (up / down); the right button is B, on any menu.
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/apt_script.hpp"
#include "skate3/assets/list_glide.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace skate3::viewer::host {

class MenuMouse {
public:
    enum class Act { up, down, left, right, select, back, tab_next, tab_previous, button, scroll };
    struct Out { // button: the picture's letter ("A", "X", "LT" ...); scroll: `bar`'s list to its row `count` at the top (Rows::top)
        Act act;
        int count = 1;
        std::string button{};
        std::shared_ptr<assets::AptObject> bar{};
    };
    struct Rows { int total = 0, shown = 0, top = 0; }; // a scroll bar's list, as its script object has it now
    static Rows rows_of(const assets::AptObject& bar) {
        const auto number = [&](const char* name) { const auto i = bar.props.find(std::string_view(name)); return i == bar.props.end() ? 0 : static_cast<int>(i->second.to_number()); };
        return {number("numRowsTotal"), number("numRowsVisible"), number("visibleRowTop")};
    }

    // One frame. `at`: the cursor in clip space (nullopt: off the picture); left / right: the buttons held; wheel: notches (+ away).
    // button_of: a texture slot's button letter ("" none).
    std::vector<Out> frame(const std::vector<assets::AptDrawn>& drawn, std::optional<std::array<float, 2>> at, bool left, bool right,
                           float wheel, const std::function<std::string(std::uint32_t)>& button_of) {
        std::vector<Out> out;
        const bool pressed = left && !left_, right_pressed = right && !right_;
        left_ = left;
        right_ = right;
        const bool moved = at && (!at_ || std::abs((*at)[0] - (*at_)[0]) + std::abs((*at)[1] - (*at_)[1]) > .002f);
        at_ = at;
        if (right_pressed) { out.push_back({Act::back}); click_.reset(); }
        const auto groups = parse(drawn, button_of);
        if (scroll_bar(drawn, groups, at, pressed, wheel, out)) return out;
        // a click that moved the highlight: select once it has got there (or give up)
        if (click_) {
            if (const auto* g = find(groups, click_->group); g && g->lit && *g->lit == click_->item) { out.push_back({Act::select}); click_.reset(); }
            else if (--click_->frames <= 0) click_.reset();
        }
        const bool settled = settle_ > 0 && --settle_ == 0; // (the wheel scrolled the rows under a still cursor)
        if (!at || (!moved && !pressed && !walking_ && !settled)) return out;
        const bool was_walking = std::exchange(walking_, false);
        Target hit = hit_test(groups, *at);
        if (!hit.group) return out;
        // a row's colour swatches: left / right once that row is lit, till then its row; never A there (Skin's A is Accept: it leaves)
        const bool move_only = hit.group->swatches;
        if (move_only) {
            const std::string row = hit.group->key.substr(0, hit.group->key.rfind('.'));
            for (const auto& other : groups)
                for (std::size_t i = 0; i < other.items.size(); ++i)
                    if (other.items[i].path == row && (!other.lit || *other.lit != static_cast<int>(i))) hit = {&other, static_cast<int>(i)};
        }
        const Group& g = *hit.group;
        if (g.kind == Kind::arrow) {
            if (pressed) out.push_back({g.items[hit.item].button == "right" ? Act::right : Act::left});
            return out;
        }
        if (g.kind == Kind::prompt) {
            if (pressed && !g.items[hit.item].button.empty()) out.push_back({Act::button, 1, g.items[hit.item].button});
            return out;
        }
        if (!g.lit) return out; // the highlight is between rows (moving): the next frame
        const int delta = hit.item - *g.lit;
        if (g.swatches) { // Edit Skater takes one colour step a frame: one, then the next once it shows (again after 20 frames)
            walking_ = delta != 0;
            if (!was_walking) walk_lit_ = -1; // (a new walk)
            if (delta && (walk_lit_ != *g.lit || --walk_frames_ <= 0)) {
                out.push_back({delta > 0 ? Act::right : Act::left});
                walk_lit_ = *g.lit;
                walk_frames_ = 20;
            }
            return out;
        }
        if (g.kind == Kind::tabs) {
            if (pressed && delta) out.push_back({g.arrows ? (delta > 0 ? Act::right : Act::left) : (delta > 0 ? Act::tab_next : Act::tab_previous), std::abs(delta)});
            return out;
        }
        if (delta && (pending_ != std::pair{g.key, hit.item} || --pending_frames_ <= 0)) { // (not again while it is on its way)
            if (g.columns > 0) { // a grid: rows, then columns
                const int rows = hit.item / g.columns - *g.lit / g.columns, cols = hit.item % g.columns - *g.lit % g.columns;
                if (rows) out.push_back({rows > 0 ? Act::down : Act::up, std::abs(rows)});
                if (cols) out.push_back({cols > 0 ? Act::right : Act::left, std::abs(cols)});
            } else out.push_back({g.vertical ? (delta > 0 ? Act::down : Act::up) : (delta > 0 ? Act::right : Act::left), std::abs(delta)});
            pending_ = {g.key, hit.item};
            pending_frames_ = 20;
        }
        if (pressed && !move_only) {
            if (!delta) out.push_back({Act::select});
            else click_ = Click{g.key, hit.item, 30};
        }
        return out;
    }
    // Not on a menu this frame: nothing pending, and the cursor and buttons as they are now (a screen that opens under a still cursor,
    // or with a button still held from the click that opened it, does not take that for a move or a press)
    void reset(std::optional<std::array<float, 2>> at, bool left, bool right) { at_ = at; left_ = left; right_ = right; click_.reset(); pending_ = {}; walking_ = false; walk_lit_ = -1; bar_ = {}; settle_ = 0; }

    // ---- the parts of a frame (public for the tests)
    enum class Kind { list, tabs, prompt, arrow };
    struct Item { std::array<float, 4> box{}; std::string button, path; };
    struct Group {
        std::string key; // parent path + name stem
        Kind kind = Kind::list;
        bool vertical = true, arrows = false, swatches = false;
        int columns = 0;        // a grid across, then down: its width (0: one row or column)
        std::vector<Item> items; // in screen order (top to bottom / left to right)
        std::optional<int> lit;
    };
    struct Target { const Group* group = nullptr; int item = 0; };

    static std::vector<Group> parse(const std::vector<assets::AptDrawn>& drawn, const std::function<std::string(std::uint32_t)>& button_of) {
        std::unordered_map<std::string, const assets::AptDrawn*> by_path;
        for (const auto& d : drawn) by_path.emplace(d.path, &d);
        const auto part = [&](const std::string& path) -> const assets::AptDrawn* { const auto i = by_path.find(path); return i == by_path.end() ? nullptr : i->second; };
        struct Raw { std::string path; const assets::AptDrawn* d; int n; };
        std::map<std::string, std::vector<Raw>> stems; // parent + stem -> its numbered siblings
        std::vector<Group> groups;
        for (const auto& d : drawn) {
            const auto dot = d.path.rfind('.');
            const std::string_view leaf = std::string_view(d.path).substr(dot == std::string::npos ? 0 : dot + 1);
            if (leaf == "mArrowleft" || leaf == "mArrowLeft" || leaf == "mArrowright" || leaf == "mArrowRight") { // (its glow is wide: the arrow's own art)
                const auto* art = part(d.path + "..mFlicker");
                groups.push_back({d.path, Kind::arrow, false, false, false, 0, {Item{(art ? art : &d)->box, leaf.find("ight") != std::string_view::npos ? "right" : "left"}}, std::nullopt});
                continue;
            }
            std::size_t digits = leaf.size();
            while (digits > 0 && std::isdigit(static_cast<unsigned char>(leaf[digits - 1]))) --digits;
            if (digits == leaf.size() || digits == 0) continue;
            const std::string stem(leaf.substr(0, digits));
            const bool swatch = stem == "item" && d.movie.ends_with("highlight_color.apt"); // Edit Skater's colour swatches
            if (stem != "Item" && stem != "mItem" && stem != "mSubcat" && stem != "player_" && stem != "mThumb" && !swatch && stem != "tab" && stem != "cat" && stem != "mButton") continue;
            stems[d.path.substr(0, dot == std::string::npos ? 0 : dot + 1) + stem].push_back({d.path, &d, std::stoi(std::string(leaf.substr(digits)))});
        }
        for (auto& [key, raws] : stems) {
            Group g;
            g.key = key;
            const std::string stem = key.substr(key.rfind('.') == std::string::npos ? 0 : key.rfind('.') + 1);
            g.kind = stem == "mButton" ? Kind::prompt : (stem == "tab" || stem == "cat") ? Kind::tabs : Kind::list;
            g.arrows = stem == "cat";
            std::vector<std::pair<Raw, Item>> items;
            int lit_count = 0, row_lit_count = 0;
            std::optional<int> row_lit;
            g.swatches = stem == "item";
            if (stem == "player_" || stem == "mThumb" || g.swatches) { // cards, swatches: the lit one plays another frame than all the
                std::map<std::uint32_t, int> frames; // rest. Edit Skater's thumbnail tiles: frames 1-18 lit, 19 on not (seen 2..18 / 21..39)
                for (const auto& r : raws) ++frames[r.d->frame];
                for (const auto& r : raws) {
                    const bool lit = stem == "mThumb" ? r.d->frame >= 1 && r.d->frame <= 18 : raws.size() >= 3 && frames[r.d->frame] == 1;
                    if (lit) { g.lit = static_cast<int>(items.size()); ++lit_count; }
                    const auto* picture = stem == "mThumb" ? part(r.path + ".mImageComponent") : nullptr; // (a tile's glow reaches over its neighbours)
                    items.push_back({r, Item{(picture ? picture : r.d)->box, {}, r.path}});
                }
                raws.clear();
            }
            for (const auto& r : raws) {
                Item it;
                it.box = r.d->box;
                it.path = r.path;
                if (g.kind == Kind::list) {
                    std::string label_path = r.path + ".mText";
                    const auto* label = part(label_path);
                    if (!label || label->frame < 1 || label->frame > 19) label = part(label_path = r.path + ".mTitle");
                    if (!label || label->frame < 1 || label->frame > 19) continue;
                    // the row's own words and icon (the lit row's glow reaches over its neighbours)
                    const auto* title = part(label_path + ".mTitle");
                    const auto* icon = part(r.path + ".mIcon");
                    if (title || icon) {
                        it.box = title ? title->box : icon->box;
                        if (title && icon) it.box = {std::min(title->box[0], icon->box[0]), std::min(title->box[1], icon->box[1]), std::max(title->box[2], icon->box[2]), std::max(title->box[3], icon->box[3])};
                    }
                    if (label->frame >= 1 && label->frame <= 9) { g.lit = static_cast<int>(items.size()); ++lit_count; }
                    // Edit Skater's Skin / Hair / Edit Clothing rows (controls/highlight_color, _morph ...): the row itself plays 1-9 lit
                    else if (r.d->movie.find("highlight_") != std::string::npos && r.d->frame >= 1 && r.d->frame <= 9) { row_lit = static_cast<int>(items.size()); ++row_lit_count; }
                } else if (g.kind == Kind::tabs) {
                    if (part(r.path + ".mSelected") || part(r.path + ".mIconSelected")) { g.lit = static_cast<int>(items.size()); ++lit_count; }
                } else {
                    const auto* render = part(r.path + ".mButtonRender");
                    it.button = button_of ? button_of((render ? render : r.d)->texture) : std::string();
                    if (const auto* text = part(key.substr(0, key.size() - stem.size()) + "mText" + std::to_string(r.n))) // its words click too
                        it.box = {std::min(it.box[0], text->box[0]), std::min(it.box[1], text->box[1]), std::max(it.box[2], text->box[2]), std::max(it.box[3], text->box[3])};
                }
                items.push_back({r, it});
            }
            if (items.size() < (g.kind == Kind::prompt ? 1u : 2u)) continue;
            if (lit_count == 0 && row_lit_count == 1) { g.lit = row_lit; lit_count = 1; } // (only where no label is lit)
            if (lit_count != 1) g.lit.reset();
            // the cursor's order is the numbers' (rows top to bottom; the settings grid down one column, then the next); up / down
            // walk them unless they lie in a row across
            bool one_column = true;
            for (const auto& [r, it] : items) one_column = one_column && it.box[0] < items[0].second.box[2] && it.box[2] > items[0].second.box[0];
            const std::optional<std::string> lit_path = g.lit ? std::optional(items[static_cast<std::size_t>(*g.lit)].first.path) : std::nullopt;
            std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a.first.n < b.first.n; });
            if (items.size() >= 2) { // the axis the cursor walks: the second one below the first, or beside it
                const auto& a = items[0].second.box;
                const auto& b = items[1].second.box;
                g.vertical = std::abs((b[1] + b[3]) - (a[1] + a[3])) >= std::abs((b[0] + b[2]) - (a[0] + a[2]));
                if (!g.vertical) { // across, then down (Edit Skater's thumbnails): its columns, the ones level with the first
                    int across = 0;
                    for (const auto& [r, it] : items) across += std::abs((it.box[1] + it.box[3]) - (a[1] + a[3])) < a[3] - a[1];
                    if (across < static_cast<int>(items.size())) g.columns = across;
                }
            }
            for (std::size_t i = 0; i < items.size(); ++i) {
                if (lit_path && items[i].first.path == *lit_path) g.lit = static_cast<int>(i);
                g.items.push_back(items[i].second);
            }
            if (g.kind == Kind::list && g.vertical && one_column) { // a row is as wide as the widest (a click right of a short label hits it)
                float x0 = 1e9f, x1 = -1e9f;
                for (const auto& it : g.items) { x0 = std::min(x0, it.box[0]); x1 = std::max(x1, it.box[2]); }
                for (auto& it : g.items) { it.box[0] = x0; it.box[2] = x1; }
            }
            groups.push_back(std::move(g));
        }
        return groups;
    }
    // The smallest box under the cursor, of any group.
    static Target hit_test(const std::vector<Group>& groups, std::array<float, 2> at) {
        Target best;
        float best_area = 1e9f;
        for (const auto& g : groups)
            for (std::size_t i = 0; i < g.items.size(); ++i) {
                const auto& b = g.items[i].box;
                if (at[0] < b[0] || at[0] > b[2] || at[1] < b[1] || at[1] > b[3]) continue;
                const float area = (b[2] - b[0]) * (b[3] - b[1]);
                if (area < best_area) { best_area = area; best = {&g, static_cast<int>(i)}; }
            }
        return best;
    }

private:
    static const Group* find(const std::vector<Group>& groups, const std::string& key) {
        for (const auto& g : groups) if (g.key == key) return &g;
        return nullptr;
    }
    // The scroll bars and the wheel. True while the button holds a bar: the menus under the cursor wait.
    bool scroll_bar(const std::vector<assets::AptDrawn>& drawn, const std::vector<Group>& groups, std::optional<std::array<float, 2>> at, bool pressed,
                    float wheel, std::vector<Out>& out) {
        struct Bar { std::shared_ptr<assets::AptObject> list; std::array<float, 4> track, thumb; };
        std::vector<Bar> bars; // (a movie draws the track, then the thumb)
        for (const auto& d : drawn) {
            if (!d.scrollbar) continue;
            if (bars.empty() || bars.back().list != d.scrollbar) bars.push_back({d.scrollbar, d.box, d.box});
            else bars.back().thumb = d.box;
        }
        std::erase_if(bars, [](const Bar& b) { const auto r = rows_of(*b.list); return r.shown <= 0 || r.total <= r.shown; });
        constexpr float reach = .012f; // (8 px a side at 1280: the bars are thin)
        const auto over = [&](const Bar& b) { return at && (*at)[0] >= b.track[0] - reach && (*at)[0] <= b.track[2] + reach && (*at)[1] >= b.track[1] && (*at)[1] <= b.track[3]; };
        if (pressed) {
            bar_ = {};
            if (const auto b = std::find_if(bars.begin(), bars.end(), over); b != bars.end()) bar_.list = b->list, click_.reset();
        }
        if (wheel != 0.f) {
            const int notches = std::max(1, static_cast<int>(std::lround(std::abs(wheel))));
            const Target hit = at ? hit_test(groups, *at) : Target{};
            const bool row = hit.group && hit.group->kind == Kind::list && !hit.group->swatches && bars.size() == 1 && // (a row beside the bar: its list's)
                             (*at)[1] >= bars[0].track[1] - .05f && (*at)[1] <= bars[0].track[3] + .05f;
            const auto b = row ? bars.begin() : std::find_if(bars.begin(), bars.end(), over);
            if (b == bars.end()) out.push_back({wheel > 0.f ? Act::up : Act::down, notches});
            else if (!bar_.drag.held) {
                const auto r = rows_of(*b->list);
                const int from = bar_.list == b->list && bar_.way ? bar_.to : r.top; // (not there yet: on from where it goes)
                bar_ = {b->list};
                aim(from + (wheel > 0.f ? -notches : notches), r);
                settle_ = 30;
                pending_ = {};
            }
        }
        const auto b = std::find_if(bars.begin(), bars.end(), [&](const Bar& x) { return x.list == bar_.list; });
        if (b == bars.end()) { bar_ = {}; return false; }
        const auto r = rows_of(*b->list);
        bar_.drag.held = bar_.drag.held && left_;
        if (at)
            if (const auto to = bar_.drag.move(pressed, left_, over(*b), (*at)[1], b->track[1], b->track[3] - b->track[1], b->thumb[3] - b->thumb[1],
                                               static_cast<float>(r.top), static_cast<float>(r.total - r.shown)))
                aim(static_cast<int>(std::lround(*to)), r);
        // there, or past it (a header the highlight skips), or going the other way (it wrapped round): that is as near as it gets
        if ((bar_.to - r.top) * bar_.way <= 0 || (r.top - bar_.top) * bar_.way < 0 || (r.top == bar_.top && ++bar_.still > 20)) bar_.way = 0;
        if (r.top != bar_.top) bar_.still = 0;
        bar_.top = r.top;
        if (bar_.way) out.push_back({Act::scroll, bar_.to, {}, b->list});
        return bar_.drag.held;
    }
    void aim(int row, const Rows& rows) {
        row = std::clamp(row, 0, rows.total - rows.shown);
        if (row == bar_.to && bar_.aimed) return;
        bar_.aimed = true;
        bar_.to = row;
        bar_.way = row > rows.top ? 1 : row < rows.top ? -1 : 0;
        bar_.top = rows.top;
        bar_.still = 0;
    }
    struct Scrolling { // the bar whose list goes to the row `to`
        std::shared_ptr<assets::AptObject> list{};
        assets::BarDrag drag{};
        bool aimed = false;
        int to = 0, way = 0, top = 0, still = 0; // way: down 1, up -1, 0 there; top: last frame's
    };
    Scrolling bar_;
    int settle_ = 0; // frames until the highlight comes back under the cursor
    struct Click { std::string group; int item = 0; int frames = 0; };
    std::optional<std::array<float, 2>> at_;
    bool left_ = false, right_ = false;
    std::optional<Click> click_;
    std::pair<std::string, int> pending_;
    int pending_frames_ = 0;
    bool walking_ = false;            // over a swatch the highlight is still walking to
    int walk_lit_ = -1, walk_frames_ = 0;
};

} // namespace skate3::viewer::host
