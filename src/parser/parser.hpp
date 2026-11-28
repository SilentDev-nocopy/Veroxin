#pragma once

#include <memory>
#include <vector>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"
#include "lexer/lexer.hpp"

namespace vx::parser {

struct ParseResult {
    std::unique_ptr<ast::Program> program;
    diag::DiagnosticBag diagnostics;
};

ParseResult parse(const std::vector<lexer::Token>& tokens);

}  // namespace vx::parser
