/* Telnet server of TCPIP.386, see telnet.c */
#ifndef TELNET_H
#define TELNET_H

#include <stdbool.h>
#include <stdint.h>

/* aps: bit k = AP k may be used. False: no memory for the listener. */
bool telnet_start(uint32_t aps);
/* Once per turn of the main loop. True: there was something to do, so there may
 * be more at once. */
bool telnet_poll(void);
void telnet_counts(void);
/* Close every connection. sessions_stop() of session.h then gives the consoles back. */
void telnet_stop(void);

#endif
