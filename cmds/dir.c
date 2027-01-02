/* DIR - a sorted directory of a drive, on the console or the printer.

     DIR {[u][d:][path/][filename]} {;D} {;L}

   ;D  one line per file, with size, date and time
   ;L  on the printer

   The heading says what file system the drive has and where it is:
     Directory of A:/WORK      TDFSD  remote 0101 A:
   The file system comes from the module FATDIR, the place from DRVTBL. A system without DRVTBL leaves it out.

   On drives with directories the files come from function 5 of FATDIR, elsewhere from C-functions 17 and 18.
   They are collected and sorted first, so that the current directory is changed only for a moment.

   A system with long file names is compiled with LONGDIR defined, and has a longdir.h. There DIR takes them, and drives
   with directories get one line per file. */
#include "tdos.h"

#define ROWS 19                                 /* lines of files on a screen */

#ifndef __SDCC                                  /* which never leaves gaps */
#pragma pack(1)
#endif
struct entry { u16 pos; u8 name[11], attr; u16 time, date; u32 size; };      /* of FATDIR */
struct file {
    u8 name[12], ro;                            /* name[0]: 0 = directory, 1 = file */
    u16 time, date;
    u32 size;
#ifdef LONGDIR
    const char *full;                           /* the long name, or 0 */
#endif
};
#ifndef __SDCC
#pragma pack()
#endif
#define E ((struct entry *)REC)
#define NAME (REC + 2)                          /* E->name, which SDCC 4.5.0 crashes on when it is indexed */

static struct file new, **ptr;                  /* ptr: the files in order, at the start of the free memory */
static u16 count, dirs, max;
static const char *path, *leaf;
static uptr room;
static u8 fcb[36], user, wild, tree;            /* tree: the files come from FATDIR */
static u32 sum;

/* [u][d:][path/]name from arg to user, drv, path (0 if there is none) and leaf */
static const char *split(void)
{
    char *p;
    u8 u = 0, digits = 0, c;
    drv = bdos(25, 0);
    for (p = arg; *p && *p != ':'; p++) ;
    if (*p) {
        *p = 0;
        for (; (c = *arg - '0') < 10; arg++) { u = u > 24 ? 99 : u * 10 + c; digits = 1; }
        if (u > 31) return "Invalid user number";
        if (digits) user = u;
        if (*arg || !digits) {
            drv = *arg - 'A';
            if (drv > 15 || arg[1]) return "Invalid drive";
        }
        arg = p + 1;
    }
    leaf = arg;
    for (p = arg; *p; p++) {
        if (*p == '\\') return "Invalid filename";
        if (*p == '/') leaf = p + 1;
    }
    if (leaf != arg) {
        path = arg;
        if (leaf - 1 == arg) path = "/"; else arg[leaf - 1 - arg] = 0;
    }
    return 0;
}

/* leaf to fcb; 1 if it is no name */
static u8 name(void)
{
    const char *p = leaf, *s;
    u8 *f = fcb + 1, *end = fcb + 9, stop = 0;
    char c;
    memset(f, ' ', 11);
    if (*p == '.') return 1;
    while ((c = *p++)) {
        if (c == '.' && end == fcb + 9) { f = end; end += 3; stop = 0; continue; }
        if (c == '*') { wild = stop = 1; while (f != end) *f++ = '?'; continue; }
        if (stop || f == end) return 1;
        for (s = ",.=<>[]|\"\177"; *s; s++) if (*s == c) return 1;
        if (c == '?') wild = 1;
        *f++ = c;
    }
    return 0;
}

static u8 find(u16 pos)
{
    memset(REC, 0, 128);
    E->pos = pos;
    REC[2] = 0x16;                              /* hidden and system files and directories too */
    memcpy(REC + 3, fcb + 1, 11);
    REC[22] = REC[23] = 0xFF;                   /* in the current directory */
    return fat(FD_FIND, 0);
}

/* Is the entry a user area of tdfsd, a directory 1 to 31 in the root? It can't be entered */
static u8 isarea(void)
{
    u8 a = NAME[0] - '0', b = NAME[1] - '0';
    if (isfat || cwd[1] || !a || a > 9 || NAME[2] != ' ' || NAME[8] != ' ') return 0;
    if (b <= 9) a = a * 10 + b;
    else if (NAME[1] != ' ') return 0;
    return (u8)(a - 1) < 31;
}

/* new to its place in the order; 1 if there is no room. The next extent of a file only adds its size */
static u8 insert(void)
{
    static struct file *f, **p;
    static u16 low, high, mid;
    static u8 i;
    low = 0;
    high = count;
    while (low != high) {
        mid = (low + high) >> 1;
        f = ptr[mid];
        for (i = 0; i < 12 && f->name[i] == new.name[i]; i++) ;
        if (i == 12) { f->size += new.size; return 0; }
        if (f->name[i] < new.name[i]) low = mid + 1; else high = mid;
    }
    if (count == max) return 1;
    for (p = ptr + count; p != ptr + low; p--) *p = p[-1];
    f = (struct file *)(ptr + max) + count;
    *p = f;
    memcpy(f, &new, sizeof new);
    count++;
    if (!new.name[0]) dirs++;
    return 0;
}

