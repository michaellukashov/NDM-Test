
#include <cstdio>
#include <cstdlib>
#include <string>

namespace test {

struct Stats {
    int passed = 0;
    int failed = 0;
};

inline Stats& stats() {
    static Stats s;
    return s;
}

inline void check(bool cond, const std::string& what) {
    if (cond) {
        ++stats().passed;
    } else {
        ++stats().failed;
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
    }
}

// Returns non-zero if any check failed.
inline int finish(const char* name) {
    std::printf("%s: %d passed, %d failed\n", name, stats().passed, stats().failed);
    return stats().failed == 0 ? 0 : 1;
}

}  // namespace test

#define CHECK(cond) ::test::check((cond), #cond)
