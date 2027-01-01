/*
 * tdos386.h - Concurrent DOS 386 & TurboDOS-386 BDOS API (INT 0x30)
 *
 * Supported natively by resident LOD386.A (in OSSLAVES.SYS) and transient
 * CPM386.CMD on TurboDOS 86 PC SMP Application Processors.
 */
#ifndef TDOS386_H
#define TDOS386_H

#include <stdint.h>

/* Standard CP/M / MP/M / Concurrent DOS 386 BDOS function numbers */
#define BDOS_F_USERNUM   32   /* C-32: EDX = 0xFF (get) or 0..31 (set) -> AL user number */
#define BDOS_F_LOCK      42   /* C-42: EDX = fcb[36] (record lock) -> AL */
#define BDOS_F_UNLOCK    43   /* C-43: EDX = fcb[36] (record unlock) -> AL */
#define BDOS_DRV_SPACE   46   /* C-46: EDX = drv (0..15) -> 24-bit free 128B recs in DMA[0..2] */
#define BDOS_T_SET       104  /* T-9:  EDX = tdos_time_t * (binary CP/M 1978 epoch) -> 0 */
#define BDOS_T_GET       105  /* T-10: EDX = tdos_time_t * (binary CP/M 1978 epoch) -> 0 */
#define BDOS_P_CODE      108  /* EDX = 0xFFFF get / else set program return code */
#define BDOS_P_DELAY     141  /* T-2:  EDX = ticks (0 = yield) -> 0 */
#define BDOS_P_DISPATCH  142  /* T-2:  voluntary yield (0 ticks) -> 0 */
#define BDOS_P_CLI       150  /* T-18: EDX = ASCIIZ CLI command (or 0 to cancel) -> AL */
#define BDOS_S_OSVER     163  /* OS version word (0x2001 = CP/M-386) */
#define BDOS_CON_CLEAR   221  /* Clear console screen (ANSI) */
#define BDOS_MEM_LAYOUT  228  /* EDX = 36-byte cpm_memlayout * */

/* TurboDOS-386 extensions (no standard CDOS BDOS number) */
#define TDOS_NODE_INFO   230  /* T-12: EDX = tdos_nodeinfo_t * -> 0 ok / 0xFFFF err */
#define TDOS_ALLOC_INFO  231  /* T-19: EDX = tdos_allocinfo_t * -> 0 ok / 0xFFFF err */
#define TDOS_CHDIR       232  /* T-41 FATDIR BL=0: EDX = ASCIIZ path -> 0 ok / 0xFF err */
#define TDOS_GETCWD      233  /* T-41 FATDIR BL=1: EDX = tdos_cwd_t * -> 0 ok / 0xFF err */
#define TDOS_MKDIR       234  /* T-41 FATDIR BL=3: EDX = ASCIIZ path -> 0 ok / 0xFF err */
#define TDOS_RMDIR       235  /* T-41 FATDIR BL=4: EDX = ASCIIZ path -> 0 ok / 0xFF err */
#define TDOS_OPEN_LEN    236  /* T-44: EDX = fcb[36] (CR=1 RO, else RW; out CR..R2=len) */
#define TDOS_MAKE_LEN    237  /* T-45: EDX = fcb[36] -> AL (0 ok) */
#define TDOS_SET_LEN     238  /* T-48: EDX = fcb[36] (in CR..R2=32-bit byte len) -> AL */
#define TDOS_GET_LEN     239  /* T-49: EDX = fcb[36] (out CR..R2=32-bit byte len) -> AL */
#define TDOS_LOCK_RANGE  240  /* T-46/47: EDX = tdos_lock_t * -> AL (0 ok) */
#define TDOS_USER_FUNC   241  /* T-41: EDX = tdos_usrfn_t * (local or remote node RPC) */

/* Ethernet frames (PC SMP with a virtio-net card, answered by MON32) */
#define TDOS_NET_CTL     242  /* EDX = tdos_net_t * -> 0 ok / NET_E* */
#define TDOS_NET_RECV    243  /* EDX = tdos_netio_t * -> frame length, 0 none, NET_E* */
#define TDOS_NET_SEND    244  /* EDX = tdos_netio_t * -> 0 ok / NET_E* */

