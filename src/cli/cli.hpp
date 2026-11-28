#pragma once

#include <optional>
#include <string>

#include "diag/diagnostic.hpp"

namespace vx::cli {

enum class Command { None, Version, Check, Build, Clean, Help };

struct Options {
    Command command = Command::None;
    std::string path;    // empty means main.vex
    std::string target;  // empty means host platform
    bool verbose = false;
};

struct ParseResult {
    std::optional<Options> options;
    diag::DiagnosticBag diagnostics;
};

ParseResult parse(int argc, char* argv[]);
const char* usage();

}  // namespace vx::cli
