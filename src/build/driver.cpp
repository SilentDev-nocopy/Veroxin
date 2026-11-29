#include "build/driver.hpp"

#include <llvm/Support/Program.h>
#include <llvm/TargetParser/Host.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "codegen/codegen.hpp"

#ifndef VEROXIN_ASSETS_DIR
#define VEROXIN_ASSETS_DIR "assets"
#endif

namespace vx::build {
namespace {

void trace(bool verbose, const std::string& message) {
    if (verbose) {
        std::cout << "[veroxin] " << message << '\n';
    }
}

struct ProcessResult {
    int status = -1;
    std::string output;
    std::string error;
};

ProcessResult runProcess(const std::string& program, const std::vector<std::string>& arguments,
                         const std::string& stderr_path) {
    ProcessResult result;
    std::vector<llvm::StringRef> refs(arguments.begin(), arguments.end());
    std::error_code cleanup_error;
    std::filesystem::remove(stderr_path, cleanup_error);
    const llvm::StringRef stderr_ref(stderr_path);
    const std::vector<std::optional<llvm::StringRef>> redirects{std::nullopt, std::nullopt,
                                                                 stderr_ref};
    result.status = llvm::sys::ExecuteAndWait(program, refs, std::nullopt, redirects, 0, 0,
                                              &result.error);
    std::ifstream errors(stderr_path);
    std::ostringstream buffer;
    buffer << errors.rdbuf();
    result.output = buffer.str();
    std::filesystem::remove(stderr_path, cleanup_error);
    return result;
}

std::string assetPath(const std::string& relative) {
    return std::string(VEROXIN_ASSETS_DIR) + "/" + relative;
}

std::string forwardSlashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

}  // namespace

std::optional<std::string> tripleFor(const std::string& target) {
    if (target.empty()) {
        return llvm::sys::getDefaultTargetTriple();
    }
    if (target == "linux-x64") return "x86_64-unknown-linux-gnu";
    if (target == "linux-arm64") return "aarch64-unknown-linux-gnu";
    if (target == "windows-x64") return "x86_64-pc-windows-msvc";
    if (target == "windows-arm64") return "aarch64-pc-windows-msvc";
    if (target == "macos-arm64") return "arm64-apple-darwin";
    if (target == "macos-x64") return "x86_64-apple-darwin";
    return std::nullopt;
}

Artifacts artifactsFor(const std::string& source_path) {
    std::filesystem::path source(source_path);
    std::string stem = source.stem().string();
    if (stem.empty()) {
        stem = "main";
    }
    const std::filesystem::path directory = "build";
    return {(directory / (stem + ".ll")).string(), (directory / stem).string(),
            (directory / (stem + ".desktop")).string(),
            (directory / (stem + ".resource.rc")).string(),
            (directory / (stem + ".resource.res")).string()};
}

BuildResult build(const ast::Program& program, const std::string& source_path,
                  const std::string& target, bool verbose,
                  const std::vector<std::string>& native_libraries) {
    BuildResult result;
    const std::optional<std::string> triple = tripleFor(target);
    if (!triple) {
        result.diagnostics.error("EBLD002", "unknown build target: " + target);
        return result;
    }
    const Artifacts artifacts = artifactsFor(source_path);
    result.executable = artifacts.executable;

    std::error_code error;
    std::filesystem::create_directories("build", error);
    if (error) {
        result.diagnostics.error("EBLD006", "cannot create build directory: " + error.message());
        return result;
    }

    trace(verbose, "generating LLVM IR for target " + *triple);
    vx::codegen::CodegenResult codegen = vx::codegen::generate(program, *triple);
    for (const auto& diagnostic : codegen.diagnostics.all()) {
        result.diagnostics.add(diagnostic.severity, diagnostic.code, diagnostic.message,
                               diagnostic.location);
    }
    if (codegen.diagnostics.hasErrors()) {
        return result;
    }

    trace(verbose, "writing " + artifacts.ir);
    std::ofstream output(artifacts.ir, std::ios::binary | std::ios::trunc);
    if (!output) {
        result.diagnostics.error("EBLD003", "cannot write LLVM IR: " + artifacts.ir);
        return result;
    }
    output << codegen.ir;
    output.close();
    if (!output) {
        result.diagnostics.error("EBLD003", "cannot write LLVM IR: " + artifacts.ir);
        return result;
    }

    std::string clang;
    for (const char* candidate : {"clang", "clang++", "cc"}) {
        auto found = llvm::sys::findProgramByName(candidate);
        if (found) {
            clang = *found;
            break;
        }
    }
    if (clang.empty()) {
        result.diagnostics.error("EBLD004",
                                 "no C compiler found; install clang to build Veroxin programs");
        return result;
    }

    for (const std::string& library : native_libraries) {
        trace(verbose, "native dependency: -l" + library);
    }

    std::vector<std::string> resources;
    if (triple->find("windows") != std::string::npos) {
        const std::string icon = assetPath("icons/veroxin_elephant_mascot.ico");
        auto resource_compiler = llvm::sys::findProgramByName("llvm-rc");
        if (std::filesystem::exists(icon) && resource_compiler) {
            std::ofstream script(artifacts.resource_script, std::ios::binary | std::ios::trunc);
            script << "1 ICON \"" << forwardSlashes(icon) << "\"\n";
            script.close();
            if (!script) {
                result.diagnostics.error("EBLD008", "cannot write icon resource: " +
                                                        artifacts.resource_script);
                return result;
            }
            trace(verbose, "embedding application icon with " + *resource_compiler);
            const ProcessResult compiled =
                runProcess(*resource_compiler,
                           {*resource_compiler, "/FO", artifacts.resource,
                            artifacts.resource_script},
                           artifacts.resource_script + ".err");
            if (compiled.status != 0) {
                const std::string detail =
                    compiled.output.empty() ? compiled.error : compiled.output;
                result.diagnostics.error("EBLD008", "cannot compile application icon: " + detail);
                return result;
            }
            resources.push_back(artifacts.resource);
        } else {
            trace(verbose, "skipping application icon (mascot or llvm-rc not found)");
        }
    }

    trace(verbose, "compiling " + artifacts.ir + " with " + clang);
    const std::string target_flag = "--target=" + *triple;
    std::vector<std::string> arguments = {clang, target_flag, "-O2", artifacts.ir};
    for (const std::string& resource : resources) {
        arguments.push_back(resource);
    }
    arguments.push_back("-o");
    arguments.push_back(artifacts.executable);
    for (const std::string& library : native_libraries) {
        arguments.push_back("-l" + library);
    }
    const ProcessResult linked = runProcess(clang, arguments, artifacts.ir + ".err");
    if (linked.status != 0) {
        const bool missing_library =
            linked.output.find("cannot find -l") != std::string::npos ||
            linked.output.find("library not found for -l") != std::string::npos;
        if (missing_library) {
            result.diagnostics.error("EBLD007", "native library not found: " + linked.output);
        } else {
            const std::string detail = linked.output.empty()
                                           ? (linked.error.empty()
                                                  ? "exit status " +
                                                        std::to_string(linked.status)
                                                  : linked.error)
                                           : linked.output;
            result.diagnostics.error("EBLD004", "clang failed to build " + artifacts.executable +
                                                     ": " + detail);
        }
        return result;
    }
    trace(verbose, "linked " + artifacts.executable);

    if (triple->find("linux") != std::string::npos) {
        const std::string icon = assetPath("linux/icons/128x128/apps/veroxin.png");
        std::ofstream desktop(artifacts.desktop, std::ios::binary | std::ios::trunc);
        desktop << "[Desktop Entry]\n"
                << "Type=Application\n"
                << "Name=" << std::filesystem::path(artifacts.executable).stem().string() << '\n'
                << "Exec=\"" << std::filesystem::absolute(artifacts.executable).string() << "\"\n"
                << "Icon=" << icon << '\n'
                << "Terminal=false\n";
        desktop.close();
        if (!desktop) {
            result.diagnostics.error("EBLD008", "cannot write desktop launcher: " +
                                                    artifacts.desktop);
            return result;
        }
        trace(verbose, "wrote application launcher " + artifacts.desktop);
    }
    return result;
}

bool clean(const std::string& source_path, bool verbose, diag::DiagnosticBag& diagnostics) {
    const Artifacts artifacts = artifactsFor(source_path);
    int removed = 0;
    for (const std::string& path : {artifacts.ir, artifacts.ir + ".err", artifacts.desktop,
                                    artifacts.resource_script, artifacts.resource_script + ".err",
                                    artifacts.resource, artifacts.executable,
                                    artifacts.executable + ".o"}) {
        std::error_code error;
        if (!std::filesystem::exists(path, error)) {
            continue;
        }
        trace(verbose, "removing " + path);
        if (!std::filesystem::remove(path, error)) {
            diagnostics.error("EBLD006", "cannot remove " + path + ": " + error.message());
            return false;
        }
        ++removed;
    }
    if (verbose) {
        trace(true, "cleaned " + std::to_string(removed) + " artifacts for " + source_path);
    }
    return true;
}

}  // namespace vx::build
