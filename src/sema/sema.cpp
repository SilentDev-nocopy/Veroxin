#include "sema/sema.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vx::sema {
namespace {

using ast::Expr;
using ast::Stmt;
using ast::TypeKind;
using ast::Visibility;

struct VariableInfo {
    TypeKind type = TypeKind::Invalid;
    bool const_type = false;
    bool const_value = false;
    bool fully_const = false;
    bool freed = false;
    bool used = false;
    bool in_local_function = false;
    const ast::DeclStmt* declaration = nullptr;
    diag::Location location;
};

struct FunctionInfo {
    std::vector<TypeKind> parameter_types;
    std::vector<std::string> parameter_names;
    std::vector<bool> has_default;
    Visibility visibility = Visibility::None;
    bool is_native = false;
    std::string origin_module;
    diag::Location location;
};

struct ExprInfo {
    TypeKind type = TypeKind::Invalid;
    bool type_descriptor = false;
    std::string type_source_name;
};

TypeKind typeFromName(const std::string& name) {
    if (name == "int") return TypeKind::Int;
    if (name == "flt") return TypeKind::Flt;
    if (name == "bool") return TypeKind::Bool;
    if (name == "str") return TypeKind::Str;
    if (name == "mod") return TypeKind::Mod;
    return TypeKind::Invalid;
}

bool numeric(TypeKind type) { return type == TypeKind::Int || type == TypeKind::Flt; }

bool convertible(TypeKind from, TypeKind to) {
    if (from == TypeKind::Invalid || to == TypeKind::Invalid) {
        return false;
    }
    if (from == to) {
        return true;
    }
    switch (from) {
        case TypeKind::Int: return to == TypeKind::Flt || to == TypeKind::Bool;
        case TypeKind::Flt: return to == TypeKind::Int;
        case TypeKind::Bool: return to == TypeKind::Int;
        default: return false;
    }
}

class Analyzer {
public:
    SemaResult run(const ast::Program& program) {
        collect(program);
        check(program);
        countUnused();
        return std::move(result_);
    }

private:
    using Scope = std::unordered_map<std::string, VariableInfo>;

    void error(const char* code, const std::string& message, const diag::Location& location) {
        result_.diagnostics.error(code, message, location);
    }

    VariableInfo* lookup(const std::string& name) {
        if (current_scope_ != nullptr) {
            auto local = current_scope_->find(name);
            if (local != current_scope_->end()) {
                return &local->second;
            }
        }
        auto global = globals_.find(name);
        return global == globals_.end() ? nullptr : &global->second;
    }

    void registerVariable(const ast::DeclStmt& declaration, Scope& scope, bool local_function) {
        if (scope.find(declaration.name()) != scope.end()) {
            error("ESEM002", "duplicate declaration of '" + declaration.name() + "'",
                  declaration.location());
            return;
        }
        scope.emplace(declaration.name(),
                      VariableInfo{declaration.type(), declaration.constType(),
                                   declaration.constValue(), declaration.fullyConst(), false,
                                   false, local_function, &declaration, declaration.location()});
    }

