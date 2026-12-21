// v1.1.0 (55): the permanent host regression suite's tiny harness. Standard C++98, no game headers.
//
// Each tests/cpp/test_*.cpp is one program: it includes the production header under test (from the include path
// run_all.py gives, the repository's or a mutated scratch copy's), runs its cases and exits 0 only when every
// CHECK held. A case names the REG-/XF- ids it covers, so the report maps results to docs/REGRESSION_MATRIX.md.
#ifndef GTAIND_TEST_HARNESS_H
#define GTAIND_TEST_HARNESS_H

// libc++ reads CHAR_BIT in <vector> without including it in C++98 mode
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace gtaind_test {

struct State
{
    int checks;
    int failures;
    const char *currentCase;
    const char *currentIds;
};

inline State &Get()
{
    static State s = {0, 0, "", ""};
    return s;
}

inline void Begin(const char *name, const char *ids)
{
    Get().currentCase = name;
    Get().currentIds = ids;
}

inline void Check(bool ok, const char *expr, const char *file, int line)
{
    State &s = Get();
    s.checks++;
    if (!ok)
    {
        s.failures++;
        printf("FAIL [%s] %s: %s (%s:%d)\n", s.currentIds, s.currentCase, expr, file, line);
    }
}

inline bool Near(double a, double b, double eps)
{
    return fabs(a - b) <= eps;
}

inline int Finish(const char *suite)
{
    State &s = Get();
    printf("SUITE %s: %d checks, %d failures\n", suite, s.checks, s.failures);
    return s.failures == 0 && s.checks > 0 ? 0 : 1;
}

}  // namespace gtaind_test

#define CASE(name, ids) gtaind_test::Begin(name, ids)
#define CHECK(expr) gtaind_test::Check((expr) ? true : false, #expr, __FILE__, __LINE__)
#define CHECK_EQ(a, b) gtaind_test::Check((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) gtaind_test::Check(gtaind_test::Near((a), (b), (eps)), #a " ~ " #b, __FILE__, __LINE__)

#endif
