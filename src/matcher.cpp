#include "modem/matcher.h"
#include <algorithm>


namespace modem {

namespace {

// Parse "[...]" starting at pattern[i] == '['. On success returns the class
// token and advances `end` past the closing ']'. On failure sets err and
// returns false.
bool parse_class(const std::string& p, size_t i, Token& out, size_t& end, std::string& err) {
    const size_t close = p.find(']', i + 1);
    if (close == std::string::npos) {
        err = "unclosed character class";
        return false;
    }

    const std::string body = p.substr(i + 1, close - i - 1);
    if (body.empty()) {
        err = "empty character class";
        return false;
    }

    Token token;
    token.op = Op::kClass;
    if (body.find(',') == std::string::npos) {
        for (char value : body) {
            token.mask[static_cast<unsigned char>(value)] = true;
        }
    } else {
        size_t start = 0;
        while (true) {
            const size_t comma = body.find(',', start);
            const std::string alternative = body.substr(
                start, comma == std::string::npos ? std::string::npos : comma - start);
            if (alternative.empty()) {
                err = "empty alternative in character class";
                return false;
            }
            if (alternative.size() != 1) {
                err = "character class alternatives must be single bytes";
                return false;
            }
            token.mask[static_cast<unsigned char>(alternative[0])] = true;
            if (comma == std::string::npos) {
                break;
            }
            start = comma + 1;
        }
    }

    out = token;
    end = close + 1;
    return true;
}

CompiledPattern compile_expect_impl(const std::string& pattern, size_t line) {
    CompiledPattern cp;
    cp.line = line;
    std::vector<Token>& tokens = cp.tokens;
    tokens.reserve(pattern.size());

    size_t i = 0;
    const size_t n = pattern.size();
    while (i < n) {
        char c = pattern[i];
        if (c == '.') {
            Token t;
            t.op = Op::kAny;
            tokens.push_back(t);
            ++i;
        } else if (c == '*') {
            Token t;
            t.op = Op::kStar;
            tokens.push_back(t);
            ++i;
        } else if (c == '[') {
            Token cls;
            size_t end = 0;
            std::string err;
            if (!parse_class(pattern, i, cls, end, err)) {
                cp.valid = false;
                cp.error = err;
                cp.line = line;
                return cp;
            }
            tokens.push_back(cls);
            i = end;
        } else {
            Token t;
            t.op = Op::kLiteral;
            t.value = static_cast<unsigned char>(c);
            tokens.push_back(t);
            ++i;
        }
    }

    cp.valid = true;
    return cp;
}

// Whole-string match with O(pattern tokens * input bytes) bounded work.
bool match_impl(const CompiledPattern& cp, const std::string& text) {
    const size_t token_count = cp.tokens.size();
    const size_t text_size = text.size();
    std::vector<unsigned char> current(text_size + 1, 0);
    std::vector<unsigned char> next(text_size + 1, 0);
    current[0] = 1;

    for (size_t token_index = 0; token_index < token_count; ++token_index) {
        std::fill(next.begin(), next.end(), 0);
        const Token& token = cp.tokens[token_index];
        if (token.op == Op::kStar) {
            bool reachable = false;
            for (size_t input_index = 0; input_index <= text_size; ++input_index) {
                reachable = reachable || current[input_index] != 0;
                next[input_index] = reachable ? 1 : 0;
            }
        } else {
            for (size_t input_index = 0; input_index < text_size; ++input_index) {
                if (current[input_index] == 0) {
                    continue;
                }
                const unsigned char value = static_cast<unsigned char>(text[input_index]);
                const bool matches = token.op == Op::kAny ||
                                     (token.op == Op::kLiteral && value == token.value) ||
                                     (token.op == Op::kClass && token.mask[value]);
                if (matches) {
                    next[input_index + 1] = 1;
                }
            }
        }
        current.swap(next);
    }

    return current[text_size] != 0;
}

}  // namespace

CompiledPattern compile_expect(const std::string& pattern, size_t line) {
    return compile_expect_impl(pattern, line);
}

bool match(const CompiledPattern& pattern, const std::string& text) {
    if (!pattern.valid) {
        return false;
    }
    return match_impl(pattern, text);
}

}  // namespace modem
