/* qga.c - the commands of the QEMU guest agent, as Proxmox uses them.
 *
 * A request is one line of JSON, {"execute":"guest-ping","arguments":{...}}, and so is
 * the answer: {"return":...} or {"error":{"class":...,"desc":...}}. The protocol is that
 * of QEMU's qga/qapi-schema.json. Nothing here waits or takes memory. The whole line is
 * checked first; after that the functions that look into it can rely on its syntax.
 */
#include <stdio.h>
#include <string.h>

#include "qga.h"

#define DEPTH       16          /* objects and arrays in each other */
#define NAME        64          /* the strings that we look at are shorter */

/* ---- JSON ----------------------------------------------------------------- */

static const char *space(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r') p++;
    return p;
}

static bool digit(char c) { return c >= '0' && c <= '9'; }

static int hex(char c)
{
    if (digit(c)) return c - '0';
    c |= 0x20;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* p is at the opening quote. The text goes to out, if there is one, cut off at NAME - 1;
 * what is not ASCII becomes '?'. After the closing quote, or NULL. */
static const char *string(const char *p, char *out)
{
    static const char from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
    unsigned n = 0;

    if (*p++ != '"') return NULL;
    while (*p != '"') {
        unsigned c = (uint8_t)*p++;
        if (c < ' ') return NULL;                   /* and the end of the line */
        if (c == '\\') {
            const char *e = *p ? strchr(from, *p) : NULL;
            if (e != NULL) { c = (uint8_t)to[e - from]; p++; }
            else if (*p++ == 'u') {
                c = 0;
                for (int i = 0; i < 4; i++, p++) {
                    if (hex(*p) < 0) return NULL;
                    c = c << 4 | (unsigned)hex(*p);
                }
            } else return NULL;
        }
        if (out != NULL && n < NAME - 1) out[n++] = c == 0 || c > '~' ? '?' : (char)c;
    }
    if (out != NULL) out[n] = '\0';
    return p + 1;
}

static const char *number(const char *p)
{
    if (*p == '-') p++;
    if (*p == '0') p++;
    else if (digit(*p)) while (digit(*p)) p++;
    else return NULL;
    if (*p == '.') {
        if (!digit(*++p)) return NULL;
        while (digit(*p)) p++;
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        if (*p == '+' || *p == '-') p++;
        if (!digit(*p)) return NULL;
        while (digit(*p)) p++;
    }
    return p;
}

/* Go over any value: what follows it, or NULL if it is wrong */
static const char *value(const char *p, int depth)
{
    static const char *const word[] = { "true", "false", "null" };
    char open = *p;

    if (open == '"') return string(p, NULL);
    if (open == '-' || digit(open)) return number(p);
    if (open == '{' || open == '[') {
        char close = open == '{' ? '}' : ']';
        if (depth == 0) return NULL;
        p = space(p + 1);
        if (*p == close) return p + 1;
        for (;;) {
            if (open == '{') {
                if ((p = string(p, NULL)) == NULL || *(p = space(p)) != ':') return NULL;
                p = space(p + 1);
            }
            if ((p = value(p, depth - 1)) == NULL) return NULL;
            p = space(p);
            if (*p == close) return p + 1;
            if (*p != ',') return NULL;
            p = space(p + 1);
        }
    }
    for (int i = 0; i < 3; i++) {
        size_t n = strlen(word[i]);
        if (strncmp(p, word[i], n) == 0) return p + n;
    }
    return NULL;
}

/* The value of that name in an object that value() found right, or NULL */
static const char *member(const char *p, const char *name)
{
    char key[NAME];

    if (p == NULL || *p != '{') return NULL;
    p = space(p + 1);
    while (*p != '}') {
        p = space(string(p, key));
        p = space(p + 1);                           /* the colon */
        if (strcmp(key, name) == 0) return p;
        p = space(value(p, DEPTH));
        if (*p == ',') p = space(p + 1);
    }
    return NULL;
}

/* ---- the answers ----------------------------------------------------------- */

struct answer {
    struct qga *q;
    char *out;
    unsigned len;
};

static void add(struct answer *a, const char *s)
{
    size_t n = strlen(s);
    if (a->len + n >= QGA_ANSWER) return;           /* the longest one, guest-info, fits */
    memcpy(a->out + a->len, s, n + 1);
    a->len += (unsigned)n;
}

/* what: words of our own only, nothing that the host sent */
static void error(struct answer *a, const char *class, const char *what)
{
    a->q->errors++;
    a->len = 0;
    add(a, "{\"error\":{\"class\":\"");
    add(a, class);
    add(a, "\",\"desc\":\"");
    add(a, what);
    add(a, "\"}}");
}

static void generic(struct answer *a, const char *what) { error(a, "GenericError", what); }

/* The number comes back as it was written: it can have 64 bits */
static void c_sync(struct answer *a, const char *args)
{
    const char *id = member(args, "id"), *end;
    char text[24];

    end = id != NULL && (*id == '-' || digit(*id)) ? number(id) : NULL;
    if (end == NULL || end - id > 20) { generic(a, "id must be an integer"); return; }
    memcpy(text, id, (size_t)(end - id));
    text[end - id] = '\0';
    if (strchr(text, '.') || strchr(text, 'e') || strchr(text, 'E')) { generic(a, "id must be an integer"); return; }
    add(a, "{\"return\":");
    add(a, text);
    add(a, "}");
}

static void c_delimited(struct answer *a, const char *args)
{
    add(a, "\xFF");
    c_sync(a, args);
}

static void c_ping(struct answer *a, const char *args)
{
    (void)args;
    add(a, "{\"return\":{}}");
}

static void c_osinfo(struct answer *a, const char *args)
{
    (void)args;
    add(a, "{\"return\":{\"id\":\"turbodos\",\"name\":\"TurboDOS\",\"pretty-name\":\"TurboDOS 86 1.44 PC SMP\","
           "\"version\":\"1.44\",\"version-id\":\"1.44\",\"kernel-release\":\"1.44\",\"machine\":\"i386\"}}");
}

static void c_interfaces(struct answer *a, const char *args)
{
    const uint8_t *m = a->q->mac;
    char text[200];

    (void)args;
    snprintf(text, sizeof(text), "{\"return\":[{\"name\":\"eth0\",\"hardware-address\":\"%02x:%02x:%02x:%02x:%02x:%02x\",",
             m[0], m[1], m[2], m[3], m[4], m[5]);
    add(a, text);
    snprintf(text, sizeof(text), "\"ip-addresses\":[{\"ip-address-type\":\"ipv4\",\"ip-address\":\"%s\",\"prefix\":%u}]}]}",
             a->q->address, a->q->prefix);
    add(a, text);
}

/* If it works there is no answer */
static void c_shutdown(struct answer *a, const char *args)
{
    const char *p = member(args, "mode");
    char mode[NAME] = "powerdown";

    if (p != NULL && string(p, mode) == NULL) mode[0] = '\0';
    if (strcmp(mode, "powerdown") == 0 || strcmp(mode, "halt") == 0) a->q->then = QGA_POWER_OFF;
    else if (strcmp(mode, "reboot") == 0) a->q->then = QGA_RESTART;
    else generic(a, "mode must be powerdown, halt or reboot");
}

static void c_info(struct answer *a, const char *args);

static const struct {
    const char *name;
    void (*run)(struct answer *a, const char *args);
} command[] = {
    { "guest-sync-delimited", c_delimited },
    { "guest-sync", c_sync },
    { "guest-ping", c_ping },
    { "guest-info", c_info },
    { "guest-get-osinfo", c_osinfo },
    { "guest-network-get-interfaces", c_interfaces },
    { "guest-shutdown", c_shutdown },
};
#define COMMANDS (sizeof(command) / sizeof(command[0]))

static void c_info(struct answer *a, const char *args)
{
    (void)args;
    add(a, "{\"return\":{\"version\":\"1.0\",\"supported_commands\":[");
    for (unsigned i = 0; i < COMMANDS; i++) {
        if (i) add(a, ",");
        add(a, "{\"name\":\"");
        add(a, command[i].name);
        add(a, "\",\"enabled\":true,\"success-response\":");
        add(a, command[i].run == c_shutdown ? "false}" : "true}");
    }
    add(a, "]}}");
}

static unsigned end_line(struct answer *a)
{
    if (a->len != 0) add(a, "\n");
    return a->len;
}

unsigned qga_too_long(struct qga *q, char out[QGA_ANSWER])
{
    struct answer a = { q, out, 0 };
    generic(&a, "the request is too long");
    return end_line(&a);
}

unsigned qga_request(struct qga *q, const char *line, char out[QGA_ANSWER])
{
    struct answer a = { q, out, 0 };
    const char *p = space(line), *end, *args;
    char name[NAME];
    unsigned i;

    if (*p == '\0') return 0;                       /* an empty line */
    q->requests++;
    end = value(p, DEPTH);
    if (end == NULL || *space(end) != '\0' || *p != '{') generic(&a, "this is not a JSON object");
    else if ((end = member(p, "execute")) == NULL || string(end, name) == NULL) generic(&a, "execute with a name is missing");
    else {
        args = member(p, "arguments");
        if (args != NULL && *args != '{' && *args != 'n') generic(&a, "arguments must be an object");
        else {
            for (i = 0; i < COMMANDS && strcmp(name, command[i].name) != 0; i++) ;
            if (i < COMMANDS) command[i].run(&a, args);
            else error(&a, "CommandNotFound", "TurboDOS does not have this command");
        }
    }
    return end_line(&a);
}
