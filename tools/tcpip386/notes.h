/* Lines on the console of TCPIP.386 that anyone who can connect can cause.
 * Printing takes time: at most ten of a kind in a minute, then one line with the
 * number of the rest. They must never have anything that was typed, which could
 * be a password or control characters. */
#ifndef NOTES_H
#define NOTES_H

#include <stdbool.h>
#include <stdint.h>

struct notes {
    const char *server, *what;      /* "Telnet", "logins" */
    uint32_t start;
    unsigned shown, hidden;
};

bool notes_may_print(struct notes *n);
void notes_poll(struct notes *n);

#endif
