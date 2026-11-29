#include "ast/ast.hpp"

#include <string>

namespace vx::ast {
namespace {

void pad(std::ostream& out, int indent) {
    for (int i = 0; i < indent; ++i) {
        out << "  ";
    }
}

std::string loc(const Location& location) {
    return "@L" + std::to_string(location.line) + ":C" + std::to_string(location.column);
}

void child(std::ostream& out, int indent, const char* label, const Expr& expr) {
    pad(out, indent);
    out << label << '\n';
    expr.dump(out, indent + 1);
}

void children(std::ostream& out, int indent, const std::vector<StmtPtr>& statements) {
    for (const StmtPtr& statement : statements) {
        statement->dump(out, indent);
    }
}

}  // namespace

const char* typeName(TypeKind type) {
    switch (type) {
        case TypeKind::Int: return "int";
        case TypeKind::Flt: return "flt";
        case TypeKind::Bool: return "bool";
        case TypeKind::Str: return "str";
        case TypeKind::Mod: return "mod";
        case TypeKind::Invalid: return "invalid";
    }
    return "invalid";
}

const char* visibilityName(Visibility visibility) {
    switch (visibility) {
        case Visibility::None: return "none";
        case Visibility::Global: return "global";
        case Visibility::Local: return "local";
    }
    return "none";
}

void LiteralExpr::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Literal " << typeName(type_) << " \"" << value_ << "\" " << loc(location()) << '\n';
}

void VariableExpr::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Variable " << name_ << " ["
        << (access_ == Access::Value ? "value" : "type") << "] " << loc(location()) << '\n';
}

void UnaryExpr::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Unary " << op_ << ' ' << loc(location()) << '\n';
    operand_->dump(out, indent + 1);
}

void BinaryExpr::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Binary " << op_ << ' ' << loc(location()) << '\n';
    left_->dump(out, indent + 1);
    right_->dump(out, indent + 1);
}

void DeclStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Decl " << name_ << ' ' << type_name_;
    if (visibility_ != Visibility::None) out << ' ' << visibilityName(visibility_);
    if (const_type_) out << " const-type";
    if (const_value_) out << " const-value";
    if (fully_const_) out << " fully-const";
    out << ' ' << loc(location()) << '\n';
    if (initializer_) {
        child(out, indent + 1, "init", *initializer_);
    }
}

void AssignStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Assign " << name_ << " [";
    for (std::size_t i = 0; i < edits_.size(); ++i) {
        if (i != 0) out << '&';
        out << edits_[i];
    }
    out << "] " << type_name_ << ' ' << loc(location()) << '\n';
    child(out, indent + 1, "value", value());
}

void PrintStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Print " << values_.size() << ' ' << loc(location()) << '\n';
    for (const ExprPtr& value : values_) {
        value->dump(out, indent + 1);
    }
}

void CallStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Call " << name_ << " " << args_.size() << ' ' << loc(location()) << '\n';
    for (const ExprPtr& arg : args_) {
        arg->dump(out, indent + 1);
    }
}

void ModuleCallStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "ModuleCall " << module_ << '.' << function_ << ' ' << arguments_.size() << ' '
        << loc(location()) << '\n';
    for (const TypedArgument& argument : arguments_) {
        pad(out, indent + 1);
        out << "Arg " << argument.name << ' ' << argument.type_name << '\n';
        argument.value->dump(out, indent + 2);
    }
}

void FreeStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Free " << name_ << ' ' << loc(location()) << '\n';
}

void SimpleStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    switch (simple_) {
        case SimpleKind::Pass: out << "Pass"; break;
        case SimpleKind::Break: out << "Break"; break;
        case SimpleKind::Skip: out << "Skip"; break;
    }
    out << ' ' << loc(location()) << '\n';
}

void ExprStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Expression " << loc(location()) << '\n';
    expression_->dump(out, indent + 1);
}

void IfStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "If " << branches_.size() << (has_else_ ? " +else" : "") << ' ' << loc(location())
        << '\n';
    for (const Branch& branch : branches_) {
        pad(out, indent + 1);
        out << "Branch\n";
        child(out, indent + 2, "cond", *branch.condition);
        pad(out, indent + 2);
        out << "body\n";
        children(out, indent + 3, branch.body);
    }
    if (has_else_) {
        pad(out, indent + 1);
        out << "Else\n";
        pad(out, indent + 2);
        out << "body\n";
        children(out, indent + 3, else_body_);
    }
}

void ForStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "For " << step_op_ << step_ << ' ' << loc(location()) << '\n';
    child(out, indent + 1, "counter", *counter_);
    child(out, indent + 1, "limit", *limit_);
    pad(out, indent + 1);
    out << "body\n";
    children(out, indent + 2, body_);
}

void FunctionStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    out << "Function " << name_ << ' ' << visibilityName(visibility_) << " params="
        << params_.size() << (locals_only_ ? " locals-only" : "")
        << (is_native_ ? " native=" + native_symbol_ : "")
        << (!origin_module_.empty() ? " module=" + origin_module_ : "") << ' '
        << loc(location()) << '\n';
    if (!params_.empty()) {
        pad(out, indent + 1);
        out << "params\n";
        children(out, indent + 2, params_);
    }
    children(out, indent + 1, body_);
}

void DirectiveStmt::dump(std::ostream& out, int indent) const {
    pad(out, indent);
    switch (directive_) {
        case DirectiveKind::Include: out << "Directive Include"; break;
        case DirectiveKind::Module: out << "Directive Module"; break;
        case DirectiveKind::ModuleFile: out << "Directive ModuleFile"; break;
        case DirectiveKind::Manual: out << "Directive Manual"; break;
    }
    for (const std::string& argument : arguments_) {
        out << ' ' << argument;
    }
    out << ' ' << loc(location()) << '\n';
}

void Program::dump(std::ostream& out) const {
    out << "Program" << (is_module_ ? " module" : "") << '\n';
    children(out, 1, statements_);
}

}  // namespace vx::ast
