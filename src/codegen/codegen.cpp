#include "codegen/codegen.hpp"

#include "ast/native_abi.hpp"

#include <llvm/Config/llvm-config.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/TargetParser/Triple.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vx::codegen {
namespace {

using ast::AbiKind;
using ast::Expr;
using ast::ExprPtr;
using ast::Stmt;
using ast::StmtPtr;
using ast::TypeKind;

struct Variable {
    llvm::Value* storage = nullptr;
    TypeKind type = TypeKind::Invalid;
};

struct Value {
    llvm::Value* ir = nullptr;
    TypeKind type = TypeKind::Invalid;
    bool type_descriptor = false;
    std::string source_name;
};

struct FunctionInfo {
    llvm::Function* function = nullptr;
    std::vector<const ast::DeclStmt*> params;
    bool is_main = false;
    bool is_native = false;
    std::string result_global;
    std::string origin_module;
    std::vector<ast::AbiKind> param_abis;
    ast::AbiKind result_abi = ast::AbiKind::Void;
};

struct LoopInfo {
    llvm::BasicBlock* break_to = nullptr;
    llvm::BasicBlock* continue_to = nullptr;
};

TypeKind typeFromName(const std::string& name) {
    if (name == "int") return TypeKind::Int;
    if (name == "flt") return TypeKind::Flt;
    if (name == "bool") return TypeKind::Bool;
    if (name == "str") return TypeKind::Str;
    if (name == "mod") return TypeKind::Mod;
    return TypeKind::Invalid;
}

class Generator {
public:
    Generator(const ast::Program& program, const std::string& triple)
        : program_(program), module_("veroxin", context_), builder_(context_) {
#if LLVM_VERSION_MAJOR >= 21
        module_.setTargetTriple(llvm::Triple(triple));
#else
        module_.setTargetTriple(triple);
#endif
    }

    CodegenResult run() {
        declarePrintf();
        declareGlobals();
        declareFunctions();

        init_ = llvm::Function::Create(llvm::FunctionType::get(voidType(), {}, false),
                                       llvm::GlobalValue::InternalLinkage, "__vx_init", module_);
        llvm::BasicBlock::Create(context_, "entry", init_);

        current_function_ = init_;
        builder_.SetInsertPoint(&init_->getEntryBlock());
        for (const StmtPtr& statement : program_.statements()) {
            if (dynamic_cast<const ast::FunctionStmt*>(statement.get()) != nullptr ||
                dynamic_cast<const ast::DirectiveStmt*>(statement.get()) != nullptr) {
                continue;
            }
            generateStatement(*statement);
        }
        if (!hasTerminator()) {
            builder_.CreateRetVoid();
        }
        current_function_ = nullptr;

        for (const StmtPtr& statement : program_.statements()) {
            const auto* function = dynamic_cast<const ast::FunctionStmt*>(statement.get());
            if (function != nullptr && !function->localsOnly()) {
                generateFunction(*function);
            }
        }
        if (!has_main_ && !program_.isModule()) {
            createSyntheticMain();
        }

        std::string ir;
        llvm::raw_string_ostream out(ir);
        module_.print(out, nullptr);
        out.flush();
        return {std::move(ir), std::move(diagnostics_)};
    }

private:
    llvm::Type* intType() { return llvm::Type::getInt32Ty(context_); }
    llvm::Type* doubleType() { return llvm::Type::getDoubleTy(context_); }
    llvm::Type* boolType() { return llvm::Type::getInt1Ty(context_); }
    llvm::Type* ptrType() { return llvm::PointerType::getUnqual(context_); }
    llvm::Type* voidType() { return llvm::Type::getVoidTy(context_); }

    llvm::Type* llvmType(TypeKind type) {
        switch (type) {
            case TypeKind::Int: return intType();
            case TypeKind::Flt: return doubleType();
            case TypeKind::Bool: return boolType();
            case TypeKind::Str:
            case TypeKind::Mod:
            case TypeKind::Invalid: return ptrType();
        }
        return ptrType();
    }

    llvm::Type* llvmAbiType(AbiKind abi) {
        switch (abi) {
            case AbiKind::Void: return voidType();
            case AbiKind::Bool: return boolType();
            case AbiKind::I8:
            case AbiKind::U8: return llvm::Type::getInt8Ty(context_);
            case AbiKind::I16:
            case AbiKind::U16: return llvm::Type::getInt16Ty(context_);
            case AbiKind::I32:
            case AbiKind::U32: return intType();
            case AbiKind::I64:
            case AbiKind::U64: return llvm::Type::getInt64Ty(context_);
            case AbiKind::F32: return llvm::Type::getFloatTy(context_);
            case AbiKind::F64: return doubleType();
            case AbiKind::Ptr: return ptrType();
            case AbiKind::Invalid: return ptrType();
        }
        return ptrType();
    }

