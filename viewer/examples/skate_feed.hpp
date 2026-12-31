#pragma once
// ==== skate.Feed ==== (HOST, Community Edition; user, 2026-12-24: "this should show the changelog for the newest update") The Career
// tab's skate.Feed row. TU3 opened EA's web page here (0x8261C644). Its frame is still in the game (main/webkit.swf: the loading art and
// the sides), the page is not, so the newest release's notes are drawn where the web view was, in that page's own colours
// (data/webkit/Content/skate3.css and Backgrounds/page_background.png: #1d2f48 fading to #0f1723).
//
//   feed_lines       the release text (GitHub Markdown, anybody's characters) as headings, bullets and plain lines
//   SkateFeedPage    those lines wrapped and drawn, with the scroll
//   WebPageScreen    the retail movie with a page over it
//   SkateFeedScreen  that with this page; up / down two lines, LB / RB a page, B back to the row
#include "chat_box.hpp" // ChatBox::wrap; CeListKit and PbOverlay::draw_button (pb_overlay.hpp)

#include "skate3/assets/retail_screen.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::viewer::host {

struct FeedLine {
    enum class Kind { blank, text, heading, bullet };
    Kind kind = Kind::blank;
    std::string text;
    bool nested = false;
    bool operator==(const FeedLine&) const = default;
};

// What the game shows in place of a character: nullptr keeps it, "" leaves it out. The game's Futura has no curly quotes, dashes,
// arrows or emoji, and its U+00AB / U+00BB are the skate. logo and a lightning bolt. A letter it lacks takes no room when drawn.
inline const char* feed_replacement(std::uint32_t c) {
    if (c == '\t' || c == 0xA0) return " ";
    if (c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xAD) return "";
    switch (c) {
    case 0x2018: case 0x2019: case 0x201A: case 0x2032: return "'";
    case 0x201C: case 0x201D: case 0x201E: case 0x2033: case 0xAB: case 0xBB: return "\"";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: case 0x2022: return "-";
    case 0x2026: return "...";
    case 0x2192: return "->";
    default: return c >= 0x2000 ? "" : nullptr; // (above: symbols, emoji, zero-width and text-direction marks)
    }
}

// A line of UTF-8 with only what the game shows; bytes that are not UTF-8 are left out.
inline std::string feed_clean(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto lead = static_cast<unsigned char>(s[i]);
        const std::size_t n = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 0;
        std::uint32_t c = n > 1 ? lead & (0x7Fu >> n) : lead;
        std::size_t k = 1;
        for (; k < n && i + k < s.size() && (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80; ++k) c = (c << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3Fu);
        constexpr std::uint32_t least[5]{0, 0, 0x80, 0x800, 0x10000};
        if (!n || k < n || c < least[n]) { ++i; continue; }
        if (const char* r = feed_replacement(c)) out += r;
        else out += s.substr(i, n);
        i += n;
    }
    return out;
}

// The Markdown inside a line: code keeps its text, a link shows as "words (address)", the marks for bold, italics and struck text go.
inline std::string feed_inline(std::string_view s) {
    const auto word = [](char c) { const auto u = static_cast<unsigned char>(c); return u >= 0x80 || std::isalnum(u); };
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '\\' && i + 1 < s.size() && std::ispunct(static_cast<unsigned char>(s[i + 1]))) { out += s[++i]; continue; }
        if (c == '`') {
            const auto end = s.find('`', i + 1);
            if (end != std::string_view::npos) { out += s.substr(i + 1, end - i - 1); i = end; }
            continue;
        }
        if (c == '*' || c == '_' || c == '~') {
            std::size_t end = i;
            while (end < s.size() && s[end] == c) ++end;
            // a mark has a word on one side only (or is doubled); "2*3" and "skate3_viewer" are the writer's own
            const bool left = i && word(s[i - 1]), right = end < s.size() && word(s[end]);
            if (left == right && (end - i == 1 || c == '_')) out += s.substr(i, end - i);
            i = end - 1;
            continue;
        }
        const bool picture = c == '!' && i + 1 < s.size() && s[i + 1] == '[';
        if (c == '[' || picture) {
            const std::size_t open = picture ? i + 1 : i;
            const auto middle = s.find("](", open + 1);
            const auto end = middle == std::string_view::npos ? middle : s.find(')', middle + 2);
            if (end != std::string_view::npos) {
                const std::string words = feed_inline(s.substr(open + 1, middle - open - 1)); // (no "](" inside: one level)
                const std::string address(s.substr(middle + 2, end - middle - 2));
                out += picture ? words : words.empty() || words == address ? address : words + " (" + address + ")";
                i = end;
                continue;
            }
        }
        if (c == '<' && s.substr(i + 1).starts_with("http")) {
            const auto end = s.find('>', i + 1);
            if (end != std::string_view::npos) { out += s.substr(i + 1, end - i - 1); i = end; continue; }
        }
        out += c;
    }
    return out;
}

