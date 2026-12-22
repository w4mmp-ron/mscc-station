/* Tiny test helper: CHECK prints one line per check, exit code = number of failures. */
#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>
#include <string.h>
static int checks_run, checks_failed;
static const char *only_group;
#define CHECK(cond, ...) do { checks_run++; int ok_ = !!(cond); if (!ok_) checks_failed++; \
    printf("  %s  ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)
#define GROUP(name) (!(only_group) || strstr(name, only_group)) && printf("%s\n", name)
static inline int check_result(const char *what)
{
    printf("%s: %d checks, %d failed\n", what, checks_run, checks_failed);
    return checks_failed ? 1 : 0;
}
#endif
