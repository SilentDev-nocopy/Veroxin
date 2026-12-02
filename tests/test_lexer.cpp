#include <iostream>
#include <string>
#include <vector>

#include "lexer/lexer.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

bool kinds(const std::vector<vx::lexer::Token>& tokens,
           const std::vector<vx::lexer::TokenKind>& expected) {
    if (tokens.size() != expected.size()) {
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (tokens[i].kind != expected[i]) {
            return false;
        }
    }
    return true;
}

}  // namespace

int main() {
    using vx::lexer::TokenKind;

    {
        auto result = vx::lexer::lex("[n:int=1]", "test.vex");
        check(!result.diagnostics.hasErrors(), "declaration lexes without errors");
        check(kinds(result.tokens,
                    {TokenKind::LBracket, TokenKind::Identifier, TokenKind::Colon,
                     TokenKind::KwInt, TokenKind::Eq, TokenKind::Integer, TokenKind::RBracket,
                     TokenKind::End}),
              "declaration token kinds");
        check(result.tokens[1].text == "n" && result.tokens[5].value == "1",
              "declaration token values");
        check(result.tokens[1].location.line == 1 && result.tokens[1].location.column == 2,
              "token positions");
    }
    {
        auto result = vx::lexer::lex("# note /# %c[flag:bool=T] a[(!-)] ++2", "test.vex");
        check(!result.diagnostics.hasErrors(), "keywords lex without errors");
        check(kinds(result.tokens,
                    {TokenKind::PercentC, TokenKind::LBracket, TokenKind::Identifier,
                     TokenKind::Colon, TokenKind::KwBool, TokenKind::Eq, TokenKind::BoolLiteral,
                     TokenKind::RBracket, TokenKind::Identifier, TokenKind::LBracket,
                     TokenKind::Free, TokenKind::RBracket, TokenKind::PlusPlus, TokenKind::Integer,
                     TokenKind::End}),
              "%c, comment, free and step tokens");
        check(result.tokens[6].value == "true", "boolean value normalized");
    }
    {
        auto result = vx::lexer::lex("$Include /home/user/a.vex", "test.vex");
        check(!result.diagnostics.hasErrors(), "include path lexes without errors");
        check(kinds(result.tokens, {TokenKind::DollarInclude, TokenKind::Path, TokenKind::End}),
              "include path is a single token");
        check(result.tokens[1].value == "/home/user/a.vex", "path value preserved");
    }
    {
        auto result = vx::lexer::lex("$Include helper.vex\npsh:(\"x\")", "test.vex");
        check(!result.diagnostics.hasErrors(), "include path stops at the newline");
        check(kinds(result.tokens,
                    {TokenKind::DollarInclude, TokenKind::Path, TokenKind::Print,
                     TokenKind::LParen, TokenKind::String, TokenKind::RParen, TokenKind::End}),
              "statement after include is lexed normally");
    }
    {
        auto result = vx::lexer::lex("$Module SDL\nSDL[init[]]", "test.vex");
        check(!result.diagnostics.hasErrors(), "module path stops at the newline");
        check(kinds(result.tokens,
                    {TokenKind::DollarModule, TokenKind::Path, TokenKind::Identifier,
                     TokenKind::LBracket, TokenKind::Identifier, TokenKind::LBracket,
                     TokenKind::RBracket, TokenKind::RBracket, TokenKind::End}),
              "module call after module directive is lexed normally");
    }
    {
        auto result = vx::lexer::lex("\"a\\nb\"", "test.vex");
        check(!result.diagnostics.hasErrors(), "string lexes without errors");
        check(result.tokens[0].value == "a\nb", "string escapes decoded");
    }
    {
        auto result = vx::lexer::lex("\"unterminated", "test.vex");
        bool found = false;
        for (const auto& diagnostic : result.diagnostics.all()) {
            if (diagnostic.code == "ELEX001") found = true;
        }
        check(found, "unterminated string is diagnosed");
    }

    if (failures == 0) {
        std::cout << "lexer tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