    void collect(const ast::Program& program) {
        for (const ast::StmtPtr& statement : program.statements()) {
            if (const auto* declaration = dynamic_cast<const ast::DeclStmt*>(statement.get())) {
                registerVariable(*declaration, globals_, false);
                continue;
            }
            if (const auto* function = dynamic_cast<const ast::FunctionStmt*>(statement.get())) {
                if (function->localsOnly() && !function->isNative()) {
                    continue;
                }
                FunctionInfo info;
                info.visibility = function->visibility();
                info.location = function->location();
                info.is_native = function->isNative();
                info.origin_module = function->originModule();
                for (const ast::StmtPtr& parameter : function->params()) {
                    const auto* decl = dynamic_cast<const ast::DeclStmt*>(parameter.get());
                    if (decl == nullptr) {
                        continue;
                    }
                    info.parameter_types.push_back(decl->type());
                    info.parameter_names.push_back(decl->name());
                    info.has_default.push_back(decl->initializer() != nullptr);
                }
                if (function->isNative()) {
                    if (functions_.find(function->name()) != functions_.end()) {
                        error("ESEM002", "duplicate native function '" + function->name() + "'",
                              function->location());
                        continue;
                    }
                    functions_.emplace(function->name(), std::move(info));
                    continue;
                }
                if (!function->originModule().empty()) {
                    if (function->visibility() == Visibility::Global) {
                        module_functions_[function->originModule()].emplace(function->name(),
                                                                             std::move(info));
                    }
                    continue;
                }
                if (functions_.find(function->name()) != functions_.end()) {
                    error("ESEM002", "duplicate function '" + function->name() + "'",
                          function->location());
                    continue;
                }
                functions_.emplace(function->name(), std::move(info));
                continue;
            }
            if (const auto* directive = dynamic_cast<const ast::DirectiveStmt*>(statement.get())) {
                if (directive->directive() == ast::DirectiveStmt::DirectiveKind::Module) {
                    for (const std::string& name : directive->arguments()) {
                        modules_.push_back(name);
                    }
                }
            }
        }
    }

    void check(const ast::Program& program) {
        current_scope_ = &globals_;
        for (const ast::StmtPtr& statement : program.statements()) {
            checkStatement(*statement);
        }
        current_scope_ = nullptr;
    }

    void checkStatement(const Stmt& statement) {
        switch (statement.kind()) {
            case Stmt::Kind::Decl: {
                const auto& declaration = static_cast<const ast::DeclStmt&>(statement);
                if (current_scope_ != &globals_) {
                    registerVariable(declaration, *current_scope_, in_local_function_);
                }
                checkInitializer(declaration);
                return;
            }
            case Stmt::Kind::Assign:
                checkAssignment(static_cast<const ast::AssignStmt&>(statement));
                return;
            case Stmt::Kind::Print:
                for (const ast::ExprPtr& value :
                     static_cast<const ast::PrintStmt&>(statement).values()) {
                    checkExpression(*value);
                }
                return;
            case Stmt::Kind::Call:
                checkCall(static_cast<const ast::CallStmt&>(statement));
                return;
            case Stmt::Kind::ModuleCall:
                checkModuleCall(static_cast<const ast::ModuleCallStmt&>(statement));
                return;
            case Stmt::Kind::Free:
                checkFree(static_cast<const ast::FreeStmt&>(statement));
                return;
            case Stmt::Kind::Simple: {
                const auto simple = static_cast<const ast::SimpleStmt&>(statement).simple();
                if ((simple == ast::SimpleStmt::SimpleKind::Break ||
                     simple == ast::SimpleStmt::SimpleKind::Skip) &&
                    loop_depth_ == 0) {
                    error("ESEM012", "BREAK and SKIP are only valid inside a FOR loop",
                          statement.location());
                }
                return;
            }
            case Stmt::Kind::Expression:
                checkExpression(static_cast<const ast::ExprStmt&>(statement).expression());
                return;
            case Stmt::Kind::If:
                checkIf(static_cast<const ast::IfStmt&>(statement));
                return;
            case Stmt::Kind::For:
                checkFor(static_cast<const ast::ForStmt&>(statement));
                return;
            case Stmt::Kind::Function:
                checkFunction(static_cast<const ast::FunctionStmt&>(statement));
                return;
            case Stmt::Kind::Directive:
                checkDirective(static_cast<const ast::DirectiveStmt&>(statement));
                return;
        }
    }

    void checkInitializer(const ast::DeclStmt& declaration) {
        const ast::Expr* initializer = declaration.initializer();
        if (initializer == nullptr) {
            return;
        }
        const ExprInfo value = checkExpression(*initializer);
        if (value.type_descriptor) {
            error("ESEM003", "a type query cannot initialize a variable", initializer->location());
            return;
        }
        if (value.type != TypeKind::Invalid && !convertible(value.type, declaration.type())) {
            error("ESEM003", "cannot initialize " + std::string(ast::typeName(declaration.type())) +
                                 " with " + std::string(ast::typeName(value.type)),
                  initializer->location());
            return;
        }
        if (declaration.type() == TypeKind::Mod) {
            const auto* literal = dynamic_cast<const ast::LiteralExpr*>(initializer);
            if (literal == nullptr || literal->type() != TypeKind::Mod ||
                std::find(modules_.begin(), modules_.end(), literal->value()) == modules_.end()) {
                error("ESEM013", "unknown module '" +
                                     (literal == nullptr ? "" : literal->value()) + "'",
                      initializer->location());
            }
        }
    }

