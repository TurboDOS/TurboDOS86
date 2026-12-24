/* users.c - who may log in to the Telnet and FTP servers of TCPIP.386.
 *
 * The file has the format of USERID.SYS, the file of the LOGON command:
 *
 *   userid,password,uu{P},{d:},{cmdline}
 *
 * As LOGON does, this ignores case and spaces, and the first line with a user id
 * is the one that counts, and a user without a password gets in without one. A
 * line that is wrong in any way is ignored. Of the rest only P means something
 * here.
 *
 * With an SSH key the password does not count, but the user must be here (keys.c).
 *
 * The file is read at every login, so that a change works at once and no password
 * stays in memory. It is not read through libc, whose buffers would keep a part.
 */
#include <ctype.h>
#include <stdint.h>
#include <string.h>

#ifdef TCPIPS
#include "keys.h"
#endif
#include "tdos386.h"
#include "users.h"
#include "lwip/sys.h"

#define F_CLOSE     16
#define F_DMAOFF    26
#define F_READRAND  33
#define F_SIZE      35
#define REC         128
#define MAX_RECS    128         /* 16 KB. Nothing else runs while we read. */
#define MAX_LINE    160         /* of a user. Longer ones are wrong. */

static uint8_t the_file[12];

bool users_name(const char *s, uint8_t file[12])
{
    int d = toupper((unsigned char)s[0]);

    if (d < 'A' || d > 'P' || s[1] != ':') return false;
    memset(file, ' ', 12);
    file[0] = (uint8_t)(d - 'A' + 1);
    s += 2;
    for (int at = 1, end = 9; ; s++) {
        if (*s == '\0') return file[1] != ' ';
        if (*s == '.' && end == 9 && at > 1) { at = 9; end = 12; continue; }
        if (at == end || *s <= ' ' || *s > '~' || strchr("*?:/\\.,;<>=[]|\"", *s) != NULL) return false;
        file[at++] = (uint8_t)toupper((unsigned char)*s);
    }
}

bool users_file(const char *s) { return users_name(s, the_file); }

struct entry {
    char user[USER_MAX + 1], password[USER_MAX + 1];
    bool privileged;
};

/* The next field of a line, in capitals and without spaces. False: too long, or
 * it has a character that no keyboard sends. */
static bool field(const char **line, char *out, unsigned max)
{
    unsigned n = 0;
    const char *s = *line;

    for (; *s != '\0' && *s != ','; s++) {
        if (*s == ' ' || *s == '\t' || *s == '\r') continue;
        if (*s < ' ' || *s > '~' || n == max) return false;
        out[n++] = (char)toupper((unsigned char)*s);
    }
    out[n] = '\0';
    *line = *s == ',' ? s + 1 : s;
    return true;
}

static bool parse(const char *line, struct entry *e)
{
    char uu[4], drive[3];
    int n = 0, i = 0;

    if (!field(&line, e->user, USER_MAX) || !field(&line, e->password, USER_MAX)
        || !field(&line, uu, 3) || !field(&line, drive, 2)) return false;
    if (e->user[0] == '\0' || e->user[0] == ';') return false;
    while (i < 2 && uu[i] >= '0' && uu[i] <= '9') n = n * 10 + (uu[i++] - '0');
    if (i == 0 || n > 31) return false;
    e->privileged = uu[i] == 'P';
    if (uu[e->privileged ? i + 1 : i] != '\0') return false;
    return drive[0] == '\0' || (drive[0] >= 'A' && drive[0] <= 'P' && (drive[1] == '\0' || drive[1] == ':'));
}

static unsigned call(uint32_t function, void *at)
{
    return (unsigned)(tdos_bdos(function, (uint32_t)at) & 0xFFu);
}

static uint32_t number(const uint8_t *fcb, unsigned bytes)
{
    uint32_t v = 0;
    while (bytes--) v = v << 8 | fcb[33 + bytes];
    return v;
}

/* Open the file and return its length in bytes, or -1. Its last record can end
 * with old data, so the exact length matters where the system knows it; it is
 * believed only if it agrees with the number of records, as in libc386. */
