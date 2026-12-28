// ==== skate 1 / 2 physics ==== The XML graph reader (xml_graph.hpp). Synthetic cases always; with Skate 3's files, which hold each
// graph as XML and compiled, both graphs must come out the same element for element.
// Usage: skate3_anim_xml_graph_tests [ASSET_ROOT]
#include "skate3/anim/xml_graph.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>

using namespace skate3::anim::graph;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}

StateGraph read(std::map<std::string, std::string> files) {
    return graph_from_xml("a.xml", [&](const std::string& name) -> std::optional<std::string> {
        const auto at = files.find(name);
        return at == files.end() ? std::nullopt : std::optional(at->second);
    });
}
bool throws(std::map<std::string, std::string> files) {
    try {
        (void)read(std::move(files));
        return false;
    } catch (const GraphError&) {
        return true;
    }
}

void synthetic() {
    const auto g = read({{"a.xml", "<!-- <state> --><state name=\"A\">\r\n\t<include filename=\"inc\\b.xml\" X=\"One\" Y=\"0.5\"/>\n"
                                   "<include filename=\"none.xml\"/><state name=\"C\" active=\"false\" v=\"360Flip\"/></state>"},
                         {"inc/b.xml", "<behaviour name=\"$X$_$X$\" time=\"$Y$\" on=\"true\"/><include filename=\"inc/c.xml\" Z=\"$X$\"></include>"},
                         {"inc/c.xml", "<state name = \"$Z$\"><hook name=\"open\"></state>"}});
    check(g.elements.size() == 5, "five elements");
    check(g.elements[0].children == std::vector<std::size_t>{1, 2, 4}, "an include's elements are its parent's children, in order");
    check(g.elements[1].attributes == std::vector<GraphAttribute>{{"name", "One_One", 0, 0}, {"time", "0.5", std::bit_cast<std::uint32_t>(0.5f), 0}, {"on", "true", 0, 1}},
          "parameters, numbers and true");
    check(g.elements[2].attributes[0].text == "One" && g.elements[2].children.size() == 1, "a parameter passed on; a tag left open ends with its parent");
    check(g.elements[4].attributes[2].float_bits == 0, "a name that starts with digits is no number");

    check(throws({}), "no such graph");
    check(throws({{"a.xml", ""}}), "an empty graph");
    check(throws({{"a.xml", "<state name=\"A\"/><state name=\"B\"/>"}}), "two roots");
    check(throws({{"a.xml", "<state name=\"A\"></hook>"}}), "a close without its open");
    check(throws({{"a.xml", "<state name=\"A"}}), "a cut-off attribute");
    check(throws({{"a.xml", "<state name"}}), "a cut-off tag");
    check(throws({{"a.xml", "<!-- x"}}), "a cut-off comment");
    check(throws({{"a.xml", "<s><include filename=\"b.xml\" P=\"1\"/></s>"}, {"b.xml", "<h n=\"$Q$\"/>"}}), "a parameter nobody gives");
    check(throws({{"a.xml", "<s><include filename=\"a.xml\"/></s>"}}), "a file that includes itself");
}

void skate1() {
    auto stock = read({{"a.xml", "<state name=\"OnBoard\"><behaviour name=\"AttachIntent\" attr=\"OB_Toggle\"/><behaviour name=\"IsDoingTrick\"/>"
                                 "<state name=\"Air\"><transition target=\"Dismount.Jump\"/><transition target=\"BoardDismount.Into\"/></state>"
                                 "<behaviour name=\"Wipeout\"/></state>"}});
    auto older = read({{"a.xml", "<state name=\"OnBoard\"><behaviour name=\"IsDoingTrick\"/><behaviour name=\"EndPumping\"/>"
                                 "<behaviour name=\"PlayAnimation\" anim=\"B_ANTIC_OUT2\"/><transition target=\"Dismount.Into\"/>"
                                 "<behaviour name=\"Wipeout\" cycle=\"true\" blendLean=\"0.075\"/></state>"}});
    prepare_skate1(stock, older);
    check(stock.elements[0].children == std::vector<std::size_t>{3, 6} && stock.elements[3].children == std::vector<std::size_t>{5}, "Skate 3's ways off the board are gone");
    check(older.elements[0].children.size() == 5, "all of Skate 1's own stays");
    check(stock.elements[6].attributes.size() == 2 && stock.elements[6].attributes[1].float_bits == std::bit_cast<std::uint32_t>(0.075f), "the pose of a fall follows as fast as Skate 1's");
    check(older.elements[2].attributes[0].text == "DisallowPumping" && older.elements[3].attributes[1].text == "B_ANTIC_OUT", "under the names Skate 3 uses");
}

