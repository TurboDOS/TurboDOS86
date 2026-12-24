/* random.c - random numbers for TCPIPS.386, also on a CPU that has none.
 *
 * They come from wolfSSL's generator (Hash_DRBG with SHA-256, NIST SP 800-90A).
 * It is only as good as what it starts from, and that is what this file collects,
 * in a pool that is one SHA-256 hash of everything:
 *
 *   events    The time stamp counter when a frame comes, when the disk answers
 *             and when a key is seen. Until there is enough, we read the disk only
 *             for that.
 *   seed      What the last run left in a file. It is replaced, and the new one
 *             read back from the disk, before anything of the old one is used, so
 *             no two runs start from the same seed, also after a crash. If it
 *             cannot be replaced it counts for nothing.
 *   hardware  RDSEED and RDRAND, if the CPU has them.
 *
 * Each has a credit, in bits. The generator starts at NEED bits, of which at least
 * NEED_EVENTS are events of this run: neither the CPU nor the file is ever enough
 * alone. The first could be bad without a sign, and the second could be an old one
 * all the same: on a disk that forgets its writes when the machine stops (a VM's
 * snapshot, a copied image) every run finds the same seed, and we cannot see that.
 *
 * EVENTS_PER_BIT is a decision and not a measurement of this machine. README.md
 * says what was measured and what is assumed.
 */
#include <stdio.h>
#include <string.h>

#include "cpu.h"
#include "files.h"
#include "random.h"
#include "tdos386.h"
#include "test.h"
#include "lwip/sys.h"

#include <wolfssl/wolfcrypt/error-crypt.h>
#include <wolfssl/wolfcrypt/hash.h>
#include <wolfssl/wolfcrypt/sha256.h>

#define NEED            256         /* bits before the generator starts */
#define NEED_EVENTS     64          /* of these from events of this run */
#define NEED_AGAIN      128         /* bits from events before it gets new material */
#define SEED_CREDIT     192
#define HARDWARE_CREDIT 192
#define EVENTS_PER_BIT  4           /* so many good events count for one bit */
#define JITTER          64          /* an event is good if its time is off by this many cycles */
#define BAD_ROW         32          /* so many bad ones in a row: the source is broken */
#define CARD_MS         20          /* one frame in this time counts, the others are only mixed in */

#define AGAIN_MS        (10 * 60 * 1000u)   /* new material for the generator */
#define FILE_MS         (60 * 60 * 1000u)   /* and a new seed file */
#define SLOW_MS         250                 /* between disk reads for new material */

/* ---- the pool ------------------------------------------------------------ */

static wc_Sha256 pool;
/* Every event is in this one too. It gives a little new material at any time, with no
 * claim of how much, and the bits that the first pool collects stay there: that one
 * is for the day when somebody knows what the generator holds. */
static wc_Sha256 quick;
static WC_RNG rng;
static bool ready, broken;          /* broken: wolfSSL has returned an error. For good. */

/* The compiler may drop a memset of something that is not used again */
static void wipe(void *p, unsigned n)
{
    volatile unsigned char *c = p;
    while (n--) *c++ = 0;
}

static void check(int error)
{
    if (error == 0 || broken) return;
    broken = true;
    ready = false;
    printf("TCPIPS: NO RANDOM NUMBERS: wolfSSL error %d\n", error);
}

static void mix(const void *data, unsigned len)
{
    check(wc_Sha256Update(&pool, data, len));
}

/* out = SHA-256 of a word that says what it is for, a number and a digest */
static void derive(const char what[4], uint32_t number, const uint8_t digest[32], uint8_t out[32])
{
    wc_Sha256 h;

    check(wc_InitSha256(&h));
    check(wc_Sha256Update(&h, (const byte *)what, 4));
    check(wc_Sha256Update(&h, (const byte *)&number, 4));
    check(wc_Sha256Update(&h, digest, 32));
    check(wc_Sha256Final(&h, out));
    wc_Sha256Free(&h);
}

/* Take len bytes out. The pool goes on from another hash of the same digest, so
 * what was taken says nothing of what comes, and the pool nothing of what was. */
static void take(const char what[4], uint8_t *out, unsigned len)
{
    uint8_t digest[32], part[32];

    check(wc_Sha256Final(&pool, digest));               /* and starts a new hash */
    derive("next", 0, digest, part);
    mix(part, sizeof(part));
    for (uint32_t i = 0; len > 0; i++) {
        unsigned n = len < sizeof(part) ? len : sizeof(part);
        derive(what, i, digest, part);
        memcpy(out, part, n);
        out += n;
        len -= n;
    }
    wipe(digest, sizeof(digest));
    wipe(part, sizeof(part));
}