inline constexpr std::size_t kFeedBytes = 16000, kFeedLineBytes = 1000, kFeedLines = 300; // (the longest release so far: 3458 bytes)

// The release text as lines. Comments (the signature block: <!-- sce-release-signature ... -->) never show.
inline std::vector<FeedLine> feed_lines(std::string_view notes) {
    std::string text;
    for (std::size_t at = 0; at < notes.size();) {
        const auto open = notes.find("<!--", at);
        text += notes.substr(at, open == std::string_view::npos ? open : open - at);
        if (open == std::string_view::npos) break;
        const auto close = notes.find("-->", open + 4);
        if (close == std::string_view::npos) break; // never closed: the rest is the comment
        at = close + 3;
    }
    if (text.size() > kFeedBytes) text.resize(kFeedBytes); // (a character cut in half is left out below)
    std::vector<FeedLine> out;
    const auto trim = [](std::string& s) {
        s.erase(s.find_last_not_of(' ') + 1);
        s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
    };
    const auto blank = [&] { if (!out.empty() && out.back().kind != FeedLine::Kind::blank) out.push_back({}); };
    for (std::size_t at = 0; at < text.size() && out.size() < kFeedLines;) {
        const auto next = std::min(text.find('\n', at), text.size());
        std::string line = feed_clean(std::string_view(text).substr(at, std::min(next - at, kFeedLineBytes)));
        at = next + 1;
        const auto indent = line.find_first_not_of(' ');
        trim(line);
        if (line.empty() || (line.size() >= 3 && line.find_first_not_of("-*_ ") == std::string::npos)) { blank(); continue; } // (a rule too)
        FeedLine result{FeedLine::Kind::text, {}, false};
        const auto starts = [&](std::string_view p) { return line.starts_with(p); };
        std::string_view bare = line;
        if (bare.ends_with(':')) bare.remove_suffix(1);
        if (starts("#")) {
            line.erase(0, line.find_first_not_of('#') == std::string::npos ? line.size() : line.find_first_not_of('#'));
            result.kind = FeedLine::Kind::heading;
        } else if (starts("- ") || starts("* ") || starts("+ ")) {
            line.erase(0, 2);
            result.kind = FeedLine::Kind::bullet;
            result.nested = indent >= 2;
        } else if (starts("> ")) line.erase(0, 2);
        else if (bare.size() > 4 && (starts("**") || starts("__")) && bare.ends_with(bare.substr(0, 2)) &&
                 bare.substr(2, bare.size() - 4).find(bare.substr(0, 2)) == std::string_view::npos)
            result.kind = FeedLine::Kind::heading;
        result.text = feed_inline(line);
        trim(result.text);
        if (!result.text.empty()) out.push_back(std::move(result));
    }
    while (!out.empty() && out.back().kind == FeedLine::Kind::blank) out.pop_back();
    return out;
}

