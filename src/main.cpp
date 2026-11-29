#include <filesystem>
#include <iostream>
#include <string>

#include "build/driver.hpp"
#include "cli/cli.hpp"
#include "diag/diagnostic.hpp"
#include "frontend/frontend.hpp"
#include "modules/loader.hpp"
#include "sema/sema.hpp"
#include "version.hpp"

namespace {

void trace(bool verbose, const std::string& message) {
    if (verbose) {
        std::cout << "[veroxin] " << message << '\n';
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    const auto parsed = vx::cli::parse(argc, argv);
    if (parsed.diagnostics.hasErrors()) {
        std::cerr << parsed.diagnostics.render();
        return 1;
    }

    const vx::cli::Options& options = *parsed.options;
    trace(options.verbose, "command selected");

    switch (options.command) {
        case vx::cli::Command::Version:
            std::cout << "Veroxin compiler " << vx::kCompilerVersion << '\n'
                      << "Veroxin language " << vx::kLanguageVersion << '\n';
            return 0;
        case vx::cli::Command::Help:
            std::cout << vx::cli::usage();
            return 0;
        case vx::cli::Command::Check:
        case vx::cli::Command::Build:
        case vx::cli::Command::Clean: {
            const std::string path = options.path.empty() ? "main.vex" : options.path;
            trace(options.verbose, "input=" + path +
                                       (options.target.empty() ? "" : " target=" + options.target));
            if (options.command == vx::cli::Command::Clean) {
                vx::diag::DiagnosticBag bag;
                if (!vx::build::clean(path, options.verbose, bag)) {
                    std::cerr << bag.render();
                    return 1;
                }
                std::cout << "clean: OK (" << path << ")\n";
                return 0;
            }
            if (!std::filesystem::exists(path)) {
                vx::diag::DiagnosticBag bag;
                bag.error("ECLI009", "input file not found: " + path);
                std::cerr << bag.render();
                return 1;
            }
            trace(options.verbose, "reading source and resolving modules");
            vx::modules::LoadResult loaded = vx::modules::loadFile(path);
            trace(options.verbose, "parsing source");
            if (loaded.diagnostics.hasErrors()) {
                std::cerr << loaded.diagnostics.render();
                return 1;
            }
            trace(options.verbose, "analyzing semantics");
            vx::sema::SemaResult sema = vx::sema::analyze(*loaded.program);
            if (sema.diagnostics.hasErrors()) {
                std::cerr << sema.diagnostics.render();
                return 1;
            }
            if (options.verbose) {
                trace(true, "dead code: " + std::to_string(sema.unused_variables) +
                                " unused variables, " + std::to_string(sema.empty_branches) +
                                " empty branches");
            }
            if (options.command == vx::cli::Command::Check) {
                std::cout << "check: OK (" << loaded.program->statements().size()
                          << " top-level statements)\n";
                return 0;
            }
            trace(options.verbose, "building executable");
            vx::build::BuildResult build =
                vx::build::build(*loaded.program, path, options.target, options.verbose,
                                 loaded.native_libraries);
            if (build.diagnostics.hasErrors()) {
                std::cerr << build.diagnostics.render();
                return 1;
            }
            std::cout << "build: OK (" << build.executable << ")\n";
            return 0;
        }
        default:
            break;
    }
    return 2;
}