/* ---- events -------------------------------------------------------------- */

static struct source {
    const char *name;
    uint64_t last, delta, delta2;
    unsigned seen, good;            /* good: since the last use of the pool */
    unsigned bad;                   /* in a row */
    unsigned broken;                /* how often it was struck off */
    u32_t counted;
} sources[EVENTS] = { { .name = "frames" }, { .name = "disk" }, { .name = "keys" } };

static uint64_t apart(uint64_t a, uint64_t b) { return a > b ? a - b : b - a; }

void random_event(int kind)
{
    struct source *s = &sources[kind];
    uint64_t t = cpu_tsc(), delta = apart(t, s->last), delta2 = apart(delta, s->delta), delta3 = apart(delta2, s->delta2);
    struct { uint64_t t; uint32_t kind, n; } what = { t, (uint32_t)kind, ++s->seen };

    TEST_EVENT(kind, t);
    mix(&what, sizeof(what));
    check(wc_Sha256Update(&quick, (const byte *)&what, sizeof(what)));
    s->last = t;
    s->delta = delta;
    s->delta2 = delta2;
    /* We look for a key ten times a second: when we see it says little about when
     * it was pressed. And a burst of frames is one event, or anyone in the network
     * could fill the pool in a moment with times that they know well. */
    if (kind == EVENT_KEY || s->seen < 4) return;
    if (kind == EVENT_CARD) {
        if (sys_now() - s->counted < CARD_MS) return;
        s->counted = sys_now();
    }
    /* A time that could be guessed from those before it is worth nothing */
    if (delta < JITTER || delta2 < JITTER || delta3 < JITTER) {
        if (++s->bad == BAD_ROW) {
            s->good = 0;
            s->broken++;
        }
        return;
    }
    s->bad = 0;
    s->good++;
}

static unsigned event_bits(void)
{
    unsigned good = 0;
    for (int i = 0; i < EVENTS; i++) good += sources[i].good;
    return good / EVENTS_PER_BIT;
}

/* Something that the disk must answer: a directory and a file, so two sectors, and
 * the driver keeps only one. The current directory is not touched. */
static const char *reread;

static bool disk_event(void)
{
    char buf[128];
    FILE *f = fopen(reread, "r");

    if (f == NULL) return false;
    fgets(buf, sizeof(buf), f);
    fclose(f);
    random_event(EVENT_DISK);
    return true;
}

/* ---- the CPU's own ------------------------------------------------------- */

static bool hardware_bad;
static unsigned hardware_bits;

/* Mix in 32 bytes of each. Values that no working one gives strike them off for
 * good: AMD CPUs exist whose RDRAND says that all is well and returns ones. */
static void hardware(void)
{
    static uint32_t last;
    uint32_t v[16];
    unsigned n = 0;

    for (int i = 0; i < 16 && !hardware_bad; i++) {
        if (i < 8 ? !cpu.rdseed || !cpu_rdseed(&v[n]) : !cpu.rdrand || !cpu_rdrand(&v[n])) continue;
        if (v[n] == 0 || v[n] == 0xFFFFFFFFu || v[n] == last) hardware_bad = true;
        last = v[n++];
    }
    mix(v, n * 4);
    wipe(v, sizeof(v));
    hardware_bits = !hardware_bad && n >= 8 ? HARDWARE_CREDIT : 0;
}

/* ---- the seed file -------------------------------------------------------- */

/* One record, and so in one sector of the disk */
struct seed {
    char magic[12];
    uint32_t number;                /* how often it was written */
    uint8_t seed[64];
    uint8_t zero[16];
    uint8_t sha256[32];
};
_Static_assert(sizeof(struct seed) == FILE_REC, "the seed file is one record");
static const char magic[12] = "TCPIPS-SEED";

static bool seed_file;              /* there is one in the config file */
static unsigned seed_bits, seed_number;
static bool seed_failed;            /* the last write */

static void seed_digest(const struct seed *s, uint8_t out[32])
{
    check(wc_Sha256Hash((const byte *)s, sizeof(*s) - sizeof(s->sha256), out));
}

/* What is in the file? NONE also if it is empty. EXISTS: something that is no seed. A
 * wrong name in the config file must not cost anyone a file, so we never write to it. */
