#include "lexer/lexer.hpp"

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>

namespace vx::lexer {
namespace {

bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isIdentStart(char c) { return isAlpha(c) || c == '_'; }
bool isIdentPart(char c) { return isAlpha(c) || isDigit(c) || c == '_'; }

bool isPathChar(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) != 0 || c == '/' || c == '\\' || c == '.' || c == '_' || c == '-';
}

TokenKind keywordKind(const std::string& text) {
    if (text == "int") return TokenKind::KwInt;
    if (text == "flt") return TokenKind::KwFlt;
    if (text == "bool") return TokenKind::KwBool;
    if (text == "str") return TokenKind::KwStr;
    if (text == "mod") return TokenKind::KwMod;
    if (text == "FN") return TokenKind::KwFN;
    if (text == "IF") return TokenKind::KwIF;
    if (text == "ELIF") return TokenKind::KwELIF;
    if (text == "ELSE") return TokenKind::KwELSE;
    if (text == "FOR") return TokenKind::KwFOR;
    if (text == "DO") return TokenKind::KwDO;
    if (text == "PASS") return TokenKind::KwPASS;
    if (text == "BREAK") return TokenKind::KwBREAK;
    if (text == "SKIP") return TokenKind::KwSKIP;
    if (text == "type") return TokenKind::WordType;
    if (text == "value") return TokenKind::WordValue;
    if (text == "TRUE" || text == "T") return TokenKind::BoolLiteral;
    if (text == "FALSE" || text == "F") return TokenKind::BoolLiteral;
    return TokenKind::Identifier;
}

class Lexer {
public:
    Lexer(std::string source, std::string filename)
        : source_(std::move(source)), filename_(std::move(filename)) {}

    LexResult run() {
        while (position_ < source_.size()) {
            mark();
            if (path_mode_ && lexPathMode()) {
                continue;
            }
            lexOne();
        }
        mark();
        add(TokenKind::End, "");
        return {std::move(tokens_), std::move(diagnostics_)};
    }

private:
    char peek(std::size_t offset = 0) const {
        const std::size_t index = position_ + offset;
        return index < source_.size() ? source_[index] : '\0';
    }

    bool startsWith(const char* text) const {
        const std::string pattern(text);
        return source_.compare(position_, pattern.size(), pattern) == 0;
    }

    void advance() {
        if (position_ >= source_.size()) {
            return;
        }
        if (source_[position_] == '\n') {
            ++line_;
            column_ = 1;
        } else {
            ++column_;
        }
        ++position_;
    }

    void mark() {
        token_line_ = line_;
        token_column_ = column_;
    }

    void add(TokenKind kind, std::string text, std::string value = "") {
        if (value.empty()) {
            value = text;
        }
        tokens_.push_back(
            {kind, std::move(text), std::move(value), {filename_, token_line_, token_column_}});
    }

    void skipWhitespace() {
        while (position_ < source_.size() && std::isspace(static_cast<unsigned char>(peek()))) {
            advance();
        }
    }

    std::string scanWhile(bool (*predicate)(char)) {
        const std::size_t start = position_;
        while (position_ < source_.size() && predicate(peek())) {
            advance();
        }
        return source_.substr(start, position_ - start);
    }

    bool lexPathMode() {
        const char c = peek();
        if (c == '\n' || c == '\r') {
            path_mode_ = false;
            return false;
        }
        if (c == ' ' || c == '\t') {
            while (peek() == ' ' || peek() == '\t') {
                advance();
            }
            return true;
        }
        if (c == ',') {
            add(TokenKind::Comma, ",");
            advance();
            return true;
        }
        if (c == '{') {
            add(TokenKind::LBrace, "{");
            advance();
            return true;
        }
        if (c == '}' || c == ';' || c == ']') {
            const TokenKind kind = c == '}' ? TokenKind::RBrace
                                   : c == ';' ? TokenKind::Semicolon
                                              : TokenKind::RBracket;
            add(kind, std::string(1, c));
            advance();
            path_mode_ = false;
            return true;
        }
        if (isPathChar(c)) {
            add(TokenKind::Path, scanWhile(isPathChar));
            return true;  // keep mode: a comma may follow
        }
        path_mode_ = false;
        return false;
    }