    static bool isSignedAbi(AbiKind abi) {
        return abi == AbiKind::I8 || abi == AbiKind::I16 || abi == AbiKind::I32 ||
               abi == AbiKind::I64;
    }

    llvm::Value* coerceToAbi(const Value& value, AbiKind abi) {
        if (value.ir == nullptr || value.type_descriptor) {
            return value.ir;
        }
        llvm::Type* target = llvmAbiType(abi);
        llvm::Type* source = value.ir->getType();
        if (source == target) {
            return value.ir;
        }
        if (abi == AbiKind::Bool && source->isIntegerTy()) {
            if (source->isIntegerTy(1)) {
                return value.ir;
            }
            return builder_.CreateICmpNE(value.ir, llvm::ConstantInt::get(source, 0));
        }
        if (target->isIntegerTy() && source->isIntegerTy()) {
            const auto* from = llvm::cast<llvm::IntegerType>(source);
            const auto* to = llvm::cast<llvm::IntegerType>(target);
            if (from->getBitWidth() < to->getBitWidth()) {
                return isSignedAbi(abi) ? builder_.CreateSExt(value.ir, target)
                                        : builder_.CreateZExt(value.ir, target);
            }
            if (from->getBitWidth() > to->getBitWidth()) {
                return builder_.CreateTrunc(value.ir, target);
            }
            return value.ir;
        }
        if (abi == AbiKind::F32 && source->isDoubleTy()) {
            return builder_.CreateFPTrunc(value.ir, target);
        }
        if (abi == AbiKind::F64 && source->isFloatTy()) {
            return builder_.CreateFPExt(value.ir, target);
        }
        if (abi == AbiKind::F64 && source->isIntegerTy()) {
            return builder_.CreateSIToFP(value.ir, target);
        }
        return value.ir;
    }

    llvm::Value* coerceFromAbi(llvm::Value* value, AbiKind abi, TypeKind target_type) {
        if (value == nullptr) {
            return nullptr;
        }
        llvm::Type* target = llvmType(target_type);
        llvm::Type* source = value->getType();
        if (source == target) {
            return value;
        }
        if (target->isIntegerTy(1) && source->isIntegerTy()) {
            return builder_.CreateICmpNE(value, llvm::ConstantInt::get(source, 0));
        }
        if (target->isIntegerTy() && source->isIntegerTy()) {
            const auto* from = llvm::cast<llvm::IntegerType>(source);
            const auto* to = llvm::cast<llvm::IntegerType>(target);
            if (from->getBitWidth() > to->getBitWidth()) {
                return builder_.CreateTrunc(value, target);
            }
            if (from->getBitWidth() < to->getBitWidth()) {
                return isSignedAbi(abi) ? builder_.CreateSExt(value, target)
                                        : builder_.CreateZExt(value, target);
            }
            return value;
        }
        if (target->isDoubleTy() && source->isFloatTy()) {
            return builder_.CreateFPExt(value, target);
        }
        if (target->isDoubleTy() && source->isIntegerTy()) {
            return builder_.CreateSIToFP(value, target);
        }
        return value;
    }

    void error(const char* code, const std::string& message, const diag::Location& location) {
        diagnostics_.error(code, message, location);
    }

    void declarePrintf() {
        auto* type = llvm::FunctionType::get(intType(), {ptrType()}, true);
        printf_ = llvm::Function::Create(type, llvm::GlobalValue::ExternalLinkage, "printf",
                                         module_);
    }

    void declareGlobals() {
        for (const StmtPtr& statement : program_.statements()) {
            const auto* declaration = dynamic_cast<const ast::DeclStmt*>(statement.get());
            if (declaration == nullptr) {
                continue;
            }
            llvm::Type* type = llvmType(declaration->type());
            auto* global = new llvm::GlobalVariable(module_, type, false,
                                                    llvm::GlobalValue::ExternalLinkage,
                                                    llvm::Constant::getNullValue(type),
                                                    declaration->name());
            globals_.emplace(declaration->name(), Variable{global, declaration->type()});
        }
    }

    std::string functionKey(const ast::FunctionStmt& function) const {
        if (function.isNative() || function.originModule().empty()) {
            return function.name();
        }
        return function.originModule() + "_" + function.name();
    }

