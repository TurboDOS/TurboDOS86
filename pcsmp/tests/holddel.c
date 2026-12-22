/* HOLDDEL : an open file is deleted, renamed or moved from another AP,
 * on FAT A:.  X = HOLDX.TMP, and so on.
 *  W  make X, write 64 records of A, READY, wait for a key, close
 *  M  as W, but after the key write 64 more, read record 0, close
 *  P  READY, wait for a key, delete X (nothing is opened in between)
 *  L  make X, write 64 records of A, delete it while it is open
 *  D  delete X            Y  delete X, make Y with 32 records of B
 *  S  delete X, make X again with 32 records of B
 *  N  rename X to R       Z  make Z with 32 records of C
 *  F  make 48 files and leave them open (X loses its slot)
 *  G  F, then Y
 *  R X|Y|Z|R  count the records, and how many carry pattern A, B, C
 * "HOLDDEL M" on AP 1, another letter on AP 2, then Enter on AP 1. */
#include <stdint.h>
#include "tdos386.h"
static uint8_t dma[128], fcb[36];
static void pc(char c){ tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s){ while (*s) pc(*s++); }
static void pd(uint32_t v){ char b[12]; int n=0; do { b[n++]='0'+v%10u; v/=10u; } while (v); while (n) pc(b[--n]); }
static uint32_t f(uint32_t fn){ return tdos_bdos(fn,(uint32_t)fcb)&0xFF; }
static void name(uint8_t *p, char c){ const char *n="HOLD    TMP"; for (int i=0;i<11;i++) p[i]=n[i]; p[4]=c; }
static void init(char c){ for (int i=0;i<36;i++) fcb[i]=0; name(fcb+1,c); }
static uint8_t pat(int tag,int r,int i){ return (uint8_t)(tag*71+r*3+i); }
static int wr(int tag,int from,int n){ int bad=0; for (int r=from;r<from+n;r++){ for (int i=0;i<128;i++) dma[i]=pat(tag,r,i); if (f(21)) bad++; } return bad; }
static void put(char c,int tag){ init(c); ps("MAKE rc="); pd(f(22)); ps(" werr="); pd(wr(tag,0,32)); ps(" close="); pd(f(16)); ps("\r\n"); }
static void fill(void){ int bad=0; for (int k=0;k<48;k++){ init('F'); fcb[6]='0'+k/10; fcb[7]='0'+k%10; if (f(22)==0xFF) bad++; else bad+=wr(3,0,1); } ps("FILL err="); pd(bad); ps("\r\n"); }
void _start(void)
{
    uintptr_t a=0x80; __asm__ ("" : "+r"(a)); const volatile uint8_t *bp=(const volatile uint8_t *)a;
    char m=0, arg=0; int i=1;
    while (i<=bp[0] && bp[i]==' ') i++;
    if (i<=bp[0]) m=bp[i++]&~32;
    while (i<=bp[0] && bp[i]==' ') i++;
    if (i<=bp[0]) arg=bp[i]&~32;
    tdos_bdos(26,(uint32_t)dma);
    if (m=='W' || m=='M') {
        init('X'); f(19); init('X');
        if (f(22)==0xFF) ps("MAKE FAILED\r\n");
        else {
            int e=wr(1,0,64); ps("READY werr="); pd(e); ps("\r\n"); tdos_bdos(1,0);
            if (m=='M') {
                ps("\r\nMORE werr="); pd(wr(1,64,64));
                uint8_t cr=fcb[32], ex=fcb[12], s2=fcb[14];
                fcb[33]=fcb[34]=fcb[35]=0; ps(" read0="); pd(f(33));
                fcb[32]=cr; fcb[12]=ex; fcb[14]=s2;
            }
            ps("\r\nCLOSE rc="); pd(f(16)); ps("\r\n");
        }
    } else if (m=='D') { init('X'); ps("DEL rc="); pd(f(19)); ps("\r\n"); }
    else if (m=='P') { ps("READY\r\n"); tdos_bdos(1,0); init('X'); ps("\r\nDEL rc="); pd(f(19)); ps("\r\n"); }
    else if (m=='L') {
        init('X'); f(19); init('X');
        if (f(22)==0xFF) ps("MAKE FAILED\r\n");
        else { ps("WROTE werr="); pd(wr(1,0,64)); init('X'); ps(" DEL rc="); pd(f(19)); ps("\r\n"); }
    }
    else if (m=='Y' || m=='S') { init('X'); ps("DEL rc="); pd(f(19)); ps("\r\n"); put(m=='S'?'X':'Y',2); }
    else if (m=='N') { init('X'); name(fcb+17,'R'); ps("REN rc="); pd(f(23)); ps("\r\n"); }
    else if (m=='Z') put('Z',3);
    else if (m=='F') fill();
    else if (m=='G') { fill(); init('X'); ps("DEL rc="); pd(f(19)); ps("\r\n"); put('Y',2); }
    else if (m=='R') {
        init(arg); ps("R "); pc(arg);
        if (f(15)==0xFF) ps(" NOFILE\r\n");
        else {
            int r=0, c[4]={0,0,0,0};
            while (r<300 && !f(20)) { for (int t=1;t<4;t++) { int ok=1; for (int k=0;k<128;k++) if (dma[k]!=pat(t,r,k)) ok=0; c[t]+=ok; } r++; }
            ps(" records="); pd(r); ps(" A="); pd(c[1]); ps(" B="); pd(c[2]); ps(" C="); pd(c[3]); ps("\r\n"); f(16);
        }
    }
    tdos_bdos(0,0);
}
