#include <filesystem>
#include <iostream>
#include <string>

#include "cli/cli.hpp"
#include "diag/diagnostic.hpp"
#include "version.hpp"

namespace {

int unimplemented(const std::string& command) {
    vx::diag::DiagnosticBag bag;
    bag.error("EBLD001", "'" + command + "' is not implemented yet (next phase: lexer and parser)");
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
    if (options.verbose) {
        std::cout << "[veroxin] verbose: command selected\n";
    }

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
            if (options.verbose) {
                std::cout << "[veroxin] verbose: input=" << path;
                if (!options.target.empty()) {
                    std::cout << " target=" << options.target;
                }
                std::cout << '\n';
            }
            if (!std::filesystem::exists(path)) {
                vx::diag::DiagnosticBag bag;
                bag.error("ECLI009", "input file not found: " + path);
                std::cerr << bag.render();
                return 1;
            }
            switch (options.command) {
                case vx::cli::Command::Check: return unimplemented("check");
                case vx::cli::Command::Build: return unimplemented("build");
                case vx::cli::Command::Clean: return unimplemented("clean");
                default: break;
            }
        }
        default:
            break;
    }
    return 2;
}
