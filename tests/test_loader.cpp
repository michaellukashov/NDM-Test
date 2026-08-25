#include <cstdio>
#include <fstream>
#include <string>

#include "modem/config_loader.h"

#include "test_main.cpp"

using namespace modem;

namespace {

std::string write_temp(const std::string& name, const std::string& content) {
    std::string path = "/tmp/modem_test_" + name;
    std::ofstream out(path);
    out << content;
    return path;
}

}  // namespace

int main() {
    // Basic ordered rules with first '=' split and answer preservation.
    {
        std::string path = write_temp("basic.txt",
            "# comment line\n"
            "\n"
            "AT=OK\n"
            "ATI=Model: X; Rev: 1\n"
            "ATE[1,0]=OK\n");
        ConfigResult r = load_config(path);
        CHECK(r.ok);
        CHECK(r.rules.size() == 3);
        CHECK(r.errors.empty());
        CHECK(r.rules[0].expect == "AT");
        CHECK(r.rules[0].answer == "OK");
        CHECK(r.rules[0].line == 3);
        CHECK(r.rules[1].expect == "ATI");
        CHECK(r.rules[1].answer == "Model: X; Rev: 1");
        CHECK(r.rules[2].expect == "ATE[1,0]");
        CHECK(r.rules[2].compiled.valid);
    }

    // Answer text preserved verbatim (including spaces after '=').
    {
        std::string path = write_temp("answer.txt", "AT= OK \n");
        ConfigResult r = load_config(path);
        CHECK(r.ok);
        CHECK(r.rules.size() == 1);
        CHECK(r.rules[0].answer == " OK ");
    }

    // First '=' splits; later '=' stays in the answer.
    {
        std::string path = write_temp("eq.txt", "AT=a=b=c\n");
        ConfigResult r = load_config(path);
        CHECK(r.ok);
        CHECK(r.rules.size() == 1);
        CHECK(r.rules[0].expect == "AT");
        CHECK(r.rules[0].answer == "a=b=c");
    }

    // Malformed line (no '=') reported with source line number.
    {
        std::string path = write_temp("malformed.txt",
            "AT=OK\n"
            "BROKENLINE\n"
            "ATI=X\n");
        ConfigResult r = load_config(path);
        CHECK(!r.ok);
        CHECK(r.rules.size() == 2);   // good lines still loaded
        CHECK(r.errors.size() == 1);
        CHECK(r.errors[0].find("line 2") != std::string::npos);
    }

    // Invalid / unclosed character class reported with source line.
    {
        std::string path = write_temp("badclass.txt",
            "AT=OK\n"
            "ATE[1\n"
            "ATI=X\n");
        ConfigResult r = load_config(path);
        CHECK(!r.ok);
        CHECK(r.rules.size() == 2);
        CHECK(r.errors.size() == 1);
        CHECK(r.errors[0].find("line 2") != std::string::npos);
    }

    // Blank and comment lines ignored.
    {
        std::string path = write_temp("blank.txt",
            "\n"
            "   \n"
            "# only comments\n"
            "   # indented comment\n"
            "AT=OK\n");
        ConfigResult r = load_config(path);
        CHECK(r.ok);
        CHECK(r.rules.size() == 1);
        CHECK(r.errors.empty());
    }

    // CRLF line endings handled.
    {
        std::string path = write_temp("crlf.txt", "AT=OK\r\nATI=X\r\n");
        ConfigResult r = load_config(path);
        CHECK(r.ok);
        CHECK(r.rules.size() == 2);
        CHECK(r.rules[0].answer == "OK");
        CHECK(r.rules[1].answer == "X");
    }

    // Missing file reported.
    {
        ConfigResult r = load_config("/tmp/modem_test_does_not_exist_xyz");
        CHECK(!r.ok);
        CHECK(!r.errors.empty());
    }

    return test::finish("test_loader");
}
