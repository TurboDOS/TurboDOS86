/* What lwIP calls in tcpip.c for every TCP segment, see lwipopts.h */
#ifndef HOOKS_H
#define HOOKS_H

#include "lwip/tcp.h"
#include "lwip/prot/tcp.h"

err_t on_tcp_segment(struct tcp_pcb *pcb, const struct tcp_hdr *header);
#define LWIP_HOOK_TCP_INPACKET_PCB(pcb, hdr, optlen, opt1len, opt2, p) on_tcp_segment(pcb, hdr)

#endif
