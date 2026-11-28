#pragma once

#include <memory>
#include <string>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"

namespace vx::frontend {

struct FrontendResult {
    std::unique_ptr<ast::Program> program;
    diag::DiagnosticBag diagnostics;
};

FrontendResult analyze(const std::string& source, const std::string& filename);
FrontendResult analyzeFile(const std::string& path);

}  // namespace vx::frontend
