#pragma once

#include <cstddef>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"

namespace vx::sema {

struct SemaResult {
    diag::DiagnosticBag diagnostics;
    std::size_t unused_variables = 0;
    std::size_t empty_branches = 0;
};

SemaResult analyze(const ast::Program& program);

}  // namespace vx::sema
