// ==== chat box ==== the online chat box (viewer/examples/chat_box.hpp): rows broken to the box, sending, the history's cap, the fade.
#include "chat_box.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace skate3;
using skate3::viewer::host::ChatBox;
using skate3::viewer::host::CeListKit;

static int failures = 0;
static void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::cout << "FAIL " << what << '\n'; }
}

int main() {
    // a font of printable ASCII and the letters to U+00FF, every character 10 units wide at the chat's size
    assets::AptFontBinding font;
    font.metrics.line_height = ChatBox::kSize;
    font.metrics.ascent = 15.f;
    for (int c = 0x20; c < 0x100; ++c) {
        if (c >= 0x7f && c < 0xc0) continue;
        font.metrics.glyphs[c] = assets::AptGlyph{8.f, 12.f, 0.f, 0.f, 10.f, 0.f, -12.f};
        font.metrics.character_map[static_cast<std::uint16_t>(c)] = c;
    }
    font.atlas = {1u, 64u, 64u};
    std::vector<render::UiVertex> v;
    std::vector<render::UiBatch> b;
    CeListKit kit(v, b, font, 1280.f);

    const auto rows = ChatBox::wrap(kit, "aaaa bbbb cccc", 95.f);
    check(rows == std::vector<std::string>{"aaaa bbbb", "cccc"}, "broken at the space before the row is full");
    const auto long_word = ChatBox::wrap(kit, "Ann: " + std::string(25, 'x'), 100.f);
    check(long_word.size() == 3 && long_word[0] == "Ann: xxxxx" && long_word[1] == std::string(10, 'x') && long_word[2] == std::string(10, 'x'),
          "a word wider than a row goes on from the name's row, broken where each row ends");
    check(ChatBox::wrap(kit, "", 100.f).size() == 1, "an empty line is one row");
    check(ChatBox::wrap(kit, "Ann: hi" + std::string(150, ' ') + "Bob: bye", 160.f) == std::vector<std::string>{"Ann: hi Bob: bye"}, "a run of spaces is one: no row of its own after it");
    std::string letters;
    for (int i = 0; i < 25; ++i) letters += "\xC3\xA4";
    const auto letter_rows = ChatBox::wrap(kit, "Ann: " + letters, 100.f);
    check(letter_rows.size() == 3 && letter_rows[0] == "Ann: " + letters.substr(0, 10) && letter_rows[1] == letters.substr(0, 20) && letter_rows[2] == letters.substr(0, 20),
          "a word of letters past ASCII breaks between them");

    ChatBox chat;
    std::vector<std::string> sent;
    chat.send = [&](const std::string& line) { sent.push_back(line); };
    chat.type('x');
    check(!chat.is_open() && sent.empty(), "closed: nothing typed");
    chat.open();
    for (char c : std::string("  hi there  ")) chat.type(c);
    chat.type('\n');
    chat.accept();
    check(!chat.is_open() && sent == std::vector<std::string>{"hi there"}, "Enter sends the line without its ends' spaces");
    chat.open();
    chat.type(' ');
    chat.accept();
    check(sent.size() == 1, "a blank line only closes");
    chat.open();
    chat.type(U'\u00e4');
    chat.accept();
    check(sent.size() == 1, "no letter past ASCII before the host names them");
    chat.letters(U"\u00e4\u00f6");
    chat.open();
    for (char32_t c : std::u32string(U"y\u00f6t\u00e4\u00e5")) chat.type(c);
    chat.accept();
    check(sent.size() == 2 && sent.back() == "y\xC3\xB6t\xC3\xA4", "the named letters are sent as UTF-8");
    chat.open();
    for (int i = 0; i < 230; ++i) { chat.type(i % 2 ? U'\u00f6' : U'\u00e4'); if (i % 50 == 0) chat.render(kit, false); }
    chat.key({assets::TextKey::Kind::select_all});
    chat.type('x');
    chat.render(kit, false);
    chat.key({assets::TextKey::Kind::paste}, {[&] { return letters; }, {}});
    chat.render(kit, false);
    chat.accept();
    check(sent.size() == 3 && sent.back() == "x" + letters, "a line wider than the box, replaced and pasted into");
    v.clear();
    b.clear();

    for (int i = 0; i < 250; ++i) chat.add("Ann", "line " + std::to_string(i), 0, false);
    check(chat.lines() == ChatBox::kHistory && chat.describe().find("line 249") != std::string::npos && chat.describe().find("line 49]") == std::string::npos,
          "the history keeps the newest 200 lines");

    chat.render(kit, true);
    check(!v.empty(), "new lines show over the HUD");
    v.clear();
    b.clear();
    chat.update(ChatBox::kShown + 1.0);
    chat.render(kit, true);
    check(v.empty(), "closed, old lines are gone from the screen");
    chat.open();
    chat.render(kit, false);
    check(!v.empty(), "open, the history shows (with the HUD off too)");

    ChatBox long_line; // a line of two rows: the second stands further in, so it is not taken for another player's
    long_line.add("Ann", std::string(static_cast<std::size_t>(ChatBox::kWidth / 10.f) - 10, 'x') + " Bob: bye", 0, false);
    v.clear();
    b.clear();
    long_line.render(kit, true);
    render::UiVertex second, in; // where the second row begins, and ten units further in
    kit.to_clip(0.f, ChatBox::kTop + ChatBox::kPad + ChatBox::kRow, second);
    kit.to_clip(10.f, 0.f, in);
    float left[2]{9.f, 9.f};
    for (const auto& corner : v) {
        float& edge = left[corner.position[1] >= second.position[1] ? 1 : 0];
        edge = std::min(edge, corner.position[0]);
    }
    check(left[1] < 9.f && left[1] - left[0] > in.position[0] - second.position[0], "a line's further rows are set in");

    check(ChatBox::name_colour(-1)[2] == 1.f && ChatBox::name_colour(0)[0] > .9f, "colours: a slot's own, light blue for no slot");
    if (failures) { std::cout << failures << " failure(s)\n"; return 1; }
    std::cout << "chat box units: ok\n";
    return 0;
}
