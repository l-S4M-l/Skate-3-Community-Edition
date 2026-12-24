// ==== skate 1 / 2 physics ==== The XML graph reader (xml_graph.hpp). Synthetic cases always; with Skate 3's files, which hold each
// graph as XML and compiled, both graphs must come out the same element for element.
// Usage: skate3_anim_xml_graph_tests [ASSET_ROOT]
#include "skate3/anim/xml_graph.hpp"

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