    void lexComment() {
        advance();  // '#'
        while (position_ < source_.size() && !startsWith("/#")) {
            advance();
        }
        if (position_ >= source_.size()) {
            diagnostics_.error("ELEX002", "unterminated comment; expected '/#'",
                               diag::Location{filename_, line_, column_});
            return;
        }
        advance();
        advance();
    }

    void lexString() {
        const std::size_t start_line = line_;
        const std::size_t start_column = column_;
        advance();  // '"'
        std::string value;
        while (position_ < source_.size() && peek() != '"') {
            if (peek() == '\\') {
                advance();
                switch (peek()) {
                    case 'n': value += '\n'; break;
                    case 't': value += '\t'; break;
                    case 'r': value += '\r'; break;
                    case '"': value += '"'; break;
                    case '\\': value += '\\'; break;
                    default:
                        diagnostics_.error("ELEX001", "unknown escape sequence in string",
                                           diag::Location{filename_, line_, column_});
                        value += peek();
                        break;
                }
                advance();
            } else {
                value += peek();
                advance();
            }
        }
        if (position_ >= source_.size()) {
            diagnostics_.error("ELEX001", "unterminated string literal",
                               diag::Location{filename_, start_line, start_column});
            add(TokenKind::String, value, value);
            return;
        }
        advance();  // closing quote
        tokens_.push_back({TokenKind::String, "\"" + value + "\"", value,
                           {filename_, start_line, start_column}});
    }

    void lexNumber() {
        std::string text = scanWhile(isDigit);
        if (peek() == '.' && isDigit(peek(1))) {
            advance();
            text += '.' + scanWhile(isDigit);
            add(TokenKind::Float, text, text);
        } else {
            add(TokenKind::Integer, text, text);
        }
    }

    void lexIdentifier() {
        const std::string text = scanWhile(isIdentPart);
        if (text == "psh" && peek() == ':') {
            advance();
            add(TokenKind::Print, "psh:");
            return;
        }
        TokenKind kind = keywordKind(text);
        std::string value;
        if (kind == TokenKind::BoolLiteral) {
            value = (text == "TRUE" || text == "T") ? "true" : "false";
        }
        add(kind, text, value);
    }

    void lexDirective() {
        advance();  // '$'
        const std::string name = scanWhile(isIdentPart);
        if (name == "Global") {
            add(TokenKind::DollarGlobal, "$Global");
        } else if (name == "Local") {
            add(TokenKind::DollarLocal, "$Local");
        } else if (name == "Include") {
            add(TokenKind::DollarInclude, "$Include");
            path_mode_ = true;
        } else if (name == "Module") {
            add(TokenKind::DollarModule, "$Module");
            path_mode_ = true;
        } else {
            diagnostics_.error("ELEX004", "unknown directive: $" + name,
                               diag::Location{filename_, line_, column_});
        }
    }

