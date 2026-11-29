#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "ast/ast.hpp"
#include "diag/diagnostic.hpp"

namespace vx::modules {

struct LoadResult {
    std::unique_ptr<ast::Program> program;
    diag::DiagnosticBag diagnostics;
    std::vector<std::string> loaded_modules;
    std::vector<std::string> native_libraries;
};

// Parses a single source and resolves all $Include / $Module directives before semantic
// analysis. Included statements are merged into one Program; <MODULE> files contribute
// only their $Global declarations and functions.
LoadResult load(const std::string& source, const std::string& filename,
                const std::filesystem::path& base_directory);

LoadResult loadFile(const std::filesystem::path& path);

}  // namespace vx::modules