    void declareFunctions() {
        for (const StmtPtr& statement : program_.statements()) {
            const auto* function = dynamic_cast<const ast::FunctionStmt*>(statement.get());
            if (function == nullptr || (function->localsOnly() && !function->isNative())) {
                continue;
            }
            const bool is_main =
                function->name() == "main" && function->originModule().empty();
            std::vector<llvm::Type*> parameter_types;
            FunctionInfo info;
            std::size_t param_index = 0;
            for (const StmtPtr& parameter : function->params()) {
                const auto* declaration = dynamic_cast<const ast::DeclStmt*>(parameter.get());
                if (declaration == nullptr) {
                    continue;
                }
                AbiKind abi = ast::AbiKind::Invalid;
                if (function->isNative() &&
                    param_index < function->nativeParamAbis().size()) {
                    abi = ast::abiFromName(function->nativeParamAbis()[param_index]);
                }
                if (abi == ast::AbiKind::Invalid) {
                    abi = ast::defaultAbi(declaration->type());
                }
                info.param_abis.push_back(abi);
                parameter_types.push_back(function->isNative() ? llvmAbiType(abi)
                                                               : llvmType(declaration->type()));
                info.params.push_back(declaration);
                ++param_index;
            }
            AbiKind result_abi = ast::AbiKind::Void;
            llvm::Type* result_type = is_main ? intType() : voidType();
            if (function->isNative() && !function->resultGlobal().empty()) {
                result_abi = ast::abiFromName(function->nativeResultAbi());
                TypeKind result_type_kind = TypeKind::Invalid;
                auto global = globals_.find(function->resultGlobal());
                if (global != globals_.end()) {
                    result_type_kind = global->second.type;
                }
                if (result_abi == ast::AbiKind::Invalid || result_abi == ast::AbiKind::Void) {
                    result_abi = ast::defaultAbi(result_type_kind);
                }
                result_type = llvmAbiType(result_abi);
            }
            llvm::FunctionType* type =
                llvm::FunctionType::get(result_type, parameter_types, false);
            const std::string name = function->isNative()
                                         ? function->nativeSymbol()
                                         : (is_main ? "main" : functionKey(*function));
            auto* llvm_function = llvm::Function::Create(
                type, llvm::GlobalValue::ExternalLinkage, name, module_);
            std::size_t index = 0;
            for (llvm::Argument& argument : llvm_function->args()) {
                if (index < info.params.size()) {
                    argument.setName(info.params[index]->name());
                }
                ++index;
            }
            info.function = llvm_function;
            info.is_main = is_main;
            info.is_native = function->isNative();
            info.result_global = function->resultGlobal();
            info.origin_module = function->originModule();
            info.result_abi = result_abi;
            if (!info.origin_module.empty() && !info.is_native) {
                module_functions_[info.origin_module][function->name()] = info;
            }
            functions_.emplace(functionKey(*function), std::move(info));
            has_main_ = has_main_ || is_main;
        }
    }

    void createSyntheticMain() {
        auto* function =
            llvm::Function::Create(llvm::FunctionType::get(intType(), {}, false),
                                   llvm::GlobalValue::ExternalLinkage, "main", module_);
        llvm::BasicBlock::Create(context_, "entry", function);
        llvm::IRBuilder<> builder(context_);
        builder.SetInsertPoint(&function->getEntryBlock());
        builder.CreateCall(init_);
        builder.CreateRet(llvm::ConstantInt::get(intType(), 0));
    }

    llvm::AllocaInst* createAlloca(TypeKind type, const std::string& name) {
        llvm::IRBuilder<>::InsertPointGuard guard(builder_);
        llvm::BasicBlock& entry = current_function_->getEntryBlock();
        builder_.SetInsertPoint(&entry, entry.begin());
        return builder_.CreateAlloca(llvmType(type), nullptr, name);
    }

    Variable* findVariable(const std::string& name) {
        auto local = locals_.find(name);
        if (local != locals_.end()) {
            return &local->second;
        }
        auto global = globals_.find(name);
        return global == globals_.end() ? nullptr : &global->second;
    }

    llvm::Value* stringLiteral(const std::string& text) {
        auto* array = llvm::ConstantDataArray::getString(context_, text, true);
        auto* global = new llvm::GlobalVariable(module_, array->getType(), true,
                                                llvm::GlobalValue::PrivateLinkage, array, ".str",
                                                nullptr, llvm::GlobalVariable::NotThreadLocal, 0,
                                                true);
        global->setUnnamedAddr(llvm::GlobalValue::UnnamedAddr::Global);
        return builder_.CreateInBoundsGEP(
            array->getType(), global,
            {llvm::ConstantInt::get(intType(), 0), llvm::ConstantInt::get(intType(), 0)},
            ".str.ptr");
    }

    void callPrintf(const std::string& format, llvm::Value* value) {
        builder_.CreateCall(printf_, {stringLiteral(format), value});
    }

