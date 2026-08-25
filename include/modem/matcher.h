#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace modem {

enum class Op : unsigned char {
    kLiteral,  // exactly one byte (value)
    kAny,      // '.' exactly one arbitrary byte
    kStar,     // '*' zero or more arbitrary bytes
    kClass,    // '[...]' one byte from alternatives (mask[256])
};

struct Token {
    Op op = Op::kLiteral;
    unsigned char value = 0;
    bool mask[256] = {};
};

// Result of compiling an expect pattern.
struct CompiledPattern {
    bool valid = false;
    std::string error;        // non-empty when valid == false
    size_t line = 0;         // source line number for diagnostics
    std::vector<Token> tokens;
};

// Hand-written whole-string matcher over a limited pattern syntax:
//   literal byte      matches itself
//   '.'               exactly one arbitrary byte
//   '*'               zero or more arbitrary bytes
//   '[...]'           one byte from comma-separated or directly listed
//                     alternatives, e.g. "[1,0]" means '1' or '0'
// No standard or external regex parser is used.
CompiledPattern compile_expect(const std::string& pattern, size_t line);

// Returns true only if `text` matches the compiled pattern as a whole string.
bool match(const CompiledPattern& pattern, const std::string& text);

}  // namespace modem
