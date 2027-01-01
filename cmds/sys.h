/* sys.h for TurboDOS-86 (.CMD, one 64 KB group), Open Watcom. The functions are in crt.asm */
typedef unsigned char u8;
typedef unsigned u16;
typedef unsigned long u32;
typedef unsigned uptr;
#define REC ((u8 *)0x80)
u8 bdos(u16 fn, uptr arg);
u8 usrfn(u16 fn, u16 d);
u8 localfn(u16 bx);
u8 alloc(void);
u8 priv(void);
u8 ready(void);
u8 clock(void);
void tick(void);
extern u8 heap[];
#define HEAP heap
#define HEAPEND (((u8 *)0)[8] ? (u8 *)0xFFF0 : (u8 *)(*(u16 *)6 & 0xFFF0))  /* the length of the group */
void *memcpy(void *, const void *, u16);
void *memset(void *, int, u16);
