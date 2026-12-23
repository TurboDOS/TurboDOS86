/* BIGFAT : size and record numbers of a large file on a FAT drive
 *  BIGFAT fn ft records     e.g. BIGFAT BIG8 DAT 65537
 * Make the file on the PC, each 128-byte record starting with its own number
 * (32 bits, little-endian):
 *   python3 -c 'import sys
 *   for r in range(65537): sys.stdout.buffer.write(r.to_bytes(4,"little")*32)' > BIG8.DAT
 * Checks compute file size, the directory entry (EX, S2, RC), random reads,
 * sequential reads across 8 MB and 32 MB, a write to record 5 + 262144 (it
 * must not reach record 5), appending 3 records, and record numbers that an
 * FCB cannot hold. The file must then be 3 records longer. */
#include <stdint.h>
#include "tdos386.h"
static uint8_t dma[128], fcb[36], tmpl[12];
static int nfail;
static void pc(char c){ tdos_bdos(2, (uint8_t)c); }
static void ps(const char *s){ while (*s) pc(*s++); }
static void pd(uint32_t v){ char b[12]; int n=0; do { b[n++]='0'+v%10u; v/=10u; } while (v); while (n) pc(b[--n]); }
static uint32_t f(uint32_t fn){ return tdos_bdos(fn,(uint32_t)fcb)&0xFF; }
static void init(void){ for (int i=0;i<36;i++) fcb[i]=0; for (int i=0;i<11;i++) fcb[1+i]=tmpl[i]; }
static uint32_t rec(void){ return dma[0]|dma[1]<<8|dma[2]<<16|(uint32_t)dma[3]<<24; }
static void setr(uint32_t r){ fcb[33]=(uint8_t)r; fcb[34]=(uint8_t)(r>>8); fcb[35]=(uint8_t)(r>>16); }
static void fill(uint32_t r){ for (int i=0;i<128;i++) dma[i]=(uint8_t)(r>>(8*(i&3))); }
static void want(const char *t, uint32_t at, uint32_t got, uint32_t exp)
{
    if (got==exp) return;
    nfail++; ps("FAIL "); ps(t); ps(" at "); pd(at); ps(": got "); pd(got); ps(", expected "); pd(exp); ps("\r\n");
}
static uint32_t rd(uint32_t r){ setr(r); fill(0xFFFFFFFFu); uint32_t e=f(33); return e ? 0xFF000000u|e : rec(); }
static void size(uint32_t n){ init(); want("size rc",n,f(35),0); want("size",n,fcb[33]|fcb[34]<<8|(uint32_t)fcb[35]<<16,n); }
static void dir(uint32_t n)
{
    init(); want("search rc",n,f(17),0);
    want("dir EX",n,dma[12],((n-1)>>7)&31); want("dir S2",n,dma[14],(n-1)>>12); want("dir RC",n,dma[15],((n-1)&127)+1);
}
static void seq(uint32_t from, uint32_t n)          /* 200 records from `from` */
{
    if (from>=n) return;
    want("random",from,rd(from),from);               /* sets EX, S2 and CR */
    for (uint32_t r=from; r<from+200; r++) {
        uint32_t e=f(20);
        if (r>=n) { want("eof",r,e,1); break; }
        want("seq rc",r,e,0); want("seq",r,rec(),r);
    }
}
void _start(void)
{
    uintptr_t a=0x80; __asm__ ("" : "+r"(a)); const volatile uint8_t *bp=(const volatile uint8_t *)a;
    int i=1, n=bp[0]; uint32_t recs=0;
    for (int k=0;k<11;k++) tmpl[k]=' ';
    while (i<=n && bp[i]==' ') i++;
    for (int k=0; i<=n && bp[i]!=' '; i++) if (k<8) tmpl[k++]=bp[i]>='a'&&bp[i]<='z' ? bp[i]-32 : bp[i];
    while (i<=n && bp[i]==' ') i++;
    for (int k=8; i<=n && bp[i]!=' '; i++) if (k<11) tmpl[k++]=bp[i]>='a'&&bp[i]<='z' ? bp[i]-32 : bp[i];
    while (i<=n && bp[i]==' ') i++;
    for (; i<=n && bp[i]>='0' && bp[i]<='9'; i++) recs=recs*10+bp[i]-'0';
    tdos_bdos(26,(uint32_t)dma);
    if (!recs) { ps("BIGFAT fn ft records\r\n"); tdos_bdos(0,0); }
    size(recs); dir(recs);
    init();
    if (f(15)==0xFF) { ps("OPEN FAILED\r\n"); tdos_bdos(0,0); }
    want("open RC",recs,fcb[15],recs<128?recs:128);
    seq(0,recs); seq(65436,recs); seq(262044,recs); seq(recs>100?recs-100:0,recs);
    setr(0x100000); want("R2=16 read",0x100000,f(33),6);
    setr(0x100000); want("R2=16 write",0x100000,f(34),6);
    want("random",5,rd(5),5);
    if (recs>262149) {
        setr(262149); fill(262149); want("write rc",262149,f(34),0);
        want("kept",5,rd(5),5); want("written",262149,rd(262149),262149);
    }
    (void)rd(recs-1); (void)f(20);                   /* sequential, at the end */
    for (uint32_t r=recs; r<recs+3; r++) { fill(r); want("append rc",r,f(21),0); }
    want("close",recs,f(16)==0xFF,0);
    size(recs+3); dir(recs+3);
    init(); want("reopen",recs,f(15)==0xFF,0);
    want("kept",0,rd(0),0); want("append",recs+2,rd(recs+2),recs+2); f(16);
    ps("BIGFAT "); pd(recs); ps(nfail ? " FAIL " : " PASS "); pd((uint32_t)nfail); ps(" errors\r\n");
    tdos_bdos(0,0);
}
