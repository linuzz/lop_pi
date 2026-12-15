#include "test_support.h"

int main() {
    RunIconTests();
    RunDrTests();
    RunNmeaTests();
    RunOverrideTests();
    RunLopTests();
    RunCurrentFixTests();
    RunTouchTests();
    RunRunningFixTests();
    const int failures = ::lop_test::Failures();
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("lop core tests ok\n");
    return 0;
}
