// ==== skate.Feed ==== the release text as the page's lines (viewer/examples/skate_feed.hpp): Markdown out, nothing the game's font
// cannot show, the signature comment never; the page's wrapping and scroll.
#include "skate_feed.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace skate3;
using skate3::viewer::host::CeListKit;
using skate3::viewer::host::FeedLine;
using skate3::viewer::host::SkateFeedPage;
using skate3::viewer::host::feed_lines;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

int main() {
    using K = FeedLine::Kind;
    const auto one = [](std::string_view notes) { const auto lines = feed_lines(notes); return lines.size() == 1 ? lines[0].text : std::string("<") + std::to_string(lines.size()) + " lines>"; };

    // a release as GitHub gives it
    const auto release = feed_lines("**Skate 3 Community Edition - build 563566**\r\nChanges since v.0.4.1:\r\n\r\n\r\n**Speed**\r\n- Twice the frame rate.\r\n"
                                    "  - nested\r\n* a star\r\n## Online:\r\n__Other__:\r\n---\r\n> quoted\r\n\r\n");
    const std::vector<FeedLine> want{{K::heading, "Skate 3 Community Edition - build 563566"}, {K::text, "Changes since v.0.4.1:"}, {},
                                     {K::heading, "Speed"}, {K::bullet, "Twice the frame rate."}, {K::bullet, "nested", true}, {K::bullet, "a star"},
                                     {K::heading, "Online:"}, {K::heading, "Other:"}, {}, {K::text, "quoted"}};
    check(release == want, "headings, bullets, blank lines");

    // the signature comment never shows, closed or not
    check(one("Fixed.\n\n<!-- sce-release-signature 1\nbuild 552564\nsignature abcdef\n-->\n") == "Fixed.", "signature comment");
    check(one("Fixed.\n<!-- sce-release-signature 1\nsignature abcdef\n") == "Fixed.", "a comment never closed");
    check(one("a<!-- one -->b<!-- two -->c") == "abc", "comments inside a line");

    // Markdown inside lines
    check(one("a **bold** and *slanted* and _this_ and ~~gone~~ word") == "a bold and slanted and this and gone word", "marks");
    check(one("**Speed**: 2*3, 5 * 3, skate3_deck_viewer, a**b**c") == "Speed: 2*3, 5 * 3, skate3_deck_viewer, abc", "marks that are the writer's own");
    check(one("set `SKATE3_PERF_OFF=10` or `*.dll`") == "set SKATE3_PERF_OFF=10 or *.dll", "code keeps its text");
    check(one("[the page](https://example.com/a_b) <https://x.y> ![picture](https://x.y/p.png) \\*not bold\\*") ==
          "the page (https://example.com/a_b) https://x.y picture *not bold*", "links and escapes");
    check(one("[https://x.y](https://x.y) [unfinished](") == "https://x.y [unfinished](", "a link that is only its address; a broken one");

    // characters: the game's font has no curly quotes or emoji, and draws its logo for U+00AB
    check(one("\xE2\x80\x9Cquoted\xE2\x80\x9D it\xE2\x80\x99s \xE2\x80\x93 done\xE2\x80\xA6 \xC2\xABx\xC2\xBB") == "\"quoted\" it's - done... \"x\"", "typographic characters");
    check(one("go \xF0\x9F\x9A\x80 fast\xE2\x9C\x85 \xE2\x80\x8B\xEF\xBB\xBF\xE2\x80\xAE") == "go  fast", "emoji and invisible marks left out");
    check(one("caf\xC3\xA9 \xC3\xA4") == "caf\xC3\xA9 \xC3\xA4", "accented letters stay");
    check(one("a\x01\x07\x1b[31m\x7f\tb\xC2\x85") == "a[31m b", "control characters");
    check(one("a\xff\xfe\xc3 b\xc0\xaf\xe2\x80") == "a b", "bytes that are not UTF-8");
    check(feed_lines("").empty() && feed_lines("\n\n \n").empty() && feed_lines("<!-- only -->").empty(), "nothing");

    // the caps
    std::string many;
    for (int i = 0; i < 5000; ++i) many += "- line\n";
    check(feed_lines(many).size() == skate3::viewer::host::kFeedLines, "no more lines than the cap");
    check(feed_lines(std::string(100000, 'x')).front().text.size() == skate3::viewer::host::kFeedLineBytes, "a line's cap");
    check(!feed_lines(std::string(100000, '[')).empty() && feed_lines(std::string(100000, '*')).empty(), "a flood of marks");

    // the page: a font of printable ASCII and the letters to U+00FF, every character half its height wide
    assets::AptFontBinding font;
    font.metrics.line_height = 20.f;
    font.metrics.ascent = 15.f;
    for (int c = 0x20; c < 0x100; ++c) {
        if (c >= 0x7f && c < 0xa1) continue;
        font.metrics.glyphs[c] = assets::AptGlyph{8.f, 12.f, 0.f, 0.f, 10.f, 0.f, -12.f};
        font.metrics.character_map[static_cast<std::uint16_t>(c)] = c;
    }
    font.atlas = {1u, 64u, 64u};
    std::vector<render::UiVertex> v;
    std::vector<render::UiBatch> b;
    CeListKit kit(v, b, font, 1280.f);
    SkateFeedPage page;
    const auto draw = [&] { v.clear(); b.clear(); page.render(kit, {}); };
    page.message("skate.Feed needs an internet connection to load the news.");
    draw();
    check(!page.scroll(1) && !v.empty(), "a message does not scroll");
    page.show("v.1", "", feed_lines("- one\n- two"));
    draw();
    check(!page.scroll(1) && !page.scroll(-1), "a short page does not scroll");
    std::string long_notes;
    for (int i = 0; i < 60; ++i) long_notes += "- entry " + std::to_string(i) + "\n";
    page.show("v.2", "You have build 1. Update in the launcher.", feed_lines(long_notes));
    draw();
    check(page.describe() == "v.2 | You have build 1. Update in the launcher. | rows 60 at 0/44", "rows and the furthest down"); // 16 rows fit
    check(page.scroll(1) && page.page(1) && page.describe().ends_with("at 16/44"), "a line, then a page");
    check(page.scroll(1000) && !page.scroll(1) && page.describe().ends_with("at 44/44"), "the end stops");
    draw();
    for (const auto& vertex : v) check(vertex.position[1] >= -1.001f && vertex.position[1] <= 1.001f, "inside the screen");
    // a word wider than the page is broken, not run off it
    page.show("v.3", "", feed_lines(std::string(400, 'w')));
    draw();
    float right = -1.f;
    for (const auto& vertex : v) if (vertex.texture != CeListKit::none) right = std::max(right, vertex.position[0]);
    check(right < 2.f * (640.f + 405.f) / 1280.f - 1.f, "a long word stays on the page");

    std::cout << (failures ? "skate_feed FAILED\n" : "skate_feed ok\n");
    return failures ? 1 : 0;
}