    ExprInfo checkExpression(const Expr& expression, bool allow_type_query = false) {
        ExprInfo result;
        switch (expression.kind()) {
            case Expr::Kind::Literal: {
                const auto& literal = static_cast<const ast::LiteralExpr&>(expression);
                result.type = literal.type();
                return result;
            }
            case Expr::Kind::Variable: {
                const auto& variable = static_cast<const ast::VariableExpr&>(expression);
                VariableInfo* info = lookup(variable.name());
                if (info == nullptr) {
                    error("ESEM001", "unknown variable '" + variable.name() + "'",
                          expression.location());
                    return result;
                }
                info->used = true;
                if (info->freed) {
                    error("ESEM007", "use of freed variable '" + variable.name() + "'",
                          expression.location());
                    return result;
                }
                if (variable.access() == ast::VariableExpr::Access::Type) {
                    if (!allow_type_query) {
                        error("ESEM014", "a type query is only valid in @type edits",
                              expression.location());
                        return result;
                    }
                    result.type_descriptor = true;
                    result.type_source_name = variable.name();
                    return result;
                }
                result.type = info->type;
                return result;
            }
            case Expr::Kind::Unary: {
                const auto& unary = static_cast<const ast::UnaryExpr&>(expression);
                ExprInfo operand = checkExpression(unary.operand());
                if (operand.type_descriptor) {
                    error("ESEM014", "a type query cannot be used as an operand",
                          expression.location());
                    return result;
                }
                if (operand.type == TypeKind::Invalid) {
                    return result;
                }
                if (unary.op() == "!") {
                    if (operand.type != TypeKind::Bool) {
                        error("ESEM004", "'!' requires a bool operand", expression.location());
                        return result;
                    }
                    result.type = TypeKind::Bool;
                } else {
                    if (!numeric(operand.type)) {
                        error("ESEM004", "unary '-' requires a numeric operand",
                              expression.location());
                        return result;
                    }
                    result.type = operand.type;
                }
                return result;
            }
            case Expr::Kind::Binary: {
                const auto& binary = static_cast<const ast::BinaryExpr&>(expression);
                ExprInfo left = checkExpression(binary.left());
                ExprInfo right = checkExpression(binary.right());
                if (left.type_descriptor || right.type_descriptor) {
                    error("ESEM014", "a type query cannot be used as an operand",
                          expression.location());
                    return result;
                }
                if (left.type == TypeKind::Invalid || right.type == TypeKind::Invalid) {
                    return result;
                }
                const std::string& op = binary.op();
                if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
                    if (!numeric(left.type) || !numeric(right.type)) {
                        error("ESEM004", "arithmetic requires numeric operands",
                              expression.location());
                        return result;
                    }
                    result.type = (left.type == TypeKind::Flt || right.type == TypeKind::Flt)
                                      ? TypeKind::Flt
                                      : TypeKind::Int;
                    return result;
                }
                if (op == "&&" || op == "||") {
                    if (left.type != TypeKind::Bool || right.type != TypeKind::Bool) {
                        error("ESEM004", "logical operators require bool operands",
                              expression.location());
                        return result;
                    }
                    result.type = TypeKind::Bool;
                    return result;
                }
                if (op == "==" || op == "!=") {
                    if (left.type != right.type && !(numeric(left.type) && numeric(right.type))) {
                        error("ESEM004", "incompatible types in comparison",
                              expression.location());
                        return result;
                    }
                    result.type = TypeKind::Bool;
                    return result;
                }
                if (op == "<" || op == "!<" || op == ">" || op == "!>" || op == "<=" ||
                    op == ">=") {
                    if (!numeric(left.type) || !numeric(right.type)) {
                        error("ESEM004", "ordering comparisons require numeric operands",
                              expression.location());
                        return result;
                    }
                    result.type = TypeKind::Bool;
                    return result;
                }
                error("ESEM004", "unknown operator '" + op + "'", expression.location());
                return result;
            }
        }
        return result;
    }