class SkateFeedPage {
public:
    // The newest release: its version and date, the line for a player on an older build ("" none), its notes.
    void show(std::string title, std::string notice, std::vector<FeedLine> lines) {
        if (title != title_ || lines != lines_) scroll_ = 0;
        title_ = std::move(title);
        notice_ = std::move(notice);
        lines_ = std::move(lines);
        message_.clear();
        room_ = 0.f;
    }
    // Nothing to show yet, or at all: one line in the middle.
    void message(std::string text) {
        title_.clear();
        notice_.clear();
        lines_.clear();
        rows_.clear();
        message_ = std::move(text);
        scroll_ = 0;
        room_ = 0.f;
    }
    void top() { scroll_ = 0; }
    // + = down. True when it moved.
    bool scroll(int rows) {
        const int to = std::clamp(scroll_ + rows, 0, last_);
        return std::exchange(scroll_, to) != to;
    }
    bool page(int direction) { return scroll(direction * std::max(1, shown_ - 1)); }
    void scroll_to(int row) { scroll_ = std::clamp(row, 0, last_); } // the scroll bar
    const ListBar& bar() const { return bar_; }

    // Test aid and tests: what the page holds, and how far down it is (as last drawn).
    std::string describe() const {
        return message_.empty() ? title_ + " | " + notice_ + " | rows " + std::to_string(rows_.size()) + " at " + std::to_string(scroll_) + "/" + std::to_string(last_)
                                : message_;
    }
    std::array<float, 4> back_box() const { return back_; } // the "B Back" prompt as last drawn, UI units (the mouse clicks it)

