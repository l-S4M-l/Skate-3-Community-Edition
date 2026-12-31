// ==== Free Play characters ==== marquee_skater.hpp against the game's own files: every Free Play roster recipe
// (private/menu/freeplay-roster.txt) built from data/content/marquee.big. Each part gets its own native bank (none falls back to the
// default skater's slot maps or the approximate shading), the composed skin covers every vertex, the board is the recipe's own,
// seven bodies with normalised weights. Args: <game data folder (big/, content/)> <repo root (private/character-native-programs.json)>.
#include "marquee_skater.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace host = skate3::viewer::host;
namespace assets = skate3::assets;

namespace {
unsigned checks = 0;
void require(bool ok, const std::string& what) { ++checks; if (!ok) throw std::runtime_error(what); }

// ==== Skate 1 / 2 pros ==== each of theirs that is set up here: whole, every part on its own native bank, every joint of the head's on
// the head, a Skate 1 pro on Skate 3's joints with a cap drawn as a cap, his own board. Returns how many were built.
std::size_t foreign_pros(const assets::BigArchive& skate3, const assets::CasBankContext& banks) {
    const auto binds = host::skate3_marquee_binds(skate3);
    std::size_t built_pros = 0;
    for (const auto& pro : assets::foreign_pros()) {
        if (!assets::foreign_pro_available(pro)) continue;
        const std::string who(pro.recipe);
        const bool skate1 = pro.game() == assets::CosmeticSource::skate1;
        const auto built = host::build_marquee_skater(*assets::foreign_marquee(pro.game()), who, banks, "marquee", &skate3);
        std::string notes;
        for (const auto& n : built.notes) notes += " | " + n;
        require(built.notes.empty(), who + ": every part read with its own native bank" + notes);
        const auto& skin = *built.model.skin;
        require(skin.joints.size() == built.model.vertices.size(), who + ": a skin on every vertex");
        std::set<std::string> banked, slots;
        for (const auto& m : built.maps) if (m.kind == 4) banked.insert(m.material);
        for (const auto& m : built.model.materials) {
            require(slots.insert(m.name).second, who + ": two parts called " + m.name);
            require(banked.contains(m.name) && m.albedo > 0, who + ": " + m.name + " has its own native bank and a base colour");
            require(m.name.find("Hair") == std::string::npos || m.alpha_mode == 1, who + ": " + m.name + " is cut out");
        }
        float low = 9.f, high = -9.f;
        for (const auto& v : built.model.vertices) low = std::min(low, v.position[1]), high = std::max(high, v.position[1]);
        require(low > -.05f && low < .05f && high > 1.6f && high < 1.95f, who + ": a whole person, " + std::to_string(low) + " to " + std::to_string(high) + " m");
        for (std::size_t j = 0; j < skin.joint_names.size(); ++j) {
            auto name = skin.joint_names[j];
            require(name.find("Hair") == std::string::npos || skin.joint_parents[j] >= 0, who + ": " + name + " hangs on nothing");
            for (auto& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (skate1) require(binds.contains(name) && binds.at(name) == skin.inverse_bind[j], who + ": " + name + " is not Skate 3's joint");
            // a Skate 2 pro's body too, his face aside: the Replay Editor's Skater row puts a recorded ride on another skater by joint name alone
            // (measured: within 8 mm and 6 degrees, on a few fingers and toes)
            bool face = false;
            std::string top = name;
            for (auto at = static_cast<std::int32_t>(j); at >= 0; at = skin.joint_parents[static_cast<std::size_t>(at)]) {
                top = skin.joint_names[static_cast<std::size_t>(at)];
                for (auto& c : top) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                face = face || top == "HEAD";
            }
            if (!skate1 && !face && top == "HIPS" && binds.contains(name)) // (some keep their face joints as roots)
                for (std::size_t k = 0; k < 16; ++k) require(std::abs(binds.at(name)[k] - skin.inverse_bind[j][k]) < .1f, who + ": " + name + " is bound where Skate 3's is");
        }
        require(built.board.empty() == (who == "s1_big_black"), who + ": his own board (Skate 1's Big Black has none)");
        if (!built.board.empty()) {
            const auto board = host::marquee_board_model(built.board, built.board_albedo, {1.f, 1.f, 1.f, 1.f});
            require(board.skin && board.skin->joint_names.size() == 7 && board.materials.front().name == "Retail_SkateBoard", who + ": the board on seven bodies");
        }
        if (who == "s1_ip_joel" || who == "s1_colin_mckay") require(slots.contains("Retail_Hat") && slots.contains("Retail_Hair"), who + ": the cap is a cap, not hair");
        if (who == "s1_mike_carroll") require(slots.contains("Retail_Leg") && slots.contains("Retail_Leg_1"), who + ": the clothes and the arms of his outfit");
        std::cout << who << ": " << built.parts << " parts, " << skin.joint_names.size() << " joints, " << built.model.cloth.size() << " of cloth\n";
        ++built_pros;
    }
    return built_pros;
}
}

int main(int argc, char** argv) {
    try {
        if (argc < 3) throw std::runtime_error("usage: skate3_marquee_skater_tests <game data> <repo root>");
        const std::filesystem::path data = argv[1], repo = argv[2];
        const assets::BigArchive marquee(data / "content/marquee.big");
        const auto banks = assets::load_cas_bank_context(data, repo / "private");
        if (argc > 3 && std::string(argv[3]) == "--foreign") { // ==== Skate 1 / 2 pros ====
            assets::set_cas_game_data(data / "big");
            assets::set_cas_createacharacter(data / "content/createacharacter.big"); // (their cloth: cas_sources)
            const auto n = foreign_pros(marquee, *banks);
            if (!n) { std::cout << "SKIP no Skate 2 or Skate 1 set up (SKATE2_DATA / SKATE1_DATA)\n"; return 77; }
            std::cout << "PASS " << checks << " checks, " << n << " Skate 1 / 2 pros\n";
            return 0;
        }
        std::vector<std::string> recipes;
        {
            std::ifstream roster(repo / "private/menu/freeplay-roster.txt");
            for (std::string line; std::getline(roster, line);) {
                const auto a = line.find('|'), b = line.find('|', a + 1);
                if (a != std::string::npos && b != std::string::npos) recipes.push_back(line.substr(a + 1, b - a - 1));
            }
        }
        require(recipes.size() >= 41, "the Free Play roster lists every skater (" + std::to_string(recipes.size()) + ")");
        const std::array<float, 4> settings{1.f, 1.f, 1.f, 1.f}; // the board's physics settings are copied through untouched
        std::size_t boards = 0;
        for (const auto& recipe : recipes) {
            const auto built = host::build_marquee_skater(marquee, recipe, *banks);
            std::string notes;
            for (const auto& n : built.notes) notes += " | " + n;
            require(built.notes.empty(), recipe + ": every part read with its own native bank" + notes);
            require(built.parts > 0 && built.model.skin && built.model.skin->joints.size() == built.model.vertices.size(), recipe + ": a skin on every vertex");
            std::set<std::string> banked;
            for (const auto& m : built.maps) if (m.kind == 4) banked.insert(m.material);
            for (const auto& m : built.model.materials) require(banked.contains(m.name), recipe + ": " + m.name + " has its own native bank");
            for (const auto& m : built.model.materials) require(m.albedo > 0, recipe + ": " + m.name + " has a base colour (never white)");
            if (built.board.empty()) continue;
            const auto board = host::marquee_board_model(built.board, built.board_albedo, settings);
            ++boards;
            require(board.skin && board.skin->joint_names.size() == 7 && board.board_rig && board.rigid_bodies.size() == board.vertices.size(),
                    recipe + ": the board on seven bodies");
            for (const auto& w : board.skin->weights) require(std::abs(w[0] + w[1] + w[2] + w[3] - 1.f) < 1e-3f, recipe + ": board weights normalised");
            require(board.board_rig->settings == settings, recipe + ": board physics settings passed through");
            for (const auto& m : board.materials) require(banked.contains(m.name), recipe + ": board " + m.name + " has its own native bank");
            // a written board reads back as the weighted board the viewer loads
            const auto path = std::filesystem::temp_directory_path() / ("skate3_marquee_board_test_" + recipe + ".s3skater");
            host::save_marquee_board(board, path);
            const auto back = assets::load_skater_model(path);
            std::filesystem::remove(path);
            require(back.vertices.size() == board.vertices.size() && back.skin && back.skin->weights.size() == board.vertices.size() && back.board_rig,
                    recipe + ": S3SKTR09 round trip");
        }
        require(boards >= 35, "most roster skaters carry their own board (" + std::to_string(boards) + ")");
        // Benny Fairfax (playtest 654014 report): his own trousers and shoes, his own deck with all seven board bones
        const auto benny = host::build_marquee_skater(marquee, "benny_fairfax", *banks);
        std::set<std::string> slots;
        for (const auto& m : benny.model.materials) slots.insert(m.name);
        for (const char* s : {"Retail_Pants", "Retail_Feet", "Retail_Rostral", "Retail_Hair", "Retail_Torso"}) require(slots.contains(s), std::string("benny: ") + s);
        require(benny.board.size() == 1 && benny.board.front().model.skin && benny.board.front().model.skin->joint_names.size() == 7, "benny: a seven-bone deck");
        std::cout << "PASS " << checks << " marquee skater checks (" << recipes.size() << " recipes, " << boards << " boards)\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