    llvm::Value* coerce(llvm::Value* value, TypeKind from, TypeKind to) {
        if (value == nullptr || from == to) {
            return value;
        }
        switch (from) {
            case TypeKind::Int:
                if (to == TypeKind::Flt) return builder_.CreateSIToFP(value, doubleType());
                if (to == TypeKind::Bool) {
                    return builder_.CreateICmpNE(value, llvm::ConstantInt::get(intType(), 0));
                }
                break;
            case TypeKind::Flt:
                if (to == TypeKind::Int) return builder_.CreateFPToSI(value, intType());
                if (to == TypeKind::Bool) {
                    value = builder_.CreateFPToSI(value, intType());
                    return builder_.CreateICmpNE(value, llvm::ConstantInt::get(intType(), 0));
                }
                break;
            case TypeKind::Bool:
                if (to == TypeKind::Int) {
                    value = builder_.CreateZExt(value, intType());
                    if (to == TypeKind::Int) return value;
                }
                break;
            default:
                break;
        }
        if (from == TypeKind::Bool && to == TypeKind::Flt) {
            value = builder_.CreateZExt(value, intType());
            return builder_.CreateSIToFP(value, doubleType());
        }
        return value;
    }

    Value loadVariable(const std::string& name, const diag::Location& location) {
        Variable* variable = findVariable(name);
        if (variable == nullptr) {
            error("EBLD005", "unknown variable '" + name + "' during code generation", location);
            return {};
        }
        return {builder_.CreateLoad(llvmType(variable->type), variable->storage, name),
                variable->type};
    }

