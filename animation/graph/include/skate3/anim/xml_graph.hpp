#pragma once
// ==== skate 1 / 2 physics ==== The authored XML form of a state graph. Skate 1 ships its graphs only like this
// (data/state/*.xml, read by its Parser::Parse 82FED2F8); Skate 3 ships both forms, which is what this reader is checked against
// (tests/xml_graph_tests.cpp: both graphs, element for element).
#include "skate3/anim/state_graph.hpp"

#include <functional>
#include <optional>
#include <string>

namespace skate3::anim::graph {

// The text of a file below data/state ("MotionGraphIncludes/Brake.xml", forward slashes); nothing when the copy has none.
using ReadGraphText = std::function<std::optional<std::string>(const std::string& name)>;

// The graph `name` with every <include filename=... PARAM=...> put in place ($PARAM$ becomes its text, below the include too). An
// include the copy does not have is empty: Skate 3's own graph names a debug file it does not ship. Throws GraphError.
StateGraph graph_from_xml(const std::string& name, const ReadGraphText& read);

// Both graphs before with_older_on_board(stock, older) puts Skate 1's OnBoard state into Skate 3's graph. Skate 3's loses its ways off
// the board, its hold on the world, and the trick flag it keeps up for a whole flip; in Skate 1's what only changed its name since gets
// Skate 3's. Throws GraphError when Skate 3's has no OnBoard state.
void prepare_skate1(StateGraph& stock, StateGraph& older);

// Skate 2's MotionGraph as its last update (1.02) has it compiled in: standing with B held he steps in eight directions round him (the disc
// has two that nothing asks for), and he turns on the spot from a twentieth of OB_Steer on. The clips are the disc's. All else on foot is
// the same in both (research/SKATE2_PHYSICS.md). Throws GraphError when the graph has no standing state with those two steps.
void update_skate2(StateGraph& motion);

} // namespace skate3::anim::graph
