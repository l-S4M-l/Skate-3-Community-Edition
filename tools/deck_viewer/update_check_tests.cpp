// SPDX-License-Identifier: GPL-3.0-only
// ==== update check ==== update_check.hpp: the release list as GitHub gives it, this build against it, the row's version text.
#include "update_check.hpp"

#include <iostream>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::cerr << "FAIL " << what << '\n'; ++failures; }
}
} // namespace

int main() {
    using namespace update_check;
    check(build_in("Playtest build 671478") == "671478", "build in a name");
    check(build_in("build:671478").empty() && build_in("build 67147").empty() && build_in("rebuild").empty(), "no build number");
    check(build_in("notes\nbuild  997639\nmore") == "997639", "build in notes");
    // newest first by published_at; drafts and pre-releases left out; a build from the notes when the name has none
    const auto releases = parse_releases(R"([
        {"tag_name":"V.0.3.2","name":"Community Edition 0.3.2 build 280748","body":"","draft":false,"prerelease":false,"published_at":"2026-12-15T10:00:00Z"},
        {"tag_name":"V.0.3.5","name":"next","body":"","draft":true,"prerelease":false,"published_at":"2026-12-20T10:00:00Z"},
        {"tag_name":"V.0.3.4","name":"Community Edition 0.3.4","body":"Signed: build 671478","draft":false,"prerelease":false,"published_at":"2026-12-18T10:00:00Z",
         "assets":[{"name":"launcher.exe"},{"name":"sce-release-671478.sig"}]},
        {"tag_name":"beta","name":"build 111111","body":"","draft":false,"prerelease":true,"published_at":"2026-12-19T10:00:00Z"}])");
    check(releases.size() == 2 && releases[0].tag == "V.0.3.4" && releases[0].build == "671478" && releases[1].build == "280748", "release list");
    check(decide(releases, "671478").status == Status::current && decide(releases, "671478").installed_tag == "V.0.3.4", "current");
    const auto old = decide(releases, "280748");
    check(old.status == Status::update && old.latest.tag == "V.0.3.4" && old.installed_tag == "V.0.3.2", "older release");
    check(decide(releases, "123456").status == Status::unknown && decide(releases, "dev").status == Status::unknown, "not a release");
    check(decide({}, "671478").status == Status::none, "no releases");
    // a newest release whose .sig is not up yet is told, never offered (the launcher would refuse it); one signed in its notes is
    auto unsigned_newest = releases;
    unsigned_newest.front().is_signed = false;
    check(decide(unsigned_newest, "280748").status == Status::not_signed && decide(unsigned_newest, "dev").status == Status::not_signed &&
          decide(unsigned_newest, "671478").status == Status::current, "not signed yet");
    check(parse_releases(R"([{"tag_name":"V.1","name":"build 700000","body":"<!-- sce-release-signature 1\nbuild 700000 -->"}])").front().is_signed, "signed in the notes");
    check(version_text("671478", "V.0.3.4") == "Version V.0.3.4 (build 671478)" && version_text("123456", "") == "Version: build 123456" &&
          version_text("dev", "") == "Version: development build", "version text");
    // ==== skate.Feed ==== the newest release's notes, kept and read back; only a player on an older release counts as older
    const auto noted = parse_releases(R"([
        {"tag_name":"v.0.5.1","name":"build 552564","body":"**One**\r\n- two\n","published_at":"2026-12-23T07:57:50Z"},
        {"tag_name":"v.0.5.0","name":"build 563566","body":"old","published_at":"2026-12-22T18:56:27Z"},
        {"tag_name":"v.0.4.1","name":"no number","body":"","published_at":"2026-12-20T21:05:23Z"}])");
    const auto feed = feed_of(noted);
    check(feed.tag == "v.0.5.1" && feed.notes == "**One**\r\n- two\n" && feed.older == std::vector<std::string>{"563566"}, "the newest release's notes");
    const auto kept = read_feed(write_feed(feed));
    check(kept && kept->tag == feed.tag && kept->published == feed.published && kept->notes == feed.notes && kept->older == feed.older, "kept and read back");
    check(!read_feed("") && !read_feed("something else\na\nb\nc\nd") && !read_feed("skate-feed 1\nv.1\n"), "not a kept copy");
    check(is_older(feed, "563566") && !is_older(feed, "552564") && !is_older(feed, "111111") && !is_older(feed, "dev") && !is_older(feed, ""), "older build");
    check(date_text(feed.published) == "23 December 2026" && date_text("2026-01-05") == "5 January 2026" && date_text("2026-13-05").empty() &&
          date_text("").empty() && date_text("yesterday!").empty(), "date");
    bool threw = false;
    try { (void)parse_releases("not json"); } catch (const std::exception&) { threw = true; }
    check(threw, "a broken answer throws");
    std::cout << (failures ? "update_check FAILED\n" : "update_check ok\n");
    return failures ? 1 : 0;
}
