// ==== skate 1 / 2 physics ==== see xml_graph.hpp
#include "skate3/anim/xml_graph.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace skate3::anim::graph {
namespace {

constexpr int kMaxDepth = 32; // the games nest three deep; this only stops a file that includes itself

// atof narrowed to float for text that is a number, else 0 ("360Flip" is a name).
std::uint32_t number(std::string_view text) {
    if (text.starts_with('+')) text.remove_prefix(1);
    double value = 0.0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    const std::string_view rest(end, static_cast<std::size_t>(text.data() + text.size() - end));
    return error == std::errc{} && (rest.empty() || rest == "f") ? std::bit_cast<std::uint32_t>(static_cast<float>(value)) : 0u;
}

struct Reader {
    const ReadGraphText& read;
    StateGraph out;

    [[noreturn]] static void fail(const std::string& file, const std::string& what) { throw GraphError("graph " + file + ": " + what); }

    void file(std::string name, const std::vector<GraphAttribute>& parameters, std::optional<std::size_t> parent, int depth) {
        std::ranges::replace(name, '\\', '/');
        if (depth > kMaxDepth) fail(name, "includes nest too deep");
        const auto raw = read(name);
        if (!raw) {
            if (!parent) fail(name, "not found");
            return;
        }
        parse(name, parameters.size() > 1 ? replaced(name, *raw, parameters) : *raw, parent, depth);
    }

    static std::string replaced(const std::string& name, std::string_view text, const std::vector<GraphAttribute>& parameters) {
        std::string result;
        for (;;) {
            const auto begin = text.find('$');
            result += text.substr(0, begin);
            if (begin == text.npos) return result;
            const auto end = text.find('$', begin + 1);
            if (end == text.npos) fail(name, "a $ without its end");
            const auto key = text.substr(begin + 1, end - begin - 1);
            const auto at = std::ranges::find(parameters, key, &GraphAttribute::name);
            if (at == parameters.end()) fail(name, "no value for $" + std::string(key) + "$");
            result += at->text;
            text.remove_prefix(end + 1);
        }
    }

    void parse(const std::string& name, std::string_view text, std::optional<std::size_t> parent, int depth) {
        std::vector<std::pair<std::string, std::size_t>> open; // tag, element (an include's children are its parent's)
        const auto here = [&] { return open.empty() ? parent : std::optional(open.back().second); };
        while (true) {
            const auto begin = text.find('<');
            if (begin == text.npos) return; // Skate 1's wipeout.xml leaves a tag open
            text.remove_prefix(begin);
            if (text.starts_with("<!--") || text.starts_with("<?")) {
                const std::string_view close = text[1] == '!' ? "-->" : "?>";
                const auto end = text.find(close);
                if (end == text.npos) fail(name, "a comment without its end");
                text.remove_prefix(end + close.size());
                continue;
            }
            const bool closing = text.starts_with("</");
            text.remove_prefix(closing ? 2 : 1);
            const std::string tag(word(text));
            if (tag.empty()) fail(name, "a tag without a name");
            std::vector<GraphAttribute> attributes;
            for (skip(text); !text.empty() && text.front() != '>' && text.front() != '/'; skip(text)) attributes.push_back(attribute(name, text));
            const bool leaf = text.starts_with('/');
            if (leaf) text.remove_prefix(1);
            if (!text.starts_with('>')) fail(name, "a tag without its end");
            text.remove_prefix(1);
            if (closing) {
                const auto at = std::find_if(open.rbegin(), open.rend(), [&](const auto& o) { return o.first == tag; });
                if (at == open.rend()) fail(name, "</" + tag + "> closes nothing");
                open.erase(std::next(at).base(), open.end());
            } else if (tag == "include") {
                const auto to = here();
                if (!to) fail(name, "an include outside the graph");
                const auto target = std::ranges::find(attributes, std::string_view("filename"), &GraphAttribute::name);
                if (target == attributes.end()) fail(name, "an include without a filename");
                file(target->text, attributes, to, depth + 1);
                if (!leaf) open.emplace_back(tag, *to);
            } else {
                const auto to = here();
                if (!to && !out.elements.empty()) fail(name, "more than one root");
                const auto id = out.elements.size();
                out.elements.push_back({id, tag, std::move(attributes), {}});
                if (to) out.elements[*to].children.push_back(id);
                if (!leaf) open.emplace_back(tag, id);
            }
        }
    }