    void lexOne() {
        const char c = peek();
        if (std::isspace(static_cast<unsigned char>(c))) {
            skipWhitespace();
            return;
        }
        if (c == '#') {
            lexComment();
            return;
        }
        if (isIdentStart(c)) {
            lexIdentifier();
            return;
        }
        if (isDigit(c)) {
            lexNumber();
            return;
        }
        if (c == '"') {
            lexString();
            return;
        }
        if (c == '$') {
            lexDirective();
            return;
        }
        if (startsWith("<MODULE>")) {
            for (int i = 0; i < 8; ++i) advance();
            add(TokenKind::ModuleDirective, "<MODULE>");
            return;
        }
        if (startsWith("!Manual!")) {
            for (int i = 0; i < 8; ++i) advance();
            add(TokenKind::ManualDirective, "!Manual!");
            return;
        }
        if (startsWith("(!-)")) {
            for (int i = 0; i < 4; ++i) advance();
            add(TokenKind::Free, "(!-)");
            return;
        }
        if (startsWith("++")) {
            advance();
            advance();
            add(TokenKind::PlusPlus, "++");
            return;
        }
        if (startsWith("--")) {
            advance();
            advance();
            add(TokenKind::MinusMinus, "--");
            return;
        }
        if (startsWith("==")) {
            advance();
            advance();
            add(TokenKind::EqEq, "==");
            return;
        }
        if (startsWith("!=")) {
            advance();
            advance();
            add(TokenKind::NotEq, "!=");
            return;
        }
        if (startsWith("<=")) {
            advance();
            advance();
            add(TokenKind::LessEq, "<=");
            return;
        }
        if (startsWith(">=")) {
            advance();
            advance();
            add(TokenKind::GreaterEq, ">=");
            return;
        }
        if (startsWith("!<")) {
            advance();
            advance();
            add(TokenKind::NotLess, "!<");
            return;
        }
        if (startsWith("!>")) {
            advance();
            advance();
            add(TokenKind::NotGreater, "!>");
            return;
        }
        if (startsWith("&&")) {
            advance();
            advance();
            add(TokenKind::AndAnd, "&&");
            return;
        }
        if (startsWith("||")) {
            advance();
            advance();
            add(TokenKind::OrOr, "||");
            return;
        }
        if (c == '%') {
            if (peek(1) == 'c') {
                advance();
                advance();
                add(TokenKind::PercentC, "%c");
            } else if (peek(1) == 't') {
                advance();
                advance();
                add(TokenKind::PercentT, "%t");
            } else {
                advance();
                add(TokenKind::Percent, "%");
            }
            return;
        }

        const TokenKind single = [c]() -> TokenKind {
            switch (c) {
                case '@': return TokenKind::At;
                case '&': return TokenKind::Amp;
                case '+': return TokenKind::Plus;
                case '-': return TokenKind::Minus;
                case '*': return TokenKind::Star;
                case '/': return TokenKind::Slash;
                case '=': return TokenKind::Eq;
                case '<': return TokenKind::Less;
                case '>': return TokenKind::Greater;
                case '!': return TokenKind::Not;
                case '[': return TokenKind::LBracket;
                case ']': return TokenKind::RBracket;
                case '{': return TokenKind::LBrace;
                case '}': return TokenKind::RBrace;
                case '(': return TokenKind::LParen;
                case ')': return TokenKind::RParen;
                case ',': return TokenKind::Comma;
                case ';': return TokenKind::Semicolon;
                case ':': return TokenKind::Colon;
                default: return TokenKind::End;
            }
        }();
        if (single != TokenKind::End) {
            advance();
            add(single, std::string(1, c));
            return;
        }
        diagnostics_.error("ELEX003", std::string("unexpected character: '") + c + "'",
                           diag::Location{filename_, line_, column_});
        advance();
    }

    std::string source_;
    std::string filename_;
    std::size_t position_ = 0;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
    std::size_t token_line_ = 1;
    std::size_t token_column_ = 1;
    bool path_mode_ = false;
    std::vector<Token> tokens_;
    diag::DiagnosticBag diagnostics_;
};

}  // namespace

LexResult lex(std::string source, std::string filename) {
    return Lexer(std::move(source), std::move(filename)).run();
}

const char* tokenName(TokenKind kind) {
    static constexpr const char* names[] = {
        "end", "identifier", "integer", "float", "string", "bool", "path",
        "int", "flt", "bool-type", "str", "mod", "FN", "IF", "ELIF", "ELSE",
        "FOR", "DO", "PASS", "BREAK", "SKIP", "type", "value", "@", "%c", "%t", "&",
        "$Global", "$Local", "$Include", "$Module", "<MODULE>", "!Manual!", "psh:",
        "+", "-", "*", "/", "%", "=", "==", "!=", "<", "!<", ">", "!>", "<=", ">=",
        "&&", "||", "!", "++", "--", "[", "]", "{", "}", "(", ")", ",", ";", ":", "(!-)",
    };
    const auto index = static_cast<std::size_t>(kind);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "unknown";
}

}  // namespace vx::lexer
