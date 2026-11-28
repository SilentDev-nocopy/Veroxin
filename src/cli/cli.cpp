#include "cli/cli.hpp"

#include <utility>

namespace vx::cli {

const char* usage() {
    return R"(Usage: veroxin <command> [path] [options]

Commands:
  veroxin version
  veroxin check [path]
  veroxin build [path] [-t <target>]
  veroxin clean [path]
  veroxin --help

Options:
  -t, --target <target>  build target (default: host)
      --verbose          print every compiler step
  -h, --help             show this help
)";
}

ParseResult parse(int argc, char* argv[]) {
    ParseResult result;
    Options options;
    bool saw_command = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            if (saw_command) {
                result.diagnostics.error("ECLI006", "--help cannot be combined with a command");
            }
            options.command = Command::Help;
            saw_command = true;
            continue;
        }
        if (arg == "--verbose") {
            options.verbose = true;
            continue;
        }
        if (arg == "--version") {
            if (saw_command) {
                result.diagnostics.error("ECLI006", "--version cannot be combined with a command");
            }
            options.command = Command::Version;
            saw_command = true;
            continue;
        }
        if (arg == "-t" || arg == "--target") {
            if (i + 1 >= argc) {
                result.diagnostics.error("ECLI003", "missing value for " + arg);
                continue;
            }
            options.target = argv[++i];
            continue;
        }
        if (!arg.empty() && arg[0] == '-') {
            result.diagnostics.error("ECLI002", "unknown option: " + arg);
            continue;
        }

        if (!saw_command) {
            if (arg == "version") {
                options.command = Command::Version;
            } else if (arg == "check") {
                options.command = Command::Check;
            } else if (arg == "build") {
                options.command = Command::Build;
            } else if (arg == "clean") {
                options.command = Command::Clean;
            } else {
                result.diagnostics.error("ECLI001", "unknown command: " + arg);
                continue;
            }
            saw_command = true;
        } else {
            if (!options.path.empty()) {
                result.diagnostics.error("ECLI004", "unexpected extra argument: " + arg);
            } else {
                options.path = arg;
            }
        }
    }

    if (options.command == Command::None) {
        result.diagnostics.error("ECLI005", "missing command; try 'veroxin --help'");
        return result;
    }
    if (!options.target.empty() && options.command != Command::Build) {
        result.diagnostics.error("ECLI007", "target is only valid with 'build'");
    }
    if ((options.command == Command::Version || options.command == Command::Help) &&
        !options.path.empty()) {
        result.diagnostics.error("ECLI008", "command takes no arguments");
    }

    result.options = std::move(options);
    return result;
}

}  // namespace vx::cli