    static void skip(std::string_view& text) { text.remove_prefix(std::min(text.find_first_not_of(" \t\r\n"), text.size())); }
    static std::string_view word(std::string_view& text) {
        const auto result = text.substr(0, text.find_first_of(" \t\r\n=/><\""));
        text.remove_prefix(result.size());
        return result;
    }
    static GraphAttribute attribute(const std::string& name, std::string_view& text) {
        GraphAttribute a;
        a.name = word(text);
        skip(text);
        if (a.name.empty() || !text.starts_with('=')) fail(name, "an attribute without a value");
        text.remove_prefix(1);
        skip(text);
        const auto end = text.starts_with('"') ? text.find('"', 1) : text.npos;
        if (end == text.npos) fail(name, "an attribute without quotes");
        a.text = text.substr(1, end - 1);
        text.remove_prefix(end + 1);
        a.float_bits = number(a.text);
        a.boolean_byte = a.text == "true";
        return a;
    }
};

} // namespace

StateGraph graph_from_xml(const std::string& name, const ReadGraphText& read) {
    Reader reader{read, {}};
    reader.file(name, {}, std::nullopt, 0);
    if (reader.out.elements.empty()) Reader::fail(name, "empty");
    return std::move(reader.out);
}

void prepare_skate1(StateGraph& stock, StateGraph& older) {
    const auto text = [](GraphElement& e, std::string_view key) -> std::string* {
        const auto at = std::ranges::find(e.attributes, key, &GraphAttribute::name);
        return at == e.attributes.end() ? nullptr : &at->text;
    };
    const auto is = [&](GraphElement& e, std::string_view key, std::initializer_list<std::string_view> values) {
        const auto* t = text(e, key);
        return t && std::ranges::find(values, std::string_view(*t).substr(0, key == "target" ? t->find('.') : t->npos)) != values.end();
    };
    const auto board = std::ranges::find_if(stock.elements, [&](GraphElement& e) { return e.tag == "state" && is(e, "name", {"OnBoard"}); });
    if (board == stock.elements.end()) throw GraphError("a graph has no OnBoard state");
    const auto walk = [&](const auto& self, std::size_t id) -> void {
        std::erase_if(stock.elements[id].children, [&](std::size_t c) {
            auto& e = stock.elements[c];
            return e.tag == "transition" ? is(e, "target", {"Dismount", "OffBoard"})
                                         : e.tag == "behaviour" && (is(e, "name", {"IsDoingTrick"}) || is(e, "attr", {"OB_Dismount", "OB_Toggle", "GrabWorld"}));
        });
        for (const auto c : stock.elements[id].children) self(self, c);
    };
    walk(walk, static_cast<std::size_t>(board - stock.elements.begin()));
    // What still leads from his feet into board states Skate 1 has not. Nothing reaches these two any more, and the game switches a
    // transition without a target off (82C16FF0).
    for (auto& e : stock.elements)
        std::erase_if(e.children, [&](std::size_t c) {
            auto& t = stock.elements[c];
            const auto* to = t.tag == "transition" ? text(t, "target") : nullptr;
            return to && (*to == "OnBoard.InAir.TransToOffBoardAir" || *to == "OnBoard.LandingOnBoard");
        });
    // The state of a fall stays Skate 3's; how fast its pose follows the body is written in Skate 1's.
    const auto fall = [&](StateGraph& g) {
        return std::ranges::find_if(g.elements, [&](GraphElement& e) { return e.tag == "behaviour" && is(e, "name", {"Wipeout"}); });
    };
    if (const auto to = fall(stock), from = fall(older); to != stock.elements.end() && from != older.elements.end())
        std::ranges::copy_if(from->attributes, std::back_inserter(to->attributes), [](const GraphAttribute& a) { return a.name.starts_with("blend"); });
    for (auto& e : older.elements) {
        if (e.tag != "behaviour") continue;
        if (auto* name = text(e, "name"); name && *name == "EndPumping") *name = "DisallowPumping"; // 827F15F0, S3 82BAC640
        if (auto* clip = text(e, "anim")) {
            if (*clip == "B_ANTIC_OUT2") *clip = "B_ANTIC_OUT";
            if (*clip == "B_N_ANTIC_OUT2") *clip = "B_N_ANTIC_OUT";
            if (*clip == "S_GR_DSMNT_CHRIST_BS_0_MED_OUT") *clip = "S_GR_DSMNT_CHRIST_BS_MED_OUT";
        }
    }
}

