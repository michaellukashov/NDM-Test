#include "modem/config_loader.h"

#include <cctype>
#include <utility>
#include <fstream>


namespace modem {

namespace {

bool is_blank(const std::string& s) {
    for (char c : s) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    return true;
}

// First non-space character.
char first_non_space(const std::string& s) {
    for (char c : s) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            return c;
        }
    }
    return '\0';
}

}  // namespace

ConfigResult load_config(const std::string& path) {
    ConfigResult result;
    std::ifstream in(path);
    if (!in) {
        result.ok = false;
        result.errors.push_back("cannot open config file: " + path);
        return result;
    }

    std::string line;
    size_t lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        // Strip a trailing carriage return (CRLF files).
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (is_blank(line) || first_non_space(line) == '#') {
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) {
            result.ok = false;
            result.errors.push_back("line " + std::to_string(lineno) + ": missing '=' separator");
            continue;
        }

        std::string expect = line.substr(0, eq);
        std::string answer = line.substr(eq + 1);   // preserved verbatim

        CompiledPattern cp = compile_expect(expect, lineno);
        if (!cp.valid) {
            result.ok = false;
            result.errors.push_back("line " + std::to_string(lineno) + ": invalid pattern '" + expect +
                                    "': " + cp.error);
            continue;
        }

        Rule rule;
        rule.expect = expect;
        rule.compiled = std::move(cp);
        rule.answer = answer;
        rule.line = lineno;
        result.rules.push_back(std::move(rule));
    }
    return result;
}

}  // namespace modem
