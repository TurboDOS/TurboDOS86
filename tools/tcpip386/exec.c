/* exec.c - commands over SSH, in TCPIPS.386.
 *
 * TurboDOS runs a command only where there is a console, so this takes the console of an
 * AP that the config file sets aside for it (EXEC), types the command there as a user
 * would, and passes on what comes back. Nothing tells us when a command has ended. So
 * what is typed is one line of several commands, with TurboDOS's own separator:
 *
 *   \0A:\DIR B:\TCPIPS-END-0001A2B3
 *
 * The line starts with the separator, so the prompts between them are not shown. The
 * first makes A: the current drive, whatever the last command has left. The last is a
 * name that no program can have. TurboDOS answers "TCPIPS-END-0001A2B3 <-- Invalid
 * command" when it gets there, so the command before it has ended. If the
 * command itself is wrong, or the program is stopped, the rest of the line is cancelled
 * and that does not come. Then there is a prompt; to be sure that it is one, and not
 * the output of a program, the name is typed again alone.
 *
 * What a program does not say we do not know: whether it did what it should.
 *
 * The program gets no input. A key that it does not take would wait for the next
 * command. If the client goes away, ^S ^C stops the program, as on a real console. An
 * AP that has no prompt after that is left alone until it has one: a user on the
 * machine's own console can restart it with PCSRESET.
 */
#include <stdio.h>
#include <string.h>

#include "exec.h"
#include "session.h"
#include "lwip/sys.h"

#define READY_MS    5000        /* until an AP must show its prompt */
#define QUIET_MS    300         /* a prompt, and then nothing for so long */
#define PART_MS     2000        /* the start of a line is passed on after so long */
#define STOP_MS     5000        /* from ^S ^C until it is tried again */
#define JOBS        4           /* at once */

#define NAME        "TCPIPS-END-"
#define NAME_LEN    (sizeof(NAME) - 1 + 8)
#define WRONG       " <-- \a"   /* how TurboDOS starts to say that */
#define WRONG_LEN   (sizeof(WRONG) - 1)

struct job {
    enum { J_FREE,
           J_CLAIM,             /* the machine's console lets go of the AP */
           J_PROMPT,            /* is there a prompt? */
           J_TYPED,             /* our line is typed: its echo comes */
           J_RUNS,
           J_ASKED,             /* there is a prompt: the name is typed again */
           J_LAST,              /* the end has come: the rest of the answer, until the prompt */
           J_OVER } state;      /* the AP is free again; there may still be output */
    int ap;
    char user[USER_MAX + 1];
    bool left;                  /* the client has gone */
    bool stopping;              /* ^S ^C was typed */
    bool given_up;              /* and did not help: it is said once */
    bool wrong;                 /* TurboDOS did not take the command */
    int status;
    uint32_t since;             /* of the state, or of the last output */
    char command[COMMAND_MAX + 1];
    char name[NAME_LEN + 1];
    uint8_t out[1024];          /* what has come */
    unsigned len, ready;        /* and how much of it the client may have */
};

static struct job jobs[JOBS];
static uint32_t the_aps;
static uint32_t number;
static unsigned n_done, n_stopped, n_unknown, n_busy;

/* -------------------------------------------------------------------------- */

static void to(struct job *j, int state)
{
    j->state = state;
    j->since = sys_now();
}

static uint32_t quiet(const struct job *j) { return sys_now() - j->since; }

static bool type(struct job *j, const char *text)
{
    unsigned n = strlen(text);
    return session_ap_write(j->ap, (const uint8_t *)text, n) == (int)n;     /* its ring has 255 */
}

/* Where this is in the output, from a place on, or -1 */
static int find(const struct job *j, unsigned from, const char *what, unsigned n)
{
    for (unsigned at = from; at + n <= j->len; at++)
        if (memcmp(j->out + at, what, n) == 0) return (int)at;
    return -1;
}

static void drop(struct job *j, unsigned n)
{
    memmove(j->out, j->out + n, j->len - n);
    j->len -= n;
    j->ready = j->ready > n ? j->ready - n : 0;
}

/* Does the output end with a line like "0A}" or "B\DIR}"? Where it starts, or -1 */
static int prompt(const struct job *j)
{
    unsigned at = j->len, end;

    if (at == 0 || j->out[at - 1] != '}') return -1;
    while (at != 0 && j->out[at - 1] != '\n' && j->out[at - 1] != '\r') at--;
    end = at;
    while (j->out[end] >= '0' && j->out[end] <= '9' && end < at + 2) end++;
    if (j->out[end] < 'A' || j->out[end] > 'P' || (j->out[end + 1] != '}' && j->out[end + 1] != '\\')) return -1;
    return (int)at;
}

