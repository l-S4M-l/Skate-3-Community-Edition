#pragma once
// ==== settings tabs ==== (HOST, Community Edition; user 2026-12-25: "i want it to look how the pause menu looks with all the tabs and everything",
// then, of a first version drawn from scratch: "the layout and everything looks good but i wanted it to use the skate 3 menu style you make a whole
// new one") Game Settings' pages with HostSettingsScreen::tabs (Video Settings > Display and Graphics) as a second pause menu: the game's own movie
// (core_menu) with the pages as its tabs and their rows as its rows, so the title, the tiles, the glow and every animation are the game's. Added
// here: each row's value, in the movie's sub-option labels, with the settings lists' arrows round the lit one (left / right change it, LB / RB turn
// the tabs). Nothing else: place, background and the career's panel are the pause menu's (user: "this should be exactly like the start menu",
// of a version that showed the picture in clear after each change: "it makes the background flash"). HDR's page alone, whose rows need the
// picture in view, slides to the left edge at the mods' side bars' size, the pause blur fading out beside it (side(), clear_from()).
// OptionsScreen::tabs says what is on it and runs the cursor.

#include "ce_settings_icons.hpp"
#include "pb_overlay.hpp" // CeListKit
#include "skate3/assets/crossbar_menu.hpp"
#include "skate3/assets/settings_grid.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace skate3::viewer::host {

class SettingsTabsMenu {
public:
    struct Art {
        std::shared_ptr<const assets::AptMovieContext> movie; // core_menu
        const assets::AptLocalization* text = nullptr;        // the pause menu's strings and its career panel's numbers
        const assets::CrossbarProgression* progression = nullptr;
        std::string row_frame, tab_frame;                     // the movie's icon frames the pictures below take the place (and size) of
        std::map<std::string, assets::AptTextureBinding, std::less<>> rows;
        std::map<std::string, assets::CrossbarScreen::TabIcon, std::less<>> tabs;
        std::optional<assets::AptTextureBinding> arrow_left, arrow_right, arrow_glow; // PauseMenuHost::retail_arrow_*
    };
    Art art;

    // One frame: `shown` what OptionsScreen::tabs has now, `side` its page is a side bar. The cues the movie asks for by itself come out of `sound`.
    void update(double seconds, const std::optional<assets::SettingsTabs>& shown, bool side, const std::function<void(const std::string&)>& sound) {
        slide_ = std::clamp(slide_ + static_cast<float>(seconds) * (side ? 6.f : -6.f), 0.f, visible() ? 1.f : 0.f); // (ten frames: as long as the movie takes to close)
        if (shown && art.movie) show(*shown);
        else if (screen_ && screen_->is_open() && !screen_->closing()) screen_->close(false);
        if (!screen_) return;
        screen_->update(seconds);
        for (const auto& cue : screen_->take_sounds()) if (sound) sound(cue);
    }
    bool visible() const { return screen_ && screen_->is_open(); }

    // ==== side bar ==== 0 the pause menu's place, 1 at the left edge; and where the pause blur then starts and stops fading out, 0 .. 1 of the width
    float side() const { return visible() ? slide_ * slide_ * (3.f - 2.f * slide_) : 0.f; }
    std::array<float, 2> clear_from(float width) const {
        const float t = side();
        return {std::lerp(1.f, kSideEnd / width, t), std::lerp(1.2f, (kSideEnd + 180.f) / width, t)};
    }

