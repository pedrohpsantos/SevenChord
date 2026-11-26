#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <math.h>
#include <stdio.h>

static int g_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                    #cond);                                                  \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

#define CHECK_NEAR(a, b, eps) CHECK(fabs((double)(a) - (double)(b)) <= (double)(eps))

#define TEST_FINISH()                                                  \
    do {                                                               \
        if (g_failures != 0) {                                         \
            fprintf(stderr, "%d check(s) failed\n", g_failures);       \
            return 1;                                                  \
        }                                                              \
        puts("all checks passed");                                     \
        return 0;                                                      \
    } while (0)

#endif /* TEST_UTIL_H */