#define NET_ENONE   (-1)      /* no interface */
#define NET_EBUSY   (-2)      /* another program has it */
#define NET_EOWNER  (-3)      /* not claimed by this program */
#define NET_EPARM   (-4)      /* bad pointer, length or frame type */
#define NET_EFULL   (-5)      /* the last frame is not sent yet: try again */
#define CON_EDOWN   (-6)      /* that AP is not running */
#define CON_EWAIT   (-7)      /* its console driver has not let go yet: try again */
#define NET_MAXF    1514      /* longest frame, without its CRC */

/* The console of another AP, for the program that has the network interface */
#define TDOS_CON_CTL     245  /* EDX = tdos_con_t * -> 0 ok / NET_E*, CON_E* */
#define TDOS_CON_READ    246  /* EDX = tdos_conio_t * -> bytes of its output, 0 none, NET_E*, CON_E* */
#define TDOS_CON_WRITE   247  /* EDX = tdos_conio_t * -> bytes taken as its input, NET_E*, CON_E* */
#define TDOS_CON_MAX     11   /* APs 1..11 */

/* Comm channels (T-34 to T-40): EDX = value | channel << 8 | T-function << 16 */
#define TDOS_COMM        248  /* -> AL of the T-function, 0xFFFF bad T-function. Use tdos_comm() */
#define COMM_STATUS      34   /* -> 0xFF a character is waiting, 0 none */
#define COMM_IN          35   /* -> character; waits for one */
#define COMM_OUT         36   /* send value; can wait */
#define COMM_SETRATE     37   /* value = baud rate code 0..15 and options */
#define COMM_GETRATE     38   /* -> the same; 0xFF = no such port (COMPC) */
#define COMM_SETMODEM    39   /* value = 0x80 RTS, 0x40 DTR */
#define COMM_GETMODEM    40   /* -> 0x80 CTS, 0x40 DSR, 0x20 DCD, 0x10 RI, COMM_ROOM */
#define COMM_ROOM        0x01 /* COMM_OUT would not wait now (COMPC) */
#define COMM_REMOTE      0x80 /* add to the channel: a channel of the master */

/* T-41 routing byte (tdos_usrfn_t.route_ch) */
#define TDOS_ROUTE_LOCAL   0x00  /* local processor */
#define TDOS_ROUTE_DRV(d)  ((uint8_t)(0x10u | ((d) & 0x0Fu))) /* drive 0..15 owner */
#define TDOS_ROUTE_PTR(p)  ((uint8_t)(0x20u | ((p) & 0x0Fu))) /* printer 0..15 owner */
#define TDOS_ROUTE_QUE(q)  ((uint8_t)(0x30u | ((q) & 0x0Fu))) /* queue 0..15 owner */
#define TDOS_ROUTE_NODE    0xFE  /* explicit 16-bit network address in dx */
#define TDOS_ROUTE_SERVER  0xFF  /* default destination server (master) */

typedef struct {
    uint16_t days;       /* +0: CP/M days since 31-Dec-1977 (1 = 1-Jan-1978) */
    uint8_t  hour;       /* +2: binary hours 0..23 */
    uint8_t  min;        /* +3: binary minutes 0..59 */
    uint8_t  sec;        /* +4: binary seconds 0..59 */
} __attribute__((packed)) tdos_time_t;

typedef struct {
    uint16_t origin;     /* +0: TurboDOS origin number, 0 since 1.44 */
    uint16_t unit;       /* +2: release in BCD, 0x0145 = 1.45 (1.44 and 1.45: 0; before: unit number) */
    uint8_t  version;    /* +4: OS version (e.g. 0x14 = 1.4) */
    uint8_t  priv;       /* +5: privilege flags (0x80 = privileged) */
    uint16_t rsvd;       /* +6 */
} tdos_nodeinfo_t;

typedef struct {
    uint8_t  drv;        /* +0: in: drive 0..15 (0xFF = current logged drive) */
    uint8_t  blksiz;     /* +1: out: block size code as T-19 (3=1K .. 7=16K, bit 7 = fixed disk, bit 6 = EXM=0) */
    uint8_t  dirblks;    /* +2: out: directory blocks */
    uint8_t  rsvd;       /* +3 */
    uint16_t total_blks; /* +4: out: total allocation blocks */
    uint16_t free_blks;  /* +6: out: free allocation blocks (0xFFFF if unknown) */
} tdos_allocinfo_t;

