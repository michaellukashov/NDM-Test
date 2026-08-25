#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "modem/matcher.h"

namespace modem {

// One ordered rule from the config file: expect pattern + answer text.
struct Rule {
    std::string expect;
    CompiledPattern compiled;
    std::string answer;   // preserved verbatim (no trimming of content)
    size_t line = 0;      // source line number
};

// Load result: rules in file order, plus per-line diagnostics for malformed
// lines and invalid/unclosed character classes.
struct ConfigResult {
    bool ok = true;
    std::vector<Rule> rules;
    // Human-readable error messages, one per problem line (includes line no.).
    std::vector<std::string> errors;
};

// Parse an `expect=answer` config file.
// - Blank lines and lines whose first non-space char is '#' are ignored.
// - The first '=' separates expect from answer; answer text is preserved as-is.
// - A line with no '=', or whose expect fails to compile (invalid/unclosed
//   class), is reported via errors[] with its source line number.
ConfigResult load_config(const std::string& path);

}  // namespace modem