    void checkAssignment(const ast::AssignStmt& statement) {
        VariableInfo* variable = lookup(statement.name());
        if (variable == nullptr) {
            error("ESEM001", "unknown variable '" + statement.name() + "'",
                  statement.location());
            return;
        }
        if (variable->freed) {
            error("ESEM007", "use of freed variable '" + statement.name() + "'",
                  statement.location());
            return;
        }
        const bool edits_type =
            std::find(statement.edits().begin(), statement.edits().end(), "type") !=
            statement.edits().end();
        const bool edits_value =
            std::find(statement.edits().begin(), statement.edits().end(), "value") !=
            statement.edits().end();
        if (edits_type && (variable->const_type || variable->fully_const)) {
            error("ESEM006", "cannot change the type of a constant-type variable",
                  statement.location());
        }
        if (edits_value && (variable->const_value || variable->fully_const)) {
            error("ESEM006", "cannot change the value of a constant-value variable",
                  statement.location());
        }
        const bool is_global =
            current_scope_ == nullptr || current_scope_ == &globals_ ||
            current_scope_->find(statement.name()) == current_scope_->end();
        if (edits_type && is_global && !current_function_.empty()) {
            // Functions are compiled against one fixed type per global, so a type change
            // inside a function body could not be observed consistently by every caller.
            error("ESEM020",
                  "cannot change the type of global variable '" + statement.name() +
                      "' inside a function",
                  statement.location());
            return;
        }

        const ExprInfo source = checkExpression(statement.value(), true);
        TypeKind source_type = source.type;
        if (source.type_descriptor) {
            VariableInfo* origin = lookup(source.type_source_name);
            if (origin == nullptr) {
                error("ESEM001", "unknown variable '" + source.type_source_name + "'",
                      statement.location());
                return;
            }
            origin->used = true;
            if (origin->freed) {
                error("ESEM007", "use of freed variable '" + origin->declaration->name() + "'",
                      statement.location());
                return;
            }
            source_type = origin->type;
        }
        if (source.type == TypeKind::Invalid && !source.type_descriptor) {
            return;
        }

        const TypeKind annotated = typeFromName(statement.typeName());
        TypeKind target_type = variable->type;
        if (edits_type) {
            const TypeKind new_type = statement.typeName().empty() ? source_type : annotated;
            if (new_type != TypeKind::Invalid && !convertible(variable->type, new_type)) {
                error("ESEM003", "cannot convert " + std::string(ast::typeName(variable->type)) +
                                     " to " + std::string(ast::typeName(new_type)),
                      statement.location());
                return;
            }
            variable->type = new_type;
            target_type = new_type;
        } else if (!statement.typeName().empty() && annotated != TypeKind::Invalid &&
                   annotated != variable->type && !convertible(annotated, variable->type)) {
            error("ESEM003", "annotation " + std::string(ast::typeName(annotated)) +
                                 " does not match " + std::string(ast::typeName(variable->type)),
                  statement.location());
            return;
        }
        if (edits_value && !convertible(source_type, target_type)) {
            error("ESEM003", "cannot assign " + std::string(ast::typeName(source_type)) + " to " +
                                 std::string(ast::typeName(target_type)),
                  statement.location());
        }
    }

