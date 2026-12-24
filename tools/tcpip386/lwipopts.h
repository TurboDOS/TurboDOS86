/* lwIP options for TCPIP.386: no OS, IPv4 with ARP, ICMP and TCP */
#ifndef LWIPOPTS_H
#define LWIPOPTS_H

#define NO_SYS                  1       /* one loop, no threads */
#define SYS_LIGHTWEIGHT_PROT    0       /* and no interrupts */
#define LWIP_NETCONN            0
#define LWIP_SOCKET             0

#define LWIP_IPV4               1
#define LWIP_IPV6               0
#define LWIP_ARP                1
#define LWIP_ICMP               1
#define LWIP_RAW                0
#define LWIP_UDP                0
#define LWIP_TCP                1

/* TCP is for the servers (telnet.c, ftp.c, ssh.c) */
#define TCP_MSS                 1460
#define TCP_WND                 (2 * TCP_MSS)   /* all have a buffer of this size for each connection */
#define TCP_SND_BUF             (4 * TCP_MSS)
#define TCP_SND_QUEUELEN        16
#define TCP_QUEUE_OOSEQ         0       /* so that no client can hold receive buffers */
#define TCP_LISTEN_BACKLOG      1
#define LWIP_TCP_KEEPALIVE      1
#ifdef TCPIPS
#define MEMP_NUM_TCP_PCB        50      /* SSH has 10 */
#define MEMP_NUM_TCP_PCB_LISTEN 5
#else
#define MEMP_NUM_TCP_PCB        32      /* 12 of Telnet, 4 of FTP, and those that are opening or closing */
#define MEMP_NUM_TCP_PCB_LISTEN 4       /* Telnet, FTP, and data of the two FTP users */
#endif
#define MEMP_NUM_TCP_SEG        (MEMP_NUM_TCP_PCB * TCP_SND_QUEUELEN)

#define MEM_ALIGNMENT           4
#define MEM_SIZE                (256 * 1024)    /* unacknowledged output is here */
#define PBUF_POOL_SIZE          64
#define PBUF_POOL_BUFSIZE       1536    /* a whole frame in one buffer */
#define ARP_QUEUEING            1

/* A ping of up to 8 KB, in fragments */
#define IP_REASSEMBLY           1
#define IP_FRAG                 1
#define IP_REASS_MAX_PBUFS      12

#define LWIP_HOOK_FILENAME      "hooks.h"       /* a client port may come again soon */

#define LWIP_STATS              1
#define LWIP_NETIF_STATUS_CALLBACK 0
#define LWIP_NETIF_LINK_CALLBACK   0

#endif
