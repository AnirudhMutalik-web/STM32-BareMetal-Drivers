#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>
#include <stdint.h>
static int run = 0, failed = 0;
#define CHECK_EQ_HEX(name, got, want) do { run++; \
    if ((uint32_t)(got) != (uint32_t)(want)) { failed++; \
        printf("FAIL %-40s got 0x%08X want 0x%08X\n", name, (unsigned)(got), (unsigned)(want)); } \
    else printf("PASS %s\n", name); } while (0)
static int check_summary(void)
{
    printf("\n%d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
#endif
