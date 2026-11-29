#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"

namespace vx::build {

struct Artifacts {
    std::string ir;
    std::string executable;
    std::string desktop;
    std::string resource_script;
    std::string resource;
};

struct BuildResult {
    diag::DiagnosticBag diagnostics;
    std::string executable;
};

std::optional<std::string> tripleFor(const std::string& target);
Artifacts artifactsFor(const std::string& source_path);

BuildResult build(const ast::Program& program, const std::string& source_path,
                  const std::string& target, bool verbose,
                  const std::vector<std::string>& native_libraries = {});
bool clean(const std::string& source_path, bool verbose, diag::DiagnosticBag& diagnostics);

}  // namespace vx::build