/* The start of the line end before this place */
static unsigned before(const struct job *j, unsigned at)
{
    if (at != 0 && j->out[at - 1] == '\n') at--;
    if (at != 0 && j->out[at - 1] == '\r') at--;
    return at;
}

/* The AP can have the next command */
static void free_ap(struct job *j)
{
    session_ap_end(j->ap);
    if (j->status == EXEC_DONE) n_done++;
    else if (j->status == EXEC_UNKNOWN) n_unknown++;
    else n_stopped++;
    j->ready = j->len;
    to(j, j->left ? J_FREE : J_OVER);
}

/* Is there a command to whose path a separator belongs? Only a blank ends such a path. */
static bool has_path(const char *s)
{
    static const char *const names[] = { "CD ", "MKDIR ", "RMDIR " };

    while (s != NULL) {
        while (*s == '\\' || *s == ' ') s++;
        for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            if (!strncasecmp(s, names[i], strlen(names[i]))) return true;
        s = strchr(s, '\\');
    }
    return false;
}

/* ---- while it runs ------------------------------------------------------- */

/* All that has come up to our name, which TurboDOS has just refused, is the output */
static void end_at(struct job *j, unsigned at, int status)
{
    j->status = status;
    j->len = j->ready = before(j, at);
    to(j, J_LAST);
}

static void stop(struct job *j)
{
    type(j, "\x13\x03");
    j->stopping = true;
    j->since = sys_now();
}

/* False: there was nothing to do */
static bool look(struct job *j)
{
    int at;
    unsigned n;

    switch (j->state) {
    case J_CLAIM:
        if (!session_ap_ready(j->ap)) {
            if (quiet(j) <= READY_MS) return false;
            j->status = EXEC_BUSY;
            free_ap(j);
            return true;
        }
        type(j, "\x15\r");                       /* ^U: not what is typed there already */
        to(j, J_PROMPT);
        return true;

    case J_PROMPT:
        if (prompt(j) >= 0 && quiet(j) >= QUIET_MS) {
            char line[COMMAND_MAX + NAME_LEN + 10];
            j->len = 0;
            if (j->left) { j->status = EXEC_STOPPED; free_ap(j); return true; }
            snprintf(line, sizeof(line), "\\0A:\\%s%s\\%s\r", j->command, has_path(j->command) ? " " : "", j->name);
            type(j, line);
            memset(line, 0, sizeof(line));
            to(j, J_TYPED);
            return true;
        }
        if (j->len > sizeof(j->out) / 2) drop(j, j->len / 2);
        if (quiet(j) <= READY_MS) return false;
        /* Something else runs there. It is not ours to stop. */
        j->status = EXEC_BUSY;
        j->len = 0;
        free_ap(j);
        return true;

    case J_TYPED:                               /* the echo ends with the name, if it is not wrapped */
        at = find(j, 0, j->name, NAME_LEN);
        if (at < 0 && quiet(j) > READY_MS) { to(j, J_RUNS); return true; }
        if (at < 0) return false;
        n = (unsigned)at + NAME_LEN;
        while (n < j->len && j->out[n] == '\r') n++;
        if (n == j->len) return false;
        if (j->out[n] == '\n') n++;
        drop(j, n);
        j->state = J_RUNS;
        return true;

    case J_RUNS:
        at = find(j, 0, j->name, NAME_LEN);
        if (at >= 0) {
            if ((unsigned)at + NAME_LEN + WRONG_LEN > j->len) return false;
            if (memcmp(j->out + at + NAME_LEN, WRONG, WRONG_LEN) == 0) {
                end_at(j, (unsigned)at, j->stopping ? EXEC_STOPPED : EXEC_DONE);
                return true;
            }
        }
        if (find(j, 0, WRONG, WRONG_LEN) >= 0) j->wrong = true;
        at = prompt(j);
        if (at >= 0) {
            j->ready = (unsigned)at;
            /* First the client takes what comes before it */
            if (quiet(j) < QUIET_MS || j->ready != 0) return false;
            j->len = 0;
            type(j, j->name);
            type(j, "\r");
            to(j, J_ASKED);
            return true;
        }
        /* Not the last characters: the name could be coming, or a prompt */
        n = j->len;
        if (quiet(j) < PART_MS) n = n > NAME_LEN + WRONG_LEN + 2 ? n - (NAME_LEN + WRONG_LEN + 2) : 0;
        if (n > j->ready) { j->ready = n; return true; }
        return false;

    case J_ASKED:
        at = find(j, 0, j->name, NAME_LEN);     /* the echo, and then the answer */
        if (at >= 0) at = find(j, (unsigned)at + 1, j->name, NAME_LEN);
        if (at >= 0 && (unsigned)at + NAME_LEN + WRONG_LEN <= j->len) {
            if (memcmp(j->out + at + NAME_LEN, WRONG, WRONG_LEN) == 0) {
                end_at(j, 0, j->wrong && !j->stopping ? EXEC_UNKNOWN : EXEC_STOPPED);
                return true;
            }
        }
        /* It was no prompt after all */
        if (quiet(j) > READY_MS) { j->ready = j->len; to(j, J_RUNS); return true; }
        return false;

    default:
        return false;
    }
}

