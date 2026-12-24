/* The QEMU guest agent of TCPIP.386, see agent.c */
#ifndef AGENT_H
#define AGENT_H

#include <stdbool.h>
#include <stdint.h>

#include "lwip/ip4_addr.h"

/* The AGENT line: "COM1" to "COM4". False: it cannot be understood. */
bool agent_port(const char *name);
/* Says on the console whether it runs. Nothing happens without agent_port(). */
void agent_start(const uint8_t mac[6], const ip4_addr_t *address, const ip4_addr_t *mask);
/* Once per turn of the main loop. True: there was something to do. */
bool agent_poll(void);
/* Has the host asked to switch the machine off, or to restart it? */
bool agent_stops_machine(void);
void agent_counts(void);
/* Do that, when everything is closed. It returns only if it does not work. */
void agent_stop_machine(void);

#endif
