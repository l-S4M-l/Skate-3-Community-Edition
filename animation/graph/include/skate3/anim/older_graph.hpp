#pragma once
// ==== skate 1 / 2 physics ==== HOST: Skate 3's graph with an older game's states on the board (research/SKATE2_PHYSICS.md section 1).
// Everything below the OnBoard state is the older game's, read from the player's own copy; the bails stay Skate 3's, and so do getting
// off and on the board and walking without `off_board` (Skate 1). The time without input is counted where the older game counts it.
// Works for the ActionGraph and the MotionGraph.
#include "skate3/anim/state_graph.hpp"

namespace skate3::anim::graph {

// Throws GraphError when either file has no OnBoard state.
StateGraph with_older_on_board(const StateGraph& stock, const StateGraph& older, bool off_board = false);

} // namespace skate3::anim::graph
