#pragma once

#include <string>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"

namespace vx::codegen {

struct CodegenResult {
    std::string ir;
    diag::DiagnosticBag diagnostics;
};

CodegenResult generate(const ast::Program& program, const std::string& target_triple);

}  // namespace vx::codegen
