/* What the CPU of this AP can do, for TCPIPS.386: see cpu.c */
#ifndef CPU_H
#define CPU_H

#include <stdbool.h>
#include <stdint.h>

struct cpu {
    char vendor[13];
    unsigned family, model, stepping;
    bool rdrand, rdseed;
};
extern struct cpu cpu;

/* Find out. NULL: it is good enough for TCPIPS.386; else what it is or lacks, and
 * then nothing else here may be called. */
const char *cpu_check(void);
uint64_t cpu_tsc(void);                 /* RDTSC */
/* One value. False: the instruction had none, also after several tries. */
bool cpu_rdrand(uint32_t *value);
bool cpu_rdseed(uint32_t *value);

#endif
