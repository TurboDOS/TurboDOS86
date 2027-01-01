/* tdos.h - small library for TurboDOS commands in C: one source for the Z80, the 8086 and TurboDOS-Zig.
   What differs per system is in the sys.h of that system. All data is static: the small processors
   reach that with fewer bytes than the stack.

   sys.h gives:
     u8, u16, u32     exactly 8, 16 and 32 bits
     uptr             holds an address
     REC              the 128-byte record at the default DMA address, where the command tail is too
     HEAP, HEAPEND    the free memory behind the program
     u8 bdos(u16 fn, uptr arg)    a C-function
     u8 usrfn(u16 fn, u16 d)      T-function 41 to the drive drv, with REC: usr_dh = DH (D) that it returns
     u8 localfn(u16 bx)           T-function 41 of this machine, with REC: BL and BH (L and H)
     u8 alloc(void)               T-function 19 for drv: the block size; blocks = their number, free = the
                                  unused ones. 0xFF: no such drive, 0xFE: the network
     u8 priv(void)                T-function 12: not 0 if a privileged user is logged on
     u8 ready(void)               T-function 21 for drv: not 0 if the drive is ready
     u8 clock(void)               T-function 10: days = the date (1 = 1 January 1948), hour, minute; 0 = all right
     void tick(void)              T-function 2: waits for a tick, so that other processes run
     memcpy, memset */
#include "sys.h"

#define ADR(p) ((uptr)(p))
#define NOUSER 0xFF

u8 drv, usr_dh, hour, minute;
u16 free, blocks, days;

static char tail[128];
static char *arg;
static u8 opt_d, opt_l, at;                     /* at: the column of the next character */

static void outc(u8 c) { bdos(opt_l ? 5 : 2, c); at++; }
static void outs(const char *s) { while (*s) outc(*s++); }
static void spaces(u8 n) { while (n--) outc(' '); }
static void tab(u8 n) { while (at < n) outc(' '); }
/* A new line, with a margin on the printer */
static void crlf(void) { outs("\r\n"); if (opt_l) spaces(3); at = 0; }
/* A message goes to the console, also with ;L */
static u8 say(const char *s) { opt_l = 0; outs(s); crlf(); return 1; }

/* The command tail without blanks at its ends, in capitals */
static void gettail(void)
{
    const u8 *q = REC + 1;
    char *t = tail;
    u8 n = *REC, c;
    arg = tail;
    if (n > 126) n = 126;
    for (; n; n--) {
        c = *q++;
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c < ' ') c = ' ';
        if (c != ' ' || t != tail) *t++ = c;
    }
    while (t != tail && t[-1] == ' ') t--;
    *t = 0;
}

/* n in at least w places. f = ' ': filled with blanks, and with commas; f = '0': with zeros */
static void num(u32 n, u8 w, char f)
{
    static char buf[14];
    char *p = buf + 13;
    u8 k = 0;
    do {
        if (k == 3 && f == ' ') { *--p = ','; k = 0; if (w) w--; }
        *--p = '0' + (u8)(n % 10);
        n /= 10;
        k++;
        if (w) w--;
    } while (n);
    while (w) { outc(f); w--; }
    outs(p);
}

/* The module FATDIR of the drive */
#define FD_CHDIR 0
#define FD_CWD 1
#define FD_SPACE 2
#define FD_FIND 5
static u8 fatdir;                               /* its first function, 0 = none */
static char cwd[128];
static u8 fat(u8 fn, u8 d) { return usrfn(fatdir + fn, d); }

static u8 chdir(const char *p)
{
    char *q = (char *)REC;
    memset(q, 0, 128);
    while ((*q++ = *p++)) ;
    return fat(FD_CHDIR, 0);
}
static u8 getcwd(void)
{
    u8 i;
    if (fat(FD_CWD, 0)) return 1;
    for (i = 0; i < 124; i++) cwd[i] = REC[i] == '\\' ? '/' : REC[i];
    return 0;
}

/* The file system of the drive: kind. 1 if it has directories, also in this user area; then cwd is the current one */
static const char *kind;
static u8 isfat;
static u8 filesystem(void)
{
    kind = "CP/M ";
    isfat = 0;
    memcpy(REC, "FATDIR  ", 8);
    fatdir = usrfn(0, 0);
    if (fatdir == 0xFF) fatdir = 0;
    if (!fatdir) return 0;
    if (getcwd()) { fatdir = 0; return 0; }
    if (usr_dh == 0xFA) { kind = "FAT  "; return isfat = 1; }
    kind = "TDFSD";
    return !bdos(32, 0xFF);
}

/* The free space of drv, after alloc and filesystem. T-function 19 has no more than 16 bits for it: 0xFFFF is
   a disk that is read-only, 0xFFFE is that much or more */
static u8 shift;                                /* a block has 1K << shift */
static void freespace(void)
{
    u32 k = free;
    u8 i;
    if (free == 0xFFFF) { outs("read only"); return; }
    for (i = shift; i; i--) k <<= 1;
    if (fatdir) {
        memset(REC, 0, 8);
        if (!fat(FD_SPACE, 1) && ((u32 *)REC)[1]) { k = ((u32 *)REC)[0]; free = 0; }
    }
    if (free == 0xFFFE) outc('>');
    num(k, 1, ' ');
    outs("K free");
}

/* The drives of this session, or of the machine: the module DRVTBL, 16 entries of 3 bytes.
   what: 0 read, 1 set, 2 the machine's again (of the machine: as at the start) */
#define OFFLINE 0xFF
#define REMOTE(e) (((e)[0] & 0xF0) == 0x80)
static u8 drvtbl, machine;                      /* machine: 0, or 3 for the machine's table */
static u8 table(u8 what) { return localfn((u16)(u8)(what + machine) << 8 | drvtbl); }

/* Reads the table to REC; 0 if this system has no module DRVTBL */
static u8 readtbl(void)
{
    memcpy(REC, "DRVTBL  ", 8);
    drvtbl = localfn(0);
    return drvtbl && drvtbl != 0xFF && !table(0);
}
static void hex(u8 n)
{
    outc("0123456789ABCDEF"[n >> 4]);
    outc("0123456789ABCDEF"[n & 15]);
}
/* Where a drive is: local, offline, or remote with the node and the drive there */
static void place(const u8 *e)
{
    if (e[0] == OFFLINE) outs("offline");
    else if (!REMOTE(e)) outs("local");
    else {
        outs("remote ");
        hex(e[2]);
        hex(e[1]);
        outc(' ');
        outc('A' + (e[0] & 15));
        outc(':');
    }
}
