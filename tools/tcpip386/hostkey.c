/* hostkey.c - the Ed25519 host key of TCPIPS.386.
 *
 * The file is a private key as OpenSSH writes it ("openssh-key-v1", without a
 * passphrase), so ssh-keygen can look at ours and make one for us:
 *
 *   ssh-keygen -t ed25519 -N "" -C "" -f TCPIPS.KEY
 *
 * It is made here only if there is no file, and never replaced. A file that is not
 * right in every detail is an error: a new key would look to every client like
 * another machine that pretends to be this one.
 *
 * The private half goes to ssh.c, if SSH is on, and is not kept here: only the
 * fingerprint is.
 */
#include <stdio.h>
#include <string.h>

#include "files.h"
#include "hostkey.h"
#include "random.h"

#include <wolfssl/wolfcrypt/asn_public.h>
#include <wolfssl/wolfcrypt/coding.h>
#include <wolfssl/wolfcrypt/ed25519.h>
#include <wolfssl/wolfcrypt/hash.h>
#include <wolfssl/wolfcrypt/sha256.h>

#define BEGIN "-----BEGIN OPENSSH PRIVATE KEY-----"
#define END   "-----END OPENSSH PRIVATE KEY-----"
#define TYPE  "ssh-ed25519"
#define MAGIC "openssh-key-v1"          /* and its NUL */

#define SEED ED25519_KEY_SIZE           /* 32: the private half */
#define PUB  ED25519_PUB_KEY_SIZE       /* 32 */

static const char *file;
static bool (*use)(const uint8_t *der, unsigned len);
static enum { K_OFF, K_WAIT, K_THERE, K_ERROR } state;
static char fingerprint[64];

/* Everything here that can have the private half in it. Wiped by done(). */
static struct {
    uint8_t text[FILE_SECRET_MAX + 1];
    uint8_t blob[FILE_SECRET_MAX];
    ed25519_key key;
    uint8_t seed[SEED];
    uint8_t der[128];
} work;

static void done(void)
{
    volatile uint8_t *p = (volatile uint8_t *)&work;
    for (unsigned n = sizeof(work); n--; ) *p++ = 0;
}

/* ---- the format ---------------------------------------------------------- */

struct reader { const uint8_t *at; unsigned left; bool bad; };

static const uint8_t *bytes(struct reader *r, unsigned n)
{
    const uint8_t *p = r->at;
    if (r->bad || n > r->left) { r->bad = true; return NULL; }
    r->at += n;
    r->left -= n;
    return p;
}

