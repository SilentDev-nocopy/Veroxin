#pragma once

#include <cstddef>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "diag/diagnostic.hpp"

namespace vx::ast {

using Location = diag::Location;

enum class TypeKind { Int, Flt, Bool, Str, Mod, Invalid };
const char* typeName(TypeKind type);

enum class Visibility { None, Global, Local };
const char* visibilityName(Visibility visibility);

class Expr {
public:
    enum class Kind { Literal, Variable, Unary, Binary };
    virtual ~Expr() = default;
    Kind kind() const { return kind_; }
    const Location& location() const { return location_; }
    virtual void dump(std::ostream& out, int indent) const = 0;

protected:
    Expr(Kind kind, Location location) : kind_(kind), location_(std::move(location)) {}

private:
    Kind kind_;
    Location location_;
};

using ExprPtr = std::unique_ptr<Expr>;

class LiteralExpr : public Expr {
public:
    LiteralExpr(TypeKind type, std::string value, Location location)
        : Expr(Kind::Literal, std::move(location)), type_(type), value_(std::move(value)) {}

    TypeKind type() const { return type_; }
    const std::string& value() const { return value_; }
    void dump(std::ostream& out, int indent) const override;

private:
    TypeKind type_;
    std::string value_;
};

class VariableExpr : public Expr {
public:
    enum class Access { Value, Type };
    VariableExpr(std::string name, Access access, Location location)
        : Expr(Kind::Variable, std::move(location)), name_(std::move(name)), access_(access) {}

    const std::string& name() const { return name_; }
    Access access() const { return access_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
    Access access_;
};

class UnaryExpr : public Expr {
public:
    UnaryExpr(std::string op, ExprPtr operand, Location location)
        : Expr(Kind::Unary, std::move(location)), op_(std::move(op)), operand_(std::move(operand)) {}

    const std::string& op() const { return op_; }
    const Expr& operand() const { return *operand_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string op_;
    ExprPtr operand_;
};

class BinaryExpr : public Expr {
public:
    BinaryExpr(std::string op, ExprPtr left, ExprPtr right, Location location)
        : Expr(Kind::Binary, std::move(location)),
          op_(std::move(op)),
          left_(std::move(left)),
          right_(std::move(right)) {}

    const std::string& op() const { return op_; }
    const Expr& left() const { return *left_; }
    const Expr& right() const { return *right_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string op_;
    ExprPtr left_;
    ExprPtr right_;
};

class Stmt {
public:
    enum class Kind {
        Decl,
        Assign,
        Print,
        Call,
        Free,
        Simple,
        Expression,
        If,
        For,
        Function,
        Directive,
    };
    virtual ~Stmt() = default;
    Kind kind() const { return kind_; }
    const Location& location() const { return location_; }
    virtual void dump(std::ostream& out, int indent) const = 0;

protected:
    Stmt(Kind kind, Location location) : kind_(kind), location_(std::move(location)) {}

private:
    Kind kind_;
    Location location_;
};

using StmtPtr = std::unique_ptr<Stmt>;

class DeclStmt : public Stmt {
public:
    DeclStmt(std::string name, std::string type_name, TypeKind type, ExprPtr initializer,
             bool const_type, bool const_value, bool fully_const, Location location)
        : Stmt(Kind::Decl, std::move(location)),
          name_(std::move(name)),
          type_name_(std::move(type_name)),
          type_(type),
          initializer_(std::move(initializer)),
          const_type_(const_type),
          const_value_(const_value),
          fully_const_(fully_const) {}

    const std::string& name() const { return name_; }
    const std::string& typeName() const { return type_name_; }
    TypeKind type() const { return type_; }
    const Expr* initializer() const { return initializer_.get(); }
    bool constType() const { return const_type_; }
    bool constValue() const { return const_value_; }
    bool fullyConst() const { return fully_const_; }
    Visibility visibility() const { return visibility_; }
    void setVisibility(Visibility visibility) { visibility_ = visibility; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
    std::string type_name_;
    TypeKind type_;
    ExprPtr initializer_;
    bool const_type_;
    bool const_value_;
    bool fully_const_;
    Visibility visibility_ = Visibility::None;
};

class AssignStmt : public Stmt {
public:
    AssignStmt(std::string name, std::vector<std::string> edits, std::string type_name,
               ExprPtr value, Location location)
        : Stmt(Kind::Assign, std::move(location)),
          name_(std::move(name)),
          edits_(std::move(edits)),
          type_name_(std::move(type_name)),
          value_(std::move(value)) {}

    const std::string& name() const { return name_; }
    const std::vector<std::string>& edits() const { return edits_; }
    const std::string& typeName() const { return type_name_; }
    const Expr& value() const { return *value_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
    std::vector<std::string> edits_;
    std::string type_name_;
    ExprPtr value_;
};

class PrintStmt : public Stmt {
public:
    PrintStmt(std::vector<ExprPtr> values, Location location)
        : Stmt(Kind::Print, std::move(location)), values_(std::move(values)) {}

