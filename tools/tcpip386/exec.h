/* Commands over SSH ("ssh host DIR"), in TCPIPS.386. See exec.c */
#ifndef EXEC_H
#define EXEC_H

#include <stdbool.h>
#include <stdint.h>

#define COMMAND_MAX 120         /* characters */

/* What the client gets as the exit status */
enum {
    EXEC_DONE = 0,              /* the command has ended. Programs do not tell how. */
    EXEC_STOPPED = 1,           /* it was stopped, or something else cancelled the line */
    EXEC_BUSY = 126,            /* there is no AP for it */
    EXEC_UNKNOWN = 127          /* TurboDOS did not take it */
};

struct job;

/* The APs that are only for this, bit k = AP k. 0: off. */
void exec_start(uint32_t aps);
bool exec_on(void);
/* Could this be a command? */
bool exec_right(const uint8_t *command, unsigned len);
/* Run it. NULL: all APs are in use, or do not answer. */
struct job *exec_begin(const uint8_t *command, unsigned len, const char *user);
/* Its output, without the prompts around it. 0: nothing now. */
unsigned exec_output(struct job *j, uint8_t *to, unsigned max);
/* Has it ended, and exec_output() given everything? Then *status is set. */
bool exec_ended(struct job *j, int *status);
/* The client does not want it any more, before or after its end. A command that still
 * runs is stopped. */
void exec_leave(struct job *j);
/* Once per turn of the main loop. True: there was something to do. */
bool exec_poll(void);
void exec_counts(void);

#endif
