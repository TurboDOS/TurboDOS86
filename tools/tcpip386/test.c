/* test.c - only in the test build of TCPIPS.386, see test.h */
#ifndef TCPIPS_TEST
#error "this file is only for the test build"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tdos386.h"
#include "test.h"

enum { H_REAL, H_ONES, H_ZEROS, H_REPEAT, H_NONE };

uint32_t test_no_flags, test_no_features, test_trace;
int test_hardware;
uint32_t test_rekey;
bool test_clock;
static char stop_at[16];

/* TCPIPS A:TCPIPS.CFG CPU386: the CPU is looked at before the config file */
void test_argument(const char *word)
{
    if (!strcasecmp(word, "CPU386")) test_no_flags = 1u << 18 | 1u << 21;
    if (!strcasecmp(word, "CPU486")) test_no_flags = 1u << 21;
    if (!strcasecmp(word, "NOTSC")) test_no_features = 1u << 4;
}

/* TEST HARDWARE ONES|ZEROS|REPEAT|NONE, TEST TRACE n, TEST CLOCK FIXED, TEST STOP name */
bool test_config(const char *what, const char *value)
{
    static const char *const how[] = { "REAL", "ONES", "ZEROS", "REPEAT", "NONE" };

    if (!strcasecmp(what, "HARDWARE"))
        for (int i = 0; i < 5; i++) if (!strcasecmp(value, how[i])) { test_hardware = i; return true; }
    if (!strcasecmp(what, "TRACE")) { test_trace = (uint32_t)atoi(value); return true; }
    if (!strcasecmp(what, "REKEY")) { test_rekey = (uint32_t)atoi(value); return true; }
    if (!strcasecmp(what, "CLOCK") && !strcasecmp(value, "FIXED")) return test_clock = true;
    if (!strcasecmp(what, "STOP") && strlen(value) < sizeof(stop_at)) { strcpy(stop_at, value); return true; }
    return false;
}

void test_tsc(uint64_t *t)
{
    static uint64_t steps;
    if (test_clock) *t = steps += 1000000;
}

void test_value(uint32_t *value, uint8_t *ok)
{
    if (test_hardware == H_NONE) *ok = 0;
    else if (test_hardware != H_REAL) {
        *ok = 1;
        *value = test_hardware == H_ONES ? 0xFFFFFFFFu : test_hardware == H_ZEROS ? 0 : 0x5EED1234u;
    }
}

void test_point(const char *name)
{
    if (strcasecmp(name, stop_at)) return;
    printf("TEST: stopped at %s\n", name);
    for (;;) tdos_bdos(BDOS_P_DELAY, 50);
}

/* Printing takes time and would be in the times, so keep them until the end */
void test_event(int source, uint64_t t)
{
    static uint32_t kept[8192];
    static uint8_t from[8192];
    static uint32_t n;

    if (n >= test_trace || n >= 8192) return;
    kept[n] = (uint32_t)t;
    from[n++] = (uint8_t)source;
    if (n < test_trace && n < 8192) return;
    for (uint32_t i = 0; i < n; i++) printf("%s%u:%08x", i % 7 == 0 ? "\nT " : " ", from[i], (unsigned)kept[i]);
    printf("\nTEST: end of trace\n");
    test_trace = 0;
}
