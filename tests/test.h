#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include <string.h>

static int t_failed = 0;
static int t_total  = 0;

#define CHECK(cond)                                                          \
	do {                                                                 \
		t_total++;                                                   \
		if (!(cond)) {                                               \
			t_failed++;                                          \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__,        \
			        __LINE__, #cond);                            \
		}                                                            \
	} while (0)

#define CHECK_STR(a, b) CHECK((a) && strcmp((a), (b)) == 0)

#define TEST_DONE()                                                          \
	do {                                                                 \
		printf("%d/%d checks passed\n", t_total - t_failed, t_total); \
		return t_failed ? 1 : 0;                                     \
	} while (0)

#endif
