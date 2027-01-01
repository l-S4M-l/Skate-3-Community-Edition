#include "code_watch.hpp"

#include <iostream>
#include <string>

int main() {
    int failed = 0;
    const auto check = [&](bool ok, const char* what) { if (!ok) { ++failed; std::cout << "FAILED: " << what << '\n'; } };
    using skate3::viewer::CodeWatch;
    std::string code(CodeWatch::piece * 3 + 100, 'a');
    CodeWatch watch(code);
    const auto round = [&] { bool same = true; for (std::size_t i = 0; i < watch.pieces(); ++i) same = watch.step(); return same; };
    check(watch.pieces() == 4 && round() && round(), "unchanged code stays the same");
    code.back() = 'b';
    check(!round(), "one byte of the last, short piece is noticed within a round");
    code.back() = 'a';
    check(!watch.step(), "it is not forgotten when the byte is put back");
    watch.restart();
    check(round(), "a new run starts clean");
    CodeWatch none({});
    check(none.step(), "no code: nothing to notice");
    auto& own = skate3::viewer::code_watch();
    bool same = own.pieces() > 0;
    for (std::size_t i = 0; i < own.pieces(); ++i) same = own.step();
    check(same, "this exe's own code is found and unchanged");
    if (!failed) std::cout << "code watch: all passed\n";
    return failed ? 1 : 0;
}
