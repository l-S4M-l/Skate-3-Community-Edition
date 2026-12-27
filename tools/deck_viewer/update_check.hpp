// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== update check ==== (user 2026-12-19: "check updates in the game replace sign in/out of ea nation display the version number as the
// subtext, if there is a update ask the user if they want to update with skate 3s yes/no modal then if they say yes restart and load back
// into the game") HOST. The Options tab's Check for Updates row asks GitHub for the Community Edition's releases, the list the launcher
// reads (launcher/backend/updater.py RELEASES_URL), and tells the newest from this game's build (the playtest number the launcher's
// --build-id gives it). Yes hands the update to the launcher (launcher.exe --update-and-play <pid>: it waits for this game to close,
// downloads and checks the signed files, puts them in place and starts the game again, which comes back where the player was).
#include <skate3/replay/studio/json.hpp>

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "winhttp.lib")

namespace update_check {

inline constexpr const wchar_t* kHost = L"api.github.com";
inline constexpr const wchar_t* kPath = L"/repos/driifty/Skate-3-Community-Edition/releases?per_page=20"; // updater.py RELEASES_URL

struct Release { std::string tag, build, published; bool is_signed = false; std::string notes; }; // is_signed: the launcher can install it (updater.py Release.signed)

// A release's build number: "build NNNNNN" in its name, else in its notes (updater.py parse_releases).
inline std::string build_in(std::string_view text) {
    for (std::size_t at = 0; (at = text.find("build", at)) != std::string_view::npos; at += 5) {
        std::size_t i = at + 5, digits = 0;
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i == at + 5) continue; // "build" then at least one space
        while (i + digits < text.size() && std::isdigit(static_cast<unsigned char>(text[i + digits]))) ++digits;
        if (digits == 6) return std::string(text.substr(i, 6));
    }
    return {};
}

// The published releases in the API's answer (a JSON list), newest first; drafts and pre-releases left out. Throws on a document
// that is not JSON.
inline std::vector<Release> parse_releases(std::string_view text) {
    namespace json = skate3::replay::studio::json;
    const auto doc = json::parse(text);
    std::vector<Release> out;
    if (!doc.is_array()) return out;
    for (const auto& item : doc.a) {
        if (!item.is_object() || item.boolean("draft", false) || item.boolean("prerelease", false)) continue;
        auto build = build_in(item.string("name"));
        if (build.empty()) build = build_in(item.string("body"));
        bool is_signed = item.string("body").find("sce-release-signature 1") != std::string::npos;
        if (const auto* assets = item.get("assets"))
            for (const auto& asset : assets->a) is_signed = is_signed || asset.string("name").ends_with(".sig");
        out.push_back({item.string("tag_name"), std::move(build), item.string("published_at"), is_signed, item.string("body")});
    }
    std::stable_sort(out.begin(), out.end(), [](const Release& a, const Release& b) { return a.published > b.published; });
    return out;
}

enum class Status { none, current, update, unknown, not_signed };
struct Outcome { Status status = Status::none; Release latest; std::string installed_tag; }; // installed_tag: this build's release ("" none)

// This build (its playtest number; "" / "dev": not a release) against the list: current when it is the newest's, update when it is an
// older release's, unknown when it is none of them (a playtest or dev build: the newest is offered anyway, as the launcher's Check now),
// not_signed when the newest is another one that the launcher would refuse (its .sig goes up after it).
inline Outcome decide(const std::vector<Release>& releases, const std::string& build) {
    Outcome o;
    if (releases.empty()) return o;
    o.latest = releases.front();
    const auto mine = std::find_if(releases.begin(), releases.end(), [&](const Release& r) { return !build.empty() && r.build == build; });
    if (mine != releases.end()) o.installed_tag = mine->tag;
    o.status = mine == releases.begin() ? Status::current : !o.latest.is_signed ? Status::not_signed
             : mine != releases.end() ? Status::update : Status::unknown;
    return o;
}