    void render(CeListKit& k, const PbOverlay::ButtonPicture& button) {
        using Rgba = CeListKit::Rgba;
        // skate3.css: the page #1d2f48 (page_background.png), rules #3d6c9c, the lit tab's text #91e0ef
        constexpr Rgba top_fill{.114f, .184f, .282f, 1.f}, low_fill{.059f, .090f, .137f, 1.f}, rule{.239f, .424f, .612f, 1.f};
        constexpr Rgba white{.94f, .95f, .97f, 1.f}, cyan{.569f, .878f, .937f, 1.f}, blue{.439f, .733f, 1.f, 1.f}, dim{.62f, .71f, .82f, 1.f};
        constexpr float panel_w = 810.f, y0 = 54.f, y1 = 666.f, pad = 28.f; // the web view: 810 x 612, 54 from the top
        const float x0 = std::round(.5f * (k.width - panel_w)), x1 = x0 + panel_w;
        k.quad(x0 - 20.f, 0.f, x1 + 20.f, 720.f, {0.f, 0.f, 0.f, 1.f}); // the page's black surround
        const auto first = k.mark(); // the fade: two triangles
        k.vertex(x0, y0, top_fill); k.vertex(x1, y0, top_fill); k.vertex(x1, y1, low_fill);
        k.vertex(x0, y0, top_fill); k.vertex(x1, y1, low_fill); k.vertex(x0, y1, low_fill);
        k.batch(first);

        // ---- the header: the game's own "skate." (U+00AB in its Futura) and the release
        k.text("\xC2\xAB" "Feed", x0 + pad, y0 + 14.f, 38.f, white, true);
        if (!title_.empty()) k.text(title_, x1 - pad - k.advance(title_, 24.f), y0 + 24.f, 24.f, cyan, true);
        k.quad(x0 + pad, y0 + 62.f, x1 - pad, y0 + 65.f, rule);
        float top = y0 + 78.f;
        if (!notice_.empty()) {
            k.text(k.fitted(notice_, 22.f, panel_w - 2.f * pad), x0 + pad, top, 22.f, {1.f, .82f, .36f, 1.f}, true);
            top += 36.f;
        }
        const float bottom = y1 - 62.f;

        // ---- the notes
        bar_ = {};
        const float room = panel_w - 2.f * pad - 16.f; // (the scroll bar's)
        if (!message_.empty()) {
            const auto rows = ChatBox::wrap(k, message_, room - 80.f, 24.f);
            float y = .5f * (top + bottom) - 16.f * static_cast<float>(rows.size());
            for (const auto& r : rows) {
                k.text(r, .5f * (x0 + x1) - .5f * k.advance(r, 24.f), y, 24.f, dim, true);
                y += 32.f;
            }
            last_ = shown_ = 0;
        } else {
            if (room != room_) wrap(k, room);
            // the furthest down: the first row from which everything left fits
            float tail = 0.f;
            last_ = static_cast<int>(rows_.size());
            while (last_ > 0 && tail + rows_[static_cast<std::size_t>(last_ - 1)].height <= bottom - top) tail += rows_[static_cast<std::size_t>(--last_)].height;
            scroll_ = std::clamp(scroll_, 0, last_);
            float y = top, above = 0.f;
            for (int i = 0; i < scroll_; ++i) above += rows_[static_cast<std::size_t>(i)].height;
            const std::size_t rows_vertex = k.v.size(), rows_batch = k.b.size();
            shown_ = 0;
            for (std::size_t i = static_cast<std::size_t>(scroll_); i < rows_.size() && y + rows_[i].height <= bottom; ++i, ++shown_) {
                const Row& r = rows_[i];
                const float text_top = y + r.height - line_height(r.kind);
                if (r.marker) k.quad(x0 + pad + r.indent - 14.f, text_top + 9.f, x0 + pad + r.indent - 8.f, text_top + 15.f, blue);
                if (r.kind == FeedLine::Kind::heading) k.text(r.text, x0 + pad + r.indent, text_top, 24.f, cyan, true);
                else if (r.kind != FeedLine::Kind::blank) k.text(r.text, x0 + pad + r.indent, text_top, 20.f, white, true);
                y += r.height;
            }
            k.glide(glide_, rows_vertex, rows_batch, above, top, bottom, std::hash<std::string>{}(title_));
            if (last_ > 0) { // the scroll bar
                const float bar = x1 - 16.f, height = bottom - top, all = static_cast<float>(last_ + shown_);
                const float thumb = std::max(30.f, height * static_cast<float>(shown_) / all);
                const float at = thumb_.follow(top + (height - thumb) * static_cast<float>(scroll_) / static_cast<float>(last_));
                k.quad(bar, top, bar + 5.f, bottom, {1.f, 1.f, 1.f, .1f});
                k.quad(bar, at, bar + 5.f, at + thumb, blue);
                bar_ = {{bar, top, bar + 5.f, bottom}, {bar, at, bar + 5.f, at + thumb}, last_ + shown_, shown_, scroll_};
            }
        }

        // ---- the footer: B Back
        k.quad(x0 + pad, y1 - 52.f, x1 - pad, y1 - 49.f, rule);
        const float label = k.advance("Back", 22.f), by = y1 - 38.f;
        const float bx = x1 - pad - label - 8.f - 26.f;
        const float wide = PbOverlay::draw_button(k, button, "B", bx, by, 26.f);
        k.text("Back", bx + wide + 8.f, by + 2.f, 22.f, white, true);
        back_ = {bx, by, x1 - pad, by + 26.f};
    }

private:
    struct Row {
        FeedLine::Kind kind = FeedLine::Kind::blank;
        std::string text;
        float indent = 0.f, height = 0.f;
        bool marker = false; // a bullet's first row
    };
    static float line_height(FeedLine::Kind kind) { return kind == FeedLine::Kind::heading ? 32.f : 27.f; }
    void wrap(const CeListKit& k, float room) {
        rows_.clear();
        room_ = room;
        for (const auto& line : lines_) {
            if (line.kind == FeedLine::Kind::blank) { rows_.push_back({line.kind, {}, 0.f, 12.f, false}); continue; }
            const bool bullet = line.kind == FeedLine::Kind::bullet, heading = line.kind == FeedLine::Kind::heading;
            const float indent = !bullet ? 0.f : line.nested ? 46.f : 22.f;
            bool starts = true;
            for (auto& text : ChatBox::wrap(k, line.text, room - indent, heading ? 24.f : 20.f)) {
                // (a heading that does not follow a gap gets one)
                const float gap = heading && starts && !rows_.empty() && rows_.back().kind != FeedLine::Kind::blank ? 10.f : 0.f;
                rows_.push_back({line.kind, std::move(text), indent, line_height(line.kind) + gap, bullet && starts});
                starts = false;
            }
        }
    }
    std::string title_, notice_, message_;
    std::vector<FeedLine> lines_;
    std::vector<Row> rows_;
    std::array<float, 4> back_{};
    ListBar bar_;
    assets::ListGlide glide_, thumb_;
    float room_ = 0.f; // the width rows_ was wrapped to (0: wrap again)
    int scroll_ = 0, last_ = 0, shown_ = 0;
};

