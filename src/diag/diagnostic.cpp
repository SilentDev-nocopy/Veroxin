#include "diag/diagnostic.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace vx::diag {

void DiagnosticBag::add(Severity severity, std::string code, std::string message,
                        std::optional<Location> location) {
    diagnostics_.push_back(
        {severity, std::move(code), std::move(message), std::move(location)});
}

void DiagnosticBag::error(std::string code, std::string message,
                          std::optional<Location> location) {
    add(Severity::Error, std::move(code), std::move(message), std::move(location));
}

bool DiagnosticBag::hasErrors() const {
    return std::any_of(diagnostics_.begin(), diagnostics_.end(), [](const Diagnostic& d) {
        return d.severity == Severity::Error;
    });
}

bool DiagnosticBag::empty() const { return diagnostics_.empty(); }

std::size_t DiagnosticBag::size() const { return diagnostics_.size(); }

const std::vector<Diagnostic>& DiagnosticBag::all() const { return diagnostics_; }

std::string DiagnosticBag::render() const {
    std::ostringstream out;
    for (const Diagnostic& d : diagnostics_) {
        if (d.location) {
            out << d.location->file << ':' << d.location->line << ':'
                << d.location->column << ": ";
        }
        switch (d.severity) {
            case Severity::Error: out << "error"; break;
            case Severity::Warning: out << "warning"; break;
            case Severity::Note: out << "note"; break;
        }
        if (d.severity != Severity::Note && !d.code.empty()) {
            out << '[' << d.code << ']';
        }
        out << ": " << d.message << '\n';
    }
    return out.str();
}

}  // namespace vx::diag
