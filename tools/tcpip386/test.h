/* Hooks for the tests of TCPIPS.386. In the program itself they are nothing.
 *
 * "make test" builds build/test/TCPIPS.386 with TCPIPS_TEST. That program can be
 * made to use random numbers that are not random. It says TEST BUILD at its start
 * and in every S, and the Makefile does not accept a normal TCPIPS.386 in which
 * those words are. */
#ifndef TEST_H
#define TEST_H

#ifdef TCPIPS_TEST

#include <stdbool.h>
#include <stdint.h>

#define TEST_BANNER "TCPIPS: TEST BUILD, NOT SAFE: never use it for anything else"

extern uint32_t test_no_flags;          /* EFLAGS bits that cannot be changed */
extern uint32_t test_no_features;       /* EDX of CPUID 1 */
extern int test_hardware;               /* what RDRAND and RDSEED do, 0 = what they do */
extern uint32_t test_trace;             /* show the times of so many events, then 0 */
extern uint32_t test_rekey;             /* SSH: new keys after so many bytes */
extern bool test_clock;                 /* a time stamp counter with a fixed step */

void test_argument(const char *word);   /* a third word of the command line */
bool test_config(const char *what, const char *value);
void test_tsc(uint64_t *t);
void test_value(uint32_t *value, uint8_t *ok);
void test_point(const char *name);      /* stop here for ever if the config says so */
void test_event(int source, uint64_t t);

#define TEST_CPU_FLAGS(bits)     ((bits) &= ~test_no_flags)
#define TEST_CPU_FEATURES(edx)   ((edx) &= ~test_no_features)
#define TEST_TSC(t)              test_tsc(&(t))
#define TEST_HARDWARE(value, ok) test_value(value, &(ok))
#define TEST_POINT(name)         test_point(name)
#define TEST_EVENT(source, t)    test_event(source, t)
#define TEST_WANTS_EVENTS        (test_trace != 0)
#define TEST_REKEY(ssh)          (test_rekey ? wolfSSH_SetHighwater(ssh, test_rekey) : 0)

#else

#define TEST_CPU_FLAGS(bits)     ((void)0)
#define TEST_CPU_FEATURES(edx)   ((void)0)
#define TEST_TSC(t)              ((void)0)
#define TEST_HARDWARE(value, ok) ((void)0)
#define TEST_POINT(name)         ((void)0)
#define TEST_EVENT(source, t)    ((void)0)
#define TEST_WANTS_EVENTS        false
#define TEST_REKEY(ssh)          ((void)0)

#endif
#endif
