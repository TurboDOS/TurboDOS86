/* HOLDFAT W|P|C : open-file length across processors, on FAT A:HOLD.TMP
 *  W  make, write 64 records, wait for a key, write 64 more, close
 *  P  open, print the size in records, close
 *  C  open, read to EOF, check the pattern, close
 * On a FAT system: "HOLDFAT W" on AP 1; when it prints READY, "HOLDFAT P"
 * on AP 2 (expect records=64); press Enter on AP 1; then "HOLDFAT C" on AP 3
 * (expect records=128 good=128). */
#include <stdint.h>
#include "tdos386.h"
static uint8_t dma[128], fcb[36];
static void pc(char c){ tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s){ while (*s) pc(*s++); }
static void pd(uint32_t v){ char b[12]; int n=0; do { b[n++]='0'+v%10u; v/=10u; } while (v); while (n) pc(b[--n]); }
static void init(void){ const char *n="HOLD    TMP"; for (int i=0;i<36;i++) fcb[i]=0; for (int i=0;i<11;i++) fcb[1+i]=n[i]; }
static int wr(int from){ for (int r=from;r<from+64;r++){ for (int i=0;i<128;i++) dma[i]=(uint8_t)(r+i); if (tdos_bdos(21,(uint32_t)fcb)&0xFF) return r; } return -1; }
void _start(void)
{
    uintptr_t a=0x80; __asm__ ("" : "+r"(a)); const volatile uint8_t *bp=(const volatile uint8_t *)a;
    char m=0; for (int i=1;i<=bp[0];i++) if (bp[i]!=' ') { m=bp[i]&~32; break; }
    init(); tdos_bdos(26,(uint32_t)dma);
    if (m=='W') {
        tdos_bdos(19,(uint32_t)fcb); init();
        if ((tdos_bdos(22,(uint32_t)fcb)&0xFF)==0xFF) ps("MAKE FAILED\r\n");
        else {
            int e=wr(0); ps("READY err="); pd((uint32_t)(e+1)); ps("\r\n");
            tdos_bdos(1,0);
            e=wr(64); ps("\r\nWROTE err="); pd((uint32_t)(e+1));
            ps(" close="); pd(tdos_bdos(16,(uint32_t)fcb)&0xFF); ps("\r\n");
        }
    } else {
        uint32_t o=tdos_bdos(15,(uint32_t)fcb)&0xFF;
        if (o==0xFF) ps("OPEN FAILED\r\n");
        else if (m=='P') { tdos_bdos(35,(uint32_t)fcb); ps("PEEK records="); pd(fcb[33]|fcb[34]<<8); ps("\r\n"); tdos_bdos(16,(uint32_t)fcb); }
        else {
            int r=0,good=0; fcb[32]=0;
            while (r<200 && !(tdos_bdos(20,(uint32_t)fcb)&0xFF)) { int ok=1; for (int i=0;i<128;i++) if (dma[i]!=(uint8_t)(r+i)) ok=0; good+=ok; r++; }
            ps("CHECK records="); pd((uint32_t)r); ps(" good="); pd((uint32_t)good); ps("\r\n"); tdos_bdos(16,(uint32_t)fcb);
        }
    }
    tdos_bdos(0,0);
}
