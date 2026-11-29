#include "modules/loader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "frontend/frontend.hpp"
#include "modules/native.hpp"

namespace vx::modules {
namespace {

namespace fs = std::filesystem;

fs::path normalized(const fs::path& path) {
    std::error_code error;
    fs::path result = fs::weakly_canonical(path, error);
    return error ? path : result;
}

std::string keyFor(const fs::path& path) { return normalized(path).lexically_normal().string(); }

void merge(vx::diag::DiagnosticBag& target, const vx::diag::DiagnosticBag& source) {
    for (const vx::diag::Diagnostic& diagnostic : source.all()) {
        target.add(diagnostic.severity, diagnostic.code, diagnostic.message, diagnostic.location);
    }
}

bool isExported(const vx::ast::Stmt& statement) {
    if (const auto* declaration = dynamic_cast<const vx::ast::DeclStmt*>(&statement)) {
        return declaration->visibility() == vx::ast::Visibility::Global;
    }
    if (const auto* function = dynamic_cast<const vx::ast::FunctionStmt*>(&statement)) {
        return function->visibility() == vx::ast::Visibility::Global;
    }
    return false;
}

vx::ast::ExprPtr nullInitializer(vx::ast::TypeKind type, const std::string& module,
                                 const vx::diag::Location& location) {
    using vx::ast::LiteralExpr;
    switch (type) {
        case vx::ast::TypeKind::Int:
            return std::make_unique<LiteralExpr>(type, "0", location);
        case vx::ast::TypeKind::Flt:
            return std::make_unique<LiteralExpr>(type, "0.0", location);
        case vx::ast::TypeKind::Bool:
            return std::make_unique<LiteralExpr>(type, "false", location);
        case vx::ast::TypeKind::Str:
            return std::make_unique<LiteralExpr>(type, "", location);
        case vx::ast::TypeKind::Mod:
            return std::make_unique<LiteralExpr>(type, module, location);
        case vx::ast::TypeKind::Invalid:
            return nullptr;
    }
    return nullptr;
}

class Loader {
public:
    bool loadSource(const std::string& source, const std::string& filename,
                    const fs::path& base_directory, std::vector<vx::ast::StmtPtr>& out,
                    bool module_context, bool is_entry, const std::string& origin_module = "") {
        vx::frontend::FrontendResult parsed = vx::frontend::analyze(source, filename);
        merge(diagnostics_, parsed.diagnostics);
        if (parsed.diagnostics.hasErrors() || !parsed.program) {
            return false;
        }
        if (parsed.program->isModule()) {
            if (is_entry) {
                diagnostics_.error("EMOD004", "module file cannot be used as an entry point: " +
                                                  filename);
                return false;
            }
            module_context = true;
        }

        const fs::path origin = base_directory.empty() ? fs::path(filename) : base_directory;
        if (module_context && parsed.program->isModule() && !origin_module.empty()) {
            const NativeManifest manifest = parseNativeManifest(origin / "native.vexcfg");
            merge(diagnostics_, manifest.diagnostics);
            for (const std::string& library : manifest.libraries) {
                if (std::find(libraries_.begin(), libraries_.end(), library) == libraries_.end()) {
                    libraries_.push_back(library);
                }
            }
            for (const NativeFunction& native : manifest.functions) {
                std::vector<vx::ast::StmtPtr> parameters;
                std::vector<std::string> parameter_abis;
                for (const auto& parameter : native.parameters) {
                    const std::string name =
                        parameter.name.empty() ? "arg" : parameter.name;
                    parameters.push_back(std::make_unique<vx::ast::DeclStmt>(
                        name, parameter.type_name, parameter.type, nullptr, false, false, false,
                        native.location));
                    parameter_abis.push_back(vx::ast::abiName(parameter.abi));
                }
                auto function = std::make_unique<vx::ast::FunctionStmt>(
                    native.name, vx::ast::Visibility::Local, std::move(parameters),
                    std::vector<vx::ast::StmtPtr>{}, native.location);
                function->setNative(true);
                function->setNativeSymbol(native.symbol);
                function->setResultGlobal(native.result_global);
                function->setOriginModule(origin_module);
                function->setNativeParamAbis(std::move(parameter_abis));
                function->setNativeResultAbi(vx::ast::abiName(native.result_abi));
                out.push_back(std::move(function));
                if (!native.result_global.empty()) {
                    out.push_back(std::make_unique<vx::ast::DeclStmt>(
                        native.result_global,
                        native.result_type == vx::ast::TypeKind::Int ? "int"
                        : native.result_type == vx::ast::TypeKind::Flt ? "flt"
                        : native.result_type == vx::ast::TypeKind::Bool ? "bool"
                        : native.result_type == vx::ast::TypeKind::Str ? "str"
                                                                       : "mod",
                        native.result_type,
                        nullInitializer(native.result_type, origin_module, native.location), false,
                        false, false, native.location));
                }
            }
        }
        for (vx::ast::StmtPtr& statement : parsed.program->editableStatements()) {
            auto* directive = dynamic_cast<vx::ast::DirectiveStmt*>(statement.get());
            if (directive == nullptr) {
                if (!module_context || isExported(*statement)) {
                    if (auto* function = dynamic_cast<vx::ast::FunctionStmt*>(statement.get())) {
                        function->setOriginModule(origin_module);
                    }
                    out.push_back(std::move(statement));
                }
                continue;
            }

            switch (directive->directive()) {
                case vx::ast::DirectiveStmt::DirectiveKind::Include:
                    for (const std::string& path : directive->arguments()) {
                        const fs::path resolved = resolveInclude(path, origin);
                        if (resolved.empty()) {
                            diagnostics_.error("EMOD001", "included file not found: " + path,
                                               directive->location());
                        } else if (!loadFile(resolved, out, module_context, "EMOD001",
                                             directive->location())) {
                            continue;
                        }
                    }
                    break;
                case vx::ast::DirectiveStmt::DirectiveKind::Module:
                    for (const std::string& name : directive->arguments()) {
                        if (std::find(modules_.begin(), modules_.end(), name) == modules_.end()) {
                            modules_.push_back(name);
                        }
                        const fs::path resolved = resolveModule(name, origin);
                        if (resolved.empty()) {
                            diagnostics_.error("EMOD003", "module not found: " + name,
                                               directive->location());
                        } else if (!loadFile(resolved, out, true, "EMOD005",
                                             directive->location(), false, name)) {
                            continue;
                        }
                    }
                    out.push_back(std::move(statement));
                    break;
                case vx::ast::DirectiveStmt::DirectiveKind::ModuleFile:
                    break;
                case vx::ast::DirectiveStmt::DirectiveKind::Manual:
                    if (!module_context) {
                        out.push_back(std::move(statement));
                    }
                    break;
            }
        }
        return true;
    }

