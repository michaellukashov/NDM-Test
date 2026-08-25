#include "modem/session.h"
#include <cctype>
#include <utility>

namespace modem {

namespace {

bool equals_ignore_case(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::toupper(static_cast<unsigned char>(a[i])) !=
            std::toupper(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

}  // namespace

Session::Session(std::vector<Rule> rules) : rules_(std::move(rules)) {}

Response Session::process(const std::string& command) {
    Response resp;

    // Overlong input: discard to terminator and emit a single ERROR.
    if (command.size() > kMaxCommandBytes) {
        resp.is_error = true;
        resp.body = "ERROR";
        return resp;
    }

    // First matching rule wins (file order).
    bool matched = false;
    for (const Rule& rule : rules_) {
        if (match(rule.compiled, command)) {
            resp.is_error = false;
            resp.body = rule.answer;
            matched = true;
            break;
        }
    }
    if (!matched) {
        resp.is_error = true;
        resp.body = "ERROR";
    }

    // ATE1 / ATE0 toggle the echo state after the current response is decided.
    if (equals_ignore_case(command, "ATE1")) {
        echo_ = true;
    } else if (equals_ignore_case(command, "ATE0")) {
        echo_ = false;
    }
    return resp;
}

}  // namespace modem
