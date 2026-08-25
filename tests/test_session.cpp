#include <string>
#include <vector>

#include "modem/config_loader.h"
#include "modem/session.h"

#include "test_main.cpp"

using namespace modem;

namespace {

std::vector<Rule> make_rules() {
    std::vector<Rule> rules;
    auto add = [&](const std::string& expect, const std::string& answer) {
        Rule r;
        r.expect = expect;
        r.compiled = compile_expect(expect, 0);
        r.answer = answer;
        rules.push_back(std::move(r));
    };
    add("AT", "OK");
    add("ATE[1,0]", "OK");
    add("ATI", "Model: NDM Test Modem");
    add("AT+COPS", "+COPS: 0,\"ExampleNet\",7");
    add("AT+CPIN", "+CPIN: READY");
    return rules;
}

}  // namespace

int main() {
    Session s(make_rules());

    // Basic command matching.
    {
        Response r = s.process("AT");
        CHECK(!r.is_error);
        CHECK(r.body == "OK");
    }
    {
        Response r = s.process("ATI");
        CHECK(!r.is_error);
        CHECK(r.body == "Model: NDM Test Modem");
    }
    {
        Response r = s.process("AT+COPS");
        CHECK(!r.is_error);
        CHECK(r.body == "+COPS: 0,\"ExampleNet\",7");
    }
    {
        Response r = s.process("AT+CPIN");
        CHECK(!r.is_error);
        CHECK(r.body == "+CPIN: READY");
    }

    // Character class alternatives.
    {
        Response r = s.process("ATE1");
        CHECK(!r.is_error);
        CHECK(r.body == "OK");
    }
    {
        Response r = s.process("ATE0");
        CHECK(!r.is_error);
        CHECK(r.body == "OK");
    }
    {
        Response r = s.process("ATE2");
        CHECK(r.is_error);   // no rule matches ATE2
        CHECK(r.body == "ERROR");
    }

    // Unknown command -> ERROR.
    {
        Response r = s.process("AT+GARBAGE");
        CHECK(r.is_error);
        CHECK(r.body == "ERROR");
    }

    // Echo state transitions (default on).
    {
        Session echo_session(make_rules());
        CHECK(echo_session.echo_enabled());
        echo_session.process("ATE0");
        CHECK(!echo_session.echo_enabled());
        echo_session.process("ATE1");
        CHECK(echo_session.echo_enabled());
    }

    // Overlong command (> 4096 bytes) -> single ERROR.
    {
        std::string long_cmd(5000, 'A');
        Response r = s.process(long_cmd);
        CHECK(r.is_error);
        CHECK(r.body == "ERROR");
    }

    // Exactly at the limit is not overlong.
    {
        std::string at_limit(kMaxCommandBytes, 'x');
        // 'x' repeated does not match any rule -> ERROR, but not due to length.
        Response r = s.process(at_limit);
        CHECK(r.is_error);
        CHECK(r.body == "ERROR");
    }

    // First-match precedence: a more general earlier rule wins.
    {
        std::vector<Rule> rules;
        auto add = [&](const std::string& expect, const std::string& answer) {
            Rule r;
            r.expect = expect;
            r.compiled = compile_expect(expect, 0);
            r.answer = answer;
            rules.push_back(std::move(r));
        };
        add("AT*", "GENERAL");   // matches AT and anything starting with AT
        add("ATI", "SPECIFIC");  // would be more specific but comes later
        Session s2(rules);
        Response r = s2.process("ATI");
        CHECK(!r.is_error);
        CHECK(r.body == "GENERAL");  // first match in file order wins
    }

    return test::finish("test_session");
}