bool exec_poll(void)
{
    bool some = false;

    for (struct job *j = jobs; j < jobs + JOBS; j++) {
        uint8_t last[64];
        int n;

        if (j->state == J_FREE || j->state == J_OVER) continue;
        if (!session_ap_up(j->ap)) {            /* PCSRESET, or the watchdog */
            j->status = EXEC_STOPPED;
            free_ap(j);
            some = true;
            continue;
        }
        if (j->state == J_LAST) {               /* "Invalid command" and the prompt */
            while (session_ap_read(j->ap, last, sizeof(last)) > 0) { j->since = sys_now(); some = true; }
            if (quiet(j) >= QUIET_MS) { free_ap(j); some = true; }
            continue;
        }
        if (j->state > J_CLAIM && j->len < sizeof(j->out)) {
            n = session_ap_read(j->ap, j->out + j->len, sizeof(j->out) - j->len);
            if (n > 0) { j->len += (unsigned)n; j->since = sys_now(); some = true; }
        }
        if (look(j)) some = true;
        if (j->left && j->state > J_PROMPT && j->state < J_LAST) {
            if (j->state == J_RUNS && j->ready != 0) drop(j, j->ready);
            if (!j->stopping) stop(j);
            else if (quiet(j) > STOP_MS) {
                if (!j->given_up) printf("TCPIPS: AP %d does not stop the command of %s. PCSRESET %d restarts it.\n", j->ap, j->user, j->ap);
                j->given_up = true;
                stop(j);
            }
        }
    }
    return some;
}

/* -------------------------------------------------------------------------- */

void exec_start(uint32_t aps) { the_aps = aps; }
bool exec_on(void) { return the_aps != 0; }

bool exec_right(const uint8_t *command, unsigned len)
{
    bool some = false;

    for (unsigned i = 0; i < len; i++) {
        if (command[i] < ' ' || command[i] > '~') return false;
        if (command[i] != ' ' && command[i] != '\\') some = true;
    }
    return some && len <= COMMAND_MAX;
}

struct job *exec_begin(const uint8_t *command, unsigned len, const char *user)
{
    struct job *j = jobs;

    while (j < jobs + JOBS && j->state != J_FREE) j++;
    for (int ap = 1; j < jobs + JOBS && ap <= TDOS_CON_MAX; ap++) {
        if (!(the_aps & 1u << ap) || !session_ap_begin(ap, user)) continue;
        memset(j, 0, sizeof(*j));
        j->ap = ap;
        strcpy(j->user, user);
        while (len != 0 && (*command == '\\' || *command == ' ')) { command++; len--; }
        memcpy(j->command, command, len);
        number = number * 69069 + sys_now() + 1;
        snprintf(j->name, sizeof(j->name), NAME "%08X", (unsigned)number);
        to(j, J_CLAIM);
        return j;
    }
    n_busy++;
    return NULL;
}

unsigned exec_output(struct job *j, uint8_t *to, unsigned max)
{
    unsigned n = j->ready < max ? j->ready : max;

    if (n == 0) return 0;
    memcpy(to, j->out, n);
    drop(j, n);
    return n;
}

bool exec_ended(struct job *j, int *status)
{
    if (j->state != J_OVER || j->len != 0) return false;
    *status = j->status;
    return true;
}

void exec_leave(struct job *j)
{
    if (j->state == J_OVER) memset(j, 0, sizeof(*j));
    else j->left = true;
}

void exec_counts(void)
{
    if (the_aps == 0) return;
    printf("TCPIP: commands %u, not taken by TurboDOS %u, stopped %u, no AP for %u\n", n_done, n_unknown, n_stopped, n_busy);
}