    Value generateExpr(const Expr& expression) {
        switch (expression.kind()) {
            case Expr::Kind::Literal: {
                const auto& literal = static_cast<const ast::LiteralExpr&>(expression);
                switch (literal.type()) {
                    case TypeKind::Int:
                        return {llvm::ConstantInt::get(intType(), std::strtoll(
                                                                    literal.value().c_str(),
                                                                    nullptr, 10)),
                                TypeKind::Int};
                    case TypeKind::Flt:
                        return {llvm::ConstantFP::get(doubleType(),
                                                      std::strtod(literal.value().c_str(),
                                                                  nullptr)),
                                TypeKind::Flt};
                    case TypeKind::Bool:
                        return {llvm::ConstantInt::get(boolType(), literal.value() == "true" ? 1
                                                                                              : 0),
                                TypeKind::Bool};
                    case TypeKind::Str: return {stringLiteral(literal.value()), TypeKind::Str};
                    case TypeKind::Mod:
                        return {llvm::ConstantPointerNull::get(
                                    llvm::cast<llvm::PointerType>(ptrType())),
                                TypeKind::Mod};
                    case TypeKind::Invalid: return {};
                }
                return {};
            }
            case Expr::Kind::Variable: {
                const auto& variable = static_cast<const ast::VariableExpr&>(expression);
                if (findVariable(variable.name()) == nullptr) {
                    error("EBLD005", "unknown variable '" + variable.name() +
                                         "' during code generation",
                          expression.location());
                    return {};
                }
                if (variable.access() == ast::VariableExpr::Access::Type) {
                    return {nullptr, TypeKind::Invalid, true, variable.name()};
                }
                return loadVariable(variable.name(), expression.location());
            }
            case Expr::Kind::Unary: {
                const auto& unary = static_cast<const ast::UnaryExpr&>(expression);
                Value operand = generateExpr(unary.operand());
                if (operand.type_descriptor || operand.ir == nullptr) {
                    return {};
                }
                if (unary.op() == "!") {
                    return {builder_.CreateNot(operand.ir, "not"), TypeKind::Bool};
                }
                if (unary.op() == "-") {
                    if (operand.type == TypeKind::Flt) {
                        return {builder_.CreateFNeg(operand.ir, "neg"), TypeKind::Flt};
                    }
                    return {builder_.CreateNeg(operand.ir, "neg"), TypeKind::Int};
                }
                return operand;
            }
            case Expr::Kind::Binary: {
                const auto& binary = static_cast<const ast::BinaryExpr&>(expression);
                Value left = generateExpr(binary.left());
                Value right = generateExpr(binary.right());
                if (left.type_descriptor || right.type_descriptor || left.ir == nullptr ||
                    right.ir == nullptr) {
                    return {};
                }
                const std::string& op = binary.op();
                const bool arithmetic = op == "+" || op == "-" || op == "*" || op == "/" ||
                                        op == "%";
                const bool comparison = op == "==" || op == "!=" || op == "<" || op == "!<" ||
                                        op == ">" || op == "!>" || op == "<=" || op == ">=";
                TypeKind common =
                    (left.type == TypeKind::Flt || right.type == TypeKind::Flt) ? TypeKind::Flt
                                                                                : TypeKind::Int;
                llvm::Value* lhs = left.ir;
                llvm::Value* rhs = right.ir;
                if ((arithmetic || comparison) && common == TypeKind::Flt) {
                    lhs = coerce(lhs, left.type, TypeKind::Flt);
                    rhs = coerce(rhs, right.type, TypeKind::Flt);
                }
                if (arithmetic) {
                    if (common == TypeKind::Flt) {
                        llvm::Value* result = nullptr;
                        if (op == "+") result = builder_.CreateFAdd(lhs, rhs, "add");
                        else if (op == "-") result = builder_.CreateFSub(lhs, rhs, "sub");
                        else if (op == "*") result = builder_.CreateFMul(lhs, rhs, "mul");
                        else if (op == "/") result = builder_.CreateFDiv(lhs, rhs, "div");
                        else result = builder_.CreateFRem(lhs, rhs, "rem");
                        return {result, TypeKind::Flt};
                    }
                    llvm::Value* result = nullptr;
                    if (op == "+") result = builder_.CreateAdd(lhs, rhs, "add");
                    else if (op == "-") result = builder_.CreateSub(lhs, rhs, "sub");
                    else if (op == "*") result = builder_.CreateMul(lhs, rhs, "mul");
                    else if (op == "/") result = builder_.CreateSDiv(lhs, rhs, "div");
                    else result = builder_.CreateSRem(lhs, rhs, "rem");
                    return {result, TypeKind::Int};
                }
                if (comparison) {
                    llvm::Value* result = nullptr;
                    if (common == TypeKind::Flt) {
                        if (op == "==") {
                            result = builder_.CreateFCmpOEQ(lhs, rhs, "eq");
                        } else if (op == "!=") {
                            result = builder_.CreateFCmpONE(lhs, rhs, "ne");
                        } else if (op == "<") {
                            result = builder_.CreateFCmpOLT(lhs, rhs, "lt");
                        } else if (op == ">") {
                            result = builder_.CreateFCmpOGT(lhs, rhs, "gt");
                        } else if (op == "<=" || op == "!>") {
                            result = builder_.CreateFCmpOLE(lhs, rhs, "le");
                        } else {
                            result = builder_.CreateFCmpOGE(lhs, rhs, "ge");
                        }
                    } else {
                        if (op == "==") {
                            result = builder_.CreateICmpEQ(lhs, rhs, "eq");
                        } else if (op == "!=") {
                            result = builder_.CreateICmpNE(lhs, rhs, "ne");
                        } else if (op == "<") {
                            result = builder_.CreateICmpSLT(lhs, rhs, "lt");
                        } else if (op == ">") {
                            result = builder_.CreateICmpSGT(lhs, rhs, "gt");
                        } else if (op == "<=" || op == "!>") {
                            result = builder_.CreateICmpSLE(lhs, rhs, "le");
                        } else {
                            result = builder_.CreateICmpSGE(lhs, rhs, "ge");
                        }
                    }
                    return {result, TypeKind::Bool};
                }
                if (op == "&&") {
                    return {builder_.CreateAnd(left.ir, right.ir, "and"), TypeKind::Bool};
                }
                if (op == "||") {
                    return {builder_.CreateOr(left.ir, right.ir, "or"), TypeKind::Bool};
                }
                error("EBLD005", "unknown operator '" + op + "' during code generation",
                      expression.location());
                return {};
            }
        }
        return {};
    }

    void generateStatement(const Stmt& statement) {
        // BREAK/SKIP terminate their block; later statements are unreachable.
        if (hasTerminator()) {
            return;
        }
        switch (statement.kind()) {
            case Stmt::Kind::Decl:
                generateDeclaration(static_cast<const ast::DeclStmt&>(statement));
                return;
            case Stmt::Kind::Assign:
                generateAssignment(static_cast<const ast::AssignStmt&>(statement));
                return;
            case Stmt::Kind::Print:
                generatePrint(static_cast<const ast::PrintStmt&>(statement));
                return;
            case Stmt::Kind::Call:
                generateCall(static_cast<const ast::CallStmt&>(statement));
                return;
            case Stmt::Kind::ModuleCall:
                generateModuleCall(static_cast<const ast::ModuleCallStmt&>(statement));
                return;
            case Stmt::Kind::Simple:
                generateSimple(static_cast<const ast::SimpleStmt&>(statement));
                return;
            case Stmt::Kind::Expression:
                generateExpr(static_cast<const ast::ExprStmt&>(statement).expression());
                return;
            case Stmt::Kind::If: generateIf(static_cast<const ast::IfStmt&>(statement)); return;
            case Stmt::Kind::For: generateFor(static_cast<const ast::ForStmt&>(statement)); return;
            case Stmt::Kind::Free:
            case Stmt::Kind::Function:
            case Stmt::Kind::Directive: return;
        }
    }

