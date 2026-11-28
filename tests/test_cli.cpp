#include <iostream>
#include <string>
#include <vector>

#include "cli/cli.hpp"
#include "diag/diagnostic.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        ++failures;
    }
}

vx::cli::ParseResult parse_args(const std::vector<std::string>& args) {
    std::vector<char*> argv;
    for (const std::string& arg : args) {
        argv.push_back(const_cast<char*>(arg.c_str()));
    }
    return vx::cli::parse(static_cast<int>(argv.size()), argv.data());
}

bool has_code(const vx::cli::ParseResult& result, const std::string& code) {
    for (const auto& d : result.diagnostics.all()) {
        if (d.code == code) {
            return true;
        }
    }
    return false;
}

}  // namespace

int main() {
    {
        auto result = parse_args({"veroxin", "version"});
        check(!result.diagnostics.hasErrors(), "version has no errors");
        check(result.options && result.options->command == vx::cli::Command::Version,
              "version command recognized");
    }
    {
        auto result = parse_args({"veroxin", "build", "examples/hello.vex", "-t", "linux-x64"});
        check(!result.diagnostics.hasErrors(), "build with target has no errors");
        check(result.options && result.options->path == "examples/hello.vex", "path parsed");
        check(result.options && result.options->target == "linux-x64", "target parsed");
    }
    {
        auto result = parse_args({"veroxin", "--verbose", "check"});
        check(!result.diagnostics.hasErrors(), "verbose check has no errors");
        check(result.options && result.options->verbose, "verbose flag parsed");
        check(result.options && result.options->command == vx::cli::Command::Check,
              "check command recognized");
        check(result.options && result.options->path.empty(), "default path is empty");
    }
    {
        auto result = parse_args({"veroxin", "build", "-t"});
        check(has_code(result, "ECLI003"), "missing target value is diagnosed");
    }
    {
        auto result = parse_args({"veroxin", "frobnicate"});
        check(has_code(result, "ECLI001"), "unknown command is diagnosed");
    }
    {
        auto result = parse_args({"veroxin", "check", "a.vex", "b.vex"});
        check(has_code(result, "ECLI004"), "extra positional argument is diagnosed");
    }
    {
        auto result = parse_args({"veroxin", "check", "a.vex", "-t", "linux-x64"});
        check(has_code(result, "ECLI007"), "target on check is diagnosed");
    }
    {
        auto result = parse_args({"veroxin"});
        check(has_code(result, "ECLI005"), "missing command is diagnosed");
    }
    {
        vx::diag::DiagnosticBag bag;
        bag.error("ESEM001", "bad type", vx::diag::Location{"main.vex", 3, 7});
        const std::string rendered = bag.render();
        check(rendered == "main.vex:3:7: error[ESEM001]: bad type\n",
              "diagnostic rendering matches spec format");
        check(bag.hasErrors() && bag.size() == 1, "diagnostic bag tracks errors");
    }

    if (failures == 0) {
        std::cout << "cli tests passed\n";
    }
    return failures == 0 ? 0 : 1;
}
