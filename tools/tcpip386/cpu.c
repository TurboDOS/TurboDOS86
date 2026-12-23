/* cpu.c - the CPU check of TCPIPS.386, and the instructions that it allows.
 *
 * This file and everything that runs before cpu_check() is compiled for a 386. An
 * instruction that a CPU does not have would end the program with a message that
 * helps nobody, so we ask in the order in which CPUs learned to answer:
 *
 *   386             bit 18 (AC) of EFLAGS cannot be changed
 *   486             it can, but on most of them not bit 21 (ID): no CPUID
 *   later           CPUID says whether there is RDTSC, and RDRAND and RDSEED
 *
 * A program in ring 3 may change both bits, and MON32 leaves RDTSC allowed.
 */
#include <string.h>

#include "cpu.h"
#include "test.h"

#define EFLAGS_AC   (1u << 18)
#define EFLAGS_ID   (1u << 21)

struct cpu cpu;

/* The bits of mask that can be changed in EFLAGS, which stays as it was */
static uint32_t eflags_can_change(uint32_t mask)
{
    uint32_t before, after;

    __asm__ volatile ("pushfl\n\t"
                      "popl %0\n\t"
                      "movl %0, %1\n\t"
                      "xorl %2, %1\n\t"
                      "pushl %1\n\t"
                      "popfl\n\t"
                      "pushfl\n\t"
                      "popl %1\n\t"
                      "pushl %0\n\t"
                      "popfl"
                      : "=&r"(before), "=&r"(after) : "r"(mask) : "cc");
    return (before ^ after) & mask;
}

static void cpuid(uint32_t leaf, uint32_t r[4])
{
    __asm__ volatile ("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0));
}

const char *cpu_check(void)
{
    uint32_t r[4], highest, bits = eflags_can_change(EFLAGS_AC | EFLAGS_ID);
    uint64_t t;

    TEST_CPU_FLAGS(bits);
    if (!(bits & EFLAGS_AC)) return "is a 386";
    if (!(bits & EFLAGS_ID)) return "has no CPUID, like most 486s";

    cpuid(0, r);
    highest = r[0];
    memcpy(cpu.vendor, &r[1], 4);
    memcpy(cpu.vendor + 4, &r[3], 4);
    memcpy(cpu.vendor + 8, &r[2], 4);
    /* it goes to the console */
    for (char *c = cpu.vendor; *c; c++) if (*c < ' ' || *c > '~') *c = '?';
    if (highest < 1) return "does not say what it can do";
    cpuid(1, r);
    cpu.stepping = r[0] & 15;
    cpu.model = r[0] >> 4 & 15;
    cpu.family = r[0] >> 8 & 15;
    if (cpu.family == 6 || cpu.family == 15) cpu.model |= r[0] >> 12 & 0xF0;
    if (cpu.family == 15) cpu.family += r[0] >> 20 & 0xFF;
    TEST_CPU_FEATURES(r[3]);
    if (!(r[3] & 1u << 4)) return "has no time stamp counter (RDTSC)";
    cpu.rdrand = (r[2] >> 30 & 1) != 0;
    if (highest >= 7) {
        cpuid(7, r);
        cpu.rdseed = (r[1] >> 18 & 1) != 0;
    }
    t = cpu_tsc();
    if (cpu_tsc() == t && cpu_tsc() == t) return "has a time stamp counter that stands still";
    return NULL;
}

uint64_t cpu_tsc(void)
{
    uint64_t t;
    __asm__ volatile ("rdtsc" : "=A"(t));
    TEST_TSC(t);
    return t;
}

/* Both set the carry flag if there is a value in EAX. Intel advises ten tries for
 * RDRAND; RDSEED can need more, as it waits for its source. */
bool cpu_rdrand(uint32_t *value)
{
    uint8_t ok = 0;
    for (int i = 0; i < 10 && !ok; i++)
        __asm__ volatile (".byte 0x0F, 0xC7, 0xF0\n\tsetc %1" : "=a"(*value), "=qm"(ok) : : "cc");
    TEST_HARDWARE(value, ok);
    return ok;
}

bool cpu_rdseed(uint32_t *value)
{
    uint8_t ok = 0;
    for (int i = 0; i < 1000 && !ok; i++)
        __asm__ volatile (".byte 0x0F, 0xC7, 0xF8\n\tsetc %1" : "=a"(*value), "=qm"(ok) : : "cc");
    TEST_HARDWARE(value, ok);
    return ok;
}
