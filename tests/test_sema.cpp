#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "frontend/frontend.hpp"
#include "sema/sema.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

vx::sema::SemaResult analyzeSource(const std::string& source) {
    auto frontend = vx::frontend::analyze(source, "test.vex");
    if (frontend.diagnostics.hasErrors() || !frontend.program) {
        vx::sema::SemaResult failure;
        failure.diagnostics = frontend.diagnostics;
        return failure;
    }
    return vx::sema::analyze(*frontend.program);
}

bool hasCode(const vx::sema::SemaResult& result, const std::string& code) {
    for (const auto& diagnostic : result.diagnostics.all()) {
        if (diagnostic.code == code) {
            return true;
        }
    }
    return false;
}

}  // namespace

int main() {
    {
        std::ifstream input("examples/flow.vex");
        std::ostringstream buffer;
        buffer << input.rdbuf();
        auto result = analyzeSource(buffer.str());
        check(!result.diagnostics.hasErrors(), "flow example passes semantic analysis");
        check(result.unused_variables == 0, "flow example has no dead variables");
    }
    {
        auto result = analyzeSource("[FN:main]\npsh:(missing[value])\n[/FN:main]\n");
        check(hasCode(result, "ESEM001"), "unknown variable is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=\"not an int\"]\n");
        check(hasCode(result, "ESEM003"), "incompatible initializer is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=%c1]\nx[@value:int=2]\n");
        check(hasCode(result, "ESEM006"), "constant-value edit is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=1]\nx[(!-)]\npsh:(x[value])\n");
        check(hasCode(result, "ESEM007"), "use after free is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=1]\nx[(!-)]\nx[(!-)]\n");
        check(hasCode(result, "ESEM008"), "double free is diagnosed");
    }
    {
        auto result = analyzeSource("[IF: 1 [DO: PASS]] [/IF]\n");
        check(hasCode(result, "ESEM005"), "non-bool condition is diagnosed");
    }
    {
        auto result = analyzeSource("BREAK\n");
        check(hasCode(result, "ESEM012"), "BREAK outside loop is diagnosed");
    }
    {
        auto result = analyzeSource("$Module SDL_module\n[x:mod=$Module:other]\n");
        check(hasCode(result, "ESEM013"), "unknown module is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=1]\n[x:flt=2.0]\n");
        check(hasCode(result, "ESEM002"), "duplicate declaration is diagnosed");
    }
    {
        auto result = analyzeSource("[x:int=1]\nx[@type&value:flt=2.5]\npsh:(x[value])\n");
        check(!result.diagnostics.hasErrors(), "int to flt conversion is allowed");
    }
    {
        auto result = analyzeSource(
            "[x:int=1]\n[FN:main]\nx[@type&value:flt=2.5]\n[/FN:main]\n");
        check(hasCode(result, "ESEM020"),
              "global type change inside a function is diagnosed");
    }
    {
        auto result = analyzeSource(
            "[x:int=1]\nx[@type&value:flt=2.5]\n[FN:main]\npsh:(x[value])\n[/FN:main]\n");
        check(!result.diagnostics.hasErrors(), "global type change at file scope is allowed");
    }
    {
        auto result = analyzeSource(
            "[FN:f, [{[a:int=1],[b:str=\"x\"]}]]\n[/FN:f]\nf[{2}]\n");
        check(!result.diagnostics.hasErrors(), "call with defaults passes");
        auto wrong = analyzeSource("[FN:f, [{[a:int=1]}]]\n[/FN:f]\nf[{\"x\"}]\n");
        check(hasCode(wrong, "ESEM010"), "wrong argument type is diagnosed");
    }
    {
        auto result = analyzeSource("!Manual!\n");
        check(hasCode(result, "ESEM015"), "manual mode is rejected");
    }
    {
        auto result = analyzeSource("[x:int=1]\n");
        check(!result.diagnostics.hasErrors(), "unused variable is not a semantic error");
        check(result.unused_variables == 1, "unused variable is counted for DCE");
    }
    {
        auto result = analyzeSource("$Local [FN:f, [x:int=1]]\n");
        check(result.unused_variables == 0,
              "variables of local functions are excluded from DCE");
    }

    if (failures == 0) {
        std::cout << "sema tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
