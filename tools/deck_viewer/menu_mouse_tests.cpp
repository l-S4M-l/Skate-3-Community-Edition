// ==== mouse ==== the game's menus by the mouse (viewer/examples/menu_mouse.hpp): rows, tabs and button prompts from the drawn boxes.
#include "menu_mouse.hpp"

#include <iostream>
#include <string>
#include <thread>
#include <vector>

using skate3::assets::AptDrawn;
using skate3::viewer::host::MenuMouse;
using Act = MenuMouse::Act;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}
static bool is(const std::vector<MenuMouse::Out>& out, Act act, int count = 1, std::string button = {}) {
    return out.size() == 1 && out[0].act == act && out[0].count == count && out[0].button == button;
}

// A crossbar-like column (rows 0..2, `lit` highlighted; the lit row's glow reaches over row 1), three categories, two prompts.
static std::vector<AptDrawn> screen(int lit) {
    std::vector<AptDrawn> d;
    for (int r = 0; r < 3; ++r) {
        const std::string row = "mColumn.mSubcat" + std::to_string(r);
        const float y = -.5f + .2f * r;
        d.push_back({"m", row + ".mText.mTitle", 0, {-.6f, y, -.4f, y + .1f}});
        d.push_back({"m", row + ".mText", r == lit ? 9u : 19u, r == lit ? std::array{-.7f, y - .2f, -.2f, y + .3f} : std::array{-.6f, y, -.4f, y + .1f}});
        d.push_back({"m", row, 0, {-.7f, y - .2f, -.2f, y + .3f}});
    }
    for (int c = 0; c < 3; ++c) {
        const float x = -.6f + .1f * c;
        d.push_back({"m", "cat" + std::to_string(c) + (c == 0 ? ".mIconSelected" : ".mIconUnselected"), 0, {x, -.8f, x + .05f, -.75f}});
        d.push_back({"m", "cat" + std::to_string(c), 0, {x, -.8f, x + .05f, -.75f}});
    }
    d.push_back({"m", "panel.buttonHelp.mButton0.mButtonRender", 0, {.5f, .8f, .55f, .85f}, 77});
    d.push_back({"m", "panel.buttonHelp.mButton0", 0, {.5f, .8f, .55f, .85f}, 77});
    d.push_back({"m", "panel.buttonHelp.mText0", 0, {.56f, .8f, .7f, .85f}});
    return d;
}

// The rows a ListGlide draws: a list of rows .2 high, the window -.5 .. .5; `top` its first row. Each row's colour is its number.
struct GlideList {
    skate3::assets::ListGlide glide;
    std::vector<skate3::render::UiVertex> v;
    std::vector<skate3::render::UiBatch> b;
    float glow = 0.f; // the last row's, past the window
    void draw(int top, std::size_t list = 0) {
        v.clear(), b.clear();
        for (int i = 0; i < 5; ++i) {
            const float y0 = -.5f + .2f * i, y1 = y0 + .2f + (i == 4 ? glow : 0.f);
            const auto first = static_cast<std::uint32_t>(v.size());
            for (const auto& [x, y] : std::array<std::array<float, 2>, 6>{{{0.f, y0}, {1.f, y0}, {1.f, y1}, {0.f, y0}, {1.f, y1}, {0.f, y1}}}) {
                skate3::render::UiVertex p{};
                p.position[0] = x, p.position[1] = y, p.colour[0] = static_cast<float>(top + i);
                v.push_back(p);
            }
            b.push_back({first, 6u, false});
        }
        glide.rows(v, b, 0, 0, .2f * top, {-1.f, -.5f, 1.f, .5f}, list);
    }
    float bottom() const { return std::max_element(v.begin(), v.end(), [](const auto& a, const auto& c) { return a.position[1] < c.position[1]; })->position[1]; }
    float row_at(float y) const { // the number of the row drawn there; -1: none, -2: two over each other
        float found = -1.f;
        for (const auto& batch : b) {
            float lo = 1e9f, hi = -1e9f;
            for (std::uint32_t i = 0; i < batch.vertex_count; ++i) {
                const float at = v[batch.first_vertex + i].position[1];
                lo = std::min(lo, at), hi = std::max(hi, at);
            }
            if (y > lo && y < hi) found = found == -1.f ? v[batch.first_vertex].colour[0] : -2.f;
        }
        return found;
    }
    bool covered() const { // the window without a gap or an overlap, nothing outside it
        for (float y = -.4975f; y < .5f; y += .005f) if (row_at(y) == -2.f || (row_at(y) == -1.f && row_at(y + .0005f) == -1.f)) return false;
        return row_at(-.51f) == -1.f && row_at(.51f) == -1.f;
    }
};