static int32_t open_file(uint8_t fcb[36], const uint8_t file[12])
{
    uint32_t length = 0, records;

    memset(fcb, 0, 36);
    memcpy(fcb, file, 12);
    fcb[32] = 1;                                        /* only to read */
    if (call(TDOS_OPEN_LEN, fcb) != 0) return -1;
    if (tdos_bdos(TDOS_GET_LEN, (uint32_t)fcb) == 0) length = number(fcb, 3) << 8 | fcb[32];
    fcb[33] = fcb[34] = fcb[35] = 0;
    if (call(F_SIZE, fcb) == 0xFF) records = MAX_RECS + 1;
    else records = number(fcb, 3);
    if (records > MAX_RECS) { call(F_CLOSE, fcb); return -1; }
    if (length > records * REC || length + REC <= records * REC) length = records * REC;
    return (int32_t)length;
}

bool users_lines(const uint8_t file[12], bool (*each)(const char *line))
{
    static uint8_t rec[REC];
    static char line[256];
    static uint8_t fcb[36];
    int32_t length = open_file(fcb, file);
    unsigned n = 0;
    bool good = true, more = true;

    if (length < 0) return false;
    call(F_DMAOFF, rec);
    for (int32_t at = 0; more && at <= length; at++) {
        char c = '\n';                                  /* the end of the file ends a line */
        if (at < length) {
            if (at % REC == 0) {
                fcb[33] = (uint8_t)(at / REC);
                fcb[34] = fcb[35] = 0;
                if (call(F_READRAND, fcb) != 0) { good = false; break; }
            }
            c = (char)rec[at % REC];
            if (c == 0x1A) { length = at; c = '\n'; }
        }
        if (c != '\n') {
            if (n < sizeof(line)) line[n++] = c;        /* a full buffer: too long */
            continue;
        }
        if (n < sizeof(line)) {
            line[n] = '\0';
            /* a NUL in the line would hide what comes after it */
            more = each(strlen(line) == n ? line : NULL);
        } else more = each(NULL);
        n = 0;
    }
    call(F_CLOSE, fcb);
    memset(rec, 0, sizeof(rec));
    memset(line, 0, sizeof(line));
    return good;
}

/* What users_check() looks for, and what it has found */
static struct {
    char *user;
    const char *password;
    bool any_password, *privileged;
    int result;
} look;

static bool look_at(const char *line)
{
    static struct entry e;

    if (line != NULL && strlen(line) < MAX_LINE && parse(line, &e)) {
        if (look.result == USERS_NONE) look.result = USERS_UNKNOWN;
        if (look.result == USERS_UNKNOWN && strcasecmp(e.user, look.user) == 0) {
            look.result = USERS_PASSWORD;
            if (look.any_password || e.password[0] == '\0' || (look.password != NULL && strcasecmp(e.password, look.password) == 0)) {
                strcpy(look.user, e.user);
                *look.privileged = e.privileged;
                look.result = USERS_OK;
            }
        }
    }
    memset(&e, 0, sizeof(e));
    return true;                    /* to the end, so that the time does not tell who is there */
}

static int check(char user[USER_MAX + 1], const char *password, bool any_password, bool *privileged)
{
    look.user = user;
    look.password = password;
    look.any_password = any_password;
    look.privileged = privileged;
    look.result = USERS_NONE;
    return users_lines(the_file, look_at) ? look.result : USERS_NOFILE;
}

int users_check(char user[USER_MAX + 1], const char *password, bool *privileged)
{
    return check(user, password, false, privileged);
}

/* Everything stops while the file is read, so that takes at most a tenth of the
 * time, also when someone tries passwords on all connections. If its drive is
 * away a read takes seconds; then there is one in half a minute. */
static u32_t last, pause, slowest;

static bool too_soon(u32_t now) { return now - last < pause; }

static void it_took(u32_t from)
{
    u32_t took;

    last = sys_now();
    took = last - from;
    pause = took < 10 ? 100 : took > 3000 ? 30000 : took * 10;
    if (took > slowest) slowest = took;
}

int users_login(char user[USER_MAX + 1], const char *password, bool *privileged)
{
    u32_t now = sys_now();
    int r;

    if (too_soon(now)) return USERS_LATER;
    r = users_check(user, password, privileged);
    it_took(now);
    return r;
}

#ifdef TCPIPS
int users_login_key(char user[USER_MAX + 1], const uint8_t key[KEY_BYTES], bool *privileged)
{
    u32_t now = sys_now();
    int r;

    if (too_soon(now)) return USERS_LATER;
    r = keys_has(user, key) ? check(user, NULL, true, privileged) : USERS_KEY;
    it_took(now);
    return r;
}
#endif

unsigned users_slowest(void) { return (unsigned)slowest; }