    // `note`: the mouse's boxes (unset: something is over the menu).
    void render(CeListKit& kit, const std::function<void(assets::AptDrawn)>& note) {
        if (!visible()) return;
        const auto first = kit.v.size();
        render_menu(kit, note);
        const auto to = place(kit.width);
        for (auto i = first; i < kit.v.size(); ++i) for (int k = 0; k < 2; ++k) kit.v[i].position[k] = kit.v[i].position[k] * to.scale + to.move[static_cast<std::size_t>(k)];
    }

private:
    static constexpr float kSideSize = .75f, kSideLeft = 48.f, kSideEnd = 590.f; // UI units: its left edge, and past its longest value
    struct Place { float scale; std::array<float, 2> move; }; // clip: position * scale + move
    Place place(float width) const {
        const float t = side(), scale = std::lerp(1.f, kSideSize, t);
        const auto clip = [](float at, float size) { return 2.f * at / size - 1.f; };
        const float x = clip(left_, width), y = clip(kTabs, 720.f); // (the tabs keep their height on the screen)
        return {scale, {std::lerp(x, clip(kSideLeft, width), t) - x * scale, y - y * scale}};
    }
    void render_menu(CeListKit& kit, const std::function<void(assets::AptDrawn)>& note) {
        const std::size_t boxes = assets::apt_drawn().size();
        screen_->render(kit.v, kit.b);
        const auto drawn = assets::apt_take_drawn(boxes);
        if (!screen_->ready()) return; // coming or going: the movie alone

        const auto unit = [&](const std::array<float, 4>& b) { // clip -> UI units
            return std::array<float, 4>{(b[0] + 1.f) * .5f * kit.width, (b[1] + 1.f) * 360.f, (b[2] + 1.f) * .5f * kit.width, (b[3] + 1.f) * 360.f};
        };
        const auto part = [&](std::string_view end) -> std::optional<std::array<float, 4>> {
            for (const auto& d : drawn) if (d.path.ends_with(end)) return unit(d.box);
            return std::nullopt;
        };
        const auto put = [&](std::string path, std::uint32_t frame, const std::array<float, 4>& b, std::uint32_t texture = 0) {
            if (!note) return;
            const auto to = place(kit.width); // (the boxes go with the picture)
            const auto at = [&](float v, float half, int k) { return (v / half - 1.f) * to.scale + to.move[static_cast<std::size_t>(k)]; };
            note({"host", "settings." + std::move(path), frame, {at(b[0], .5f * kit.width, 0), at(b[1], 360.f, 1), at(b[2], .5f * kit.width, 0), at(b[3], 360.f, 1)}, texture});
        };

        // ---- the tabs' boxes under the names of a tab row (the pause menu's own step with left / right)
        const int tabs = static_cast<int>(menu_.tabs.size());
        for (int i = 0; i < tabs; ++i) {
            const auto name = "cat" + std::to_string(i);
            const bool on = i == menu_.selected;
            const auto box = part(name + (on ? ".mIconSelected" : ".mIconUnselected"));
            if (!box) return;
            const float cx = .5f * ((*box)[0] + (*box)[2]);
            const std::array<float, 4> hit{cx - 23.f, (*box)[1] - 4.f, cx + 23.f, (*box)[3] + 4.f};
            put("tab" + std::to_string(i), 0, hit);
            if (i == 0) left_ = hit[0];
            if (on) put("tab" + std::to_string(i) + ".mSelected", 0, hit);
        }

        // ---- the rows' boxes, each with its value, and the arrows round the lit one's
        const auto& page = menu_.current();
        for (int i = 0; i < static_cast<int>(page.rows.size()); ++i) {
            const auto index = std::to_string(i);
            const auto name = part("mSubcat" + index + ".mText.mTitle"), shown = part("Item" + index + ".mText.mTitle"), icon = part("mSubcat" + index + ".mIcon");
            if (!name) continue;
            std::array<float, 4> box = *name;
            for (const auto& other : {shown, icon}) if (other) box = {std::min(box[0], (*other)[0]), std::min(box[1], (*other)[1]), std::max(box[2], (*other)[2]), std::max(box[3], (*other)[3])};
            if (!page.rows[static_cast<std::size_t>(i)].disabled) { // (the cursor passes a greyed one, so the mouse does not count it either)
                put("Item" + index, 0, box);
                put("Item" + index + ".mText", i == page.cursor ? 9 : 19, box);
            }
            if (i == page.cursor && shown && !page.rows[static_cast<std::size_t>(i)].opens) arrows(kit, "Item" + index, *shown, put);
        }
    }

    static constexpr float kValues = 700.f, kTabs = 183.f; // the values' edge and the middle of the tabs in the movie, UI units
    static constexpr CeListKit::Rgba kWhite{1.f, 1.f, 1.f, 1.f};

