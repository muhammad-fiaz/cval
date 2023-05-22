#ifndef CVAL_TEST_HARNESS_H
#define CVAL_TEST_HARNESS_H

/*
 * Small dependency-free test harness shared by the CVAL unit tests.
 * Every translation unit that includes this header gets its own counters, so
 * each test executable reports and exits independently.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int cval_test_checks = 0;
static int cval_test_failures = 0;

#define CHECK(condition)                                                                         \
    do {                                                                                         \
        cval_test_checks++;                                                                      \
        if (!(condition)) {                                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                 \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define CHECK_MSG(condition, message)                                                            \
    do {                                                                                         \
        cval_test_checks++;                                                                      \
        if (!(condition)) {                                                                      \
            fprintf(stderr, "FAIL %s:%d: %s (%s)\n", __FILE__, __LINE__, #condition, message);   \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define CHECK_INT(actual, expected)                                                              \
    do {                                                                                         \
        long long cval_test_a = (long long) (actual);                                            \
        long long cval_test_e = (long long) (expected);                                          \
        cval_test_checks++;                                                                      \
        if (cval_test_a != cval_test_e) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s == %lld, expected %s == %lld\n", __FILE__, __LINE__, \
                    #actual, cval_test_a, #expected, cval_test_e);                               \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define CHECK_UINT(actual, expected)                                                             \
    do {                                                                                         \
        unsigned long long cval_test_a = (unsigned long long) (actual);                          \
        unsigned long long cval_test_e = (unsigned long long) (expected);                        \
        cval_test_checks++;                                                                      \
        if (cval_test_a != cval_test_e) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s == %llu, expected %s == %llu\n", __FILE__, __LINE__, \
                    #actual, cval_test_a, #expected, cval_test_e);                               \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define CHECK_STR(actual, expected)                                                              \
    do {                                                                                         \
        const char *cval_test_a = (actual);                                                      \
        const char *cval_test_e = (expected);                                                    \
        cval_test_checks++;                                                                      \
        if (cval_test_a == NULL || cval_test_e == NULL || strcmp(cval_test_a, cval_test_e) != 0) { \
            fprintf(stderr, "FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__,                \
                    cval_test_a != NULL ? cval_test_a : "(null)",                                \
                    cval_test_e != NULL ? cval_test_e : "(null)");                               \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define CHECK_STATUS(actual, expected)                                                           \
    do {                                                                                         \
        cval_status_t cval_test_a = (actual);                                                    \
        cval_status_t cval_test_e = (expected);                                                  \
        cval_test_checks++;                                                                      \
        if (cval_test_a != cval_test_e) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s == %d (%s), expected %d (%s)\n", __FILE__, __LINE__, \
                    #actual, (int) cval_test_a, cval_status_string(cval_test_a), (int) cval_test_e, \
                    cval_status_string(cval_test_e));                                            \
            cval_test_failures++;                                                                \
        }                                                                                        \
    } while (0)

#define RUN_TEST(fn)                                                                             \
    do {                                                                                         \
        int cval_test_before = cval_test_failures;                                               \
        fn();                                                                                    \
        printf("%s %s\n", cval_test_failures == cval_test_before ? "ok" : "not ok", #fn);       \
    } while (0)

#define TEST_SUMMARY()                                                                           \
    (printf("%d checks, %d failures\n", cval_test_checks, cval_test_failures),                   \
     cval_test_failures == 0 ? 0 : 1)

#endif /* CVAL_TEST_HARNESS_H */