static int look_at_seed(struct seed *s, unsigned *len)
{
    int r;

    memset(s, 0, sizeof(*s));
    r = file_read_secret(FILE_SEED, (uint8_t *)s, sizeof(*s), len);
    if (r == FILE_OK && *len == 0) return FILE_NONE;
    if (r == FILE_FULL || (r == FILE_OK && memcmp(s->magic, magic, sizeof(magic)) != 0)) return FILE_EXISTS;
    return r;
}

static const char *seed_error(int r)
{
    return r == FILE_EXISTS ? "that file is not a seed, delete it or name another one"
         : r == FILE_DENIED ? "in use, or not on a FAT drive" : file_error(r);
}

/* Leave a new seed for the next run */
static bool write_seed(void)
{
    struct seed s;
    unsigned len;
    int r = look_at_seed(&s, &len);

    if (r != FILE_OK && r != FILE_NONE) {
        printf("TCPIPS: cannot write the seed file: %s\n", seed_error(r));
        wipe(&s, sizeof(s));
        seed_failed = true;
        return false;
    }
    memset(&s, 0, sizeof(s));
    memcpy(s.magic, magic, sizeof(magic));
    s.number = ++seed_number;
    take("file", s.seed, sizeof(s.seed));
    seed_digest(&s, s.sha256);
    r = broken ? FILE_ERROR : file_put_secret(FILE_SEED, (const uint8_t *)&s);
    wipe(&s, sizeof(s));
    if (r != FILE_OK) printf("TCPIPS: cannot write the seed file: %s\n", seed_error(r));
    seed_failed = r != FILE_OK;
    return r == FILE_OK;
}

static void read_seed(void)
{
    struct seed s;
    uint8_t digest[32];
    unsigned len;
    int r = look_at_seed(&s, &len);

    if (r != FILE_OK) {
        printf("TCPIPS: no seed file: %s\n", seed_error(r));
        wipe(&s, sizeof(s));
        return;
    }
    seed_digest(&s, digest);
    if (len != sizeof(s) || memcmp(digest, s.sha256, 32) != 0) {
        printf("TCPIPS: the seed file is damaged and does not count\n");
        mix(&s, len);
    } else {
        /* The new one is made from the old one and from what the pool has now. It
         * must be on the disk before the generator gets anything of the old one. */
        seed_number = s.number;
        mix(&s, sizeof(s));
        if (write_seed()) seed_bits = SEED_CREDIT;
        else printf("TCPIPS: so the old seed does not count\n");
        TEST_POINT("seed");
        /* Who can read the file can try all that the few events until now can be,
         * so they are used up */
        for (int i = 0; i < EVENTS; i++) sources[i].good = 0;
        mix(&s, sizeof(s));
    }
    wipe(&s, sizeof(s));
}

/* ---- the generator --------------------------------------------------------- */

static u32_t started, refreshed, filed, looked, ready_ms;
static unsigned refreshes;

/* wolfSSL asks for its seed here: at the start, and if we never gave it new
 * material, after a million requests. Then there may be too little.
 * wolfSSH has a generator for each connection. Those start from ours. */
static bool may_take, lending;

static int give(OS_Seed *os, byte *out, word32 len)
{
    (void)os;
    if (ready && !broken && !lending) {
        int r;
        lending = true;
        r = wc_RNG_GenerateBlock(&rng, out, len);
        lending = false;
        return r;
    }
    if (!may_take || broken) return RNG_FAILURE_E;
    take("rng.", out, len);
    return broken ? RNG_FAILURE_E : 0;
}

/* The credit is used up, whatever it was used for */
static void used(void)
{
    for (int i = 0; i < EVENTS; i++) sources[i].good = 0;
    seed_bits = hardware_bits = 0;
}

void random_start(bool seed, const unsigned char mac[6], const char *config)
{
    tdos_time_t date = {0};

    seed_file = seed;
    reread = config;
    started = looked = sys_now();
    check(wc_InitSha256(&pool));
    check(wc_InitSha256(&quick));
    /* Not random, but it makes this machine and this start another one */
    mix("TCPIPS.386 pool 1", 17);
    mix(mac, 6);
    tdos_bdos(BDOS_T_GET, (uint32_t)&date);
    mix(&date, sizeof(date));
    mix(&started, sizeof(started));
    hardware();
    for (int i = 0; i < 8; i++) disk_event();
    if (seed_file) read_seed();
}