// Skate 2's last update in the disc's graph: eight steps in place of two, and earlier turns.
void skate2() {
    const std::string turn = "<state name=\"Still\"><expression><condition name=\"HasIntent\" intent=\"OB_Steer\" lessEqual=\"0.2\"/><condition name=\"HasIntent\" intent=\"OB_Steer\" "
                             "greaterEqual=\"-0.2\"/><condition name=\"Time\" greater=\"0.2\"/></expression></state>";
    const std::string before = "<state name=\"Root\"><state name=\"OffBoard\"><state name=\"OBGround\"><state name=\"Mount\"/><state name=\"Locomotion\"><state name=\"RunAround\"/>"
                               "<state name=\"MovingObject\"/><state name=\"Idle\"><state name=\"Standing\">" + turn;
    const std::string after = "<transition target=\"RunAround\"/></state><state name=\"StepForward\"/><state name=\"StepBackward\"/><state name=\"ToStepForward\"/></state></state></state></state></state>";
    auto g = read({{"a.xml", before + "<transition target=\"StepForward\"/><transition target=\"StepBackward\"/>" + after}});
    update_skate2(g);
    const auto text = [&](std::size_t id, std::string_view key) {
        for (const auto& a : g.elements[id].attributes) if (a.name == key) return a.text;
        return std::string();
    };
    const auto names = [&](std::size_t id, std::string_view key) {
        std::string out;
        for (const auto c : g.elements[id].children) if (const auto name = text(c, key); !name.empty()) out += name + " ";
        return out;
    };
    const std::string steps = "StepForward StepForwardRight StepRight StepBackRight StepBackward StepBackLeft StepLeft StepForwardLeft ";
    const auto idle = static_cast<std::size_t>(std::ranges::find_if(g.elements, [](const GraphElement& e) { return !e.attributes.empty() && e.attributes[0].text == "Idle"; }) - g.elements.begin());
    const auto standing = g.elements[idle].children[0], right = g.elements[idle].children[3];
    check(names(idle, "name") == "Standing " + steps + "ToStepForward ", "eight steps where the two were");
    check(names(standing, "target") == steps + "RunAround ", "and a way to each");
    check(names(right, "target") == "Standing RunAround Mount MovingObject " + steps, "from each to the next");
    const auto clip = g.elements[right].children[2];
    check(text(clip, "anim") == "OFB_STEP_BRD_90" && g.elements[clip].attributes.back().float_bits == std::bit_cast<std::uint32_t>(1.5f), "right is a quarter turn, at the update's pace");
    const auto either = g.elements[right].children[0];
    const auto intent = [&](std::size_t n) { return text(g.elements[g.elements[either].children[n]].children[0], "intent"); };
    check(intent(0) == "StepRight" && intent(1) == "StepLeft", "a mirrored skater steps with the other side's clip");
    const auto& turns = g.elements[g.elements[g.elements[standing].children[0]].children[0]].children;
    check(text(turns[0], "lessEqual") == "0.05" && text(turns[1], "greaterEqual") == "-0.05" && g.elements[turns[1]].attributes[2].float_bits == std::bit_cast<std::uint32_t>(-0.05f)
          && text(turns[2], "greater") == "0.2", "he turns from a twentieth of the stick on");
    auto other = read({{"a.xml", before + after}});
    bool refused = false;
    try { update_skate2(other); } catch (const GraphError&) { refused = true; }
    check(refused, "a graph without the two steps is no Skate 2 graph");
}

void stock(const std::filesystem::path& state) {
    for (const char* name : {"ActionGraph_OnBoard", "MotionGraph_OnBoard"}) {
        const auto xml = graph_from_xml(std::string(name) + ".xml", [&](const std::string& file) -> std::optional<std::string> {
            std::ifstream in(state / file, std::ios::binary);
            if (!in) return std::nullopt;
            return std::string(std::istreambuf_iterator<char>(in), {});
        });
        const auto compiled = StateGraph::load(state / (std::string(name) + ".stategraph"));
        bool same = xml.elements.size() == compiled.elements.size();
        for (std::size_t i = 0; same && i < xml.elements.size(); ++i) {
            const auto &a = xml.elements[i], &b = compiled.elements[i];
            same = a.tag == b.tag && a.attributes == b.attributes && a.children == b.children;
        }
        check(same, name);
        std::printf("%s: %zu elements from XML, %zu compiled\n", name, xml.elements.size(), compiled.elements.size());
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        synthetic();
        skate1();
        skate2();
        const auto state = argc > 1 ? std::filesystem::path(argv[1]) / "private/stock/data/state" : std::filesystem::path{};
        if (std::filesystem::exists(state / "MotionGraph_OnBoard.xml") && std::filesystem::exists(state / "MotionGraph_OnBoard.stategraph")) stock(state);
        else std::printf("no Skate 3 graphs here: synthetic cases only\n");
    } catch (const std::exception& e) {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
    std::printf(failures ? "xml graph: %d failures\n" : "xml graph: ok\n", failures);
    return failures ? 1 : 0;
}