// ---- Skate 2's last update ----
namespace {
constexpr std::array<std::string_view, 8> kSteps{"StepForward", "StepForwardRight", "StepRight", "StepBackRight", "StepBackward", "StepBackLeft", "StepLeft", "StepForwardLeft"};
// $OTHER$: the same step for a mirrored skater.
constexpr std::string_view kStep = R"(<state name="$STEP$" interruptable="false">
  <expression op="or">
    <expression op="and"><condition name="HasIntent" intent="$STEP$" mask="precond"/><expression op="not"><condition name="IsMirrored"/></expression></expression>
    <expression op="and"><condition name="HasIntent" intent="$OTHER$" mask="precond"/><condition name="IsMirrored"/></expression>
    <condition name="LastState" state="To$STEP$"/>
  </expression>
  <behaviour name="CreateAttribute" attName="OB_TRAJ"/>
  <behaviour name="PlayAnimation" transType="blend" anim="OFB_STEP_BRD_$ANGLE$" time="0.1" playBackSpeed="1.5"/>
  <transition target="Standing"><expression><condition name="WillExpire" inTime="0.1"/></expression></transition>
  <transition target="RunAround"><expression><condition name="HasIntent" intent="OB_SteerMagnitudeHeld"/></expression></transition>
  <transition target="Mount"/>
  <transition target="MovingObject"/>
  <include filename="next"/>
</state>)";
} // namespace

void update_skate2(StateGraph& motion) {
    const auto text = [&](std::size_t id, std::string_view key) -> std::string_view {
        const auto& a = motion.elements[id].attributes;
        const auto at = std::ranges::find(a, key, &GraphAttribute::name);
        return at == a.end() ? std::string_view{} : std::string_view(at->text);
    };
    const auto place = [&](std::size_t parent, std::string_view tag, std::string_view key, std::string_view name) {
        const auto& kids = motion.elements[parent].children;
        const auto at = std::ranges::find_if(kids, [&](std::size_t c) { return motion.elements[c].tag == tag && text(c, key) == name; });
        if (at == kids.end()) throw GraphError("Skate 2's motion graph has no " + std::string(name));
        return at - kids.begin();
    };
    const auto state = [&](std::size_t parent, std::string_view name) { return motion.elements[parent].children[static_cast<std::size_t>(place(parent, "state", "name", name))]; };
    std::size_t idle = 0;
    for (const auto* name : {"OffBoard", "OBGround", "Locomotion", "Idle"}) idle = state(idle, name);
    const auto standing = state(idle, "Standing");

    std::string states, now, next; // the steps; the ways to them from standing, and from a step when it ends
    for (std::size_t i = 0; i < kSteps.size(); ++i) {
        const std::string step(kSteps[i]);
        states += "<include filename=\"step\" STEP=\"" + step + "\" OTHER=\"" + std::string(kSteps[(8 - i) % 8]) + "\" ANGLE=\"" + std::to_string(45 * i) + "\"/>";
        now += "<transition target=\"" + step + "\"/>";
        next += "<transition target=\"" + step + "\"><expression><condition name=\"WillExpire\" inTime=\"0.1\"/></expression></transition>";
    }
    const auto added = graph_from_xml("steps", [&](const std::string& name) -> std::optional<std::string> {
        return name == "step" ? std::string(kStep) : name == "next" ? next : "<steps>" + states + now + "</steps>";
    });
    const auto first = motion.elements.size();
    for (auto e : added.elements) {
        for (auto& c : e.children) c += first;
        motion.elements.push_back(std::move(e));
    }
    const auto all = motion.elements[first].children; // eight states, eight transitions
    const auto replace = [&](std::size_t parent, std::string_view tag, std::string_view key, std::size_t from) {
        const auto at = place(parent, tag, key, "StepForward");
        (void)place(parent, tag, key, "StepBackward");
        auto& kids = motion.elements[parent].children;
        std::erase_if(kids, [&](std::size_t c) { return motion.elements[c].tag == tag && (text(c, key) == "StepForward" || text(c, key) == "StepBackward"); });
        const auto begin = all.begin() + static_cast<std::ptrdiff_t>(from);
        kids.insert(kids.begin() + at, begin, begin + 8);
    };
    replace(idle, "state", "name", 0);
    replace(standing, "transition", "target", 8);

    const auto turns = [&](const auto& self, std::size_t id) -> void {
        if (motion.elements[id].tag == "condition" && text(id, "intent") == "OB_Steer")
            for (auto& a : motion.elements[id].attributes)
                if (a.text == "0.2" || a.text == "-0.2") a = {a.name, a.text[0] == '-' ? "-0.05" : "0.05", std::bit_cast<std::uint32_t>(a.text[0] == '-' ? -0.05f : 0.05f), 0};
        for (const auto c : motion.elements[id].children) self(self, c);
    };
    turns(turns, standing);
}

} // namespace skate3::anim::graph
