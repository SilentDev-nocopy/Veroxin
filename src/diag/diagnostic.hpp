#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace vx::diag {

struct Location {
    std::string file;
    std::size_t line = 0;
    std::size_t column = 0;
};

enum class Severity { Error, Warning, Note };

struct Diagnostic {
    Severity severity = Severity::Error;
    std::string code;
    std::string message;
    std::optional<Location> location;
};

class DiagnosticBag {
public:
    void add(Severity severity, std::string code, std::string message,
             std::optional<Location> location = std::nullopt);
    void error(std::string code, std::string message,
               std::optional<Location> location = std::nullopt);

    bool hasErrors() const;
    bool empty() const;
    std::size_t size() const;
    const std::vector<Diagnostic>& all() const;

    // Renders all diagnostics as "file:line:col: error[CODE]: message" lines.
    std::string render() const;

private:
    std::vector<Diagnostic> diagnostics_;
};

}  // namespace vx::diag