    void checkCall(const ast::CallStmt& statement) {
        auto function = functions_.find(statement.name());
        if (function == functions_.end()) {
            error("ESEM009", "unknown function '" + statement.name() + "'",
                  statement.location());
            return;
        }
        const FunctionInfo& info = function->second;
        if (info.is_native && info.origin_module != current_module_) {
            error("ESEM017", "native helper '" + statement.name() +
                                 "' is private to module '" + info.origin_module + "'",
                  statement.location());
        }
        if (statement.args().size() > info.parameter_types.size()) {
            error("ESEM010", "too many arguments in call to '" + statement.name() + "'",
                  statement.location());
        }
        const std::size_t count =
            std::min(statement.args().size(), info.parameter_types.size());
        for (std::size_t i = 0; i < count; ++i) {
            const ExprInfo argument = checkExpression(*statement.args()[i]);
            if (argument.type != TypeKind::Invalid &&
                !convertible(argument.type, info.parameter_types[i])) {
                error("ESEM010", "argument " + std::to_string(i + 1) + " of '" +
                                     statement.name() + "' has the wrong type",
                      statement.args()[i]->location());
            }
        }
        for (std::size_t i = count; i < info.parameter_types.size(); ++i) {
            if (!info.has_default[i]) {
                error("ESEM010", "missing argument " + std::to_string(i + 1) + " in call to '" +
                                     statement.name() + "'",
                      statement.location());
            }
        }
    }

    void checkModuleCall(const ast::ModuleCallStmt& statement) {
        if (std::find(modules_.begin(), modules_.end(), statement.module()) == modules_.end()) {
            error("ESEM018", "unknown module '" + statement.module() + "'", statement.location());
            return;
        }
        const auto module = module_functions_.find(statement.module());
        if (module == module_functions_.end()) {
            error("ESEM019", "module '" + statement.module() + "' exports no functions",
                  statement.location());
            return;
        }
        const auto function = module->second.find(statement.function());
        if (function == module->second.end()) {
            error("ESEM019", "unknown function '" + statement.function() + "' in module '" +
                                 statement.module() + "'",
                  statement.location());
            return;
        }
        const FunctionInfo& info = function->second;
        std::vector<bool> provided(info.parameter_names.size(), false);
        for (const ast::TypedArgument& argument : statement.arguments()) {
            const auto parameter = std::find(info.parameter_names.begin(),
                                             info.parameter_names.end(), argument.name);
            if (parameter == info.parameter_names.end()) {
                error("ESEM019", "unknown parameter '" + argument.name + "' in module function '" +
                                     statement.function() + "'",
                      argument.location);
                continue;
            }
            const std::size_t index =
                static_cast<std::size_t>(parameter - info.parameter_names.begin());
            if (provided[index]) {
                error("ESEM019", "duplicate parameter '" + argument.name + "' in module function '" +
                                     statement.function() + "'",
                      argument.location);
                continue;
            }
            provided[index] = true;
            const ExprInfo value = checkExpression(*argument.value);
            if (argument.type != TypeKind::Invalid && value.type != TypeKind::Invalid &&
                argument.type != value.type) {
                error("ESEM019", "type annotation does not match value of parameter '" +
                                     argument.name + "'",
                      argument.location);
            }
            if (value.type != TypeKind::Invalid &&
                !convertible(value.type, info.parameter_types[index])) {
                error("ESEM019", "parameter '" + argument.name + "' has the wrong type",
                      argument.location);
            }
        }
        for (std::size_t index = 0; index < provided.size(); ++index) {
            if (!provided[index] && !info.has_default[index]) {
                error("ESEM019", "missing parameter '" + info.parameter_names[index] + "' in '" +
                                     statement.function() + "'",
                      statement.location());
            }
        }
    }

    void checkFree(const ast::FreeStmt& statement) {
        VariableInfo* variable = lookup(statement.name());
        if (variable == nullptr) {
            error("ESEM001", "unknown variable '" + statement.name() + "'",
                  statement.location());
            return;
        }
        if (variable->freed) {
            error("ESEM008", "variable '" + statement.name() + "' is already freed",
                  statement.location());
            return;
        }
        variable->freed = true;
    }