    const std::vector<ExprPtr>& values() const { return values_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::vector<ExprPtr> values_;
};

class CallStmt : public Stmt {
public:
    CallStmt(std::string name, std::vector<ExprPtr> args, Location location)
        : Stmt(Kind::Call, std::move(location)), name_(std::move(name)), args_(std::move(args)) {}

    const std::string& name() const { return name_; }
    const std::vector<ExprPtr>& args() const { return args_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
    std::vector<ExprPtr> args_;
};

class FreeStmt : public Stmt {
public:
    FreeStmt(std::string name, Location location)
        : Stmt(Kind::Free, std::move(location)), name_(std::move(name)) {}

    const std::string& name() const { return name_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
};

class SimpleStmt : public Stmt {
public:
    enum class SimpleKind { Pass, Break, Skip };
    SimpleStmt(SimpleKind simple, Location location)
        : Stmt(Kind::Simple, std::move(location)), simple_(simple) {}

    SimpleKind simple() const { return simple_; }
    void dump(std::ostream& out, int indent) const override;

private:
    SimpleKind simple_;
};

class ExprStmt : public Stmt {
public:
    ExprStmt(ExprPtr expression, Location location)
        : Stmt(Kind::Expression, std::move(location)), expression_(std::move(expression)) {}

    const Expr& expression() const { return *expression_; }
    void dump(std::ostream& out, int indent) const override;

private:
    ExprPtr expression_;
};

class IfStmt : public Stmt {
public:
    struct Branch {
        ExprPtr condition;
        std::vector<StmtPtr> body;
    };

    IfStmt(std::vector<Branch> branches, std::vector<StmtPtr> else_body, bool has_else,
           Location location)
        : Stmt(Kind::If, std::move(location)),
          branches_(std::move(branches)),
          else_body_(std::move(else_body)),
          has_else_(has_else) {}

    const std::vector<Branch>& branches() const { return branches_; }
    const std::vector<StmtPtr>& elseBody() const { return else_body_; }
    bool hasElse() const { return has_else_; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::vector<Branch> branches_;
    std::vector<StmtPtr> else_body_;
    bool has_else_;
};

class ForStmt : public Stmt {
public:
    ForStmt(ExprPtr counter, std::string step_op, long long step, ExprPtr limit,
            std::vector<StmtPtr> body, Location location)
        : Stmt(Kind::For, std::move(location)),
          counter_(std::move(counter)),
          step_op_(std::move(step_op)),
          step_(step),
          limit_(std::move(limit)),
          body_(std::move(body)) {}

    const Expr& counter() const { return *counter_; }
    const std::string& stepOp() const { return step_op_; }
    long long step() const { return step_; }
    const Expr& limit() const { return *limit_; }
    const std::vector<StmtPtr>& body() const { return body_; }
    void dump(std::ostream& out, int indent) const override;

private:
    ExprPtr counter_;
    std::string step_op_;
    long long step_;
    ExprPtr limit_;
    std::vector<StmtPtr> body_;
};

class FunctionStmt : public Stmt {
public:
    FunctionStmt(std::string name, Visibility visibility, std::vector<StmtPtr> params,
                 std::vector<StmtPtr> body, Location location)
        : Stmt(Kind::Function, std::move(location)),
          name_(std::move(name)),
          visibility_(visibility),
          params_(std::move(params)),
          body_(std::move(body)) {}

    const std::string& name() const { return name_; }
    Visibility visibility() const { return visibility_; }
    const std::vector<StmtPtr>& params() const { return params_; }
    const std::vector<StmtPtr>& body() const { return body_; }
    bool localsOnly() const { return locals_only_; }
    void setLocalsOnly(bool locals_only) { locals_only_ = locals_only; }
    void dump(std::ostream& out, int indent) const override;

private:
    std::string name_;
    Visibility visibility_;
    std::vector<StmtPtr> params_;
    std::vector<StmtPtr> body_;
    bool locals_only_ = false;
};

class DirectiveStmt : public Stmt {
public:
    enum class DirectiveKind { Include, Module, ModuleFile, Manual };
    DirectiveStmt(DirectiveKind directive, std::vector<std::string> arguments, Location location)
        : Stmt(Kind::Directive, std::move(location)),
          directive_(directive),
          arguments_(std::move(arguments)) {}

    DirectiveKind directive() const { return directive_; }
    const std::vector<std::string>& arguments() const { return arguments_; }
    void dump(std::ostream& out, int indent) const override;

private:
    DirectiveKind directive_;
    std::vector<std::string> arguments_;
};

class Program {
public:
    void add(StmtPtr statement) { statements_.push_back(std::move(statement)); }
    void setStatements(std::vector<StmtPtr> statements) { statements_ = std::move(statements); }
    void setModule(bool is_module) { is_module_ = is_module; }
    const std::vector<StmtPtr>& statements() const { return statements_; }
    std::vector<StmtPtr>& editableStatements() { return statements_; }
    bool isModule() const { return is_module_; }
    void dump(std::ostream& out) const;

private:
    std::vector<StmtPtr> statements_;
    bool is_module_ = false;
};

}  // namespace vx::ast
