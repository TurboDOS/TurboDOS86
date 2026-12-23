/* Included before everything else in wolftest.c and wolfSSL's test.c, see the Makefile */
#include <wolfssl/wolfcrypt/settings.h>
#include <wolfssl/wolfcrypt/random.h>
int wolftest_seed(OS_Seed *os, byte *out, word32 len);