static void first(void)
{
    unsigned events = event_bits(), have = events + seed_bits + hardware_bits;

    if (events < NEED_EVENTS || have < NEED) return;
    may_take = true;
    check(wc_SetSeed_Cb(give));
    check(wc_InitRng(&rng));
    may_take = false;
    if (broken) return;
    ready = true;
    refreshed = filed = sys_now();
    ready_ms = refreshed - started;
    printf("TCPIPS: random numbers ready after %u ms: events %u bits, seed file %u, CPU %u\n",
           (unsigned)ready_ms, events, seed_bits, hardware_bits);
    used();
    if (seed_file) write_seed();                /* there was none, or it is from the start */
}

static void again(void)
{
    uint8_t material[64];

    hardware();
    take("more", material, sizeof(material));
    check(wc_RNG_DRBG_Reseed(&rng, material, sizeof(material)));
    wipe(material, sizeof(material));
    used();
    refreshes++;
    refreshed = sys_now();
    if (seed_file && refreshed - filed >= FILE_MS) {
        write_seed();
        filed = refreshed;
    }
}

bool random_poll(void)
{
    u32_t now = sys_now();
    static bool slow;                           /* the disk gives nothing, so wait for frames */

    if (broken) return false;
    if (ready) {
        if (TEST_WANTS_EVENTS) { disk_event(); return true; }
        if (now - refreshed < AGAIN_MS) return false;
        if (event_bits() >= NEED_AGAIN) { again(); return false; }
        if (now - looked < SLOW_MS) return false;
    } else {
        first();
        if (ready) return false;
        if (slow && now - looked < SLOW_MS) return false;
    }
    slow = !disk_event() || sources[EVENT_DISK].broken > 0;
    looked = now;
    return !ready && !slow;
}

WC_RNG *random_rng(void)
{
    return ready && !broken ? &rng : NULL;
}

bool random_fresh(WC_RNG *other)
{
    uint8_t digest[32], material[64];
    uint32_t v[8] = {0};
    int r;

    if (!ready || broken) return false;
    wc_SetSeed_Cb(give);                        /* wolfSSH_Init() sets another one */
    for (int i = 0; i < 8 && cpu.rdrand && !hardware_bad; i++) cpu_rdrand(&v[i]);
    check(wc_Sha256Update(&quick, (const byte *)v, sizeof(v)));
    check(wc_Sha256Final(&quick, digest));      /* and starts a new hash */
    check(wc_Sha256Update(&quick, digest, sizeof(digest)));
    derive("soon", 0, digest, material);
    derive("soon", 1, digest, material + 32);
    check(wc_RNG_DRBG_Reseed(&rng, material, sizeof(material)));
    r = 0;
    if (other != NULL && !broken) {
        r = wc_RNG_GenerateBlock(&rng, material, sizeof(material));
        if (r == 0) r = wc_RNG_DRBG_Reseed(other, material, sizeof(material));
    }
    wipe(v, sizeof(v));
    wipe(digest, sizeof(digest));
    wipe(material, sizeof(material));
    return r == 0 && !broken;
}

void random_counts(void)
{
#ifdef TCPIPS_TEST
    printf(TEST_BANNER "\n");
#endif
    printf("TCPIPS: CPU %s family %u model %u, RDSEED %s, RDRAND %s%s\n", cpu.vendor, cpu.family, cpu.model,
           cpu.rdseed ? "yes" : "no", cpu.rdrand ? "yes" : "no", hardware_bad ? ", BAD VALUES, not used" : "");
    if (broken) printf("TCPIPS: random numbers BROKEN\n");
    else if (ready) printf("TCPIPS: random numbers ready after %u ms, refreshed %u times\n", (unsigned)ready_ms, refreshes);
    else printf("TCPIPS: random numbers NOT READY: events %u of %u bits, all %u of %u\n",
                event_bits(), NEED_EVENTS, event_bits() + seed_bits + hardware_bits, NEED);
    printf("TCPIPS: events:");
    for (int i = 0; i < EVENTS; i++) {
        const struct source *s = &sources[i];
        printf("%s %s %u", i ? "," : "", s->name, s->seen);
        if (s->broken) printf(" (struck off %u times)", s->broken);
    }
    printf("; seed file %s\n", !seed_file ? "none" : seed_failed ? "NOT WRITTEN" : seed_number ? "written" : "not yet");
}

void random_stop(void)
{
    if (ready && seed_file) write_seed();
    if (ready) wc_FreeRng(&rng);
    ready = false;
    wc_Sha256Free(&pool);
    wipe(&pool, sizeof(pool));
    wc_Sha256Free(&quick);
    wipe(&quick, sizeof(quick));
}
