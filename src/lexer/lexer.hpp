#pragma once

#include <string>
#include <vector>

#include "diag/diagnostic.hpp"

namespace vx::lexer {

enum class TokenKind {
    End,
    Identifier,
    Integer,
    Float,
    String,
    BoolLiteral,
    Path,
    KwInt,
    KwFlt,
    KwBool,
    KwStr,
    KwMod,
    KwFN,
    KwIF,
    KwELIF,
    KwELSE,
    KwFOR,
    KwDO,
    KwPASS,
    KwBREAK,
    KwSKIP,
    WordType,
    WordValue,
    At,
    PercentC,
    PercentT,
    Amp,
    DollarGlobal,
    DollarLocal,
    DollarInclude,
    DollarModule,
    ModuleDirective,
    ManualDirective,
    Print,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Eq,
    EqEq,
    NotEq,
    Less,
    NotLess,
    Greater,
    NotGreater,
    LessEq,
    GreaterEq,
    AndAnd,
    OrOr,
    Not,
    PlusPlus,
    MinusMinus,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    LParen,
    RParen,
    Comma,
    Semicolon,
    Colon,
    Free,
};

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;
    std::string value;  // decoded string / numeric / boolean value
    diag::Location location;
};

struct LexResult {
    std::vector<Token> tokens;
    diag::DiagnosticBag diagnostics;
};

LexResult lex(std::string source, std::string filename);
const char* tokenName(TokenKind kind);

}  // namespace vx::lexer
