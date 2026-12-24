/* keys.c - who may log on over SSH with a key, in TCPIPS.386.
 *
 * AUTHKEYS in the config file names a text file. Each line has a user id and then a
 * public key as ssh-keygen writes it into its .pub file:
 *
 *   userid ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAA... comment
 *
 * A user may have several lines. Empty lines and those that start with # or ; do not
 * count. Only Ed25519 keys work, and options before the key do not, so a line with
 * something else there is wrong and ignored. The user must also be in the file of users
 * (users.c), which says who is privileged; the password there does not matter.
 *
 * As the file of users it is read at every login, so a key that is taken out is refused
 * at once.
 */
#include <stdio.h>
#include <string.h>

#include "keys.h"
#include "users.h"

#include <wolfssl/wolfcrypt/coding.h>

#define TYPE "ssh-ed25519"
#define BLOB (4 + sizeof(TYPE) - 1 + 4 + KEY_BYTES)     /* 51 */

static uint8_t file[12];
static char shown[16];                      /* its name */

bool keys_file(const char *name)
{
    if (!users_name(name, file)) return false;
    strcpy(shown, name);                    /* D:NAME.EXT has 14 characters at most */
    return true;
}

bool keys_on(void) { return shown[0] != '\0'; }

bool keys_unpack(const uint8_t *blob, unsigned len, uint8_t key[KEY_BYTES])
{
    static const uint8_t head[] = "\0\0\0\13" TYPE "\0\0\0\40";

    if (len != BLOB || memcmp(blob, head, sizeof(head) - 1) != 0) return false;
    memcpy(key, blob + sizeof(head) - 1, KEY_BYTES);
    return true;
}

/* The next word of a line and its length, or 0 */
static unsigned word(const char **line, const char **start)
{
    const char *s = *line;

    while (*s == ' ' || *s == '\t') s++;
    *start = s;
    while (*s != '\0' && *s != ' ' && *s != '\t' && *s != '\r') s++;
    *line = s;
    return (unsigned)(s - *start);
}

/* 1: a key. 0: nothing, or a comment. -1: wrong, as NULL is. */
static int parse(const char *line, char user[USER_MAX + 1], uint8_t key[KEY_BYTES])
{
    uint8_t blob[BLOB + 1];
    word32 len = sizeof(blob);
    const char *w;
    unsigned n;

    if (line == NULL) return -1;
    n = word(&line, &w);
    if (n == 0 || *w == '#' || *w == ';') return 0;
    if (n > USER_MAX) return -1;
    memcpy(user, w, n);
    user[n] = '\0';
    n = word(&line, &w);
    if (n != sizeof(TYPE) - 1 || memcmp(w, TYPE, n) != 0) return -1;
    n = word(&line, &w);
    if (n != BLOB / 3 * 4 || Base64_Decode((const byte *)w, n, blob, &len) != 0) return -1;
    return keys_unpack(blob, len, key) ? 1 : -1;
}

/* What keys_has() looks for, and what it has found */
static const char *the_user;
static const uint8_t *the_key;
static bool found;

static bool look_at(const char *line)
{
    char user[USER_MAX + 1];
    uint8_t key[KEY_BYTES];

    if (parse(line, user, key) == 1 && strcasecmp(user, the_user) == 0 && memcmp(key, the_key, KEY_BYTES) == 0) found = true;
    return true;                            /* to the end, so that the time tells nothing */
}

bool keys_has(const char *user, const uint8_t key[KEY_BYTES])
{
    the_user = user;
    the_key = key;
    found = false;
    return keys_on() && users_lines(file, look_at) && found;
}

static unsigned good, wrong;

static bool count(const char *line)
{
    char user[USER_MAX + 1];
    uint8_t key[KEY_BYTES];
    int r = parse(line, user, key);

    if (r > 0) good++;
    else if (r < 0) wrong++;
    return true;
}

void keys_show(void)
{
    good = wrong = 0;
    if (!users_lines(file, count)) printf("TCPIPS: SSH keys: %s cannot be read, so there are none\n", shown);
    else {
        printf("TCPIPS: SSH keys in %s: %u", shown, good);
        if (wrong != 0) printf(", and %u wrong lines (userid ssh-ed25519 AAAA...)", wrong);
        printf("\n");
    }
}
