#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>

#include "ast/native_abi.hpp"
#include "codegen/codegen.hpp"
#include "modules/loader.hpp"
#include "modules/native.hpp"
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
            check(contains(codegen.ir, "@test_module_test_fn"), "module function emitted in IR");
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
    {
        vx::modules::LoadResult loaded =
            vx::modules::loadFile("tests/fixtures/native_module_app.vex");
        check(!loaded.diagnostics.hasErrors(), "native module app loads without errors");
        check(loaded.native_libraries.size() == 1 && loaded.native_libraries[0] == "m",
              "only the used native library is collected");
        if (loaded.program && !loaded.diagnostics.hasErrors()) {
            vx::sema::SemaResult sema = vx::sema::analyze(*loaded.program);
            check(!sema.diagnostics.hasErrors(), "native module app passes semantic analysis");
            vx::codegen::CodegenResult codegen =
                vx::codegen::generate(*loaded.program, "x86_64-unknown-linux-gnu");
            check(!codegen.diagnostics.hasErrors(), "native module app passes code generation");
            check(contains(codegen.ir, "declare double @floor(double)"),
                  "C function declared with its ABI signature");
            check(contains(codegen.ir, "call void @native_math_floor_of(double 3.700000e+00)"),
                  "typed module call forwards its argument");
        }
    }
    {
        vx::modules::NativeManifest manifest = vx::modules::parseNativeManifest(
            "tests/fixtures/Vexorin/Modules/native_math/native.vexcfg");
        check(!manifest.diagnostics.hasErrors(), "native math manifest parses");
        check(manifest.libraries.size() == 1 && manifest.libraries[0] == "m",
              "library line parsed");
        check(manifest.functions.size() == 1 && manifest.functions[0].name == "vx_floor" &&
                  manifest.functions[0].symbol == "floor",
              "native function parsed");
        check(manifest.functions.size() == 1 &&
                  manifest.functions[0].parameters[0].abi == vx::ast::AbiKind::F64,
              "default ABI inferred from Veroxin type");
    }
    {
        vx::modules::NativeManifest manifest = vx::modules::parseNativeManifest(
            "examples/Vexorin/Modules/SDL/native.vexcfg");
        check(!manifest.diagnostics.hasErrors(), "SDL manifest parses");
        const auto window = std::find_if(
            manifest.functions.begin(), manifest.functions.end(),
            [](const vx::modules::NativeFunction& function) {
                return function.name == "vx_sdl_window";
            });
        check(window != manifest.functions.end(), "SDL window helper parsed");
        if (window != manifest.functions.end()) {
            check(window->parameters.size() == 4 &&
                      window->parameters[3].abi == vx::ast::AbiKind::U64,
                  "SDL window flags use a 64-bit C ABI type");
            check(window->result_abi == vx::ast::AbiKind::Ptr,
                  "SDL window handle lowers to an opaque pointer");
        }
    }
    {
        vx::modules::NativeManifest manifest =
            vx::modules::parseNativeManifest("tests/fixtures/bad_native.vexcfg");
        check(hasCode(manifest.diagnostics, "EMOD006"), "invalid manifest line reported");
        check(hasCode(manifest.diagnostics, "EMOD007"), "unknown native type reported");
        check(hasCode(manifest.diagnostics, "EMOD008"), "duplicate native helper reported");
    }
    {
        vx::modules::LoadResult loaded =
            vx::modules::loadFile("tests/fixtures/native_private_app.vex");
        if (!loaded.diagnostics.hasErrors() && loaded.program) {
            vx::sema::SemaResult sema = vx::sema::analyze(*loaded.program);
            check(hasCode(sema.diagnostics, "ESEM017"), "native helper privacy enforced");
        }
    }

    if (failures == 0) {
        std::cout << "module tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