    void generateDeclaration(const ast::DeclStmt& declaration) {
        if (declaration.initializer() == nullptr) {
            return;
        }
        Variable* target = nullptr;
        if (current_function_ == init_) {
            auto global = globals_.find(declaration.name());
            if (global != globals_.end()) {
                target = &global->second;
            }
        }
        if (target == nullptr) {
            llvm::AllocaInst* slot = createAlloca(declaration.type(), declaration.name());
            locals_[declaration.name()] = Variable{slot, declaration.type()};
            target = &locals_[declaration.name()];
        }
        Value value = generateExpr(*declaration.initializer());
        if (value.ir == nullptr) {
            return;
        }
        builder_.CreateStore(coerce(value.ir, value.type, declaration.type()), target->storage);
    }

    void generateAssignment(const ast::AssignStmt& assignment) {
        Variable* variable = findVariable(assignment.name());
        if (variable == nullptr) {
            error("EBLD005", "unknown variable '" + assignment.name() +
                                 "' during code generation",
                  assignment.location());
            return;
        }
        const bool edits_type = std::find(assignment.edits().begin(), assignment.edits().end(),
                                          "type") != assignment.edits().end();
        const bool edits_value = std::find(assignment.edits().begin(), assignment.edits().end(),
                                           "value") != assignment.edits().end();
        Value source = generateExpr(assignment.value());
        TypeKind source_type = source.type;
        TypeKind descriptor_type = TypeKind::Invalid;
        llvm::Value* source_ir = source.ir;
        if (source.type_descriptor) {
            Variable* origin = findVariable(source.source_name);
            if (origin == nullptr) {
                error("EBLD005", "unknown type source '" + source.source_name + "'",
                      assignment.location());
                return;
            }
            descriptor_type = origin->type;
            source_type = edits_value ? origin->type : variable->type;
            source_ir = edits_value
                            ? builder_.CreateLoad(llvmType(origin->type), origin->storage)
                            : builder_.CreateLoad(llvmType(variable->type), variable->storage);
        }
        if (source_ir == nullptr) {
            return;
        }
        TypeKind target_type = variable->type;
        if (edits_type) {
            target_type = assignment.typeName().empty()
                              ? (descriptor_type == TypeKind::Invalid ? source_type
                                                                      : descriptor_type)
                              : typeFromName(assignment.typeName());
            if (target_type == TypeKind::Invalid) {
                target_type = source_type;
            }
        }
        llvm::Value* converted = coerce(source_ir, source_type, target_type);
        if (edits_type && target_type != variable->type) {
            auto global = globals_.find(assignment.name());
            if (global != globals_.end() && &global->second == variable) {
                auto* replacement = new llvm::GlobalVariable(
                    module_, llvmType(target_type), false,
                    llvm::GlobalValue::ExternalLinkage,
                    llvm::Constant::getNullValue(llvmType(target_type)),
                    assignment.name());
                builder_.CreateStore(converted, replacement);
                global->second = Variable{replacement, target_type};
            } else {
                llvm::AllocaInst* slot = createAlloca(target_type, assignment.name());
                builder_.CreateStore(converted, slot);
                locals_[assignment.name()] = Variable{slot, target_type};
            }
        } else {
            builder_.CreateStore(converted, variable->storage);
        }
    }

    void generatePrint(const ast::PrintStmt& print) {
        for (const ExprPtr& expression : print.values()) {
            Value value = generateExpr(*expression);
            if (value.ir == nullptr) {
                continue;
            }
            switch (value.type) {
                case TypeKind::Int: callPrintf("%d\n", value.ir); break;
                case TypeKind::Flt: callPrintf("%g\n", value.ir); break;
                case TypeKind::Bool: {
                    llvm::Value* text = builder_.CreateSelect(
                        value.ir, stringLiteral("TRUE"), stringLiteral("FALSE"), "bool.text");
                    callPrintf("%s\n", text);
                    break;
                }
                case TypeKind::Str: callPrintf("%s\n", value.ir); break;
                case TypeKind::Mod: callPrintf("%p\n", value.ir); break;
                case TypeKind::Invalid: break;
            }
        }
    }