typedef struct {
    uint8_t  drv;        /* +0: in: 0=default, 1..16=A..P; out: 1..16=A..P */
    uint8_t  rsvd[3];    /* +1..3 */
    char     path[124];  /* +4: out: NUL-terminated path (e.g. "\" or "\SUB") */
} tdos_cwd_t;

typedef struct {
    uint32_t fcb_ptr;    /* +0:  Ring-3 pointer to 36-byte FCB */
    uint32_t offset;     /* +4:  32-bit byte offset */
    uint32_t length;     /* +8:  32-bit byte length */
    uint32_t unlock;     /* +12: 0 = lock (T-46), non-zero = unlock (T-47) */
} tdos_lock_t;

typedef struct {
    uint8_t  route_ch;   /* +0:  CH routing byte (TDOS_ROUTE_*) */
    uint8_t  func_bl;    /* +1:  BL user function (0 = lookup 8B name in buf) */
    uint8_t  arg_bh;     /* +2:  BH extra user arg */
    uint8_t  rsvd;       /* +3:  reserved */
    uint16_t dx;         /* +4:  DX input (or 16-bit node addr if route_ch==0xFE) */
    uint16_t ax_out;     /* +6:  returned AX */
    uint16_t bx_out;     /* +8:  returned BX */
    uint16_t cx_out;     /* +10: returned CX */
    uint16_t dx_out;     /* +12: returned DX */
    uint16_t rsvd2;      /* +14: reserved */
    uint32_t buf_ptr;    /* +16: optional Ring-3 ptr to 128-byte in/out buffer (0=none) */
} tdos_usrfn_t;

typedef struct {
    uint32_t op;         /* +0:  in: 0 = status, 1 = claim, 2 = release */
    uint32_t ms;         /* +4:  out: clock in ms, in steps of 20 */
    uint8_t  mac[6];     /* +8:  out: address of the card */
    uint16_t owner;      /* +14: out: AP that has the interface, 0 = none */
    uint16_t received;   /* +16: out: frames received */
    uint16_t dropped;    /* +18: out: frames lost, every buffer was full */
    uint16_t sent;       /* +20: out: frames sent */
    uint16_t rsvd[5];    /* +22 */
} tdos_net_t;

typedef struct {
    uint32_t buf;        /* +0:  Ring-3 pointer to the frame */
    uint32_t len;        /* +4:  its length; receive: buffer size, >= NET_MAXF */
    uint32_t wait;       /* +8:  receive: 1 = halt until a frame or an interrupt */
    uint32_t rsvd[5];    /* +12 */
} tdos_netio_t;

typedef struct {
    uint32_t op;         /* +0:  in: 0 = status, 1 = claim, 2 = release */
    uint32_t ap;         /* +4:  in: AP 1..11 whose console it is */
    uint16_t owner;      /* +8:  out: AP whose program has it, 0 = the machine's own console */
    uint16_t ready;      /* +10: out: 1 = it is ours and can be read and written */
    uint16_t up;         /* +12: out: 1 = that AP is running */
    uint16_t self;       /* +14: out: the AP of the caller */
    uint16_t rsvd[8];    /* +16 */
} tdos_con_t;

typedef struct {
    uint32_t ap;         /* +0:  AP 1..11, claimed before */
    uint32_t buf;        /* +4:  Ring-3 pointer */
    uint32_t len;        /* +8:  bytes to write, or size of the buffer; at most 255 pass at once */
    uint32_t rsvd[5];    /* +12 */
} tdos_conio_t;

static inline uint32_t tdos_bdos(uint32_t func, uint32_t info) {
    uint32_t ret;
    __asm__ volatile ("int $0x30"
                      : "=a"(ret)
                      : "a"(func), "d"(info)
                      : "memory", "cc");
    return ret;
}

/* T-function fn (34..40) on a comm channel. Channels 0-3 of the master are COM1-COM4 */
static inline uint32_t tdos_comm(uint32_t fn, uint8_t channel, uint8_t value) {
    return tdos_bdos(TDOS_COMM, fn << 16 | (uint32_t)channel << 8 | value);
}

#endif /* TDOS386_H */
