#include "frontend/frontend.hpp"

#include <fstream>
#include <sstream>
#include <utility>

#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

namespace vx::frontend {

namespace {

void merge(diag::DiagnosticBag& target, const diag::DiagnosticBag& source) {
    for (const diag::Diagnostic& diagnostic : source.all()) {
        target.add(diagnostic.severity, diagnostic.code, diagnostic.message, diagnostic.location);
    }
}

}  // namespace

FrontendResult analyze(const std::string& source, const std::string& filename) {
    FrontendResult result;
    lexer::LexResult lexed = lexer::lex(source, filename);
    merge(result.diagnostics, lexed.diagnostics);
    if (lexed.diagnostics.hasErrors()) {
        return result;
    }
    parser::ParseResult parsed = parser::parse(lexed.tokens);
    result.program = std::move(parsed.program);
    merge(result.diagnostics, parsed.diagnostics);
    return result;
}

FrontendResult analyzeFile(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        FrontendResult result;
        result.diagnostics.error("ECLI010", "cannot open input file: " + path);
        return result;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return analyze(buffer.str(), path);
}

}  // namespace vx::frontend
