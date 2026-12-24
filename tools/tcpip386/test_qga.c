/* test_qga.c - tests of qga.c, "make test-qga". It runs here, not on TurboDOS. Python
 * checks in pcsmp/tests/smptest.py that the answers are JSON; here it is that nothing
 * the host sends can do harm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qga.h"

#define GENERIC "{\"error\":{\"class\":\"GenericError\""

static struct qga q = { { 0x52, 0x54, 0, 0xAB, 0xCD, 0xEF }, "192.168.0.36", 24, QGA_STAY, 0, 0 };
static int failed;

/* line at the end of its own memory, so that a read behind it is noticed */
static const char *ask(const char *line)
{
    static char out[QGA_ANSWER + 1];
    char *copy = strdup(line);
    unsigned n = qga_request(&q, copy, out);
    free(copy);
    if (n >= QGA_ANSWER || (n != 0 && (out[n - 1] != '\n' || strlen(out) != n))) { printf("wrong length %u for %s\n", n, line); failed++; }
    out[n] = '\0';
    return out;
}

static void is(const char *line, const char *want)
{
    const char *got = ask(line);
    if (strncmp(got, want, strlen(want)) == 0 && (*want || !*got)) return;
    printf("%s\n  gives %s  not  %s\n", line, got, want);
    failed++;
}

static void ends(const char *line, int want)
{
    q.then = QGA_STAY;
    if (*ask(line) != '\0' || q.then != want) { printf("%s: %d, not %d\n", line, q.then, want); failed++; }
    q.then = QGA_STAY;
}

int main(void)
{
    static const char *const seed[] = {
        "{\"execute\":\"guest-sync-delimited\",\"arguments\":{\"id\":1234567890123}}",
        "{\"execute\":\"guest-shutdown\",\"arguments\":{\"mode\":\"powerdown\",\"x\":[1,2.5e3,{\"a\":null}]}}",
        "{ \"arguments\" : { \"id\" : -5 } , \"execute\" : \"\\u0067uest-sync\" }",
        "{\"execute\":\"guest-info\",\"arguments\":null,\"id\":[true,false,\"\\n\\\"\"]}",
    };
    static const char odd[] = "{}[]\",:\\u0-.eE \x01\xFFntf";
    static char big[QGA_LINE];

    is("", "");
    is("  \r", "");
    is("{\"execute\":\"guest-ping\"}\r", "{\"return\":{}}\n");
    is("{\"execute\":\"guest-ping\",\"arguments\":null}", "{\"return\":{}}\n");
    is("{\"arguments\":{},\"execute\":\"guest-ping\"}", "{\"return\":{}}\n");
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"id\":9223372036854775807}}", "{\"return\":9223372036854775807}\n");
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"id\":-9223372036854775808}}", "{\"return\":-9223372036854775808}\n");
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"a\":{\"id\":1},\"id\":2}}", "{\"return\":2}\n");
    is(seed[0], "\xFF{\"return\":1234567890123}\n");
    is(seed[2], "{\"return\":-5}\n");
    is("{\"execute\":\"guest-sync\"}", GENERIC);
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"id\":\"1\"}}", GENERIC);
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"id\":1.5}}", GENERIC);
    is("{\"execute\":\"guest-sync\",\"arguments\":{\"id\":111111111111111111111}}", GENERIC);
    is("{\"execute\":\"guest-sync-delimited\"}", GENERIC);
    is("{\"execute\":\"guest-ping\",\"arguments\":[]}", GENERIC);
    is("{\"execute\":\"guest-ping\",\"arguments\":3}", GENERIC);
    is("{\"execute\":7}", GENERIC);
    is("{}", GENERIC);
    is("[]", GENERIC);
    is("\"guest-ping\"", GENERIC);
    is("guest-ping", GENERIC);
    is("{\"execute\":\"guest-ping\"", GENERIC);
    is("{\"execute\":\"guest-ping\"} x", GENERIC);
    is("{\"execute\":\"guest-ping\",}", GENERIC);
    is("{\"execute\":\"guest-ping\\\"}", GENERIC);
    is("{\"execute\":\"guest-ping\\u12\"}", GENERIC);
    is("{\"execute\":\"guest-exec\"}", "{\"error\":{\"class\":\"CommandNotFound\"");
    is("{\"execute\":\"guest-ping\\u0000\"}", "{\"error\":{\"class\":\"CommandNotFound\"");
    is("{\"execute\":\"\"}", "{\"error\":{\"class\":\"CommandNotFound\"");
    is("{\"execute\":\"guest-network-get-interfaces\"}",
       "{\"return\":[{\"name\":\"eth0\",\"hardware-address\":\"52:54:00:ab:cd:ef\",\"ip-addresses\":"
       "[{\"ip-address-type\":\"ipv4\",\"ip-address\":\"192.168.0.36\",\"prefix\":24}]}]}\n");
    if (strstr(ask("{\"execute\":\"guest-info\"}"), "\"success-response\":false}]}}\n") == NULL) { printf("guest-info does not fit\n"); failed++; }
    if (q.then != QGA_STAY) { printf("something ended the machine\n"); failed++; }
    ends("{\"execute\":\"guest-shutdown\"}", QGA_POWER_OFF);
    ends(seed[1], QGA_POWER_OFF);
    ends("{\"execute\":\"guest-shutdown\",\"arguments\":{\"mode\":\"halt\"}}", QGA_POWER_OFF);
    ends("{\"execute\":\"guest-shutdown\",\"arguments\":{\"mode\":\"reboot\"}}", QGA_RESTART);
    is("{\"execute\":\"guest-shutdown\",\"arguments\":{\"mode\":\"off\"}}", GENERIC);
    is("{\"execute\":\"guest-shutdown\",\"arguments\":{\"mode\":1}}", GENERIC);
    if (q.then != QGA_STAY) { printf("a wrong mode ended the machine\n"); failed++; }

    memset(big, '[', sizeof(big) - 1);
    is(big, GENERIC);
    memset(big, '"', 1); memset(big + 1, 'a', sizeof(big) - 2);
    is(big, GENERIC);
    memcpy(big, "{\"execute\":\"", 12); memcpy(big + sizeof(big) - 3, "\"}", 3);
    is(big, "{\"error\":{\"class\":\"CommandNotFound\"");

    srand(1);
    for (long i = 0; i < 1000000; i++) {
        char s[200];
        strcpy(s, seed[rand() % 4]);
        for (int k = rand() % 4; k >= 0; k--) {
            size_t n = strlen(s), at = n ? (size_t)rand() % n : 0;
            switch (rand() % 4) {
            case 0: s[at] = odd[(size_t)rand() % (sizeof(odd) - 1)]; break;
            case 1: s[at] = '\0'; break;
            case 2: if (n) memmove(s + at, s + at + 1, n - at); break;
            default: if (n < 150) { memmove(s + at + 1, s + at, n - at + 1); s[at] = odd[(size_t)rand() % (sizeof(odd) - 1)]; }
            }
        }
        ask(s);
    }
    printf("guest agent requests: %s\n", failed ? "FAILED" : "good, also a million damaged ones");
    return failed != 0;
}