static uint32_t number(struct reader *r)
{
    const uint8_t *p = bytes(r, 4);
    return p == NULL ? 0 : (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* A string (its length and its bytes) that must be these */
static void expect(struct reader *r, const void *what, unsigned n)
{
    const uint8_t *p = number(r) == n ? bytes(r, n) : NULL;
    if (p == NULL || memcmp(p, what, n) != 0) r->bad = true;
}

/* A string as a reader of its own */
static struct reader inside(struct reader *r)
{
    struct reader in = {0};
    in.left = number(r);
    in.at = bytes(r, in.left);
    in.bad = in.at == NULL;
    return in;
}

struct writer { uint8_t *at; };

static void put(struct writer *w, const void *data, unsigned n) { memcpy(w->at, data, n); w->at += n; }
static void put_number(struct writer *w, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    put(w, b, 4);
}
static void put_string(struct writer *w, const void *data, unsigned n) { put_number(w, n); put(w, data, n); }

#define PUBLIC_BLOB (4 + 11 + 4 + PUB)

static void public_blob(uint8_t out[PUBLIC_BLOB], const uint8_t pub[PUB])
{
    struct writer w = { out };
    put_string(&w, TYPE, 11);
    put_string(&w, pub, PUB);
}

/* The private key of n characters in work.text. NULL: work.seed and pub have it;
 * else what is wrong. */
static const char *parse(unsigned n, uint8_t pub[PUB])
{
    static const char wrong[] = "it is damaged or not an OpenSSH private key";
    char *text = (char *)work.text, *from, *to;
    word32 len = sizeof(work.blob);
    uint8_t blob[PUBLIC_BLOB], mine[PUB];
    struct reader r, in;
    const uint8_t *p;
    uint32_t one, two;

    text[n] = '\0';
    if (strlen(text) != n) return wrong;
    if (strncmp(text, BEGIN, sizeof(BEGIN) - 1) != 0) return wrong;
    from = text + sizeof(BEGIN) - 1;
    to = strstr(from, END);
    if (to == NULL) return wrong;
    for (const char *rest = to + sizeof(END) - 1; *rest; rest++) if (strchr("\r\n\x1a", *rest) == NULL) return wrong;
    if (Base64_Decode((byte *)from, (word32)(to - from), work.blob, &len) != 0) return wrong;

    r = (struct reader){ work.blob, len, false };
    p = bytes(&r, sizeof(MAGIC));
    if (p == NULL || memcmp(p, MAGIC, sizeof(MAGIC)) != 0) return wrong;
    in = inside(&r);
    if (in.bad) return wrong;
    if (in.left != 4 || memcmp(in.at, "none", 4) != 0) return "it has a passphrase";
    expect(&r, "none", 4);
    expect(&r, "", 0);
    if (number(&r) != 1) return wrong;
    in = inside(&r);
    if (in.bad || r.left < 4) return wrong;
    if (in.left != PUBLIC_BLOB || memcmp(in.at + 4, TYPE, 11) != 0) return "it is not an Ed25519 key";
    memcpy(blob, in.at, PUBLIC_BLOB);
    memcpy(pub, blob + PUBLIC_BLOB - PUB, PUB);
    in = inside(&r);
    if (r.bad || r.left != 0) return wrong;
    one = number(&in);
    two = number(&in);
    if (one != two) return wrong;
    expect(&in, TYPE, 11);
    expect(&in, pub, PUB);
    if (number(&in) != SEED + PUB || (p = bytes(&in, SEED + PUB)) == NULL || memcmp(p + SEED, pub, PUB) != 0) return wrong;
    memcpy(work.seed, p, SEED);
    bytes(&in, number(&in));                                    /* the comment */
    if (in.bad || in.left > 255) return wrong;
    for (unsigned i = 1; in.left > 0; i++) if (*bytes(&in, 1) != (uint8_t)i) return wrong;

    /* do the halves belong together? */
    if (wc_ed25519_init(&work.key) != 0
        || wc_ed25519_import_private_only(work.seed, SEED, &work.key) != 0
        || wc_ed25519_make_public(&work.key, mine, PUB) != 0) return "wolfSSL cannot use it";
    wc_ed25519_free(&work.key);
    if (memcmp(mine, pub, PUB) != 0) return wrong;
    return NULL;
}

/* And the other way, into work.text. Returns its length, 0 = error. */
static unsigned format(const uint8_t pub[PUB], uint32_t check)
{
    uint8_t blob[PUBLIC_BLOB];
    struct writer w = { work.blob };
    word32 len = sizeof(work.text) - sizeof(BEGIN) - sizeof(END) - 4;
    char *text = (char *)work.text;
    unsigned private = 4 + 4 + PUBLIC_BLOB + 4 + SEED + PUB + 4, pad = 8 - private % 8;

    if (pad == 8) pad = 0;
    public_blob(blob, pub);
    put(&w, MAGIC, sizeof(MAGIC));
    put_string(&w, "none", 4);
    put_string(&w, "none", 4);
    put_number(&w, 0);
    put_number(&w, 1);
    put_string(&w, blob, PUBLIC_BLOB);
    put_number(&w, private + pad);
    put_number(&w, check);
    put_number(&w, check);
    put(&w, blob, PUBLIC_BLOB);
    put_number(&w, SEED + PUB);
    put(&w, work.seed, SEED);
    put(&w, pub, PUB);
    put_number(&w, 0);                                          /* no comment */
    for (uint8_t i = 1; i <= pad; i++) put(&w, &i, 1);

    strcpy(text, BEGIN "\n");
    if (Base64_Encode(work.blob, (word32)(w.at - work.blob), work.text + strlen(text), &len) != 0) return 0;
    text[sizeof(BEGIN) + len] = '\0';                           /* lines of 64, each with its \n */
    strcat(text, END "\n");
    return strlen(text);
}

/* ---- the key ------------------------------------------------------------- */

/* Give the key in work.seed and pub to SSH, and show it as ssh-keygen -l does */
static bool there(const uint8_t pub[PUB])
{
    uint8_t blob[PUBLIC_BLOB], digest[WC_SHA256_DIGEST_SIZE];
    word32 len = sizeof(fingerprint) - 1;

    if (use != NULL) {
        int n = wc_ed25519_init(&work.key);
        if (n == 0) n = wc_ed25519_import_private_key(work.seed, SEED, pub, PUB, &work.key);
        if (n == 0) n = wc_Ed25519KeyToDer(&work.key, work.der, sizeof(work.der));
        wc_ed25519_free(&work.key);
        if (n <= 0 || !use(work.der, (unsigned)n)) return false;
    }
    public_blob(blob, pub);
    if (wc_Sha256Hash(blob, sizeof(blob), digest) != 0
        || Base64_Encode_NoNl(digest, sizeof(digest), (byte *)fingerprint, &len) != 0) return false;
    while (len > 0 && fingerprint[len - 1] == '=') len--;
    fingerprint[len] = '\0';
    state = K_THERE;
    hostkey_counts();
    return true;
}

static void failed(const char *what, const char *why)
{
    state = K_ERROR;
    printf("TCPIPS: %s %s: %s\n", what, file, why);
}

static void load(void)
{
    uint8_t pub[PUB];
    unsigned len = 0;
    int r = file_read_secret(FILE_KEY, work.text, FILE_SECRET_MAX, &len);
    const char *why = NULL;

    if (r == FILE_NONE) {
        state = K_WAIT;
        return;
    }
    if (r == FILE_DENIED) why = "in use, or not on a FAT drive";
    else if (r == FILE_FULL) why = "it is too long for a key";
    else if (r != FILE_OK) why = file_error(r);
    else why = parse(len, pub);
    if (why == NULL && !there(pub)) why = "wolfSSL error";
    done();
    if (why == NULL) return;
    failed("cannot use the host key", why);
    printf("TCPIPS: it stays as it is. Repair it, or delete it for a new key.\n");
}

void hostkey_start(const char *name, bool (*user)(const uint8_t *der, unsigned len))
{
    use = user;
    file = name;
    load();
    if (state == K_WAIT) printf("TCPIPS: no host key %s yet, it is made when there are random numbers\n", file);
}

void hostkey_poll(void)
{
    uint8_t pub[PUB], again[PUB];
    word32 seed = SEED, half = PUB;
    uint32_t check;
    unsigned len;
    WC_RNG *rng;
    int r;

    if (state != K_WAIT || (rng = random_rng()) == NULL) return;
    /* Somebody can have put one there since */
    load();
    if (state != K_WAIT) return;
    r = wc_ed25519_init(&work.key);
    if (r == 0) r = wc_ed25519_make_key(rng, ED25519_KEY_SIZE, &work.key);
    if (r == 0) r = wc_ed25519_export_private_only(&work.key, work.seed, &seed);
    if (r == 0) r = wc_ed25519_export_public(&work.key, pub, &half);
    if (r == 0) r = wc_RNG_GenerateBlock(rng, (byte *)&check, sizeof(check));
    wc_ed25519_free(&work.key);
    len = r == 0 ? format(pub, check) : 0;
    if (len == 0) failed("cannot make the host key", "wolfSSL error");
    else {
        /* what we write must be what we can read */
        static uint8_t copy[1024];
        r = len <= sizeof(copy) ? FILE_OK : FILE_FULL;
        if (r == FILE_OK) memcpy(copy, work.text, len);
        if (r == FILE_OK && (parse(len, again) != NULL || memcmp(pub, again, PUB) != 0)) r = FILE_ERROR;
        if (r == FILE_OK) r = file_new_secret(FILE_KEY, copy, len);
        for (volatile uint8_t *p = copy; p < copy + sizeof(copy); p++) *p = 0;
        if (r == FILE_OK) {
            printf("TCPIPS: made a new host key\n");
            if (!there(pub)) failed("cannot use the host key", "wolfSSL error");
        } else failed("cannot write the host key", file_error(r));
    }
    done();
}

void hostkey_counts(void)
{
    if (state == K_THERE) printf("TCPIPS: host key 256 SHA256:%s (ED25519) in %s\n", fingerprint, file);
    else printf("TCPIPS: host key: %s\n", state == K_OFF ? "none, no HOSTKEY line" : state == K_WAIT ? "waits for random numbers" : "ERROR, see above");
}
