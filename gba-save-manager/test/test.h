#ifndef TEST_H
#define TEST_H

// Checks shared by the tests. Each test is one program, so each has its own
// failure count.

#include <stdio.h>

static int failures;

// Prints the failure (printf arguments) and counts it, if cond is false
#define CHECK(cond, ...) do {                                   \
    if (!(cond)) {                                              \
        printf("  FAIL %s:%d: ", __FILE__, __LINE__);           \
        printf(__VA_ARGS__);                                    \
        printf("\n");                                           \
        failures++;                                             \
    }                                                           \
} while (0)

// Prints the outcome. Returns the exit code of the test: 1 if a check failed.
static int test_result(void) {
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All tests passed\n");
    return 0;
}

#endif // TEST_H
