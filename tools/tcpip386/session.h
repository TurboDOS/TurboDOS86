/* The sessions of the servers that lead to the console of an AP: the login, the menu
 * and the AP itself, see session.c. Telnet (telnet.c) is one of them, and in
 * TCPIPS.386 SSH (ssh.c) is the other. */
#ifndef SESSION_H
#define SESSION_H

#include <stdbool.h>
#include <stdint.h>

#include "notes.h"
#include "tdos386.h"
#include "users.h"
#include "lwip/ip_addr.h"

#define TRIES       3           /* wrong user ids and passwords of a connection */
#define SESSION_OUT 1200        /* what a server must take at once if it is idle: the menu */

enum {
    S_FREE,
    S_ASK,                      /* the server waits for a user id or a password */
    S_CHECK,                    /* it has one: session_poll() looks at it */
    S_WRONG,                    /* it is wrong: the answer waits */
    S_OPEN,                     /* logged in, but there is no terminal yet (SSH) */
    S_MENU, S_CLAIM, S_JOINED,
    S_FILES,                    /* the server does it all: SFTP, or a command (SSH) */
    S_CLOSE                     /* only our last words are to be sent */
};

struct session;

/* A server. The functions are for one session of it. */
struct server {
    const char *name;
    /* Send these characters, or none of them if they do not fit */
    void (*put)(struct session *s, const uint8_t *text, unsigned len);
    /* Has everything gone that put() took? */
    bool (*idle)(struct session *s);
    /* The next character that the user typed, or -1 */
    int (*key)(struct session *s);
    /* In S_ASK: look for a user id or a password. True: there was something to do. */
    bool (*ask)(struct session *s);
    /* The user id is right and needs a password */
    void (*password)(struct session *s);
    /* The user has this public key, and must now show that they have the private one.
     * If so the server calls session_welcome(). */
    void (*prove)(struct session *s);
    /* The user has logged in */
    void (*welcome)(struct session *s);
    /* s->result was wrong, and the time for the answer has come. last: no more tries.
     * For a public key it comes at once and is no try: nobody guesses one, and clients
     * offer all that they have. */
    void (*wrong)(struct session *s, bool last);

    uint32_t aps;               /* bit k = AP k may be used */
    struct notes logins, failures;
    unsigned n_logins, n_wrong_id, n_wrong_password, n_wrong_key, n_nobody;
};

/* A server has this at the start of what it keeps for a connection */
struct session {
    int state;
    struct server *server;
    struct session *next;
    bool lost;                      /* the other side has gone */
    ip_addr_t from;
    uint32_t connected;
    uint32_t since;                 /* S_MENU: last key; S_CHECK, S_WRONG, S_CLAIM, S_CLOSE: start */
    bool echo;                      /* show what is typed */

    char user[USER_MAX + 1];        /* who has logged in; "" = nobody yet */
    bool privileged;
    char name[USER_MAX + 1];        /* as typed: for no one else to see */
    char password[USER_MAX + 1];
    bool second;                    /* there is a password, not only a user id */
    const uint8_t *public_key;      /* SSH: they have this instead of a password, or NULL */
    bool bad;                       /* it cannot be right */
    int result;                     /* S_WRONG: from users.h */
    int tries;

    int ap;                         /* S_CLAIM, S_JOINED */
    uint8_t key[64];                /* input for the AP */
    unsigned key_at, key_len;
    bool attention;                 /* the last key was ATNCHR: D disconnects */
    char line[8];                   /* the menu's input line */
    unsigned line_len;
};

/* ATNCHR and RESCHR of the APs, control characters. ATNCHR and then D disconnects; 0 =
 * no key does. Without this call they are ^S and ^Q. */
void session_attention(uint8_t attention, uint8_t go_on);
/* A new connection. s is all zero. It starts in S_ASK. */
void session_begin(struct session *s, struct server *server, const ip_addr_t *from);
/* It is over. An AP that it had is detached. s is all zero after it. */
void session_end(struct session *s, bool ending);
/* Everything about the user is right */
void session_welcome(struct session *s);
void session_say(struct session *s, const char *text);
/* The user has a terminal: show the menu */
void session_menu(struct session *s);
/* The last words */
void session_close(struct session *s, const char *why);
bool session_close_late(const struct session *s);
/* Once per turn of the main loop for each session. True: there was something to do. */
bool session_serve(struct session *s);

/* For commands (exec.c): an AP that nobody uses, for this user. False: it cannot be had. */
bool session_ap_begin(int ap, const char *user);
bool session_ap_ready(int ap);      /* the machine's console has let go of it */
bool session_ap_up(int ap);
int session_ap_read(int ap, uint8_t *to, unsigned max);
int session_ap_write(int ap, const uint8_t *from, unsigned len);
void session_ap_end(int ap);        /* give it back */

/* Once per turn, after all the servers: look at one login, and let the detached APs go on */
bool sessions_poll(void);
void session_counts(const struct server *server);
void sessions_counts(uint32_t aps);
/* After all the servers: give every console back */
void sessions_stop(void);

#endif
