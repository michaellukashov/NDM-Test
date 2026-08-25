#include "modem/matcher.h"

#include <string>

#include "test_main.cpp"

using namespace modem;

int main() {
    // Literal bytes.
    {
        CompiledPattern p = compile_expect("AT", 1);
        CHECK(p.valid);
        CHECK(match(p, "AT"));
        CHECK(!match(p, "A"));
        CHECK(!match(p, "ATA"));
        CHECK(!match(p, ""));
    }

    // '.' matches exactly one byte.
    {
        CompiledPattern p = compile_expect("A.E", 2);
        CHECK(p.valid);
        CHECK(match(p, "AXE"));
        CHECK(match(p, "A E"));
        CHECK(!match(p, "AE"));   // needs exactly one between
        CHECK(!match(p, "ABCE")); // too many
    }

    // '*' zero or more bytes.
    {
        CompiledPattern p = compile_expect("A*E", 3);
        CHECK(p.valid);
        CHECK(match(p, "AE"));       // zero
        CHECK(match(p, "AbE"));      // one
        CHECK(match(p, "AbcdE"));    // several
        CHECK(match(p, "AbcdxyzE")); // any length
        CHECK(!match(p, "AB"));      // no trailing E
        CHECK(!match(p, "EA"));      // wrong order
    }

    // Leading/trailing star.
    {
        CompiledPattern p = compile_expect("*OK", 4);
        CHECK(p.valid);
        CHECK(match(p, "OK"));
        CHECK(match(p, "hello OK"));
        CHECK(!match(p, "KO"));
    }
    {
        CompiledPattern p = compile_expect("AT*", 5);
        CHECK(p.valid);
        CHECK(match(p, "AT"));
        CHECK(match(p, "AT+CPIN?"));
        CHECK(!match(p, "XAT"));
    }

    // Character class: comma-separated alternatives "[1,0]" means '1' or '0'.
    {
        CompiledPattern p = compile_expect("ATE[1,0]", 6);
        CHECK(p.valid);
        CHECK(match(p, "ATE1"));
        CHECK(match(p, "ATE0"));
        CHECK(!match(p, "ATE2"));
        CHECK(!match(p, "ATE"));
        CHECK(!match(p, "ATE10"));
    }

    // Directly listed alternatives (no commas).
    {
        CompiledPattern p = compile_expect("[abc]", 7);
        CHECK(p.valid);
        CHECK(match(p, "a"));
        CHECK(match(p, "b"));
        CHECK(match(p, "c"));
        CHECK(!match(p, "d"));
        CHECK(!match(p, "ab"));
    }

    // Class combined with literals and star.
    {
        CompiledPattern p = compile_expect("AT+[C]OPS", 8);
        CHECK(p.valid);
        CHECK(match(p, "AT+COPS"));
        CHECK(!match(p, "AT+DOPS"));
    }

    // Whole-string semantics: pattern must consume all input.
    {
        CompiledPattern p = compile_expect("AT", 9);
        CHECK(!match(p, "AT\r\n"));
        CHECK(!match(p, " AT"));
    }

    // Empty pattern matches only empty string.
    {
        CompiledPattern p = compile_expect("", 10);
        CHECK(p.valid);
        CHECK(match(p, ""));
        CHECK(!match(p, "x"));
    }

    // Invalid / unclosed character classes are reported.
    {
        CompiledPattern p = compile_expect("ATE[1", 11);
        CHECK(!p.valid);
        CHECK(p.line == 11);
        CHECK(!p.error.empty());
    }
    {
        CompiledPattern p = compile_expect("[1,]", 12);
        CHECK(!p.valid);
        CHECK(p.line == 12);
    }
    {
        CompiledPattern p = compile_expect("[]", 13);
        CHECK(!p.valid);
        CHECK(p.line == 13);
    }
    {
        CompiledPattern p = compile_expect("[ab", 14);
        CHECK(!p.valid);
        CHECK(p.line == 14);
    }

    return test::finish("test_matcher");
}