// ==== skate.Feed ==== the newest release as the page shows it and keeps it for a start with no internet, and the older releases'
// build numbers (a player on one of them is told; a build of nobody's release is not)
struct Feed { std::string tag, published, notes; std::vector<std::string> older; };
inline Feed feed_of(const std::vector<Release>& releases) { // newest first, not empty
    Feed feed{releases.front().tag, releases.front().published, releases.front().notes.substr(0, 64000), {}};
    for (std::size_t i = 1; i < releases.size(); ++i)
        if (!releases[i].build.empty() && releases[i].build != releases.front().build) feed.older.push_back(releases[i].build);
    return feed;
}
inline bool is_older(const Feed& feed, const std::string& build) { return std::find(feed.older.begin(), feed.older.end(), build) != feed.older.end(); }
// The kept copy: a header line, the tag, the date, the older builds, then the notes as they are.
inline std::string write_feed(const Feed& feed) {
    std::string out = "skate-feed 1\n" + feed.tag + "\n" + feed.published + "\n";
    for (const auto& build : feed.older) out += build + " ";
    return out + "\n" + feed.notes;
}
inline std::optional<Feed> read_feed(std::string_view text) {
    std::string_view lines[4];
    for (auto& line : lines) {
        const auto end = text.find('\n');
        if (end == std::string_view::npos) return std::nullopt;
        line = text.substr(0, end);
        text.remove_prefix(end + 1);
    }
    if (lines[0] != "skate-feed 1") return std::nullopt;
    Feed feed{std::string(lines[1]), std::string(lines[2]), std::string(text.substr(0, 64000)), {}};
    for (std::size_t at = 0, end; (end = lines[3].find(' ', at)) != std::string_view::npos; at = end + 1) feed.older.emplace_back(lines[3].substr(at, end - at));
    return feed;
}
// "2026-12-23T07:57:50Z" as "23 December 2026"; "" when it is not a date.
inline std::string date_text(std::string_view published) {
    static constexpr const char* months[12]{"January", "February", "March", "April", "May", "June",
                                            "July", "August", "September", "October", "November", "December"};
    if (published.size() < 10 || published[4] != '-' || published[7] != '-') return {};
    for (const int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (!std::isdigit(static_cast<unsigned char>(published[static_cast<std::size_t>(i)]))) return {};
    const auto two = [&](std::size_t at) { return (published[at] - '0') * 10 + published[at + 1] - '0'; };
    const int month = two(5), day = two(8);
    if (month < 1 || month > 12 || day < 1 || day > 31) return {};
    return std::to_string(day) + " " + months[month - 1] + " " + std::string(published.substr(0, 4));
}

// The row's helper text: "Version V.0.3.4 (build 671478)" when this build is a release, else its build number.
inline std::string version_text(const std::string& build, const std::string& tag) {
    if (build.empty() || build == "dev") return "Version: development build";
    return tag.empty() ? "Version: build " + build : "Version " + tag + " (build " + build + ")";
}

// A page's text over HTTPS, through WinHTTP (the system's proxy settings; nothing of the player's is sent). `site`: its name in the
// errors. Throws std::runtime_error saying why it could not be read. Blocks: run it on a worker.
inline std::string https_get(const wchar_t* host, const wchar_t* path, const wchar_t* headers, const std::string& site, std::size_t most = 8u << 20) {
    struct Handle { HINTERNET h = nullptr; ~Handle() { if (h) WinHttpCloseHandle(h); } };
    const auto fail = [](const std::string& what) { throw std::runtime_error(what + " (error " + std::to_string(GetLastError()) + ")"); };
    Handle session{WinHttpOpen(L"Skate3CE-Game", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.h) fail("no internet connection");
    WinHttpSetTimeouts(session.h, 5000, 5000, 8000, 8000);
    Handle connection{WinHttpConnect(session.h, host, INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!connection.h) fail(site + " could not be reached");
    Handle request{WinHttpOpenRequest(connection.h, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!request.h) fail(site + " could not be reached");
    DWORD packed = WINHTTP_DECOMPRESSION_FLAG_ALL;
    WinHttpSetOption(request.h, WINHTTP_OPTION_DECOMPRESSION, &packed, sizeof(packed)); // (a tenth of the bytes; refused: they come unpacked)
    if (!WinHttpSendRequest(request.h, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request.h, nullptr))
        fail(site + " could not be reached");
    DWORD code = 0, size = sizeof(code);
    WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
    if (code != 200)
        throw std::runtime_error(site + " answered " + std::to_string(code) + (code == 403 || code == 429 ? ": its limit is reached for now" : ""));
    std::string body;
    for (DWORD available = 0; WinHttpQueryDataAvailable(request.h, &available) && available;) {
        std::string chunk(available, '\0');
        DWORD got = 0;
        if (!WinHttpReadData(request.h, chunk.data(), available, &got)) fail("the answer broke off");
        body.append(chunk.data(), got);
        if (body.size() > most) throw std::runtime_error("the answer is too large");
    }
    return body;
}
// The API's answer: the release list's JSON text.
inline std::string fetch_releases() { return https_get(kHost, kPath, L"Accept: application/vnd.github+json\r\n", "GitHub"); }

} // namespace update_check
