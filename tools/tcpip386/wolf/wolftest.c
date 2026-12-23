/* wolftest.c - WOLFTEST.386: wolfSSL's own tests of the parts that TCPIPS.386 uses,
 * with the same objects. Only for pcsmp/tests/smptest.py. */
#include <stdio.h>

#include <wolfssl/wolfcrypt/settings.h>
#include <wolfssl/wolfcrypt/random.h>
#include <wolfcrypt/test/test.h>
#include "wolftest.h"

wc_test_ret_t base64_test(void);
wc_test_ret_t sha256_test(void);
wc_test_ret_t sha512_test(void);
wc_test_ret_t random_test(void);
wc_test_ret_t ed25519_test(void);
wc_test_ret_t curve25519_test(void);
wc_test_ret_t hmac_sha256_test(void);
wc_test_ret_t sshkdf_test(void);
wc_test_ret_t aes_test(void);
wc_test_ret_t aes_ctr_test(void);
wc_test_ret_t aesgcm_test(void);

/* Not random at all, and it need not be: the tests only want some bytes. The Makefile
 * tells test.c about it, which goes back to it after tests with a bad one. See wolftest.h. */
int wolftest_seed(OS_Seed *os, byte *out, word32 len)
{
    static word32 x = 12345;
    (void)os;
    while (len--) { x = x * 1103515245u + 12345u; *out++ = (byte)(x >> 16); }
    return 0;
}

int main(void)
{
    static const struct { const char *name; wc_test_ret_t (*test)(void); } tests[] = {
        { "base64", base64_test }, { "SHA-256", sha256_test }, { "SHA-512", sha512_test },
        { "random", random_test }, { "Ed25519", ed25519_test }, { "Curve25519", curve25519_test },
        { "HMAC", hmac_sha256_test }, { "SSH-KDF", sshkdf_test },
        { "AES", aes_test }, { "AES-CTR", aes_ctr_test }, { "AES-GCM", aesgcm_test }
    };
    int bad = 0;

    wc_SetSeed_Cb(wolftest_seed);
    for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        int r = (int)tests[i].test();
        printf("WOLFTEST %s %s %d\n", r == 0 ? "ok  " : "FAIL", tests[i].name, r);
        bad += r != 0;
    }
    printf("WOLFTEST: %d failed\n", bad);
    return bad != 0;
}
