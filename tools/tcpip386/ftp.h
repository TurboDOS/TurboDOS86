/* FTP server of TCPIP.386, see ftp.c */
#ifndef FTP_H
#define FTP_H

#include <stdbool.h>
#include "lwip/ip_addr.h"

#define FTP_USERS     2         /* control connections at once */
#define FTP_DATA_PORT 50021     /* and the next one: each has its own port for data */

/* address: what PASV tells the client, or 0.0.0.0 for our own. False: no memory. */
bool ftp_start(u16_t data_port, const ip4_addr_t *address);
/* Once per turn of the main loop. True: there may be more to do at once. */
bool ftp_poll(void);
void ftp_counts(void);
void ftp_stop(void);

#endif
