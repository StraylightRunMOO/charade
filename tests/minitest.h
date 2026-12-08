/* Minimal greatest.h-style test harness; no allocation, no global registry. */
#ifndef CHARADE_MINITEST_H
#define CHARADE_MINITEST_H

#include <stdio.h>
#include <string.h>

typedef int (*charade_test_fn)(void);

#define CHARADE_CHECK(condition_) do { \
    if (!(condition_)) { \
        (void)fprintf(stderr,"%s:%d: check failed: %s\n",__FILE__,__LINE__,#condition_); \
        return 1; \
    } \
} while (0)

#define CHARADE_CHECK_EQ(expected_, actual_) do { \
    long charade_expected__ = (long)(expected_); \
    long charade_actual__ = (long)(actual_); \
    if (charade_expected__ != charade_actual__) { \
        (void)fprintf(stderr,"%s:%d: expected %ld, got %ld: %s\n", \
                      __FILE__,__LINE__,charade_expected__,charade_actual__,#actual_); \
        return 1; \
    } \
} while (0)

static int charade__run_test(const char *name, charade_test_fn fn, unsigned *failures)
{
    int result = fn();
    if (result != 0) {
        ++*failures;
        (void)fprintf(stderr,"[FAIL] %s\n",name);
    } else {
        (void)printf("[PASS] %s\n",name);
    }
    return result;
}

#define CHARADE_RUN(test_) charade__run_test(#test_,test_,&failures)

#endif
