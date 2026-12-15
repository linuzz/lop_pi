#pragma once

#include <cmath>
#include <cstdio>

namespace lop_test {

inline int& Failures() {
    static int failures = 0;
    return failures;
}

inline void Check(bool ok, const char* what, const char* file, int line) {
    if (!ok) {
        ++Failures();
        std::fprintf(stderr, "%s:%d: FAIL %s\n", file, line, what);
    }
}

inline void Near(double got, double want, double tolerance, const char* what, const char* file, int line) {
    if (!(std::fabs(got - want) <= tolerance)) {
        ++Failures();
        std::fprintf(stderr, "%s:%d: FAIL %s: got %.6f, want %.6f (+/- %.6f)\n", file, line, what, got, want,
                     tolerance);
    }
}

}  // namespace lop_test

#define CHECK(expr) ::lop_test::Check((expr), #expr, __FILE__, __LINE__)
#define CHECK_NEAR(got, want, tol) ::lop_test::Near((got), (want), (tol), #got, __FILE__, __LINE__)

void RunIconTests();
void RunDrTests();
void RunNmeaTests();
void RunOverrideTests();
void RunLopTests();
void RunCurrentFixTests();
void RunTouchTests();
void RunRunningFixTests();
