// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// One line of typed text with a caret and a selection: the editing behind every typed entry of the port (the cheat code, a
// park's name, the team / teammate names, the new career's names). HOST: TU3 pushes the keyboard state 46, which shows the
// console's keyboard and leaves the editing to it; this is what a PC keyboard gets instead. The host queues the keys with the
// system's key repeat (viewer Win32Window::consume_text_keys) and feeds them to apply(); the owner shows display().
// New typed entries use this through assets::TextEntryPopup (pause_submenus.hpp), not their own key handling.
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace skate3::assets {

// A typed key, in the order typed.
struct TextKey {
    enum class Kind : std::uint8_t { character, backspace, del, left, right, home, end, select_all, copy, cut, paste };
    Kind kind = Kind::character;
    char32_t character = 0; // Kind::character
    bool shift = false; // left / right / home / end: the selection grows from where it started
};

// Where copy / cut put the selection and what paste reads (the host's clipboard). An unset half does nothing.
struct TextClipboard {
    std::function<std::string()> get;
    std::function<void(const std::string&)> set;
};

class TextEdit {
public:
    std::size_t max_length = 16;
    std::string valid_characters; // the characters taken; empty = letters, digits and space
    // Letters past ASCII also taken (U+0080..U+07FF; none unless the owner sets them: the online chat). The text is UTF-8: the
    // caret and the selection are byte offsets between whole characters, and with letters set max_length counts characters.
    std::u32string valid_letters;

    // Where the character after / before the one at `at` starts.
    static std::size_t next(std::string_view text, std::size_t at) {
        if (at < text.size()) ++at;
        while (at < text.size() && continues(text[at])) ++at;
        return at;
    }
    static std::size_t previous(std::string_view text, std::size_t at) {
        if (at > 0) --at;
        while (at > 0 && continues(text[at])) --at;
        return at;
    }

    const std::string& text() const { return text_; }
    std::size_t caret() const { return caret_; }
    bool has_selection() const { return anchor_ != caret_; }
    std::size_t selection_begin() const { return std::min(anchor_, caret_); }
    std::size_t selection_end() const { return std::max(anchor_, caret_); }
    std::string selected() const { return text_.substr(selection_begin(), selection_end() - selection_begin()); }

    // The text to start from, as given (cut to max_length): the caret after it, nothing selected.
    void set(std::string_view text) {
        text_.assign(first(text, max_length));
        caret_ = anchor_ = text_.size();
    }
    // Printable ASCII (the names and codes are byte strings) of the owner's set, then the owner's letters.
    bool accepts(char32_t c) const {
        if (c > 0x7f && c < 0x800) return valid_letters.find(c) != std::u32string::npos;
        if (c < 0x20 || c > 0x7e) return false;
        return valid_characters.empty() ? std::isalnum(static_cast<int>(c)) || c == U' ' : valid_characters.find(static_cast<char>(c)) != std::string::npos;
    }
    // Every function below returns whether the text, the caret or the selection changed.
    bool type(char32_t c) { return accepts(c) && insert_accepted(encoded(c)); }
    // A paste: the accepted characters of `text` (so a line break or an odd character is dropped), as many as fit.
    bool insert(std::string_view text) {
        std::string taken;
        for (std::size_t at = 0, end; at < text.size(); at = end) {
            end = next(text, at);
            const char32_t c = decoded(text.substr(at, end - at));
            if (accepts(c)) taken += encoded(c);
        }
        return insert_accepted(taken);
    }
    bool backspace() {
        if (has_selection()) return erase_selection();
        if (caret_ == 0) return false;
        const std::size_t begin = previous(text_, caret_);
        text_.erase(begin, caret_ - begin);
        caret_ = anchor_ = begin;
        return true;
    }
    bool del() {
        if (has_selection()) return erase_selection();
        if (caret_ >= text_.size()) return false;
        text_.erase(caret_, next(text_, caret_) - caret_);
        return true;
    }
    bool move_to(std::size_t position, bool select) {
        position = std::min(position, text_.size());
        const bool changed = position != caret_ || (!select && anchor_ != position);
        caret_ = position;
        if (!select) anchor_ = position;
        return changed;
    }
    bool select_all() {
        const bool changed = anchor_ != 0 || caret_ != text_.size();
        anchor_ = 0;
        caret_ = text_.size();
        return changed;
    }
    bool apply(const TextKey& key, const TextClipboard& clipboard = {}) {
        using K = TextKey::Kind;
        switch (key.kind) {
        case K::character: return type(key.character);
        case K::backspace: return backspace();
        case K::del: return del();
        // An arrow without Shift leaves a selection at its near end, as an edit box does.
        case K::left: return move_to(!key.shift && has_selection() ? selection_begin() : previous(text_, caret_), key.shift);
        case K::right: return move_to(!key.shift && has_selection() ? selection_end() : next(text_, caret_), key.shift);
        case K::home: return move_to(0, key.shift);
        case K::end: return move_to(text_.size(), key.shift);
        case K::select_all: return select_all();
        case K::copy:
        case K::cut:
            if (!has_selection()) return false; // nothing selected: nothing copied
            if (clipboard.set) clipboard.set(selected());
            return key.kind == K::cut && erase_selection();
        case K::paste: return clipboard.get && insert(clipboard.get());
        }
        return false;
    }
    // The text as shown: the caret as '|' where the next character goes, or the selection between '[' and ']' (none of the
    // three is a character the game's keyboard accepts, so they cannot be mistaken for typed text).
    std::string display() const {
        std::string shown = text_;
        if (has_selection()) {
            shown.insert(selection_end(), 1, ']');
            shown.insert(selection_begin(), 1, '[');
        } else {
            shown.insert(caret_, 1, '|');
        }
        return shown;
    }

private:
    static bool continues(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; } // a UTF-8 character's later byte
    static std::string encoded(char32_t c) { // up to U+07FF, as accepts() takes them
        if (c < 0x80) return std::string(1, static_cast<char>(c));
        return {static_cast<char>(0xC0 | (c >> 6)), static_cast<char>(0x80 | (c & 0x3F))};
    }
    static char32_t decoded(std::string_view c) { // one character's bytes; 0 (never accepted) past U+07FF or not UTF-8
        const auto lead = static_cast<unsigned char>(c[0]);
        if (c.size() == 1) return lead < 0x80 ? lead : 0;
        return c.size() == 2 && (lead & 0xE0) == 0xC0 ? static_cast<char32_t>(((lead & 0x1F) << 6) | (static_cast<unsigned char>(c[1]) & 0x3F)) : 0;
    }
    std::size_t length(std::string_view text) const {
        return valid_letters.empty() ? text.size() : static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](char c) { return !continues(c); }));
    }
    std::string_view first(std::string_view text, std::size_t count) const { // its first `count` characters, as length() counts them
        if (valid_letters.empty()) return text.substr(0, count);
        std::size_t end = 0;
        for (; count > 0 && end < text.size(); --count) end = next(text, end);
        return text.substr(0, end);
    }
    bool erase_selection() {
        const std::size_t begin = selection_begin();
        text_.erase(begin, selection_end() - begin);
        caret_ = anchor_ = begin;
        return true;
    }
    bool insert_accepted(std::string_view taken) {
        if (taken.empty()) return false;
        const std::size_t kept = length(text_) - length(std::string_view(text_).substr(selection_begin(), selection_end() - selection_begin()));
        if (kept >= max_length) return false; // full, and nothing selected to replace
        if (has_selection()) erase_selection();
        taken = first(taken, max_length - kept);
        text_.insert(caret_, taken);
        caret_ = anchor_ = caret_ + taken.size();
        return true;
    }

    std::string text_;
    std::size_t caret_ = 0, anchor_ = 0; // the selection is between the two
};

} // namespace skate3::assets
