/* What the tests share: a check that reports and goes on, and the summary that becomes the exit status. */
#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>

static int failures;

#define CHECK(condition, ...)                                                                                          \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            failures++;                                                                                                \
            printf("FAILED %s:%d: ", __FILE__, __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                                       \
            putchar('\n');                                                                                             \
        }                                                                                                              \
    } while (0)

/* Ends main: the exit status is 0 only when nothing failed. */
static inline int finish_checks(const char *test)
{
    if (failures)
        printf("%s: %d failures\n", test, failures);
    else
        printf("%s: ok\n", test);
    return failures != 0;
}
#endif
