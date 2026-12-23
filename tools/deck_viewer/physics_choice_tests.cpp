// ==== skate 1 / 2 physics ==== Units for physics_choice.hpp: which set a load runs on, what the menu steps to and says, which demos are
// refused, and that another set's scores have a session of their own in the PB book.
#include "physics_choice.hpp"
#include "../../viewer/examples/pb_book.hpp"
#include <iostream>
#include <stdexcept>

namespace pc = physics_choice;
using skate3::PhysicsSet;
namespace {
unsigned checks{};
void require(bool b, const std::string& message) { ++checks; if (!b) throw std::runtime_error(message); }
}

int main() {
    try {
        constexpr auto s3 = PhysicsSet::skate3, s2 = PhysicsSet::skate2, s1 = PhysicsSet::skate1;
        require(static_cast<int>(s3) == 0 && static_cast<int>(s2) == 1 && static_cast<int>(s1) == 2, "the numbers demos and online messages carry");
        for (const auto set : {s3, s2, s1}) require(skate3::physics_set_from_text(to_text(set)) == set, "a set's word reads back");

        const pc::Here all{{true, true, true}, {true, true, true}}, no_files{{true, true, true}, {true, false, false}},
            only_two{{true, true, true}, {true, true, false}}, not_built{{true, false, false}, {true, true, true}};
        // the row: only what can run, wrapping round; what cannot is said
        require(all.step(s3, 1) == s2 && all.step(s2, 1) == s1 && all.step(s1, 1) == s3 && all.step(s3, -1) == s1, "all three");
        require(only_two.step(s3, 1) == s2 && only_two.step(s2, 1) == s3 && only_two.step(s3, -1) == s2, "Skate 1 has no files: passed over");
        require(no_files.step(s3, 1) == s3 && no_files.step(s3, -1) == s3 && not_built.step(s3, 1) == s3, "nothing else can run: Skate 3 stays");
        require(all.menu_note(PhysicsSet::skate3).empty(), "nothing missing, nothing said");
        require(only_two.menu_note(PhysicsSet::skate3) == "Skate 1 physics need your Skate 1 game files (the launcher's settings)", "one game missing");
        require(no_files.menu_note(PhysicsSet::skate3) == "Skate 2 and Skate 1 physics need your own game files (the launcher's settings)", "both missing");
        require(not_built.menu_note(PhysicsSet::skate3) == "Skate 2 and Skate 1 physics are not in this version yet", "files found, physics not in the build");

        // a copy that is found but damaged: never offered, and its reason is said once with one full stop
        const pc::Here damaged{{true, true, true}, {true, true, true}, {"", "Your copy of Skate 2 is damaged (x).", ""}},
            both_damaged{{true, true, true}, {true, true, true}, {"", "Two is damaged.", "One is damaged."}};
        require(!damaged.can_run(s2) && damaged.step(s3, 1) == s1 && pc::for_load({.own = s2}, damaged) == s3, "a damaged copy: passed over, Skate 3 instead");
        require(damaged.menu_note(s3) == "Your copy of Skate 2 is damaged (x)" && both_damaged.menu_note(s3) == "Two is damaged. One is damaged", "and why");

        require(all.menu_note(s2) == "Easy, Normal and Hardcore skate the same on Skate 2 physics", "the older games have one set of numbers");
        require(only_two.menu_note(s2) == "Easy, Normal and Hardcore skate the same on Skate 2 physics. Skate 1 physics need your Skate 1 game files (the launcher's settings)",
                "and what is missing is still said");

        // a load: a file's own set, Party Play stock, an online game the session's, else the player's choice
        require(pc::for_load({}, all) == s3, "the default is Skate 3");
        require(pc::for_load({.own = s2}, all) == s2, "the player's choice");
        require(pc::for_load({.own = s2}, no_files) == s3 && pc::for_load({.own = s1}, not_built) == s3, "a choice this PC cannot run: Skate 3");
        require(pc::for_load({.party = true, .own = s2}, all) == s3, "Party Play is stock");
        require(pc::for_load({.session = s3, .own = s2}, all) == s3 && pc::for_load({.session = s1, .own = s2}, all) == s1, "online: the session's, whatever the player chose");
        require(pc::for_load({.file = s3, .session = s1, .own = s2}, all) == s3 && pc::for_load({.file = s2, .own = s3}, all) == s2, "a file: its own");

        // a demo's line
        const std::string skate2 = "skate2", skate3_text = "skate3", unknown = "skate4", empty;
        require(pc::file_problem(nullptr, not_built).empty() && pc::file_problem(&skate3_text, not_built).empty(), "no line (every older demo) and skate3 play anywhere");
        require(pc::file_problem(&skate2, all).empty(), "a Skate 2 run plays where Skate 2 is");
        require(pc::file_problem(&skate2, no_files) == "It was skated on Skate 2 physics. Skate 2 physics need your Skate 2 game files (the launcher's settings).", "the missing game is named");
        require(!pc::file_problem(&skate2, not_built).empty() && !pc::file_problem(&unknown, all).empty() && !pc::file_problem(&empty, all).empty(), "not in the build, an unknown name: refused");

        // records: a better score on another set leaves the Skate 3 PB where it is
        require(pc::record_key("party|x|DownTown", s3) == "party|x|DownTown" && pc::record_title("Berm Turn", s3) == "Berm Turn", "a Skate 3 run's session is as it was");
        skate3::viewer::pb::Book book;
        const auto add = [&](PhysicsSet set, std::int64_t score) {
            skate3::viewer::pb::Session session{pc::record_key("party|x|DownTown|round 2", set), pc::record_title("Berm Turn", set), "1-Up", "DownTown.skate", "party", skate3::viewer::pb::Kind::points};
            return book.add(session, "The Legend", score, 0.0, 1, std::nullopt);
        };
        const auto stock = add(s3, 100), two = add(s2, 900), one = add(s1, 800);
        require(book.place(stock) == 1 && book.place(two) == 1 && book.place(one) == 1 && book.ranked("party|x|DownTown|round 2").size() == 1, "each set has its own PB");
        require(pc::record_title("Berm Turn", s2) == "Berm Turn (Skate 2 physics)", "and says which");
        std::cout << "physics choice: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
