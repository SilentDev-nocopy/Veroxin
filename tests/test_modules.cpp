#include <iostream>
#include <sstream>
#include <string>

#include "codegen/codegen.hpp"
#include "modules/loader.hpp"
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

bool hasCode(const vx::diag::DiagnosticBag& diagnostics, const std::string& code) {
    for (const vx::diag::Diagnostic& diagnostic : diagnostics.all()) {
        if (diagnostic.code == code) {
            return true;
        }
    }
    return false;
}

std::string dump(const vx::ast::Program& program) {
    std::ostringstream output;
    program.dump(output);
    return output.str();
}

}  // namespace

int main() {
    {
        vx::modules::LoadResult loaded = vx::modules::loadFile("tests/fixtures/modules_app.vex");
        check(!loaded.diagnostics.hasErrors(), "module app loads without errors");
        check(loaded.program != nullptr, "module app produces a program");
        if (loaded.program) {
            const std::string text = dump(*loaded.program);
            check(contains(text, "helper_value"), "include statement merged");
            check(contains(text, "module_value"), "global module export merged");
            check(contains(text, "Function test_fn"), "global module function merged");
            check(!contains(text, "secret"), "non-global module statement filtered");
        }
        check(loaded.loaded_modules.size() == 1 && loaded.loaded_modules[0] == "test_module",
              "loaded module recorded");

        if (loaded.program && !loaded.diagnostics.hasErrors()) {
            vx::sema::SemaResult sema = vx::sema::analyze(*loaded.program);
            check(!sema.diagnostics.hasErrors(), "merged program passes semantic analysis");
            vx::codegen::CodegenResult codegen =
                vx::codegen::generate(*loaded.program, "x86_64-unknown-linux-gnu");
            check(!codegen.diagnostics.hasErrors(), "merged program passes code generation");
            check(contains(codegen.ir, "@test_fn"), "module function emitted in IR");
            check(contains(codegen.ir, "@helper_value"), "included global emitted in IR");
        }
    }
    {
        vx::modules::LoadResult loaded =
            vx::modules::loadFile("tests/fixtures/cycle_a.vex");
        check(hasCode(loaded.diagnostics, "EMOD002"), "include cycle reported");
    }
    {
        vx::modules::LoadResult loaded =
            vx::modules::loadFile("tests/fixtures/missing_module_app.vex");
        check(hasCode(loaded.diagnostics, "EMOD003"), "missing module reported");
    }
    {
        vx::modules::LoadResult loaded = vx::modules::load(
            "$Include does_not_exist.vex\n", "test.vex", "tests/fixtures");
        check(hasCode(loaded.diagnostics, "EMOD001"), "missing include reported");
    }
    {
        vx::modules::LoadResult loaded = vx::modules::loadFile(
            "tests/fixtures/Vexorin/Modules/test_module/main.vex");
        check(hasCode(loaded.diagnostics, "EMOD004"), "module as entry point rejected");
    }

    if (failures == 0) {
        std::cout << "module tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