static void glide_tests() {
    const auto frame = [] { std::this_thread::sleep_for(std::chrono::milliseconds(16)); };
    GlideList g;
    g.draw(0);
    frame();
    g.draw(1); // (a controller: nobody called smooth_scroll_input)
    check(g.v.size() == 30 && g.row_at(-.49f) == 1.f, "a controller's row: there at once");
    frame();
    skate3::assets::smooth_scroll_input();
    g.draw(2);
    check(g.row_at(-.49f) == 1.f && g.covered(), "the keyboard's row: the old row is still leaving, no gap");
    frame();
    g.draw(4); // two more on the way
    check(g.covered(), "a step on the way: no gap");
    frame();
    g.draw(3);
    check(g.covered(), "back again on the way: no gap");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    for (int i = 0; i < 30; ++i) g.draw(3), frame();
    check(g.v.size() == 30 && g.row_at(-.49f) == 3.f, "then at rest: the rows alone");
    skate3::assets::smooth_scroll_input();
    g.draw(60);
    check(g.covered() && g.row_at(-.49f) < 10.f, "a jump by the scroll bar: the old rows leave next to the new ones");
    frame();
    skate3::assets::smooth_scroll_input();
    g.draw(5, 1);
    check(g.v.size() == 30 && g.row_at(-.49f) == 5.f, "another list in its place: no glide");
    g.glow = .1f;
    frame();
    skate3::assets::smooth_scroll_input();
    g.draw(6, 1);
    check(g.bottom() < .55f, "a lit row's glow past the window: not yet while its row comes in");
    float before = 0.f;
    for (int i = 0; i < 60 && g.v.size() != 30; ++i) before = g.bottom(), frame(), g.draw(6, 1);
    check(before > .59f && std::abs(g.bottom() - .6f) < 1e-4f, "it comes back with the row, not at once at the end");
}

// A list of 40 rows, 10 shown, and its bar (track -.5 .. .5): the bar's own script object
static void bar_tests() {
    const auto letter = [](std::uint32_t) { return std::string(); };
    const auto bar = std::make_shared<skate3::assets::AptObject>();
    const auto list = [&](int top) {
        bar->props["numRowsTotal"] = skate3::assets::AptValue::of(40);
        bar->props["numRowsVisible"] = skate3::assets::AptValue::of(10);
        bar->props["visibleRowTop"] = skate3::assets::AptValue::of(top);
        std::vector<AptDrawn> d;
        for (int r = 0; r < 10; ++r) {
            const std::string row = "mMenu.Item" + std::to_string(r);
            const float y = -.5f + .1f * r;
            d.push_back({"m", row, 0, {-.4f, y, .4f, y + .09f}});
            d.push_back({"m", row + ".mText", r == 0 ? 9u : 19u, {-.4f, y, .4f, y + .09f}});
        }
        d.push_back({"controls/scrollbar.apt", "mMenu.mScrollbar.mBacker", 0, {.5f, -.5f, .51f, .5f}, 0, bar});
        d.push_back({"controls/scrollbar.apt", "mMenu.mScrollbar.mBar", 0, {.5f, -.5f + .025f * top, .51f, -.25f + .025f * top}, 0, bar});
        return d;
    };
    const auto at = [](float x, float y) { return std::optional(std::array{x, y}); };
    const auto to = [&](const std::vector<MenuMouse::Out>& out, int row) { return out.size() == 1 && out[0].act == Act::scroll && out[0].count == row && out[0].bar == bar; };
    MenuMouse m;
    m.frame(list(0), at(.505f, .4f), false, false, 0.f, letter);
    check(to(m.frame(list(0), at(.505f, .4f), true, false, 0.f, letter), 30), "a click low on the track: its end");
    check(m.frame(list(30), at(.505f, .4f), true, false, 0.f, letter).empty(), "there: nothing more");
    check(to(m.frame(list(30), at(.505f, 0.f), true, false, 0.f, letter), 15), "held up to the middle");
    check(to(m.frame(list(20), at(-.9f, 0.f), true, false, 0.f, letter), 15), "off the bar: still held, on its way");
    check(m.frame(list(14), at(-.9f, 0.f), true, false, 0.f, letter).empty(), "past it (a header skipped): done");
    m.frame(list(14), at(-.9f, 0.f), false, false, 0.f, letter);
    check(m.frame(list(14), at(-.9f, .3f), false, false, 0.f, letter).empty(), "let go: the bar stays");
    m.frame(list(14), at(.505f, -.14f), false, false, 0.f, letter);
    check(m.frame(list(14), at(.505f, -.14f), true, false, 0.f, letter).empty(), "taken by its thumb: nothing until it moves");
    check(to(m.frame(list(14), at(.505f, -.09f), true, false, 0.f, letter), 16), "two rows' way down: two rows");
    m.frame(list(16), at(.505f, -.09f), false, false, 0.f, letter);
    MenuMouse w;
    w.frame(list(5), at(0.f, 0.f), false, false, 0.f, letter);
    check(to(w.frame(list(5), at(0.f, 0.f), false, false, -1.f, letter), 6), "the wheel over a row: the list down one");
    check(to(w.frame(list(5), at(0.f, 0.f), false, false, -2.f, letter), 8), "more before it is there: on from where it goes");
    check(to(w.frame(list(0), at(0.f, 0.f), false, false, 3.f, letter), 5), "back up on the way");
    check(is(w.frame(list(5), at(.9f, .9f), false, false, -1.f, letter), Act::down), "the wheel off the list: the highlight, as before");
}