    void checkIf(const ast::IfStmt& statement) {
        for (const ast::IfStmt::Branch& branch : statement.branches()) {
            const ExprInfo condition = checkExpression(*branch.condition);
            if (condition.type != TypeKind::Invalid && condition.type != TypeKind::Bool) {
                error("ESEM005", "IF condition must be bool", branch.condition->location());
            }
            for (const ast::StmtPtr& nested : branch.body) {
                checkStatement(*nested);
            }
        }
        for (const ast::StmtPtr& nested : statement.elseBody()) {
            checkStatement(*nested);
        }
        bool all_empty = statement.elseBody().empty() || !statement.hasElse();
        for (const ast::IfStmt::Branch& branch : statement.branches()) {
            if (!branch.body.empty()) {
                all_empty = false;
            }
        }
        if (all_empty) {
            ++result_.empty_branches;
        }
    }

    void checkFor(const ast::ForStmt& statement) {
        const auto* counter = dynamic_cast<const ast::VariableExpr*>(&statement.counter());
        if (counter == nullptr || counter->access() != ast::VariableExpr::Access::Value) {
            error("ESEM011", "FOR counter must be an int variable", statement.location());
        } else {
            VariableInfo* variable = lookup(counter->name());
            if (variable != nullptr && variable->type != TypeKind::Int) {
                error("ESEM011", "FOR counter '" + counter->name() + "' must be an int",
                      statement.location());
            }
        }
        const ExprInfo limit = checkExpression(statement.limit());
        if (limit.type != TypeKind::Invalid && limit.type != TypeKind::Int) {
            error("ESEM011", "FOR limit must be an int expression", statement.location());
        }
        ++loop_depth_;
        for (const ast::StmtPtr& nested : statement.body()) {
            checkStatement(*nested);
        }
        --loop_depth_;
    }

    void checkFunction(const ast::FunctionStmt& statement) {
        if (statement.isNative()) {
            return;
        }
        Scope* previous_scope = current_scope_;
        const std::string previous_function = current_function_;
        const std::string previous_module = current_module_;
        const bool previous_local = in_local_function_;

        current_function_ = statement.name();
        current_module_ = statement.originModule();
        Scope& scope = function_scopes_[current_function_];
        current_scope_ = &scope;
        in_local_function_ = statement.visibility() == Visibility::Local;
        for (auto& entry : scope) {
            entry.second.freed = false;
        }
        for (const ast::StmtPtr& parameter : statement.params()) {
            const auto* declaration = dynamic_cast<const ast::DeclStmt*>(parameter.get());
            if (declaration != nullptr) {
                registerVariable(*declaration, scope, in_local_function_);
                checkInitializer(*declaration);
            }
        }
        for (const ast::StmtPtr& nested : statement.body()) {
            checkStatement(*nested);
        }
        current_scope_ = previous_scope;
        current_function_ = previous_function;
        current_module_ = previous_module;
        in_local_function_ = previous_local;
    }

    void checkDirective(const ast::DirectiveStmt& statement) {
        using Kind = ast::DirectiveStmt::DirectiveKind;
        switch (statement.directive()) {
            case Kind::Manual:
                error("ESEM015", "!Manual! is reserved for a future version",
                      statement.location());
                return;
            case Kind::Include:
                for (const std::string& path : statement.arguments()) {
                    if (path.size() < 5 || path.substr(path.size() - 4) != ".vex") {
                        error("ESEM016", "include path must end with .vex: " + path,
                              statement.location());
                    }
                }
                return;
            default:
                return;
        }
    }

    void countUnused() {
        auto count = [this](const Scope& scope) {
            for (const auto& entry : scope) {
                const VariableInfo& info = entry.second;
                if (!info.used && !info.in_local_function) {
                    ++result_.unused_variables;
                }
            }
        };
        count(globals_);
        for (const auto& entry : function_scopes_) {
            count(entry.second);
        }
    }

    SemaResult result_;
    Scope globals_;
    std::map<std::string, Scope> function_scopes_;
    std::unordered_map<std::string, FunctionInfo> functions_;
    std::map<std::string, std::map<std::string, FunctionInfo>> module_functions_;
    std::vector<std::string> modules_;
    Scope* current_scope_ = nullptr;
    std::string current_function_;
    std::string current_module_;
    bool in_local_function_ = false;
    int loop_depth_ = 0;
};

}  // namespace

SemaResult analyze(const ast::Program& program) {
    return Analyzer().run(program);
}

}  // namespace vx::sema