// The retail web page's frame (main/webkit) with a page of ours over it: skate.Feed's, and the Leaderboards' (records_page.hpp).
class WebPageScreen : public assets::RetailScreen {
public:
    WebPageScreen(std::shared_ptr<const assets::AptMovieContext> movie, std::string row, bool feed) : RetailScreen(std::move(movie), std::move(row), {}), feed_(feed) {
        waits_for_intro_ = false;
    }
    std::function<void(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&)> paint; // the host: the page over the movie
    assets::AptValue global(std::string_view name) override { // _global.FEWebkitScreenMode_* (TU3 table 0x8302675C, value = index)
        static constexpr std::array<std::string_view, 4> modes{"Loading", "LoadingDone", "HideSides", "ShowSides"};
        constexpr std::string_view prefix = "FEWebkitScreenMode_";
        if (name.starts_with(prefix))
            for (std::size_t i = 0; i < modes.size(); ++i)
                if (name.substr(prefix.size()) == modes[i]) return assets::AptValue::of(static_cast<int>(i));
        return RetailScreen::global(name);
    }
    void render(std::vector<render::UiVertex>& v, std::vector<render::UiBatch>& b) const override {
        // the game never shows round the frame (off 16:9 its own background ends short of the picture's edges)
        const auto first = static_cast<std::uint32_t>(v.size());
        for (const auto& [x, y] : std::array<std::array<float, 2>, 6>{{{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}}}) {
            render::UiVertex o;
            o.position[0] = x;
            o.position[1] = y;
            o.colour[0] = o.colour[1] = o.colour[2] = 0.f;
            o.colour[3] = 1.f;
            o.texture = CeListKit::none;
            v.push_back(o);
        }
        b.push_back({first, 6u, false});
        RetailScreen::render(v, b);
        if (paint && is_open() && !closing()) paint(v, b);
    }

protected:
    void on_open() override {
        queue_state(1); // FEWebkitScreenMode_LoadingDone: the frame's loading art goes
        queue_state(3); // FEWebkitScreenMode_ShowSides
    }
    std::optional<assets::AptValue> native(std::string_view object, std::string_view method, std::span<const assets::AptValue> args) override {
        if (object == "Game" && method == "Webkit_IsSkateFeed") return assets::AptValue::of(feed_);
        return RetailScreen::native(object, method, args);
    }

private:
    bool feed_;
};

class SkateFeedScreen final : public WebPageScreen {
public:
    explicit SkateFeedScreen(std::shared_ptr<const assets::AptMovieContext> movie) : WebPageScreen(std::move(movie), "SkateFeed", true) {}
    SkateFeedPage page;

protected:
    void on_open() override {
        page.top();
        WebPageScreen::on_open();
    }
    bool on_input(assets::FeInput in) override {
        using assets::FeInput;
        const auto nav = [&](bool moved, const char* cue) { if (moved) play_sound(cue); };
        if (in == FeInput::back) { play_sound("FE_SOUND_CORE_B_BUTTON"); return true; }
        if (in == FeInput::up) nav(page.scroll(-2), "FE_SOUND_CORE_NAV_UP");
        if (in == FeInput::down) nav(page.scroll(2), "FE_SOUND_CORE_NAV_DOWN");
        if (in == FeInput::tab_previous) nav(page.page(-1), "FE_SOUND_CORE_NAV_UP");
        if (in == FeInput::tab_next) nav(page.page(1), "FE_SOUND_CORE_NAV_DOWN");
        return false;
    }
};

} // namespace skate3::viewer::host
