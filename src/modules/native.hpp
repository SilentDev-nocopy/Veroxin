#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "ast/ast.hpp"
#include "ast/native_abi.hpp"
#include "diag/diagnostic.hpp"

namespace vx::modules {

struct NativeParameter {
    std::string name;
    std::string type_name;
    ast::TypeKind type = ast::TypeKind::Invalid;
    ast::AbiKind abi = ast::AbiKind::Invalid;
};

struct NativeFunction {
    std::string name;
    std::string symbol;
    std::vector<NativeParameter> parameters;
    std::string result_global;
    ast::TypeKind result_type = ast::TypeKind::Invalid;
    ast::AbiKind result_abi = ast::AbiKind::Void;
    diag::Location location;
};

// Reserved for future struct/opaque support; parsed and validated but not lowered yet.
struct NativeType {
    std::string name;
    std::size_t size = 0;
    std::string declaration;
    diag::Location location;
};

struct NativeManifest {
    std::vector<std::string> libraries;
    std::vector<NativeType> types;
    std::vector<NativeFunction> functions;
    diag::DiagnosticBag diagnostics;
};

NativeManifest parseNativeManifest(const std::filesystem::path& path);

}  // namespace vx::modules