    bool loadFile(const fs::path& path, std::vector<vx::ast::StmtPtr>& out, bool module_context,
                  const char* read_error, const std::optional<vx::diag::Location>& location,
                  bool is_entry = false, const std::string& origin_module = "") {
        const fs::path canonical = normalized(path);
        const std::string id = keyFor(canonical);
        if (std::find(stack_.begin(), stack_.end(), id) != stack_.end()) {
            diagnostics_.error("EMOD002", "cyclic include or module: " + id, location);
            return false;
        }
        if (loaded_.count(id) != 0) {
            return true;
        }
        std::ifstream input(canonical, std::ios::binary);
        if (!input) {
            diagnostics_.error(read_error, "cannot open " + id, location);
            return false;
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();

        stack_.push_back(id);
        const bool ok = loadSource(buffer.str(), canonical.string(), canonical.parent_path(), out,
                                   module_context, is_entry, origin_module);
        stack_.pop_back();
        if (ok) {
            loaded_.insert(id);
        }
        return ok;
    }

    vx::diag::DiagnosticBag& diagnostics() { return diagnostics_; }
    const std::vector<std::string>& modules() const { return modules_; }
    const std::vector<std::string>& libraries() const { return libraries_; }

private:
    static std::vector<fs::path> searchRoots(const fs::path& origin) {
        std::vector<fs::path> roots;
        auto addAncestors = [&roots](fs::path path) {
            if (path.empty()) {
                return;
            }
            if (!path.is_absolute()) {
                path = fs::absolute(path);
            }
            for (fs::path current = path;; current = current.parent_path()) {
                roots.push_back(current);
                if (current == current.root_path() || current.parent_path() == current) {
                    break;
                }
            }
        };
        addAncestors(origin);
        std::error_code error;
        addAncestors(fs::current_path(error));
        return roots;
    }

    fs::path resolveInclude(const std::string& name, const fs::path& origin) const {
        const fs::path path(name);
        std::vector<fs::path> candidates;
        if (path.is_absolute()) {
            candidates.push_back(path);
        } else {
            candidates.push_back(origin / path);
            candidates.push_back(fs::path(name));
            for (const fs::path& root : searchRoots(origin)) {
                candidates.push_back(root / path);
            }
        }
        for (const fs::path& candidate : candidates) {
            std::error_code error;
            if (fs::is_regular_file(candidate, error)) {
                return normalized(candidate);
            }
        }
        return {};
    }

    fs::path resolveModule(const std::string& name, const fs::path& origin) const {
        for (const fs::path& root : searchRoots(origin)) {
            const fs::path module_root = root / "Vexorin" / "Modules";
            const std::vector<fs::path> candidates = {
                module_root / name / "main.vex",
                module_root / (name + ".vex"),
                root / name / "main.vex",
                root / (name + ".vex"),
            };
            for (const fs::path& candidate : candidates) {
                std::error_code error;
                if (fs::is_regular_file(candidate, error)) {
                    return normalized(candidate);
                }
            }
        }
        return {};
    }

    vx::diag::DiagnosticBag diagnostics_;
    std::set<std::string> loaded_;
    std::vector<std::string> stack_;
    std::vector<std::string> modules_;
    std::vector<std::string> libraries_;
};

}  // namespace

LoadResult load(const std::string& source, const std::string& filename,
                const fs::path& base_directory) {
    LoadResult result;
    std::vector<vx::ast::StmtPtr> statements;
    Loader loader;
    loader.loadSource(source, filename, base_directory, statements, false, true);
    result.diagnostics = std::move(loader.diagnostics());
    result.loaded_modules = std::move(loader.modules());
    result.native_libraries = std::move(loader.libraries());
    auto program = std::make_unique<vx::ast::Program>();
    program->setStatements(std::move(statements));
    result.program = std::move(program);
    return result;
}

LoadResult loadFile(const fs::path& path) {
    LoadResult result;
    std::vector<vx::ast::StmtPtr> statements;
    Loader loader;
    loader.loadFile(path, statements, false, "ECLI010", std::nullopt, true);
    result.diagnostics = std::move(loader.diagnostics());
    result.loaded_modules = std::move(loader.modules());
    result.native_libraries = std::move(loader.libraries());
    auto program = std::make_unique<vx::ast::Program>();
    program->setStatements(std::move(statements));
    result.program = std::move(program);
    return result;
}

}  // namespace vx::modules