    static std::u16string wide(const std::string& s) {
        const auto codes = CeListKit::codes(s);
        return {codes.begin(), codes.end()};
    }
    // The movie is made for these tabs and rows; another set of them (a new scene's registry is the same one) makes it again.
    void make(const assets::SettingsTabs& menu) {
        screen_.reset();
        model_.reset();
        tables_ = {};
        assets::CrossbarMode mode;
        mode.key = "#Settings";
        mode.title = "##" + menu.title;
        std::vector<assets::CrossbarScreen::TabIcon> tab_icons;
        std::map<std::string, assets::AptTextureBinding, std::less<>> row_icons;
        for (const auto& tab : menu.tabs) {
            tables_.categories.push_back({tab.title, "##" + tab.title, art.tab_frame});
            assets::CrossbarTab column{tab.title, {}};
            for (const auto& row : tab.rows) {
                column.items.push_back(tab.title + "/" + row.title);
                tables_.items.push_back({column.items.back(), "##" + row.title, art.row_frame, "##" + row.help, -1, row.disabled});
                if (const auto icon = art.rows.find(row.icon); icon != art.rows.end()) row_icons[column.items.back()] = icon->second;
            }
            mode.tabs.push_back(std::move(column));
            if (const auto icon = art.tabs.find(tab.icon); icon != art.tabs.end()) tab_icons.push_back(icon->second);
        }
        tables_.modes.push_back(std::move(mode));
        model_ = std::make_unique<assets::CrossbarMenuModel>(tables_, art.text, "#Settings");
        screen_ = std::make_unique<assets::CrossbarScreen>(assets::CrossbarScreen::Movies{art.movie, nullptr}, *model_);
        screen_->row_icons = std::move(row_icons);
        if (tab_icons.size() == menu.tabs.size()) screen_->tab_icons = std::move(tab_icons);
    }
    void show(const assets::SettingsTabs& menu) {
        const bool same = screen_ && menu_.title == menu.title && std::equal(menu_.tabs.begin(), menu_.tabs.end(), menu.tabs.begin(), menu.tabs.end(), [](const auto& a, const auto& b) {
            return a.title == b.title && std::equal(a.rows.begin(), a.rows.end(), b.rows.begin(), b.rows.end(), [](const auto& c, const auto& d) { return c.title == d.title && c.help == d.help; }); });
        if (!same) make(menu);
        menu_ = menu;
        bool states = false;
        std::size_t item = 0;
        for (const auto& tab : menu.tabs) for (const auto& row : tab.rows) { auto& now = tables_.items[item++].disabled; states = states || now != row.disabled; now = row.disabled; }
        const auto& page = menu.current();
        std::vector<std::u16string> values;
        for (const auto& row : page.rows) values.push_back(wide(row.value));
        const bool turned = model_->move_menu(menu.selected - model_->current_menu_index());
        const bool moved = page.cursor >= 0 && model_->move_option(page.cursor - model_->current_option_index());
        screen_->set_row_values(std::move(values), kValues);
        if (!screen_->is_open()) {
            if (art.progression) model_->progression = *art.progression; // (the career goes on between two visits)
            screen_->open(false);
            return;
        }
        if (states) screen_->refresh_row_states();
        if (turned || moved) screen_->show_selection(turned);
    }
    // The settings lists' own arrow pictures (render_settings_grid): one picture pointing right for both sides, or one each.
    template <class Put> void arrows(CeListKit& kit, const std::string& row, const std::array<float, 4>& value, const Put& put) const {
        if (!art.arrow_left) return;
        constexpr float size = 18.f, gap = 8.f;
        const auto &left = *art.arrow_left, &right = art.arrow_right ? *art.arrow_right : left;
        const bool turned = left.slot == right.slot;
        const float cy = .5f * (value[1] + value[3]);
        for (const bool to_left : {true, false}) {
            const float x = to_left ? value[0] - gap - size : value[2] + gap;
            const std::array<float, 4> uv = to_left && turned ? std::array<float, 4>{1.f, 0.f, 0.f, 1.f} : std::array<float, 4>{0.f, 0.f, 1.f, 1.f};
            if (art.arrow_glow) {
                const float s = size / static_cast<float>(std::max(1u, left.width)), w = s * static_cast<float>(art.arrow_glow->width), h = s * static_cast<float>(art.arrow_glow->height);
                kit.quad(x + .5f * (size - w), cy - .5f * h, x + .5f * (size + w), cy + .5f * h, {1.f, 1.f, 1.f, .6f * std::max(.2f, kit.glow_strength)}, art.arrow_glow->slot | kit.glow_flags, uv);
            }
            kit.quad(x, cy - .5f * size, x + size, cy + .5f * size, kWhite, (to_left ? left : right).slot | kit.glow_flags, uv);
            put(row + (to_left ? ".mArrowleft" : ".mArrowright"), 0, std::array<float, 4>{x - 5.f, cy - 16.f, x + size + 5.f, cy + 16.f});
        }
    }

    assets::CrossbarTables tables_; // (the model points into it)
    std::unique_ptr<assets::CrossbarMenuModel> model_;
    std::unique_ptr<assets::CrossbarScreen> screen_;
    assets::SettingsTabs menu_;
    float slide_ = 0.f, left_ = 232.f; // ==== side bar ==== (left_: the menu's own left edge, UI units)
};

} // namespace skate3::viewer::host
