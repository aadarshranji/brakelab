/* minitest.h - tiny test macros: CHECK(cond, msg). */
#ifndef MINITEST_H
#define MINITEST_H
#include <stdio.h>
static int mt_fail, mt_pass;
#define CHECK(c, msg) do { if (c) { mt_pass++; printf("  ok   %s\n", msg); } \
    else { mt_fail++; printf("  FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); } } while (0)
#define DONE() (printf("%d passed, %d failed\n", mt_pass, mt_fail), mt_fail ? 1 : 0)
#endif
