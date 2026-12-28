// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== fast compile ==== (research/SHADER_LEAN.md 36) A map shader without the blocks its specialisation constants switch off. The driver
// is handed 4.3 MB for every set and reads, lowers and drops what the constants turn off itself, at 2 to 5 times the cost of the
// part that stays. This follows the constants through the whole-number and yes / no values (sparse conditional constant propagation), then
// writes the reachable blocks alone, their instructions word for word; the constants stay specialisation constants.
// 32-bit scalars only: a value it cannot follow is "anything" and its branch keeps both sides.
#include <cstdint>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace skate3::render {

inline std::vector<std::uint32_t> trim_spirv(std::span<const std::uint32_t> in, std::span<const std::pair<std::uint32_t, std::uint32_t>> constants) {
    enum Op : std::uint32_t {
        op_name = 5, op_type_first = 19, op_type_bool = 20, op_type_int = 21, op_type_last = 39, op_true = 41, op_false = 42, op_constant = 43, op_null = 46,
        op_spec_true = 48, op_spec_false = 49, op_spec_constant = 50, op_spec_op = 52, op_function = 54, op_decorate = 71, op_copy = 83, op_bitcast = 124,
        op_iadd = 128, op_isub = 130, op_imul = 132, op_logical_equal = 164, op_logical_not_equal, op_logical_or, op_logical_and, op_logical_not, op_select,
        op_iequal, op_inot_equal, op_ugreater, op_sgreater, op_ugreater_equal, op_sgreater_equal, op_uless, op_sless, op_uless_equal, op_sless_equal,
        op_shift_right = 194, op_shift_right_signed, op_shift_left, op_or, op_xor, op_and, op_not, op_phi = 245, op_loop_merge, op_selection_merge, op_label,
        op_branch, op_branch_conditional, op_switch, op_decorate_id = 332};
    constexpr std::uint32_t spec_id_decoration = 1;
    const std::vector<std::uint32_t> unchanged(in.begin(), in.end());
    if (in.size() < 5 || in[0] != 0x07230203u) return unchanged;
    const std::uint32_t bound = in[3];
    enum State : std::uint8_t {unknown, known, anything};
    struct Value { State state; std::uint32_t is; };
    const Value any{anything, 0};
    std::vector<Value> values(bound, any);
    std::vector<std::uint8_t> type(bound); // 1 a type, 2 a yes / no or 32-bit whole number
    const auto of = [&](std::uint32_t id) { return values[id]; };

    struct Block { std::uint32_t label, first, merge = 0, last = 0, end = 0; bool live = false; std::vector<std::uint32_t> follow{}; };
    std::vector<Block> blocks;
    std::vector<std::uint32_t> block_of(bound, ~0u);

    const auto fold = [&](std::uint32_t op, const std::uint32_t* a, std::uint32_t count) -> Value {
        const Value x = of(a[0]), y = count > 1 ? of(a[1]) : Value{known, 0};
        const auto yes = [](bool b) { return Value{known, b ? 1u : 0u}; };
        // one side settles it
        if ((op == op_and || op == op_logical_and || op == op_imul) && ((x.state == known && !x.is) || (y.state == known && !y.is))) return yes(false);
        if (op == op_logical_or && ((x.state == known && x.is) || (y.state == known && y.is))) return yes(true);
        if (op == op_select) {
            const Value chosen = y, other = of(a[2]);
            if (x.state == known) return x.is ? chosen : other;
            if (x.state == unknown || chosen.state == unknown || other.state == unknown) return Value{unknown, 0};
            return chosen.state == known && other.state == known && chosen.is == other.is ? chosen : any; // (either way the same)
        }
        if (x.state == unknown || y.state == unknown) return Value{unknown, 0};
        if (x.state == anything || y.state == anything) return any;
        const auto p = static_cast<std::int32_t>(x.is), q = static_cast<std::int32_t>(y.is);
        switch (op) {
        case op_copy: case op_bitcast: return x;
        case op_iadd: return {known, x.is + y.is};
        case op_isub: return {known, x.is - y.is};
        case op_imul: return {known, x.is * y.is};
        case op_and: case op_logical_and: return {known, x.is & y.is};
        case op_or: case op_logical_or: return {known, x.is | y.is};
        case op_xor: return {known, x.is ^ y.is};
        case op_not: return {known, ~x.is};
        case op_logical_not: return yes(!x.is);
        case op_shift_right: return y.is < 32 ? Value{known, x.is >> y.is} : any;
        case op_shift_left: return y.is < 32 ? Value{known, x.is << y.is} : any;
        case op_shift_right_signed: return y.is < 32 ? Value{known, static_cast<std::uint32_t>(p >> y.is)} : any;
        case op_iequal: case op_logical_equal: return yes(x.is == y.is);
        case op_inot_equal: case op_logical_not_equal: return yes(x.is != y.is);
        case op_ugreater: return yes(x.is > y.is);
        case op_ugreater_equal: return yes(x.is >= y.is);
        case op_uless: return yes(x.is < y.is);
        case op_uless_equal: return yes(x.is <= y.is);
        case op_sgreater: return yes(p > q);
        case op_sgreater_equal: return yes(p >= q);
        case op_sless: return yes(p < q);
        case op_sless_equal: return yes(p <= q);
        default: return any;
        }
    };
    const auto followed = [](std::uint32_t op) {
        return op == op_copy || op == op_bitcast || op == op_iadd || op == op_isub || op == op_imul || (op >= op_logical_equal && op <= op_sless_equal) ||
               (op >= op_shift_right && op <= op_not) || op == op_phi;
    };

    // The module's constants, then where its blocks are and which of their values to follow
    std::unordered_map<std::uint32_t, std::uint32_t> spec_value; // an id's specialised value
    std::uint32_t a_number = 0, functions = 0;                   // some 32-bit whole-number constant; the first function
    bool entry = false;
    for (std::uint32_t i = 5; i < in.size();) {
        const std::uint32_t* w = &in[i];
        const std::uint32_t op = w[0] & 0xffffu, count = w[0] >> 16;
        if (!count || i + count > in.size()) return unchanged;
        if (op >= op_type_first && op <= op_type_last) type[w[1]] = op == op_type_bool || (op == op_type_int && w[2] == 32) ? 2 : 1;
        else if (op == op_decorate && w[2] == spec_id_decoration) {
            for (const auto& [id, value] : constants) if (id == w[3]) spec_value[w[1]] = value;
        } else if (op == op_function) { if (!functions) functions = i; entry = true; }
        else if (op == op_label) {
            block_of[w[1]] = static_cast<std::uint32_t>(blocks.size());
            blocks.push_back({w[1], i + count});
            blocks.back().live = std::exchange(entry, false);
        } else if (count > 2 && type[w[1]] == 2 && !functions) {
            const auto given = spec_value.find(w[2]);
            if (op == op_true || op == op_false || op == op_null) values[w[2]] = {known, op == op_true};
            else if (op == op_constant) values[w[2]] = {known, w[3]}, a_number = w[2];
            else if (op == op_spec_constant) values[w[2]] = {known, given != spec_value.end() ? given->second : w[3]};
            else if (op == op_spec_true || op == op_spec_false) values[w[2]] = {known, given != spec_value.end() ? given->second != 0 : op == op_spec_true};
            else if (op == op_spec_op && followed(w[3])) values[w[2]] = fold(w[3], w + 4, count - 4);
        } else if (count > 2 && type[w[1]] == 2 && functions && followed(op)) { values[w[2]].state = unknown; blocks.back().follow.push_back(i); }
        if (functions && !blocks.empty() && !blocks.back().end) {
            auto& b = blocks.back();
            if (op == op_loop_merge || op == op_selection_merge) b.merge = i;
            if (op >= op_branch && op <= 255u) b.last = i, b.end = i + count; // (249 .. 255: every way a block ends here)
            else if (op == 4416u) b.last = i, b.end = i + count;              // OpTerminateInvocation
        }
        i += count;
    }
    for (const auto& b : blocks) if (!b.end) return unchanged;
    if (!functions || !a_number) return unchanged;

    const auto targets = [&](const Block& b, auto&& each) { // where the block can go, as far as its condition is known
        const std::uint32_t* w = &in[b.last];
        const std::uint32_t op = w[0] & 0xffffu, count = w[0] >> 16;
        if (op == op_branch) each(w[1]);
        else if (op == op_branch_conditional) {
            const Value c = of(w[1]);
            if (c.state == anything) each(w[2]), each(w[3]);
            else if (c.state == known) each(c.is ? w[2] : w[3]);
        } else if (op == op_switch) {
            const Value c = of(w[1]);
            std::uint32_t to = w[2];
            for (std::uint32_t k = 3; k + 1 < count; k += 2) {
                if (c.state == anything) each(w[k + 1]);
                else if (w[k] == c.is) to = w[k + 1];
            }
            if (c.state != unknown) each(to);
        }
    };
    const auto comes_from = [&](std::uint32_t from, std::uint32_t to) {
        if (from >= bound || block_of[from] == ~0u || !blocks[block_of[from]].live) return false;
        bool found = false;
        targets(blocks[block_of[from]], [&](std::uint32_t t) { found |= t == to; });
        return found;
    };
    // Values only ever go from unknown to known to anything and blocks from dead to live, so this ends.
    for (bool changed = true; changed;) {
        changed = false;
        for (auto& b : blocks) {
            if (!b.live) continue;
            for (const std::uint32_t i : b.follow) {
                const std::uint32_t* w = &in[i];
                const std::uint32_t op = w[0] & 0xffffu, count = w[0] >> 16;
                Value now{unknown, 0};
                if (op == op_phi) {
                    for (std::uint32_t k = 3; k + 1 < count && now.state != anything; k += 2) {
                        const Value v = of(w[k]);
                        if (v.state == unknown || !comes_from(w[k + 1], b.label)) continue;
                        if (now.state == unknown) now = v;
                        else if (v.state == anything || v.is != now.is) now = any;
                    }
                } else now = fold(op, w + 3, count - 3);
                Value& kept = values[w[2]];
                if (kept.state == known && now.state == known && kept.is != now.is) now = any;
                if (now.state > kept.state) kept = now, changed = true;
            }
            targets(b, [&](std::uint32_t t) { if (auto& to = blocks[block_of[t]]; !to.live) to.live = true, changed = true; });
        }
    }

    // What a structured header still names must stay a block: a merge nothing reaches as an empty one, a continue as the way back.
    std::vector<std::uint8_t> left(bound); // 1: a branch with two sides left goes there past its own merge (a selection's early way out)
    std::vector<std::uint32_t> stub(bound); // 1: ends in OpUnreachable; else the loop header it goes back to
    const auto one_way = [&](const Block& b) { const std::uint32_t op = in[b.last] & 0xffffu; return (op == op_branch_conditional || op == op_switch) && of(in[b.last + 1]).state == known; };
    for (const auto& b : blocks)
        if (b.live && !one_way(b)) targets(b, [&](std::uint32_t t) { if ((in[b.last] & 0xffffu) != op_branch && (!b.merge || in[b.merge + 1] != t)) left[t] = 1; });
    // A selection whose way is known: a plain branch. A switch, or a selection left early from inside, keeps its shape: a switch with one way.
    const auto keeps_shape = [&](const Block& b) { return (in[b.last] & 0xffffu) == op_switch || left[in[b.merge + 1]]; };
    for (const auto& b : blocks) {
        if (!b.live || !b.merge) continue;
        const bool loop = (in[b.merge] & 0xffffu) == op_loop_merge;
        if (!loop && one_way(b) && !keeps_shape(b)) continue;
        if (!blocks[block_of[in[b.merge + 1]]].live) stub[in[b.merge + 1]] = 1;
        if (loop && !blocks[block_of[in[b.merge + 2]]].live) stub[in[b.merge + 2]] = b.label;
    }

    std::vector<std::uint8_t> gone(bound); // values of blocks that are not written: their decorations go too
    std::vector<std::uint32_t> body, undefined; // (a loop's value from a way back that never runs: one OpUndef a type)
    std::unordered_map<std::uint32_t, std::uint32_t> undefined_of;
    std::uint32_t next_id = bound;
    const auto put = [&](std::initializer_list<std::uint32_t> words) { body.insert(body.end(), words); };
    std::uint32_t at = functions;
    for (const auto& b : blocks) {
        body.insert(body.end(), in.begin() + at, in.begin() + (b.first - 2)); // between blocks: OpFunction, its parameters, OpFunctionEnd
        at = b.end;
        if (!b.live) {
            for (std::uint32_t i = b.first; i < b.end; i += in[i] >> 16) if ((in[i] >> 16) > 2 && type[in[i + 1]]) gone[in[i + 2]] = 1;
            if (!stub[b.label]) gone[b.label] = 1;
            else if (stub[b.label] == 1) put({2u << 16 | op_label, b.label, 1u << 16 | 255u});
            else put({2u << 16 | op_label, b.label, 2u << 16 | op_branch, stub[b.label]});
            continue;
        }
        put({2u << 16 | op_label, b.label});
        const bool loop = b.merge && (in[b.merge] & 0xffffu) == op_loop_merge, one = one_way(b);
        const std::uint32_t way_back = loop && stub[in[b.merge + 2]] == b.label ? in[b.merge + 2] : 0;
        const std::uint32_t stop = one ? (b.merge ? b.merge : b.last) : b.end;
        for (std::uint32_t i = b.first; i < stop; i += in[i] >> 16) {
            const std::uint32_t* w = &in[i];
            const std::uint32_t count = w[0] >> 16;
            if ((w[0] & 0xffffu) != op_phi) { body.insert(body.end(), w, w + count); continue; }
            const std::size_t phi = body.size();
            put({0, w[1], w[2]});
            for (std::uint32_t k = 3; k + 1 < count; k += 2) if (comes_from(w[k + 1], b.label)) put({w[k], w[k + 1]});
            if (way_back) {
                auto& id = undefined_of[w[1]];
                if (!id) id = next_id++, undefined.insert(undefined.end(), {3u << 16 | 1u, w[1], id});
                put({id, way_back});
            }
            body[phi] = static_cast<std::uint32_t>(body.size() - phi) << 16 | op_phi;
        }
        if (!one) continue;
        std::uint32_t to = 0;
        targets(b, [&](std::uint32_t t) { to = t; });
        const bool shape = b.merge && !loop && keeps_shape(b);
        if (loop || shape) body.insert(body.end(), in.begin() + b.merge, in.begin() + b.last);
        if (shape) put({3u << 16 | op_switch, a_number, to});
        else put({2u << 16 | op_branch, to});
    }
    body.insert(body.end(), in.begin() + at, in.end());

    std::vector<std::uint32_t> out(in.begin(), in.begin() + 5);
    out.reserve(functions + undefined.size() + body.size());
    out[3] = next_id;
    for (std::uint32_t i = 5; i < functions; i += in[i] >> 16) {
        const std::uint32_t op = in[i] & 0xffffu;
        if ((op == op_name || op == op_decorate || op == op_decorate_id) && gone[in[i + 1]]) continue;
        out.insert(out.end(), in.begin() + i, in.begin() + i + (in[i] >> 16));
    }
    out.insert(out.end(), undefined.begin(), undefined.end());
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

// ==== chowder ==== The shader with its false-by-default bool constant `constant_id` true by default (as it came when it has none).
inline std::vector<std::uint32_t> spirv_with_constant_on(std::span<const std::uint32_t> code, std::uint32_t constant_id) {
    std::vector<std::uint32_t> out(code.begin(), code.end());
    constexpr std::uint32_t op_spec_true = 48, op_spec_false = 49, op_decorate = 71, spec_id = 1;
    std::uint32_t constant = 0;
    for (std::size_t i = 5; i + 3 < out.size() && (out[i] >> 16); i += out[i] >> 16) {
        const std::uint32_t op = out[i] & 0xffffu;
        if (op == op_decorate && out[i + 2] == spec_id && out[i + 3] == constant_id) constant = out[i + 1];
        if (op == op_spec_false && out[i + 2] == constant) { out[i] = (out[i] & 0xffff0000u) | op_spec_true; break; }
    }
    return out;
}

} // namespace skate3::render
