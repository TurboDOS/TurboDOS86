/* lwIP options for TCPIP.386: no OS, IPv4 with ARP and ICMP only */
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
#define LWIP_TCP                0

#define MEM_ALIGNMENT           4
#define MEM_SIZE                (64 * 1024)
#define PBUF_POOL_SIZE          64
#define PBUF_POOL_BUFSIZE       1536    /* a whole frame in one buffer */
#define ARP_QUEUEING            1

/* A ping of up to 8 KB, in fragments */
#define IP_REASSEMBLY           1
#define IP_FRAG                 1
#define IP_REASS_MAX_PBUFS      12

#define LWIP_STATS              1
#define LWIP_NETIF_STATUS_CALLBACK 0
#define LWIP_NETIF_LINK_CALLBACK   0

#endif