    void generateCall(const ast::CallStmt& call) {
        auto function = functions_.find(call.name());
        if (function == functions_.end()) {
            error("EBLD005", "unknown function '" + call.name() + "' during code generation",
                  call.location());
            return;
        }
        const FunctionInfo& info = function->second;
        std::vector<llvm::Value*> arguments;
        for (std::size_t i = 0; i < info.params.size(); ++i) {
            Value argument;
            if (i < call.args().size()) {
                argument = generateExpr(*call.args()[i]);
                if (argument.type_descriptor) {
                    Variable* origin = findVariable(argument.source_name);
                    if (origin != nullptr) {
                        argument.ir = builder_.CreateLoad(llvmType(origin->type), origin->storage);
                        argument.type = origin->type;
                        argument.type_descriptor = false;
                    }
                }
            } else if (info.params[i]->initializer() != nullptr) {
                argument = generateExpr(*info.params[i]->initializer());
            }
            llvm::Value* value = nullptr;
            if (argument.ir != nullptr && !argument.type_descriptor) {
                value = info.is_native && i < info.param_abis.size()
                            ? coerceToAbi(argument, info.param_abis[i])
                            : coerce(argument.ir, argument.type, info.params[i]->type());
            }
            if (value != nullptr) {
                arguments.push_back(value);
            }
        }
        llvm::CallInst* call_result = builder_.CreateCall(info.function, arguments);
        if (info.is_native && !info.result_global.empty()) {
            Variable* destination = findVariable(info.result_global);
            if (destination != nullptr) {
                llvm::Value* stored =
                    coerceFromAbi(call_result, info.result_abi, destination->type);
                builder_.CreateStore(stored, destination->storage);
            }
        }
    }

    void generateModuleCall(const ast::ModuleCallStmt& call) {
        const auto module = module_functions_.find(call.module());
        if (module == module_functions_.end()) {
            error("EBLD005", "unknown module '" + call.module() + "' during code generation",
                  call.location());
            return;
        }
        const auto function = module->second.find(call.function());
        if (function == module->second.end()) {
            error("EBLD005", "unknown module function '" + call.function() +
                                 "' during code generation",
                  call.location());
            return;
        }
        const FunctionInfo& info = function->second;
        std::vector<llvm::Value*> arguments;
        std::vector<bool> provided(info.params.size(), false);
        for (std::size_t index = 0; index < info.params.size(); ++index) {
            llvm::Value* value = nullptr;
            const ast::DeclStmt* parameter = info.params[index];
            for (const ast::TypedArgument& argument : call.arguments()) {
                if (argument.name != parameter->name()) {
                    continue;
                }
                provided[index] = true;
                Value generated = generateExpr(*argument.value);
                const TypeKind source =
                    argument.type == TypeKind::Invalid ? generated.type : argument.type;
                value = coerce(generated.ir, source, parameter->type());
                break;
            }
            if (value == nullptr && parameter->initializer() != nullptr) {
                Value fallback = generateExpr(*parameter->initializer());
                value = coerce(fallback.ir, fallback.type, parameter->type());
            }
            if (value != nullptr) {
                arguments.push_back(value);
            }
        }
        (void)provided;
        builder_.CreateCall(info.function, arguments);
    }

    void generateSimple(const ast::SimpleStmt& statement) {
        if (statement.simple() == ast::SimpleStmt::SimpleKind::Pass) {
            return;
        }
        if (loops_.empty()) {
            error("EBLD005", "loop control outside a loop during code generation",
                  statement.location());
            return;
        }
        if (statement.simple() == ast::SimpleStmt::SimpleKind::Break) {
            builder_.CreateBr(loops_.back().break_to);
        } else {
            builder_.CreateBr(loops_.back().continue_to);
        }
    }

    bool hasTerminator() const {
        llvm::BasicBlock* block = builder_.GetInsertBlock();
        return block != nullptr && !block->empty() && block->back().isTerminator();
    }

    void terminateWith(llvm::BasicBlock* target) {
        if (!hasTerminator()) {
            builder_.CreateBr(target);
        }
    }

    void generateIf(const ast::IfStmt& statement) {
        llvm::BasicBlock* end = llvm::BasicBlock::Create(context_, "if.end", current_function_);
        llvm::BasicBlock* next = llvm::BasicBlock::Create(context_, "if.next", current_function_);
        builder_.CreateBr(next);
        for (const ast::IfStmt::Branch& branch : statement.branches()) {
            builder_.SetInsertPoint(next);
            Value condition = generateExpr(*branch.condition);
            llvm::BasicBlock* body = llvm::BasicBlock::Create(context_, "if.body",
                                                              current_function_);
            next = llvm::BasicBlock::Create(context_, "if.next", current_function_);
            if (condition.ir != nullptr) {
                builder_.CreateCondBr(condition.ir, body, next);
            } else {
                builder_.CreateBr(body);
            }
            builder_.SetInsertPoint(body);
            for (const StmtPtr& nested : branch.body) {
                generateStatement(*nested);
            }
            terminateWith(end);
        }
        builder_.SetInsertPoint(next);
        for (const StmtPtr& nested : statement.elseBody()) {
            generateStatement(*nested);
        }
        terminateWith(end);
        builder_.SetInsertPoint(end);
    }

