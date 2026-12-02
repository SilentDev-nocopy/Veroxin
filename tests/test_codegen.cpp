#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

#include "build/driver.hpp"
#include "codegen/codegen.hpp"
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

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

std::string readFile(const std::string& path) {
    std::ifstream input(path);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

std::string generate(const std::string& source, const std::string& triple) {
    auto frontend = vx::frontend::analyze(source, "test.vex");
    if (frontend.diagnostics.hasErrors() || !frontend.program) {
        for (const auto& diagnostic : frontend.diagnostics.all()) {
            std::cerr << "frontend " << diagnostic.code << ": " << diagnostic.message << '\n';
        }
        return "";
    }
    auto sema = vx::sema::analyze(*frontend.program);
    if (sema.diagnostics.hasErrors()) {
        for (const auto& diagnostic : sema.diagnostics.all()) {
            std::cerr << "sema " << diagnostic.code << ": " << diagnostic.message << '\n';
        }
        return "";
    }
    auto codegen = vx::codegen::generate(*frontend.program, triple);
    for (const auto& diagnostic : codegen.diagnostics.all()) {
        std::cerr << "codegen " << diagnostic.code << ": " << diagnostic.message << '\n';
    }
    return codegen.ir;
}

}  // namespace

int main() {
    {
        const std::string ir = generate(readFile("examples/hello.vex"),
                                        "x86_64-unknown-linux-gnu");
        check(!ir.empty(), "hello IR generated");
        check(contains(ir, "target triple = \"x86_64-unknown-linux-gnu\""),
              "target triple emitted");
        check(contains(ir, "define i32 @main()"), "main entry point emitted");
        check(contains(ir, "@printf"), "printf declaration emitted");
        check(contains(ir, "Hello, world!"), "string literal emitted");
        check(contains(ir, "ret i32 0"), "main returns zero");
    }
    {
        const std::string ir = generate(readFile("examples/flow.vex"),
                                        "x86_64-unknown-linux-gnu");
        check(!ir.empty(), "flow IR generated");
        check(contains(ir, "icmp"), "comparisons emitted");
        check(contains(ir, "br i1"), "conditional branches emitted");
        check(contains(ir, "call"), "printf calls emitted");
        check(contains(ir, "Veroxin"), "flow string literal emitted");
    }
    {
        const std::string ir = generate(
            "[a:int=1]\n[b:flt=2.5]\nb[@type:[a]]\npsh:(b[value])\n",
            "x86_64-unknown-linux-gnu");
        check(!ir.empty(), "type edit IR generated");
        check(contains(ir, "sitofp") || contains(ir, "fptosi"), "type conversion emitted");
    }
    {
        const std::string ir = generate(
            "[FN:main]\n[a:flt=1.5]\n[IF: a[value] == 1.5 [DO: PASS]] [/IF]\n"
            "[IF: a[value] !< 1.5 [DO: PASS]] [/IF]\n[/FN:main]\n",
            "x86_64-unknown-linux-gnu");
        check(!ir.empty(), "float comparison IR generated");
        check(contains(ir, "fcmp oeq"), "float equality uses fcmp");
        check(contains(ir, "fcmp oge"), "not-less uses >= for floats");
        check(!contains(ir, "icmp eq double"), "float equality does not use icmp");
    }
    {
        check(vx::build::tripleFor("linux-x64") == "x86_64-unknown-linux-gnu",
              "linux-x64 triple");
        check(vx::build::tripleFor("linux-arm64") == "aarch64-unknown-linux-gnu",
              "linux-arm64 triple");
        check(vx::build::tripleFor("macos-arm64") == "arm64-apple-darwin",
              "macos-arm64 triple");
        check(!vx::build::tripleFor("unknown").has_value(), "unknown target rejected");
        check(vx::build::artifactsFor("examples/hello.vex").ir == "build/hello.ll",
              "IR artifact path");
    }

    if (failures == 0) {
        std::cout << "codegen tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
