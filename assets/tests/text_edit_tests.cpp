// SPDX-License-Identifier: GPL-3.0-only
// assets::TextEdit (text_edit.hpp): the editor behind every typed entry (HOST: TU3 leaves the editing to the console's keyboard).
#include "skate3/assets/text_edit.hpp"

#include <iostream>
#include <string>

namespace {
int g_failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) { ++g_failures; std::cerr << "FAIL " << what << '\n'; }
}
using skate3::assets::TextClipboard;
using skate3::assets::TextEdit;
using skate3::assets::TextKey;
using K = skate3::assets::TextKey::Kind;
TextKey key(K kind, bool shift = false) { return TextKey{kind, 0, shift}; }
void type(TextEdit& e, const std::string& text) { for (const char c : text) e.type(c); }
} // namespace

int main() {
    // Typing: the default set is letters, digits and space; the length limit holds; the caret follows.
    TextEdit e;
    e.max_length = 6;
    type(e, "ab%c 1!23");
    check(e.text() == "abc 12" && e.caret() == 6 && !e.has_selection() && e.display() == "abc 12|", "typing, default set, limit");
    check(!e.type('x') && e.text() == "abc 12", "full: nothing typed");

    // An owner's set (TU3's ALL_VALID_ALPHANUMERIC_CHARACTERS holds punctuation); ASCII only.
    TextEdit code;
    code.max_length = 32;
    code.valid_characters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789',.?!@#$*()\"/_ -";
    type(code, "Zo%Mb^ie~_!");
    check(code.text() == "ZoMbie_!", "owner set");
    check(!code.type('\0') && !code.type('\n') && !code.type(U'\u00e9') && !code.type(U'\U0001f600'), "control / non-ASCII refused");

    // Caret: Home / End / Left / Right; typing and Backspace / Delete act at the caret.
    TextEdit c;
    c.set("zombie");
    check(c.caret() == 6 && c.display() == "zombie|", "set: caret after the text");
    check(c.apply(key(K::home)) && c.caret() == 0 && c.display() == "|zombie", "home");
    check(!c.apply(key(K::home)) && !c.apply(key(K::left)) && !c.apply(key(K::backspace)), "nothing left of the start");
    check(c.apply(key(K::right)) && c.apply(key(K::right)) && c.caret() == 2, "right");
    check(c.type('X') && c.text() == "zoXmbie" && c.caret() == 3 && c.display() == "zoX|mbie", "typed at the caret");
    check(c.apply(key(K::backspace)) && c.text() == "zombie" && c.caret() == 2, "backspace at the caret");
    check(c.apply(key(K::del)) && c.text() == "zobie" && c.caret() == 2, "delete at the caret");
    check(c.apply(key(K::end)) && c.caret() == 5 && !c.apply(key(K::end)) && !c.apply(key(K::right)) && !c.apply(key(K::del)), "end");

    // Selection: Ctrl+A, Shift+arrows / Home / End; typing, Backspace and Delete replace it; a plain arrow leaves it.
    TextEdit s;
    s.set("zombie");
    check(s.apply(key(K::select_all)) && s.has_selection() && s.selected() == "zombie" && s.display() == "[zombie]", "select all");
    check(!s.apply(key(K::select_all)), "select all twice: no change");
    check(s.type('m') && s.text() == "m" && s.caret() == 1 && !s.has_selection(), "typing replaces the selection");
    s.set("zombie");
    s.apply(key(K::select_all));
    check(s.apply(key(K::backspace)) && s.text().empty() && s.display() == "|", "backspace clears the selection");
    s.set("zombie");
    s.apply(key(K::home));
    check(s.apply(key(K::right, true)) && s.apply(key(K::right, true)) && s.selected() == "zo" && s.display() == "[zo]mbie", "shift+right");
    check(s.apply(key(K::del)) && s.text() == "mbie" && s.caret() == 0, "delete removes the selection");
    check(s.apply(key(K::end, true)) && s.selected() == "mbie" && s.apply(key(K::left, true)) && s.selected() == "mbi", "shift+end, shift+left");
    check(s.apply(key(K::left)) && !s.has_selection() && s.caret() == 0, "left leaves the selection at its start");
    check(s.apply(key(K::end)) && s.apply(key(K::home, true)) && s.selected() == "mbie" && s.apply(key(K::right)) && s.caret() == 4 && !s.has_selection(),
          "shift+home, right leaves the selection at its end");

    // Clipboard: copy / cut need a selection; paste keeps the accepted characters, as many as fit, over the selection.
    std::string board = "old";
    const TextClipboard clip{[&] { return board; }, [&](const std::string& text) { board = text; }};
    TextEdit p;
    p.max_length = 8;
    p.set("zombie");
    check(!p.apply(key(K::copy), clip) && board == "old", "copy without a selection: nothing");
    p.apply(key(K::select_all));
    check(!p.apply(key(K::copy), clip) && board == "zombie" && p.text() == "zombie" && p.has_selection(), "copy");
    check(p.apply(key(K::cut), clip) && board == "zombie" && p.text().empty(), "cut");
    check(p.apply(key(K::paste), clip) && p.text() == "zombie" && p.caret() == 6, "paste");
    board = "mc\r\nfly!";
    check(p.apply(key(K::paste), clip) && p.text() == "zombiemc" && p.caret() == 8, "paste: accepted characters, up to the limit");
    check(!p.apply(key(K::paste), clip) && p.text() == "zombiemc", "paste into a full text: nothing");
    p.apply(key(K::select_all));
    check(p.apply(key(K::paste), clip) && p.text() == "mcfly" && !p.has_selection(), "paste over the selection");
    board = "\r\n%%";
    p.apply(key(K::select_all));
    check(!p.apply(key(K::paste), clip) && p.text() == "mcfly" && p.has_selection(), "paste with nothing accepted keeps the selection");
    check(!p.apply(key(K::paste)) && !p.apply(key(K::copy)) && p.apply(key(K::cut)) && p.text().empty(), "no clipboard: paste / copy nothing, cut still deletes");

    // set() cuts to the limit; display() of an empty text is the caret alone.
    TextEdit t;
    t.max_length = 4;
    t.set("abcdefgh");
    check(t.text() == "abcd" && t.caret() == 4, "set cut to the limit");
    t.set("");
    check(t.display() == "|", "empty: the caret alone");

    // An owner's letters past ASCII (the online chat): one character each to the limit, the caret and the clipboard.
    TextEdit l;
    l.max_length = 5;
    l.valid_letters = U"\u00e4\u00f6";
    check(l.type('y') && l.type(U'\u00f6') && l.type('t') && l.type(U'\u00e4') && !l.type(U'\u00e5') && l.text() == "y\xC3\xB6t\xC3\xA4" && l.caret() == 6, "letters typed");
    check(l.apply(key(K::left)) && l.caret() == 4 && l.apply(key(K::left)) && l.apply(key(K::left)) && l.caret() == 1 && l.display() == "y|\xC3\xB6t\xC3\xA4",
          "left over whole letters");
    check(l.apply(key(K::right, true)) && l.selected() == "\xC3\xB6" && l.apply(key(K::del)) && l.text() == "yt\xC3\xA4" && l.caret() == 1, "a letter selected and deleted");
    check(l.apply(key(K::end)) && l.apply(key(K::backspace)) && l.text() == "yt" && l.caret() == 2, "backspace takes a whole letter");
    board = "\xC3\xA4\xC3\xA5\xD1\x8F\xF0\x9F\x98\x80\xC3\xB6\xC3\xB6\xC3\xB6";
    check(l.apply(key(K::paste), clip) && l.text() == "yt\xC3\xA4\xC3\xB6\xC3\xB6" && l.caret() == 8, "paste: the letters taken, up to the limit in characters");
    check(!l.type('x') && !l.type(U'\u00e4'), "five characters: full");
    l.set("\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4\xC3\xA4");
    check(l.text().size() == 10, "set cut to the limit in characters");

    if (g_failures) { std::cerr << g_failures << " text_edit test(s) failed\n"; return 1; }
    std::cout << "text_edit tests passed\n";
    return 0;
}
