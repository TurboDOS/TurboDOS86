/* FARFAT : one write far past the end of a file, on the default drive
 *  FARFAT records   make FAR.TMP, write record 0, then record records-1
 *  FARFAT D         delete FAR.TMP
 * Prints the return codes and the size. Time it from outside, and run
 * fsck.fat -n on the disk image afterwards. If the drive has no room for the
 * whole file, the far write must fail and take no space: size=1. */
#include <stdint.h>
#include "tdos386.h"
static uint8_t dma[128], fcb[36];
static void pc(char c){ tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s){ while (*s) pc(*s++); }
static void pd(uint32_t v){ char b[12]; int n=0; do { b[n++]='0'+v%10u; v/=10u; } while (v); while (n) pc(b[--n]); }
static uint32_t f(uint32_t fn){ return tdos_bdos(fn,(uint32_t)fcb)&0xFF; }
static void init(void){ const char *n="FAR     TMP"; for (int i=0;i<36;i++) fcb[i]=0; for (int i=0;i<11;i++) fcb[1+i]=n[i]; }
static uint32_t wr(uint32_t r)
{
    for (int i=0;i<128;i++) dma[i]=(uint8_t)(r>>(8*(i&3)));
    fcb[33]=(uint8_t)r; fcb[34]=(uint8_t)(r>>8); fcb[35]=(uint8_t)(r>>16);
    return f(34);
}
void _start(void)
{
    uintptr_t a=0x80; __asm__ ("" : "+r"(a)); const volatile uint8_t *bp=(const volatile uint8_t *)a;
    int i=1, n=bp[0]; uint32_t recs=0;
    while (i<=n && bp[i]==' ') i++;
    init();
    if (i<=n && (bp[i]&~32)=='D') { ps("DEL rc="); pd(f(19)); ps("\r\n"); tdos_bdos(0,0); }
    for (; i<=n && bp[i]>='0' && bp[i]<='9'; i++) recs=recs*10+bp[i]-'0';
    if (!recs) { ps("FARFAT records | D\r\n"); tdos_bdos(0,0); }
    tdos_bdos(26,(uint32_t)dma);
    f(19); init();
    if (f(22)==0xFF) { ps("MAKE FAILED\r\n"); tdos_bdos(0,0); }
    ps("FARFAT first="); pd(wr(0));
    ps(" far="); pd(wr(recs-1));
    ps(" close="); pd(f(16));
    init(); f(35); ps(" size="); pd(fcb[33]|fcb[34]<<8|(uint32_t)fcb[35]<<16); ps("\r\n");
    tdos_bdos(0,0);
}