static u8 readtree(void)
{
    u16 pos = 0;
    while (!find(pos)) {
        pos = E->pos;
        memcpy(new.name + 1, E->name, 11);
        new.name[0] = !(E->attr & 0x10);
        if (!new.name[0]) {
            if (NAME[0] == '.' || isarea()) continue;
            E->size = 0;
        }
        new.ro = E->attr & 1;
        new.time = E->time;
        new.date = E->date;
        new.size = E->size;
        if (insert()) return 1;
    }
    return 0;
}

static u8 readcpm(void)
{
    u8 a, i, *n;
    fcb[0] = drv + 1;
    fcb[12] = '?';                              /* all extents */
    for (a = bdos(17, ADR(fcb)); a <= 3; a = bdos(18, ADR(fcb))) {
        n = REC + (a << 5);
        if (*n == 0xE5) continue;
        new.name[0] = 1;
        for (i = 1; i < 12; i++) new.name[i] = n[i] & 0x7F;
        new.ro = n[9] >> 7;
        new.size = 0;
        for (n += 16, i = 0; i < 16; i++) {     /* its blocks, with numbers of 8 or 16 bits */
            a = n[i];
            if (blocks > 256) a |= n[++i];
            if (a) new.size += 1 << shift;
        }
        if (insert()) return 1;
    }
    return 0;
}

/* The size in K, in whole blocks */
static u32 inK(const struct file *f)
{
    u32 k = f->size;
    u16 more = (1 << shift) - 1;
    if (!tree) return k;
    k = (k >> 10) + ((k & 1023) != 0) + more;
    return k & ~(u32)more;
}

static void two(u8 n, char sep) { num(n, 2, '0'); if (sep) outc(sep); }
static void when(u16 year, u8 month, u8 day, u8 h, u8 m)
{
    num(year, 4, '0');
    outc('-');
    two(month, '-');
    two(day, ' ');
    two(h, ':');
    two(m, 0);
}

/* The date and time of a file, or that it has none */
static void filedate(const struct file *f)
{
    u16 d = f->date, t = f->time;
    u8 month = d >> 5 & 15;
    if (!(d & 31) || !month || month > 12) outs("----/--/-- --:--");
    else when(1980 + (d >> 9), month, d & 31, t >> 11, t >> 5 & 63);
}

