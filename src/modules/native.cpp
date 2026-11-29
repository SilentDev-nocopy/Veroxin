#include "modules/native.hpp"

#include <algorithm>
#include <fstream>
#include <regex>
#include <string>

namespace vx::modules {
namespace {

std::string trim(const std::string& text) {
    const std::string whitespace = " \t\r\n";
    const std::size_t first = text.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return "";
    }
    const std::size_t last = text.find_last_not_of(whitespace);
    return text.substr(first, last - first + 1);
}

ast::TypeKind typeFromName(const std::string& name) {
    if (name == "int") return ast::TypeKind::Int;
    if (name == "flt") return ast::TypeKind::Flt;
    if (name == "bool") return ast::TypeKind::Bool;
    if (name == "str") return ast::TypeKind::Str;
    if (name == "mod") return ast::TypeKind::Mod;
    return ast::TypeKind::Invalid;
}

void split(const std::string& text, char separator, std::vector<std::string>& parts) {
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find(separator, start);
        parts.push_back(trim(text.substr(start, end == std::string::npos ? end : end - start)));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
}

}  // namespace

NativeManifest parseNativeManifest(const std::filesystem::path& path) {
    NativeManifest manifest;
    std::ifstream input(path);
    if (!input) {
        return manifest;
    }

    const std::regex library_pattern(R"(^\s*library\s+([A-Za-z0-9_+.-]+)\s*$)");
    const std::regex type_pattern(R"(^\s*type\s+([A-Za-z_]\w*)\s+size\s+(\d+)\s*(.*)$)");
    const std::regex native_pattern(
        R"(^\s*native\s+([A-Za-z_]\w*)\s*=\s*([A-Za-z_]\w*)\s*\(([^)]*)\)\s*(?:->\s*([A-Za-z_]\w*)\s*:\s*([A-Za-z_]\w*)(?:\s*:\s*([A-Za-z_]\w*))?\s*)?$)");

    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        const std::string text = trim(line);
        if (text.empty() || text[0] == '#') {
            continue;
        }
        const diag::Location location{path.string(), line_number, 1};
        std::smatch match;

        if (std::regex_match(text, match, library_pattern)) {
            const std::string library = match[1].str();
            if (std::find(manifest.libraries.begin(), manifest.libraries.end(), library) ==
                manifest.libraries.end()) {
                manifest.libraries.push_back(library);
            }
            continue;
        }
        if (std::regex_match(text, match, type_pattern)) {
            NativeType declaration;
            declaration.name = match[1].str();
            declaration.size = static_cast<std::size_t>(std::stoull(match[2].str()));
            declaration.declaration = trim(match[3].str());
            declaration.location = location;
            const bool duplicate =
                std::any_of(manifest.types.begin(), manifest.types.end(),
                            [&declaration](const NativeType& existing) {
                                return existing.name == declaration.name;
                            });
            if (duplicate) {
                manifest.diagnostics.error("EMOD006",
                                           "duplicate native type '" + declaration.name + "'",
                                           location);
            } else {
                manifest.types.push_back(std::move(declaration));
            }
            continue;
        }
        if (std::regex_match(text, match, native_pattern)) {
            NativeFunction function;
            function.name = match[1].str();
            function.symbol = match[2].str();
            function.location = location;

            std::vector<std::string> parameter_texts;
            if (!trim(match[3].str()).empty()) {
                split(match[3].str(), ',', parameter_texts);
            }
            for (const std::string& parameter_text : parameter_texts) {
                std::vector<std::string> pieces;
                split(parameter_text, ':', pieces);
                if (pieces.size() < 2 || pieces.size() > 3 || pieces[0].empty()) {
                    manifest.diagnostics.error(
                        "EMOD006", "invalid native parameter: " + parameter_text, location);
                    continue;
                }
                NativeParameter parameter;
                parameter.name = pieces[0];
                parameter.type_name = pieces[1];
                parameter.type = typeFromName(parameter.type_name);
                if (parameter.type == ast::TypeKind::Invalid) {
                    manifest.diagnostics.error("EMOD007",
                                               "unknown native type '" + parameter.type_name + "'",
                                               location);
                }
                if (pieces.size() == 3) {
                    parameter.abi = ast::abiFromName(pieces[2]);
                    if (parameter.abi == ast::AbiKind::Invalid) {
                        manifest.diagnostics.error("EMOD007",
                                                   "unknown ABI type '" + pieces[2] + "'",
                                                   location);
                    }
                } else {
                    parameter.abi = ast::defaultAbi(parameter.type);
                }
                function.parameters.push_back(std::move(parameter));
            }
            if (!match[4].str().empty()) {
                function.result_global = match[4].str();
                function.result_type = typeFromName(match[5].str());
                if (function.result_type == ast::TypeKind::Invalid) {
                    manifest.diagnostics.error("EMOD007",
                                               "unknown native type '" + match[5].str() + "'",
                                               location);
                }
                if (match[6].matched && !match[6].str().empty()) {
                    function.result_abi = ast::abiFromName(match[6].str());
                    if (function.result_abi == ast::AbiKind::Invalid) {
                        manifest.diagnostics.error("EMOD007",
                                                   "unknown ABI type '" + match[6].str() + "'",
                                                   location);
                    }
                } else {
                    function.result_abi = ast::defaultAbi(function.result_type);
                }
            }
            const bool duplicate =
                std::any_of(manifest.functions.begin(), manifest.functions.end(),
                            [&function](const NativeFunction& existing) {
                                return existing.name == function.name;
                            });
            if (duplicate) {
                manifest.diagnostics.error("EMOD008",
                                           "duplicate native function '" + function.name + "'",
                                           location);
            } else {
                manifest.functions.push_back(std::move(function));
            }
            continue;
        }
        manifest.diagnostics.error("EMOD006", "invalid native manifest line: " + text, location);
    }
    return manifest;
}

}  // namespace vx::modules
