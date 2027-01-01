/* MOUNT - shows and changes where the drives of this session are, after MOUNT.PAS of the System Manager
   (Lodden Technology, 1986).

     MOUNT d: AS d: ON node     the drive is drive d: of that node: 0101, or B1 (the circuit as a letter)
     MOUNT d: OFFLINE
     MOUNT DISPLAY
     MOUNT RESTORE              the drives of the machine again
     ;M                         the machine's table, for sessions that start later

   The module DRVTBL does the work and has the checks: only a privileged user changes drives, never a drive
   with a do-file or a print job, and a drive that is local for the machine only within the session. */
#include "tdos.h"

static const char *p;                           /* the rest of the command */

static void skip(void) { while (*p == ' ') p++; }

/* The word w comes next (the first letters of it do, at least 3, or all of a short one) */
static u8 word(const char *w)
{
    const char *q = p;
    u8 n = 0;
    while (*w && *q == *w) { q++; w++; n++; }
    if ((*w && n < 3) || (*q && *q != ' ')) return 0;
    p = q;
    skip();
    return 1;
}

/* A drive letter with its colon, or 0xFF */
static u8 letter(void)
{
    u8 d = *p - 'A';
    if (d > 15 || p[1] != ':') return 0xFF;
    p += 2;
    skip();
    return d;
}

/* A node: 0101 (hexadecimal, circuit and node) or B1 (circuit as letter, node decimal); 0xFFFF = wrong */
static u16 node(void)
{
    u16 n = 0;
    u8 ckt, c, i = 0;
    if (*p > '9') {
        ckt = *p++ - 'A';
        for (; *p >= '0' && *p <= '9' && i < 3; i++) n = n * 10 + *p++ - '0';
        if (ckt > 25 || !i || n > 255) return 0xFFFF;
        n |= ckt << 8;
    } else {
        for (; i < 4; i++) {
            c = *p - '0';
            if (c > 9) { c -= 7; if (c < 10 || c > 15) return 0xFFFF; }
            n = n << 4 | c;
            p++;
        }
    }
    skip();
    return *p || (n & 0xFF) == 0xFF ? 0xFFFF : n;
}

static void letters(u8 d) { outc('A' + d); outs(": "); }

static u8 display(void)
{
    static u8 t[48];
    u8 i;
    memcpy(t, REC, 48);                         /* the console has the record too */
    for (i = 0; i < 16; i++) { letters(i); place(t + i * 3); crlf(); }
    return 0;
}

static u8 change(u8 what)
{
    u8 r = priv() ? table(what) : 1;            /* while nobody is logged on the module says yes, for LOGON */
    if (!r) return 0;
    return say(r == 1 ? "Only a privileged user can change drives" :
               r == 3 ? "That is a local drive" :
               r == 4 ? "That drive is in use" : "The drives can't be changed");
}

int main(void)
{
    static u8 entry[3];
    u8 d, r, *e;
    u16 n;
    char *q;

    gettail();
    for (q = arg; *q; q++) ;
    if (q > arg + 1 && q[-1] == 'M' && q[-2] == ';') { q[-2] = 0; machine = 3; }
    p = arg;
    skip();
    if (!*p) goto usage;
    if (!readtbl()) return say("This system has no module DRVTBL");
    if (word("DISPLAY")) { if (*p) goto usage; return display(); }
    if (word("RESTORE") || word("DEFAULT")) {
        if (*p) goto usage;
        if (change(2)) return 1;
        say(machine ? "Drives as at the start" : "Drives as the machine's");
        return 0;
    }
    if ((d = letter()) == 0xFF) goto usage;
    e = REC + d * 3;
    if (word("OFFLINE")) {
        if (*p) goto usage;
        e[0] = OFFLINE;
        if (change(1)) return 1;
        letters(d);
        say("offline");
        return 0;
    }
    if (!word("AS") || (r = letter()) == 0xFF || !word("ON")) goto usage;
    if ((n = node()) == 0xFFFF) return say("Invalid node");
    if (e[0] != OFFLINE && !REMOTE(e)) return say("That is a local drive");
    e[0] = 0x80 | r;
    e[1] = n;
    e[2] = n >> 8;
    memcpy(entry, e, 3);
    if (change(1)) return 1;
    letters(d);
    place(entry);
    if (!machine) {                             /* this session sees the drive */
        drv = d;
        if (!ready() || (r = alloc()) >= 0xFE) return say(", but that drive is not ready");
        shift = (r & 7) - 3;
        filesystem();
        outs(", ");
        outs(kind);
        outs(", ");
        freespace();
    }
    crlf();
    return 0;
usage:
    outs("MOUNT O: AS A: ON 0101   drive O: is drive A: of node 0101 (or B1)\r\n"
         "MOUNT O: OFFLINE         no drive O:\r\n"
         "MOUNT DISPLAY            where the drives are\r\n"
         "MOUNT RESTORE            the drives of the machine again\r\n"
         "For this session, or with ;M for sessions that start later\r\n");
    return 1;
}