/* Now: days counts from 1 January 1948; 0x8001 is a clock that was never set */
static void today(void)
{
    static const u8 length[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    u16 year = 1948, n, d = days - 1;
    u8 month = 0;
    if (clock() || days == 0x8001) return;
    d = days - 1;
    while (d >= (n = year & 3 ? 365 : 366)) { d -= n; year++; }
    while (d >= (n = length[month] + (month == 1 && !(year & 3)))) { d -= n; month++; }
    when(year, month + 1, d + 1, hour, minute);
}

static void fullname(const u8 *n, u8 ro)
{
    u8 i;
    for (i = 0; i < 11; i++) {
        if (i == 8) outc(ro ? ':' : '.');
        outc(n[i] & 0x7F);
    }
}
static void shortname(const u8 *n)
{
    u8 i, c;
    for (i = 0; i < 11; i++) {
        c = n[i] & 0x7F;
        if (c == ' ') continue;
        if (i == 8) outc('.');
        outc(c);
    }
}

/* The label of the disk, which is the first entry of its directory, and (H) if that is hashed.
   tdfsd gives the name of the directory; a single letter says nothing */
static void label(void)
{
    u8 was = bdos(25, 0), a;
    static u8 any[36];
    memset(any, '?', 12);
    bdos(14, drv);
    a = bdos(17, ADR(any));
    bdos(14, was);
    if (a || REC[0] != 0xE5 || REC[15] != 0xFF) return;
    if (REC[2] != ' ') { outs("Disk "); shortname(REC + 1); spaces(2); }
    if (REC[12] & 0x80) outs("(H)  ");
}

static u8 more(void);
#ifdef LONGDIR
#include "longdir.h"
#else
#define CWD cwd
#define AREA (!tree)                            /* files of a user area, not of a directory */
#endif

static void heading(const u8 *e)
{
    u8 from;
    if (opt_l) spaces(3);
    outs("Directory of ");
    outc('A' + drv);
    outc(':');
    if (tree) { outs(CWD); if (*leaf && CWD[1]) outc('/'); }
    outs(leaf);
    if (AREA && user) { outs(" user "); num(user, 1, ' '); }
    spaces(2);
    tab(26);
    from = at;
    outs(kind);
    if (e) { tab(from + 7); place(e); }
    crlf();
    label();
    today();
    crlf();
}

/* Waits for RETURN after a full screen; 1 after Ctrl-C */
static u8 more(void)
{
    u8 c;
    outs("<CR> to Continue ");
    while ((c = bdos(6, 0xFF)) != 13) {
        if (c == 3) { crlf(); return 1; }
        if (c) outc(7); else tick();
    }
    outs("\r                 \r");
    at = 0;
    return 0;
}

static void line(const struct file *f)
{
    if (!f->name[0]) outs("        <DIR> ");
    else { num(f->size, 13, ' '); outc(tree ? ' ' : 'K'); }
    outs(f->ro ? " R/O  " : "      ");
    filedate(f);
    spaces(2);
    shortname(f->name + 1);
}

static void cell(const struct file *f, u8 wide)
{
    u8 from = at;
    if (f->name[0]) {
        fullname(f->name + 1, f->ro);
        num(inK(f), wide ? 11 : 5, ' ');
        outc('K');
    } else {
        shortname(f->name + 1);
        tab(from + 8);
        outs(" <DIR>");
    }
}

static void show(void)
{
    static u16 first, left, rows, row, i;
    static u8 wide, cols, width, col;
    for (i = 0; i < count; i++) {
        u32 k = inK(ptr[i]);
        sum += k;
        if (k > 999) wide = 1;
    }
#ifdef LONGDIR
    if (tree) { if (longshow()) return; } else {
#endif
    cols = opt_d ? 1 : wide ? 3 : 4;
    width = wide ? 27 : 20;
    for (first = 0; first < count; first += rows * cols) {
        if (first && more()) return;
        left = count - first;
        rows = (left + cols - 1) / cols;
        if (rows > ROWS && !opt_l) rows = ROWS;
        for (row = 0; row < rows; row++) {
            for (col = 0, i = first + row; col < cols && i < count; col++, i += rows) {
                tab(col * width);
                if (opt_d) line(ptr[i]); else cell(ptr[i], wide);
            }
            crlf();
        }
    }
#ifdef LONGDIR
    }
#endif
    if (!count) outs("No file, ");
    else {
        if (dirs) { num(dirs, 1, ' '); outs(" SUBDIRECTOR"); outs(dirs == 1 ? "Y, " : "IES, "); }
        num(count - dirs, 1, ' ');
        outs(count - dirs == 1 ? " FILE " : " FILES ");
        num(sum, 1, ' ');
        outs("K, ");
    }
    freespace();
    crlf();
}

int main(void)
{
    static char old[128];
    static u8 entry[3], known, was;
    const char *e, *q, *usage = "Usage: DIR {[u][d:][path/]filename} {;D} {;L}";
#ifndef LONGDIR
    char *p;
#endif
    u8 b;

#ifdef LONGDIR
    if ((e = longtail(&arg, &opt_d, &opt_l))) return say(*e ? e : usage);
#else
    gettail();
    for (p = arg; *p && *p != ';' && *p != ' '; p++) ;
    while (*p == ' ') *p++ = 0;
    if (*p && *p != ';') return say(usage);
    while (*p) {
        b = *p;
        *p++ = 0;
        if (b == 'D') opt_d = 1;
        else if (b == 'L') opt_l = 1;
        else if (b != ';' && b != ' ') return say("Invalid option");
    }
#endif
    user = was = bdos(32, 0xFF);
    if ((e = split())) return say(e);
    if (user != was) {
        bdos(32, user);
        if (bdos(32, 0xFF) != user) return say("Non-privileged user");
    }
    if ((known = readtbl())) {
        memcpy(entry, REC + drv * 3, 3);
        if (*entry == OFFLINE) { e = "Invalid drive"; goto end; }
    }
    b = alloc();
    if (b >= 0xFE) { e = b == 0xFE || (known && REMOTE(entry)) ? "Network error" : "Invalid drive"; goto end; }
    shift = (b & 7) - 3;
#ifdef LONGDIR
    if ((e = longdrive(drv, &b))) goto end;
    if (b) {
        filesystem();
        tree = 1;
        if ((e = longread(drv, path, &leaf, &ptr, &count, &dirs))) goto end;
        heading(known ? entry : 0);
        show();
        goto end;
    }
#endif
    ptr = (struct file **)HEAP;
    room = (uptr)HEAPEND - ADR(HEAP);
    room /= sizeof(struct file) + sizeof *ptr;
    max = (u16)room;

    if (!(tree = filesystem())) {
        if (path || *leaf == '.') { e = "No directories on this drive"; goto end; }
    } else {
        memcpy(old, cwd, 128);
        if (path && chdir(path)) { e = "Directory not found"; goto end; }
        if (*leaf == '.' || (*leaf && !name() && !wild)) {
            if (!chdir(leaf)) leaf = "";
            else if (*leaf == '.') e = "Directory not found";
        }
    }
    if (!e) {
        q = leaf;
        if (!*leaf) leaf = "*.*";
        if (name()) e = "Invalid filename";
        else {
            if (tree) getcwd();
            if (tree ? readtree() : readcpm()) e = "Insufficient memory";
        }
        leaf = q;
    }
    if (tree) chdir(old);
    if (!e) { heading(known ? entry : 0); show(); }
end:
    if (user != was) bdos(32, was);
    return e ? say(e) : 0;
}
