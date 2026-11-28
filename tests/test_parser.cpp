#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "frontend/frontend.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

std::string dumpSource(const std::string& source) {
    auto result = vx::frontend::analyze(source, "test.vex");
    if (!result.program) {
        return "";
    }
    std::ostringstream out;
    result.program->dump(out);
    return out.str();
}

}  // namespace

int main() {
    {
        const std::string source = R"vex([FN:main]
psh:("Hello, world!")
[/FN:main]
)vex";
        auto result = vx::frontend::analyze(source, "test.vex");
        check(!result.diagnostics.hasErrors(), "hello program parses without errors");
        const std::string dump = dumpSource(source);
        check(contains(dump, "Program\n"), "program node dumped");
        check(contains(dump, "Function main none params=0"), "function node dumped");
        check(contains(dump, "Print 1"), "print node dumped");
        check(contains(dump, "Literal str \"Hello, world!\""), "string literal dumped");
    }
    {
        std::ifstream input("examples/flow.vex");
        std::ostringstream buffer;
        buffer << input.rdbuf();
        auto result = vx::frontend::analyze(buffer.str(), "examples/flow.vex");
        check(!result.diagnostics.hasErrors(), "flow example parses without errors");
        const std::string dump = dumpSource(buffer.str());
        check(contains(dump, "Decl count int"), "declaration dumped");
        check(contains(dump, "Assign count [value] int"), "edit statement dumped");
        check(contains(dump, "If 1"), "if statement dumped");
        check(contains(dump, "For ++1"), "for loop dumped");
        check(contains(dump, "Free count"), "free statement dumped");
    }
    {
        const std::string source = R"vex([FN:main]
[IF: a[value] == 1 [DO: psh:("one")]] [/IF]
[ELIF: a[value] == 2 [DO: psh:("two")]] [/ELIF]
[ELSE: [psh:("other")]] [/ELSE]
[/FN:main]
)vex";
        auto result = vx::frontend::analyze(source, "test.vex");
        check(!result.diagnostics.hasErrors(), "if/elif/else parses without errors");
        const std::string dump = dumpSource(source);
        check(contains(dump, "If 2 +else"), "if branches and else dumped");
        check(contains(dump, "Literal str \"two\""), "elif body dumped");
        check(contains(dump, "Literal str \"other\""), "else body dumped");
    }
    {
        const std::string source = R"vex([FN:test, [{[count:int=0],[text:str="x"]}]]
[/FN:test]
$Local [FN:asd, [local:int=1]]
[m:mod=$Module:SDL_module]
a[@type&value:flt=3.1]
b[@type:[a]]
b[%t]
)vex";
        auto result = vx::frontend::analyze(source, "test.vex");
        check(!result.diagnostics.hasErrors(), "arguments, edits and module ref parse");
        const std::string dump = dumpSource(source);
        check(contains(dump, "Function test none params=2"), "function arguments dumped");
        check(contains(dump, "Function asd local params=1 locals-only"),
              "local variables dumped");
        check(contains(dump, "Decl m mod"), "module declaration dumped");
        check(contains(dump, "Literal mod \"SDL_module\""), "module reference dumped");
        check(contains(dump, "Assign a [type&value] flt"), "combined edit dumped");
        check(contains(dump, "Variable b [type]"), "%t query dumped");
        check(contains(dump, "Assign b [type]") && contains(dump, "Variable a [type]"),
              "type-only edit reads a type query");
    }
    {
        const std::string source = R"vex([FN:main]
[n:int=]
[/FN:main]
)vex";
        auto result = vx::frontend::analyze(source, "test.vex");
        bool found = false;
        for (const auto& diagnostic : result.diagnostics.all()) {
            if (diagnostic.code == "EPAR004") found = true;
        }
        check(found, "missing initializer value is diagnosed");
    }
    {
        const std::string source = R"vex($Global {[a:int=1],[b:flt=2.0]}
$Include {a.vex, b.vex}
<MODULE>
)vex";
        auto result = vx::frontend::analyze(source, "test.vex");
        check(!result.diagnostics.hasErrors(), "directives and bundles parse without errors");
        const std::string dump = dumpSource(source);
        check(contains(dump, "Decl a int global"), "global declaration visibility dumped");
        check(contains(dump, "Directive Include a.vex b.vex"), "include directive dumped");
        check(contains(dump, "Program module"), "module marker dumped");
    }

    if (failures == 0) {
        std::cout << "parser tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