int main() {
    glide_tests();
    bar_tests();
    const auto letter = [](std::uint32_t slot) { return slot == 77 ? std::string("B") : std::string(); };
    MenuMouse m;
    const auto at = [](float x, float y) { return std::optional(std::array{x, y}); };
    check(m.frame(screen(0), at(.9f, .9f), false, false, 0.f, letter).empty(), "nothing under the cursor: nothing");
    check(is(m.frame(screen(0), at(-.5f, -.05f), false, false, 0.f, letter), Act::down, 2), "over row 2: two down (not the lit row's glow)");
    check(m.frame(screen(0), at(-.5f, -.05f), false, false, 0.f, letter).empty(), "still: nothing more");
    check(is(m.frame(screen(2), at(-.5f, -.05f), true, false, 0.f, letter), Act::select), "a click on the lit row selects it");
    m.frame(screen(2), at(-.5f, -.05f), false, false, 0.f, letter);
    const auto click = m.frame(screen(2), at(-.45f, -.25f), true, false, 0.f, letter);
    check(is(click, Act::up, 1), "a click on another row moves there first");
    check(m.frame(screen(2), at(-.45f, -.25f), true, false, 0.f, letter).empty(), "held, on its way: nothing");
    check(is(m.frame(screen(1), at(-.45f, -.25f), false, false, 0.f, letter), Act::select), "then selects it once lit");
    check(is(m.frame(screen(1), at(-.38f, -.78f), true, false, 0.f, letter), Act::right, 2), "a category: right twice");
    m.frame(screen(1), at(.6f, .82f), false, false, 0.f, letter);
    check(is(m.frame(screen(1), at(.6f, .82f), true, false, 0.f, letter), Act::button, 1, "B"), "a prompt's words press its button");
    check(is(m.frame(screen(1), at(.9f, .9f), false, true, 0.f, letter), Act::back), "the right button is B");
    check(is(m.frame(screen(1), at(.9f, .9f), false, false, -2.f, letter), Act::down, 2), "the wheel towards you: down");

    const auto groups = MenuMouse::parse(screen(1), letter);
    check(groups.size() == 3, "three groups: the column, the categories, the prompts");

    // Game Settings' rows: the label is .mTitle (its words .mTitle.mTitle); a value's arrow
    std::vector<AptDrawn> settings;
    for (int r = 0; r < 2; ++r) {
        const std::string row = "mContent.mItem" + std::to_string(r);
        const float y = r * .2f;
        settings.push_back({"m", row + ".mTitle.mTitle", 0, {0.f, y, .3f, y + .1f}});
        settings.push_back({"m", row + ".mTitle", r == 0 ? 9u : 19u, {0.f, y, .3f, y + .1f}});
        settings.push_back({"m", row, 0, {0.f, y, .3f, y + .1f}});
    }
    settings.push_back({"m", "mContent.mItem0.mArrowright", 0, {.3f, -.2f, .6f, .3f}});
    settings.push_back({"m", "mContent.mItem0.mArrowright..mFlicker", 0, {.32f, 0.f, .36f, .1f}});
    MenuMouse s;
    check(is(s.frame(settings, at(.1f, .25f), false, false, 0.f, letter), Act::down, 1), "a .mTitle row: down");
    s.frame(settings, at(.34f, .05f), false, false, 0.f, letter);
    check(is(s.frame(settings, at(.34f, .05f), true, false, 0.f, letter), Act::right), "a value's right arrow: right");
    // the host's two-column settings grid: the cursor walks down the left column, then the right one
    std::vector<AptDrawn> grid;
    for (int i = 0; i < 4; ++i) {
        const float x = i < 2 ? -.5f : 0.f, y = (i % 2) * .2f;
        grid.push_back({"host", "settings.Item" + std::to_string(i), 0, {x, y, x + .4f, y + .15f}});
        grid.push_back({"host", "settings.Item" + std::to_string(i) + ".mText", i == 0 ? 9u : 19u, {x, y, x + .4f, y + .15f}});
    }
    MenuMouse g;
    check(is(g.frame(grid, at(.1f, .05f), false, false, 0.f, letter), Act::down, 2), "the grid's top right cell: two down (the cursor's order)");
    MenuMouse still;
    still.reset(at(.1f, .05f), true, false); // off the menus last frame (the click that opened this one still held)
    check(still.frame(grid, at(.1f, .05f), true, false, 0.f, letter).empty(), "a screen that opens under a still cursor and a held button: nothing");
    // Edit Skater's thumbnail grid: 3 across, tile 1 lit (frame 18, the rest 39); the tile's glow box reaches over its neighbours
    const auto thumbs = [](int lit) {
        std::vector<AptDrawn> d;
        for (int i = 0; i < 9; ++i) {
            const float x = -.8f + .17f * (i % 3), y = -.7f + .28f * (i / 3);
            const std::string tile = "mSelection.mThumbnails.mThumb" + std::to_string(i);
            d.push_back({"m", tile + ".mImageComponent", 0, {x, y, x + .14f, y + .24f}});
            d.push_back({"m", tile, i == lit ? 18u : 39u, {x - .03f, y - .03f, x + .2f, y + .3f}});
        }
        return d;
    };
    check(MenuMouse::parse(thumbs(1), letter).size() == 1 && MenuMouse::parse(thumbs(1), letter)[0].columns == 3, "the thumbnails: one grid, 3 across");
    MenuMouse t;
    const auto to8 = t.frame(thumbs(1), at(-.8f + .17f * 2 + .07f, -.7f + .56f + .12f), true, false, 0.f, letter); // tile 8's picture
    check(to8.size() == 2 && to8[0].act == Act::down && to8[0].count == 2 && to8[1].act == Act::right && to8[1].count == 1,
          "a click on the bottom right tile: two down, one right");
    check(is(t.frame(thumbs(8), at(-.8f + .17f * 2 + .07f, -.7f + .56f + .12f), true, false, 0.f, letter), Act::select), "then selects it once lit");
    // Edit Skater's Skin: the Skin Color row (mItem0) holds swatches item0..4 (item1 lit: frame 8, the rest 27); the Hue row below
    const auto skin = [](int row, int swatch) {
        std::vector<AptDrawn> d;
        for (int r = 0; r < 2; ++r) {
            const std::string item = "mMorphmenu.mItem" + std::to_string(r);
            const float y = -.6f + .3f * r;
            d.push_back({"m", item + ".mTitle.mTitle", 0, {-.8f, y, -.6f, y + .05f}});
            d.push_back({"m", item + ".mTitle", 19u, {-.8f, y, -.6f, y + .05f}}); // (these rows' labels stay unlit: the row plays 9 / 19)
            d.push_back({"data/fe\\source/controls/highlight_morph.apt", item, r == row ? 9u : 19u, {-.8f, y, -.3f, y + .2f}});
        }
        for (int k = 0; k < 5; ++k) {
            const float x = -.8f + .06f * k;
            d.push_back({"data/fe\\source/controls/highlight_color.apt", "mMorphmenu.mItem0.item" + std::to_string(k), k == swatch ? 8u : 27u, {x, -.55f, x + .05f, -.4f}});
        }
        return d;
    };
    const float sw3 = -.8f + .06f * 3 + .025f;
    MenuMouse c;
    check(is(c.frame(skin(1, 1), at(sw3, -.47f), true, false, 0.f, letter), Act::up), "a swatch of another row: up to that row first (no A)");
    check(c.frame(skin(0, 1), at(sw3, -.47f), false, false, 0.f, letter).empty(), "the click does not select the row");
    check(is(c.frame(skin(0, 1), at(sw3 + .003f, -.47f), false, false, 0.f, letter), Act::right), "then over swatch 3 on the lit row: one right");
    check(c.frame(skin(0, 1), at(sw3 + .003f, -.47f), false, false, 0.f, letter).empty(), "still at swatch 1: wait for that step");
    check(is(c.frame(skin(0, 2), at(sw3 + .003f, -.47f), false, false, 0.f, letter), Act::right), "swatch 2 lit: the next right");
    check(c.frame(skin(0, 3), at(sw3 + .003f, -.47f), false, false, 0.f, letter).empty(), "there: nothing more");
    c.frame(skin(0, 3), at(sw3, -.47f), false, false, 0.f, letter);
    check(c.frame(skin(0, 3), at(sw3, -.47f), true, false, 0.f, letter).empty(), "a click on the lit swatch: nothing (A is the screen's Accept)");
    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "menu mouse units: ok\n";
    return 0;
}
