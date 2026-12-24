/* The commands of the QEMU guest agent, without the port and the machine, see qga.c */
#ifndef QGA_H
#define QGA_H

#include <stdbool.h>
#include <stdint.h>

#define QGA_LINE    4096        /* a request is at most this long, with its end */
#define QGA_ANSWER  1536        /* and an answer */

enum { QGA_STAY, QGA_POWER_OFF, QGA_RESTART };

struct qga {
    uint8_t mac[6];
    char address[16];           /* "192.168.0.36" */
    unsigned prefix;            /* bits of the network mask */
    int then;                   /* what guest-shutdown wants, QGA_... */
    unsigned requests, errors;
};

/* One request, without the end of the line. The answer goes to out, with its end of the
 * line; the result is its length, 0 for none. */
unsigned qga_request(struct qga *q, const char *line, char out[QGA_ANSWER]);
/* The answer to something that was too long to be a request */
unsigned qga_too_long(struct qga *q, char out[QGA_ANSWER]);

#endif
