#include "parser/parser.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vx::parser {
namespace {

using lexer::Token;
using lexer::TokenKind;

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens) : tokens_(tokens) {}

    ParseResult run() {
        auto program = std::make_unique<ast::Program>();
        std::vector<ast::StmtPtr> statements = parseStatementsUntil([this] { return atEnd(); });
        for (ast::StmtPtr& statement : statements) {
            program->add(std::move(statement));
        }
        program->setModule(is_module_);
        return {std::move(program), std::move(diagnostics_)};
    }

private:
    const Token& current() const { return tokens_[position_]; }

    const Token& peek(std::size_t offset) const {
        const std::size_t index = position_ + offset;
        return tokens_[index < tokens_.size() ? index : tokens_.size() - 1];
    }

    bool at(TokenKind kind) const { return current().kind == kind; }
    bool atEnd() const { return at(TokenKind::End); }

    Token take() {
        const Token token = current();
        if (!atEnd()) {
            ++position_;
        }
        return token;
    }

    bool accept(TokenKind kind) {
        if (!at(kind)) {
            return false;
        }
        take();
        return true;
    }

    Token expect(TokenKind kind, const char* what) {
        if (at(kind)) {
            return take();
        }
        error("EPAR002", std::string("expected ") + what + " but found '" + current().text + "'",
              current().location);
        return current();
    }

    void error(const char* code, const std::string& message, const diag::Location& location) {
        diagnostics_.error(code, message, location);
    }

    static int precedence(TokenKind kind) {
        switch (kind) {
            case TokenKind::OrOr: return 1;
            case TokenKind::AndAnd: return 2;
            case TokenKind::EqEq:
            case TokenKind::NotEq:
            case TokenKind::Less:
            case TokenKind::NotLess:
            case TokenKind::Greater:
            case TokenKind::NotGreater:
            case TokenKind::LessEq:
            case TokenKind::GreaterEq: return 3;
            case TokenKind::Plus:
            case TokenKind::Minus: return 4;
            case TokenKind::Star:
            case TokenKind::Slash:
            case TokenKind::Percent: return 5;
            default: return 0;
        }
    }

    ast::TypeKind typeKind(TokenKind kind) const {
        switch (kind) {
            case TokenKind::KwInt: return ast::TypeKind::Int;
            case TokenKind::KwFlt: return ast::TypeKind::Flt;
            case TokenKind::KwBool: return ast::TypeKind::Bool;
            case TokenKind::KwStr: return ast::TypeKind::Str;
            case TokenKind::KwMod: return ast::TypeKind::Mod;
            default: return ast::TypeKind::Invalid;
        }
    }

    std::string expectTypeName() {
        const Token token = current();
        switch (token.kind) {
            case TokenKind::KwInt:
            case TokenKind::KwFlt:
            case TokenKind::KwBool:
            case TokenKind::KwStr:
            case TokenKind::KwMod:
                take();
                return token.text;
            default:
                error("EPAR010", "expected a type name but found '" + token.text + "'",
                      token.location);
                return "invalid";
        }
    }

    ast::ExprPtr parseExpression(int min_precedence = 0) {
        ast::ExprPtr left = parsePrimary();
        while (true) {
            const int level = precedence(current().kind);
            if (level == 0 || level < min_precedence) {
                break;
            }
            const Token op = take();
            ast::ExprPtr right = parseExpression(level + 1);
            left = std::make_unique<ast::BinaryExpr>(op.text, std::move(left), std::move(right),
                                                     op.location);
        }
        return left;
    }

    ast::ExprPtr parsePrimary() {
        const Token token = current();
        switch (token.kind) {
            case TokenKind::Integer:
                take();
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Int, token.text,
                                                          token.location);
            case TokenKind::Float:
                take();
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Flt, token.text,
                                                          token.location);
            case TokenKind::String:
                take();
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Str, token.value,
                                                          token.location);
            case TokenKind::BoolLiteral:
                take();
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Bool, token.value,
                                                          token.location);
            case TokenKind::DollarModule: {
                take();
                expect(TokenKind::Colon, "':' after $Module");
                const Token name = expect(TokenKind::Identifier, "module name");
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Mod, name.text,
                                                          token.location);
            }
            case TokenKind::LParen: {
                take();
                ast::ExprPtr value = parseExpression(0);
                expect(TokenKind::RParen, "')'");
                return value;
            }
            case TokenKind::Not:
            case TokenKind::Minus: {
                take();
                ast::ExprPtr operand = parseExpression(6);
                return std::make_unique<ast::UnaryExpr>(token.text, std::move(operand),
                                                        token.location);
            }
            case TokenKind::LBracket: {
                take();
                const Token name = expect(TokenKind::Identifier, "variable name");
                expect(TokenKind::RBracket, "']'");
                const ast::VariableExpr::Access access = type_query_context_
                                                             ? ast::VariableExpr::Access::Type
                                                             : ast::VariableExpr::Access::Value;
                return std::make_unique<ast::VariableExpr>(name.text, access, token.location);
            }
            case TokenKind::Identifier: {
                take();
                ast::VariableExpr::Access access = ast::VariableExpr::Access::Value;
                if (accept(TokenKind::LBracket)) {
                    if (accept(TokenKind::WordValue) || at(TokenKind::RBracket)) {
                        access = ast::VariableExpr::Access::Value;
                    } else if (accept(TokenKind::WordType) || accept(TokenKind::PercentT)) {
                        access = ast::VariableExpr::Access::Type;
                    } else {
                        error("EPAR005", "invalid variable access after '" + token.text + "'",
                              current().location);
                        skipTo(TokenKind::RBracket);
                    }
                    expect(TokenKind::RBracket, "']'");
                }
                return std::make_unique<ast::VariableExpr>(token.text, access, token.location);
            }
            default:
                error("EPAR004", "expected an expression but found '" + token.text + "'",
                      token.location);
                take();
                return std::make_unique<ast::LiteralExpr>(ast::TypeKind::Invalid, "?",
                                                          token.location);
        }
    }

    void skipTo(TokenKind kind) {
        while (!at(kind) && !atEnd()) {
            take();
        }
    }

    std::vector<ast::StmtPtr> parseStatementsUntil(const std::function<bool()>& stop) {
        std::vector<ast::StmtPtr> statements;
        while (!atEnd() && !stop()) {
            const std::size_t before = position_;
            parseStatement(statements);
            if (position_ == before) {
                take();
            }
        }
        return statements;
    }

    void parseStatement(std::vector<ast::StmtPtr>& out) {
        switch (current().kind) {
            case TokenKind::Print: parsePrint(out); return;
            case TokenKind::Identifier: parseIdentifierStatement(out); return;
            case TokenKind::LBracket:
                switch (peek(1).kind) {
                    case TokenKind::KwFN:
                        out.push_back(parseFunction(ast::Visibility::None));
                        return;
                    case TokenKind::KwIF:
                        take();
                        out.push_back(parseIf());
                        return;
                    case TokenKind::KwFOR:
                        take();
                        out.push_back(parseFor());
                        return;
                    default:
                        out.push_back(parseDeclaration());
                        return;
                }
            case TokenKind::LBrace: {
                std::vector<ast::StmtPtr> declarations = parseBundle();
                for (ast::StmtPtr& declaration : declarations) {
                    out.push_back(std::move(declaration));
                }
                return;
            }
            case TokenKind::DollarGlobal:
            case TokenKind::DollarLocal: parseVisibility(out); return;
            case TokenKind::DollarInclude:
            case TokenKind::DollarModule: parseDirectivePaths(out); return;
            case TokenKind::ModuleDirective: {
                const Token token = take();
                is_module_ = true;
                out.push_back(std::make_unique<ast::DirectiveStmt>(
                    ast::DirectiveStmt::DirectiveKind::ModuleFile, std::vector<std::string>{},
                    token.location));
                return;
            }
            case TokenKind::ManualDirective: {
                const Token token = take();
                out.push_back(std::make_unique<ast::DirectiveStmt>(
                    ast::DirectiveStmt::DirectiveKind::Manual, std::vector<std::string>{},
                    token.location));
                return;
            }
            case TokenKind::KwFN: out.push_back(parseFunction(ast::Visibility::None)); return;
            case TokenKind::KwIF: out.push_back(parseIf()); return;
            case TokenKind::KwFOR: out.push_back(parseFor()); return;
            case TokenKind::KwPASS:
            case TokenKind::KwBREAK:
            case TokenKind::KwSKIP: parseSimple(out); return;
            case TokenKind::Semicolon: take(); return;
            default:
                error("EPAR001", "unexpected token '" + current().text + "'", current().location);
                take();
                return;
        }
    }

    void parseSimple(std::vector<ast::StmtPtr>& out) {
        const Token token = take();
        ast::SimpleStmt::SimpleKind kind = ast::SimpleStmt::SimpleKind::Pass;
        if (token.kind == TokenKind::KwBREAK) {
            kind = ast::SimpleStmt::SimpleKind::Break;
        } else if (token.kind == TokenKind::KwSKIP) {
            kind = ast::SimpleStmt::SimpleKind::Skip;
        }
        out.push_back(std::make_unique<ast::SimpleStmt>(kind, token.location));
    }

    void parsePrint(std::vector<ast::StmtPtr>& out) {
        const Token start = take();
        expect(TokenKind::LParen, "'('");
        std::vector<ast::ExprPtr> values;
        if (!at(TokenKind::RParen)) {
            values.push_back(parseExpression(0));
            while (accept(TokenKind::Comma)) {
                values.push_back(parseExpression(0));
            }
        }
        expect(TokenKind::RParen, "')'");
        out.push_back(std::make_unique<ast::PrintStmt>(std::move(values), start.location));
    }

    void parseIdentifierStatement(std::vector<ast::StmtPtr>& out) {
        const Token name = take();
        if (!at(TokenKind::LBracket)) {
            error("EPAR002", "expected '[' after '" + name.text + "'", current().location);
            return;
        }
        take();
        if (at(TokenKind::Identifier) && peek(1).kind == TokenKind::LBracket) {
            const Token function = take();
            take();  // '[' of the function call
            std::vector<ast::TypedArgument> arguments;
            if (!at(TokenKind::RBracket)) {
                while (true) {
                    const Token argument = expect(TokenKind::Identifier, "argument name");
                    expect(TokenKind::LBracket, "'[' after argument name");
                    const Token type_token = current();
                    const std::string type_name = expectTypeName();
                    expect(TokenKind::Eq, "'=' in typed argument");
                    ast::ExprPtr value = parseExpression(0);
                    expect(TokenKind::RBracket, "']' after typed argument");
                    arguments.push_back(ast::TypedArgument{argument.text, type_name,
                                                           typeKind(type_token.kind),
                                                           std::move(value), argument.location});
                    if (accept(TokenKind::Comma)) {
                        continue;
                    }
                    if (!at(TokenKind::Identifier) || peek(1).kind != TokenKind::LBracket) {
                        break;
                    }
                }
            }
            expect(TokenKind::RBracket, "']' after module function call");
            expect(TokenKind::RBracket, "']' after module call");
            out.push_back(std::make_unique<ast::ModuleCallStmt>(
                name.text, function.text, std::move(arguments), name.location));
            return;
        }
        if (accept(TokenKind::Free)) {
            expect(TokenKind::RBracket, "']'");
            out.push_back(std::make_unique<ast::FreeStmt>(name.text, name.location));
            return;
        }
        if (at(TokenKind::At)) {
            out.push_back(parseAssignment(name));
            return;
        }
        if (at(TokenKind::PercentT) || at(TokenKind::WordType) ||
            at(TokenKind::WordValue)) {
            const ast::VariableExpr::Access access =
                at(TokenKind::WordType) || at(TokenKind::PercentT)
                    ? ast::VariableExpr::Access::Type
                    : ast::VariableExpr::Access::Value;
            take();
            expect(TokenKind::RBracket, "']'");
            out.push_back(std::make_unique<ast::ExprStmt>(
                std::make_unique<ast::VariableExpr>(name.text, access, name.location),
                name.location));
            return;
        }
        if (accept(TokenKind::RBracket)) {
            out.push_back(std::make_unique<ast::CallStmt>(name.text, std::vector<ast::ExprPtr>{},
                                                          name.location));
            return;
        }
        if (accept(TokenKind::LBrace)) {
            std::vector<ast::ExprPtr> arguments;
            if (!at(TokenKind::RBrace)) {
                arguments.push_back(parseExpression(0));
                while (accept(TokenKind::Comma)) {
                    arguments.push_back(parseExpression(0));
                }
            }
            expect(TokenKind::RBrace, "'}'");
            expect(TokenKind::RBracket, "']'");
            out.push_back(
                std::make_unique<ast::CallStmt>(name.text, std::move(arguments), name.location));
            return;
        }
        error("EPAR007", "invalid variable or function access on '" + name.text + "'",
              current().location);
        skipTo(TokenKind::RBracket);
    }

    ast::StmtPtr parseAssignment(const Token& name) {
        take();  // '@'
        std::vector<std::string> edits;
        auto readEdit = [&]() {
            if (accept(TokenKind::WordType)) {
                edits.push_back("type");
                return;
            }
            if (accept(TokenKind::WordValue)) {
                edits.push_back("value");
                return;
            }
            error("EPAR009", "expected 'type' or 'value' after '@'", current().location);
        };
        readEdit();
        while (accept(TokenKind::Amp)) {
            readEdit();
        }
        expect(TokenKind::Colon, "':' after edit keywords");
        std::string type_name;
        if (typeKind(current().kind) != ast::TypeKind::Invalid) {
            type_name = expectTypeName();
            expect(TokenKind::Eq, "'='");
        }
        type_query_context_ =
            std::find(edits.begin(), edits.end(), "type") != edits.end() &&
            std::find(edits.begin(), edits.end(), "value") == edits.end();
        ast::ExprPtr value = parseExpression(0);
        type_query_context_ = false;
        expect(TokenKind::RBracket, "']'");
        return std::make_unique<ast::AssignStmt>(name.text, std::move(edits), type_name,
                                                 std::move(value), name.location);
    }

    ast::StmtPtr parseDeclaration() {
        const bool fully_const = accept(TokenKind::PercentC);
        expect(TokenKind::LBracket, "'['");
        const Token name = expect(TokenKind::Identifier, "variable name");
        expect(TokenKind::Colon, "':'");
        const bool const_type = accept(TokenKind::PercentC);
        const ast::TypeKind type = typeKind(current().kind);
        const std::string type_name = expectTypeName();
        expect(TokenKind::Eq, "'='");
        const bool const_value = accept(TokenKind::PercentC);
        ast::ExprPtr initializer = parseExpression(0);
        expect(TokenKind::RBracket, "']'");
        return std::make_unique<ast::DeclStmt>(name.text, type_name, type, std::move(initializer),
                                               const_type, const_value, fully_const,
                                               name.location);
    }

    std::vector<ast::StmtPtr> parseBundle() {
        expect(TokenKind::LBrace, "'{'");
        std::vector<ast::StmtPtr> declarations;
        if (!at(TokenKind::RBrace)) {
            declarations.push_back(parseDeclaration());
            while (accept(TokenKind::Comma)) {
                declarations.push_back(parseDeclaration());
            }
        }
        expect(TokenKind::RBrace, "'}'");
        return declarations;
    }

    void parseVisibility(std::vector<ast::StmtPtr>& out) {
        const Token directive = take();
        const ast::Visibility visibility = directive.kind == TokenKind::DollarGlobal
                                               ? ast::Visibility::Global
                                               : ast::Visibility::Local;
        if (at(TokenKind::KwFN) || (at(TokenKind::LBracket) && peek(1).kind == TokenKind::KwFN)) {
            out.push_back(parseFunction(visibility));
            return;
        }
        if (at(TokenKind::LBracket)) {
            auto declaration = parseDeclaration();
            if (auto* decl = dynamic_cast<ast::DeclStmt*>(declaration.get())) {
                decl->setVisibility(visibility);
            }
            out.push_back(std::move(declaration));
            return;
        }
        if (at(TokenKind::LBrace)) {
            std::vector<ast::StmtPtr> declarations = parseBundle();
            for (ast::StmtPtr& declaration : declarations) {
                if (auto* decl = dynamic_cast<ast::DeclStmt*>(declaration.get())) {
                    decl->setVisibility(visibility);
                }
                out.push_back(std::move(declaration));
            }
            return;
        }
        error("EPAR008", "expected a declaration or function after '" + directive.text + "'",
              current().location);
    }

    void parseDirectivePaths(std::vector<ast::StmtPtr>& out) {
        const Token directive = take();
        const auto kind = directive.kind == TokenKind::DollarInclude
                              ? ast::DirectiveStmt::DirectiveKind::Include
                              : ast::DirectiveStmt::DirectiveKind::Module;
        std::vector<std::string> arguments;
        if (accept(TokenKind::LBrace)) {
            while (!at(TokenKind::RBrace) && !atEnd()) {
                if (at(TokenKind::Path) || at(TokenKind::Identifier)) {
                    arguments.push_back(take().text);
                } else if (accept(TokenKind::Comma)) {
                    continue;
                } else {
                    error("EPAR011", "expected a file or module name in directive list",
                          current().location);
                    take();
                }
            }
            expect(TokenKind::RBrace, "'}'");
        } else if (at(TokenKind::Path) || at(TokenKind::Identifier)) {
            arguments.push_back(take().text);
        } else {
            error("EPAR011", "expected a file or module name after '" + directive.text + "'",
                  current().location);
        }
        out.push_back(
            std::make_unique<ast::DirectiveStmt>(kind, std::move(arguments), directive.location));
    }

    bool isClosingTag(const char* name) const {
        if (!at(TokenKind::LBracket) || peek(1).kind != TokenKind::Slash) {
            return false;
        }
        const TokenKind tag = peek(2).kind;
        if (std::string(name) == "FN") return tag == TokenKind::KwFN;
        if (std::string(name) == "IF") return tag == TokenKind::KwIF;
        if (std::string(name) == "ELIF") return tag == TokenKind::KwELIF;
        if (std::string(name) == "ELSE") return tag == TokenKind::KwELSE;
        if (std::string(name) == "FOR") return tag == TokenKind::KwFOR;
        return false;
    }

    void parseClosingTag(const char* name, const std::string& expected_name) {
        expect(TokenKind::LBracket, "'['");
        expect(TokenKind::Slash, "'/'");
        const Token tag = take();
        if (tag.text != name) {
            error("EPAR003", "expected closing tag [/" + std::string(name) + "] but found [/" +
                                 tag.text + "]",
                  tag.location);
        }
        if (std::string(name) == "FN") {
            expect(TokenKind::Colon, "':' in function closing tag");
            const Token closing_name = expect(TokenKind::Identifier, "function name");
            if (closing_name.text != expected_name) {
                error("EPAR003", "function closing tag name does not match '" + expected_name + "'",
                      closing_name.location);
            }
        }
        expect(TokenKind::RBracket, "']'");
    }

    std::vector<ast::StmtPtr> parseInlineBody() {
        expect(TokenKind::LBracket, "'['");
        if (accept(TokenKind::KwDO)) {
            expect(TokenKind::Colon, "':' after DO");
        }
        std::vector<ast::StmtPtr> body;
        while (!at(TokenKind::RBracket) && !atEnd()) {
            const std::size_t before = position_;
            parseStatement(body);
            if (position_ == before) {
                take();
            }
        }
        expect(TokenKind::RBracket, "']'");
        return body;
    }

    ast::StmtPtr parseFunction(ast::Visibility visibility) {
        const Token start = current();
        expect(TokenKind::LBracket, "'['");
        expect(TokenKind::KwFN, "'FN'");
        expect(TokenKind::Colon, "':'");
        const Token name = expect(TokenKind::Identifier, "function name");
        std::vector<ast::StmtPtr> parameters;
        const bool has_comma = accept(TokenKind::Comma);
        if (has_comma) {
            if (at(TokenKind::LBracket) && peek(1).kind == TokenKind::LBrace) {
                take();
                parameters = parseBundle();
                expect(TokenKind::RBracket, "']' after arguments");
            } else if (at(TokenKind::LBrace)) {
                parameters = parseBundle();
            } else if (at(TokenKind::LBracket)) {
                parameters.push_back(parseDeclaration());
            } else {
                error("EPAR013", "expected a declaration or bundle after ','", current().location);
            }
        }
        expect(TokenKind::RBracket, "']' after function header");

        if (visibility == ast::Visibility::Local && has_comma) {
            for (ast::StmtPtr& parameter : parameters) {
                if (auto* decl = dynamic_cast<ast::DeclStmt*>(parameter.get())) {
                    decl->setVisibility(ast::Visibility::Local);
                }
            }
            auto function = std::make_unique<ast::FunctionStmt>(
                name.text, visibility, std::move(parameters), std::vector<ast::StmtPtr>{},
                start.location);
            function->setLocalsOnly(true);
            return function;
        }

        std::vector<ast::StmtPtr> body;
        if (!isClosingTag("FN")) {
            if (at(TokenKind::LBracket) && peek(1).kind == TokenKind::KwDO) {
                std::vector<ast::StmtPtr> inline_body = parseInlineBody();
                for (ast::StmtPtr& statement : inline_body) {
                    body.push_back(std::move(statement));
                }
            }
            std::vector<ast::StmtPtr> rest =
                parseStatementsUntil([this] { return isClosingTag("FN") || atEnd(); });
            for (ast::StmtPtr& statement : rest) {
                body.push_back(std::move(statement));
            }
        }
        parseClosingTag("FN", name.text);
        return std::make_unique<ast::FunctionStmt>(name.text, visibility, std::move(parameters),
                                                   std::move(body), start.location);
    }

    bool atTaggedKeyword(TokenKind kind) const {
        return at(kind) || (at(TokenKind::LBracket) && peek(1).kind == kind);
    }

    void consumeTaggedKeyword(TokenKind kind) {
        if (at(TokenKind::LBracket)) {
            take();
        }
        take();
    }

    ast::StmtPtr parseIf() {
        const Token start = take();
        expect(TokenKind::Colon, "':'");
        ast::ExprPtr condition = parseExpression(0);
        std::vector<ast::StmtPtr> body;
        if (at(TokenKind::LBracket)) {
            std::vector<ast::StmtPtr> inline_body = parseInlineBody();
            for (ast::StmtPtr& statement : inline_body) {
                body.push_back(std::move(statement));
            }
        }
        expect(TokenKind::RBracket, "']' after IF header");
        std::vector<ast::StmtPtr> rest = parseStatementsUntil([this] {
            return isClosingTag("IF") || atTaggedKeyword(TokenKind::KwELIF) ||
                   atTaggedKeyword(TokenKind::KwELSE) || atEnd();
        });
        for (ast::StmtPtr& statement : rest) {
            body.push_back(std::move(statement));
        }
        parseClosingTag("IF", "");

        std::vector<ast::IfStmt::Branch> branches;
        branches.push_back({std::move(condition), std::move(body)});

        while (atTaggedKeyword(TokenKind::KwELIF)) {
            consumeTaggedKeyword(TokenKind::KwELIF);
            expect(TokenKind::Colon, "':'");
            ast::ExprPtr branch_condition = parseExpression(0);
            std::vector<ast::StmtPtr> branch_body;
            if (at(TokenKind::LBracket)) {
                std::vector<ast::StmtPtr> inline_body = parseInlineBody();
                for (ast::StmtPtr& statement : inline_body) {
                    branch_body.push_back(std::move(statement));
                }
            }
            expect(TokenKind::RBracket, "']' after ELIF header");
            std::vector<ast::StmtPtr> branch_rest = parseStatementsUntil([this] {
                return isClosingTag("ELIF") || atTaggedKeyword(TokenKind::KwELSE) || atEnd();
            });
            for (ast::StmtPtr& statement : branch_rest) {
                branch_body.push_back(std::move(statement));
            }
            parseClosingTag("ELIF", "");
            branches.push_back({std::move(branch_condition), std::move(branch_body)});
        }

        bool has_else = false;
        std::vector<ast::StmtPtr> else_body;
        if (atTaggedKeyword(TokenKind::KwELSE)) {
            consumeTaggedKeyword(TokenKind::KwELSE);
            expect(TokenKind::Colon, "':'");
            if (at(TokenKind::LBracket)) {
                std::vector<ast::StmtPtr> inline_body = parseInlineBody();
                for (ast::StmtPtr& statement : inline_body) {
                    else_body.push_back(std::move(statement));
                }
            }
            expect(TokenKind::RBracket, "']' after ELSE header");
            std::vector<ast::StmtPtr> rest =
                parseStatementsUntil([this] { return isClosingTag("ELSE") || atEnd(); });
            for (ast::StmtPtr& statement : rest) {
                else_body.push_back(std::move(statement));
            }
            parseClosingTag("ELSE", "");
            has_else = true;
        }
        return std::make_unique<ast::IfStmt>(std::move(branches), std::move(else_body), has_else,
                                             start.location);
    }

    ast::StmtPtr parseFor() {
        const Token start = take();
        expect(TokenKind::Colon, "':'");
        ast::ExprPtr counter = parseExpression(0);
        if (!at(TokenKind::PlusPlus) && !at(TokenKind::MinusMinus)) {
            error("EPAR012", "expected '++N' or '--N' step in FOR header", current().location);
        }
        const Token step_token = take();
        const Token step_value = expect(TokenKind::Integer, "loop step");
        const long long step = std::strtoll(step_value.text.c_str(), nullptr, 10);
        if (step <= 0) {
            error("EPAR012", "loop step must be a positive integer", step_value.location);
        }
        ast::ExprPtr limit = parseExpression(0);
        std::vector<ast::StmtPtr> body;
        if (at(TokenKind::LBracket)) {
            std::vector<ast::StmtPtr> inline_body = parseInlineBody();
            for (ast::StmtPtr& statement : inline_body) {
                body.push_back(std::move(statement));
            }
        }
        expect(TokenKind::RBracket, "']' after FOR header");
        std::vector<ast::StmtPtr> rest =
            parseStatementsUntil([this] { return isClosingTag("FOR") || atEnd(); });
        for (ast::StmtPtr& statement : rest) {
            body.push_back(std::move(statement));
        }
        parseClosingTag("FOR", "");
        return std::make_unique<ast::ForStmt>(std::move(counter), step_token.text, step,
                                              std::move(limit), std::move(body), start.location);
    }

    const std::vector<Token>& tokens_;
    std::size_t position_ = 0;
    diag::DiagnosticBag diagnostics_;
    bool is_module_ = false;
    bool type_query_context_ = false;
};

}  // namespace

ParseResult parse(const std::vector<Token>& tokens) {
    return Parser(tokens).run();
}

}  // namespace vx::parser
