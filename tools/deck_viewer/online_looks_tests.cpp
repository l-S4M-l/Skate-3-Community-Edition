// The looks on their way to the puppets (online_looks.hpp Board): a swap made in the background lands some frames after it began, and what its
// player did meanwhile stays (research/ONLINE.md "The skater swap in the background").
#include "online_looks.hpp"

#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAILED: %s\n", what); }
}
online_looks::Slot& taken(online_looks::Board& board, std::size_t k, std::uint64_t user, std::uint64_t serial) { // as main.cpp takes a recipe up
    auto& slot = board.slot(k);
    slot.user = user;
    slot.serial = serial;
    slot.settled = false;
    slot.since = 10.0;
    return slot;
}
}

int main() {
    {
        online_looks::Board board;
        board.reset(3, "own");
        taken(board, 1, 7, 100);
        check(!board.swapping(1) && board.swapping().empty(), "nothing on its way at first");
        board.swap_begun({{1, 7, 100, "marquee:a", true}});
        check(board.swapping(1) && !board.swapping(0) && !board.swapping(2), "only the puppet of the swap waits for it");
        check(board.slot(1).shown == "own" && !board.visible(1, 11.0), "until it lands the puppet holds its old skater and is not drawn");
        const auto landed = board.swap_landed(true);
        check(landed.size() == 1 && landed[0].puppet == 1 && board.swapping().empty(), "it lands once");
        check(board.slot(1).shown == "marquee:a" && board.slot(1).own_board && board.visible(1, 11.0), "then the puppet shows it and is drawn");
        check(board.swap_landed(true).empty(), "nothing lands a second time");
    }
    { // the player left and another took the puppet while the swap ran
        online_looks::Board board;
        board.reset(1, "own");
        taken(board, 0, 7, 100);
        board.swap_begun({{0, 7, 100, "marquee:a", std::nullopt}});
        auto& slot = board.slot(0);
        slot.user = 8, slot.serial = 0, slot.settled = true, slot.since = 20.0;
        (void)board.swap_landed(true);
        check(slot.shown == "marquee:a", "the puppet is known to show the skater of the one who left");
        check(slot.user == 8 && slot.serial == 0 && !slot.own_board && !board.visible(0, 21.0) && board.visible(0, 23.5), "the new player's look is still awaited");
    }
    { // the same player's next recipe came in while the swap ran
        online_looks::Board board;
        board.reset(1, "own");
        taken(board, 0, 7, 100);
        board.swap_begun({{0, 7, 100, "marquee:a", false}});
        taken(board, 0, 7, 101);
        (void)board.swap_landed(true);
        check(board.slot(0).shown == "marquee:a" && !board.slot(0).settled && board.slot(0).serial == 101, "the newer recipe is still being built");
    }
    { // the scene could not take it
        online_looks::Board board;
        board.reset(1, "own");
        taken(board, 0, 7, 100);
        board.swap_begun({{0, 7, 100, "marquee:a", true}});
        (void)board.swap_landed(false);
        check(board.slot(0).shown == "own" && !board.slot(0).own_board && board.slot(0).settled, "a swap that failed leaves the puppet as it was, drawn");
    }
    { // another scene
        online_looks::Board board;
        board.reset(1, "own");
        taken(board, 0, 7, 100);
        board.swap_begun({{0, 7, 100, "marquee:a", true}});
        board.reset(1, "own");
        check(board.swapping().empty() && board.swap_landed(true).empty() && board.slot(0).shown == "own", "a scene's swap ends with it");
    }
    { // the Replay Editor: what a player wore at the playhead
        online_looks::WornLog log;
        check(!log.at(0, 50), "nobody was on the puppet");
        log.put({10, 0, 7, 1, "a", {}});
        log.put({20, 1, 8, 2, "b", {}});
        log.put({100, 0, 7, 3, "a", {}});
        log.put({200, 0, 9, 4, "c", {}});
        check(log.at(0, 5)->look_serial == 1 && log.at(0, 99)->look_serial == 1, "the first outfit up to the change");
        check(log.at(0, 100)->look_serial == 3 && log.at(0, 199)->look_serial == 3, "the next one from the tick of the change");
        check(log.at(0, 5000)->user_id == 9 && log.at(1, 5000)->user_id == 8, "another player on the puppet, and the other puppet's own");
        for (std::uint64_t k = 0; k < 300; ++k) log.put({300 + k, 0, 9, 10 + k, "c", {}});
        check(log.at(0, 0) && log.at(0, 1000)->look_serial == 309, "it keeps the newest");
    }
    std::printf(failures ? "%d check(s) failed\n" : "online looks: all checks passed\n", failures);
    return failures ? 1 : 0;
}