    void generateFor(const ast::ForStmt& statement) {
        const auto* counter = dynamic_cast<const ast::VariableExpr*>(&statement.counter());
        Variable* variable = nullptr;
        if (counter != nullptr) {
            variable = findVariable(counter->name());
        }
        if (variable == nullptr || variable->type != TypeKind::Int) {
            error("EBLD005", "invalid FOR counter during code generation", statement.location());
            return;
        }
        Value limit = generateExpr(statement.limit());
        if (limit.ir == nullptr) {
            return;
        }
        llvm::AllocaInst* limit_slot = createAlloca(TypeKind::Int, "for.limit");
        builder_.CreateStore(coerce(limit.ir, limit.type, TypeKind::Int), limit_slot);

        llvm::BasicBlock* condition = llvm::BasicBlock::Create(context_, "for.cond",
                                                               current_function_);
        llvm::BasicBlock* body = llvm::BasicBlock::Create(context_, "for.body", current_function_);
        llvm::BasicBlock* increment = llvm::BasicBlock::Create(context_, "for.inc",
                                                               current_function_);
        llvm::BasicBlock* end = llvm::BasicBlock::Create(context_, "for.end", current_function_);
        builder_.CreateBr(condition);

        builder_.SetInsertPoint(condition);
        llvm::Value* current = builder_.CreateLoad(intType(), variable->storage, "counter");
        llvm::Value* bound = builder_.CreateLoad(intType(), limit_slot, "limit");
        llvm::Value* test = statement.stepOp() == "++"
                                ? builder_.CreateICmpSLE(current, bound, "loop.test")
                                : builder_.CreateICmpSGE(current, bound, "loop.test");
        builder_.CreateCondBr(test, body, end);

        builder_.SetInsertPoint(body);
        loops_.push_back({end, increment});
        for (const StmtPtr& nested : statement.body()) {
            generateStatement(*nested);
        }
        terminateWith(increment);
        loops_.pop_back();

        builder_.SetInsertPoint(increment);
        current = builder_.CreateLoad(intType(), variable->storage, "counter");
        llvm::Value* step = llvm::ConstantInt::get(intType(), statement.step());
        llvm::Value* next = statement.stepOp() == "++"
                                ? builder_.CreateAdd(current, step, "counter.next")
                                : builder_.CreateSub(current, step, "counter.next");
        builder_.CreateStore(next, variable->storage);
        builder_.CreateBr(condition);

        builder_.SetInsertPoint(end);
    }

    void generateFunction(const ast::FunctionStmt& function) {
        if (function.isNative()) {
            return;
        }
        auto found = functions_.find(functionKey(function));
        if (found == functions_.end()) {
            return;
        }
        current_function_ = found->second.function;
        locals_.clear();
        loops_.clear();
        llvm::BasicBlock::Create(context_, "entry", current_function_);
        builder_.SetInsertPoint(&current_function_->getEntryBlock());

        std::size_t index = 0;
        for (llvm::Argument& argument : current_function_->args()) {
            if (index >= found->second.params.size()) {
                break;
            }
            const ast::DeclStmt* declaration = found->second.params[index];
            llvm::AllocaInst* slot = createAlloca(declaration->type(), declaration->name());
            llvm::Value* value = &argument;
            builder_.CreateStore(coerce(value, declaration->type(), declaration->type()), slot);
            locals_[declaration->name()] = Variable{slot, declaration->type()};
            ++index;
        }
        (void)index;

        if (found->second.is_main) {
            builder_.CreateCall(init_);
        }
        for (const StmtPtr& nested : function.body()) {
            generateStatement(*nested);
        }
        if (!hasTerminator()) {
            if (found->second.is_main) {
                builder_.CreateRet(llvm::ConstantInt::get(intType(), 0));
            } else {
                builder_.CreateRetVoid();
            }
        }
        current_function_ = nullptr;
    }

    const ast::Program& program_;
    llvm::LLVMContext context_;
    llvm::Module module_;
    llvm::IRBuilder<> builder_;
    llvm::Function* printf_ = nullptr;
    llvm::Function* init_ = nullptr;
    bool has_main_ = false;
    std::unordered_map<std::string, Variable> globals_;
    std::unordered_map<std::string, Variable> locals_;
    std::unordered_map<std::string, FunctionInfo> functions_;
    std::unordered_map<std::string, std::unordered_map<std::string, FunctionInfo>> module_functions_;
    std::vector<LoopInfo> loops_;
    llvm::Function* current_function_ = nullptr;
    diag::DiagnosticBag diagnostics_;
};

}  // namespace

CodegenResult generate(const ast::Program& program, const std::string& triple) {
    return Generator(program, triple).run();
}

}  // namespace vx::codegen
