#include <filesystem>
#include <iostream>
#include <string>

#include "cli/cli.hpp"
#include "diag/diagnostic.hpp"
#include "frontend/frontend.hpp"
#include "sema/sema.hpp"
#include "version.hpp"

namespace {

void trace(bool verbose, const std::string& message) {
    if (verbose) {
        std::cout << "[veroxin] " << message << '\n';
    }
}

int unimplemented(const std::string& command) {
    vx::diag::DiagnosticBag bag;
    bag.error("EBLD001", "'" + command + "' is not implemented yet (next phase: code generation)");
    std::cerr << bag.render();
    return 1;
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
            if (!std::filesystem::exists(path)) {
                vx::diag::DiagnosticBag bag;
                bag.error("ECLI009", "input file not found: " + path);
                std::cerr << bag.render();
                return 1;
            }
            if (options.command == vx::cli::Command::Clean) {
                return unimplemented("clean");
            }
            trace(options.verbose, "reading and lexing source");
            vx::frontend::FrontendResult frontend = vx::frontend::analyzeFile(path);
            trace(options.verbose, "parsing source");
            if (frontend.diagnostics.hasErrors()) {
                std::cerr << frontend.diagnostics.render();
                return 1;
            }
            trace(options.verbose, "analyzing semantics");
            vx::sema::SemaResult sema = vx::sema::analyze(*frontend.program);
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
                std::cout << "check: OK (" << frontend.program->statements().size()
                          << " top-level statements)\n";
                return 0;
            }
            return unimplemented("build");
        }
        default:
            break;
    }
    return 2;
}
