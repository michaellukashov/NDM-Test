#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "modem/config_loader.h"

namespace modem {

// Maximum accepted command length in bytes (before line terminator).
constexpr size_t kMaxCommandBytes = 4096;

// Result of feeding one command to the session.
struct Response {
    bool is_error = false;
    std::string body;   // answer text or "ERROR" (without CRLF)
};

// Thin, fully testable AT session. Owns the ordered rule set and the echo /
// ATE state. No I/O: callers feed commands and read responses, then perform
// framing/echo themselves if desired.
class Session {
public:
    explicit Session(std::vector<Rule> rules);

    // Process one command line (no CR/LF). Returns the response body and
    // whether it is an error. First matching rule wins (file order).
    // An overlong command (> kMaxCommandBytes) yields a single ERROR.
    Response process(const std::string& command);

    // Echo behavior: when true, the command bytes are echoed back followed by
    // one CRLF before the response. Toggled by ATE1/ATE0. Default on.
    bool echo_enabled() const { return echo_; }

private:
    std::vector<Rule> rules_;
    bool echo_ = true;
};

}  // namespace modem
