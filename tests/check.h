#ifndef TERRA_TEST_CHECK_H
#define TERRA_TEST_CHECK_H

#include <stdio.h>

/* The least a test needs. CHECK goes on after a failure, so one run shows all of them;
 * main() returns CHECK_RESULT(). Not assert(): a Release build leaves that out. */

static int s_checks, s_failed;

#define CHECK(what) \
    (s_checks++, (what) ? (void)0 : (s_failed++, (void)fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #what)))

#define CHECK_RESULT() (printf("%d checks, %d failed\n", s_checks, s_failed), s_failed != 0)

#endif
