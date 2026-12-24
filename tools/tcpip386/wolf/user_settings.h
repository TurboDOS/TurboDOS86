/* wolfSSL and wolfSSH options for TCPIPS.386. Only what it uses: SHA-256, SHA-512,
 * Ed25519, Curve25519, AES-128 (GCM and CTR), HMAC, base64, the format of a private key
 * (ASN.1) and the random generator (Hash_DRBG with SHA-256, NIST SP 800-90A).
 * And only C: no instructions that a Pentium lacks. */
#ifndef USER_SETTINGS_H
#define USER_SETTINGS_H

#include <stddef.h>

#define WOLFCRYPT_ONLY
#define SINGLE_THREADED
#define WOLFSSL_NO_ATOMICS
#define SIZEOF_LONG             4
#define SIZEOF_LONG_LONG        8

/* libc386 has no time, no signals and only some of the files */
#define NO_FILESYSTEM
#define NO_WRITEV
#define WOLFSSL_USER_IO
#define NO_ASN_TIME
#define WOLFSSL_NO_FLOAT_FMT
#define NO_MAIN_DRIVER
#define NO_ERROR_STRINGS

#define NO_RSA
#define NO_DH
#define NO_DSA
#define NO_RC4
#define NO_MD4
#define NO_MD5
#define NO_SHA
#define NO_DES3
#define NO_PSK
#define NO_PWDBASED
#define NO_OLD_TLS
#define NO_PKCS7
#define NO_PKCS12

#define WOLFSSL_SHA512
#define HAVE_ED25519
#define WOLFSSL_ED25519_STREAMING_VERIFY    /* wolfSSH asks for it */
#define HAVE_CURVE25519
#define WOLFSSL_BASE64_ENCODE
#define NO_AES_CBC
#define NO_AES_192
#define NO_AES_256
#define HAVE_AESGCM
#define GCM_TABLE_4BIT
#define WOLFSSL_AES_COUNTER
#define WOLFSSL_AES_DIRECT
#define WOLFSSL_SP_MATH_ALL             /* the headers want a big number library */
#define WOLFSSL_SP_SMALL_STACK
#define SP_INT_BITS             256
#define WOLFSSL_SMALL_STACK             /* the stack has 96 KB */

/* wolfSSH: a server without anything that ssh.c does not offer. No SHA-1, no CBC, no
 * Diffie-Hellman over primes, RSA or ECDSA */
#define WOLFSSL_WOLFSSH
#define WOLFSSH_USER_IO
#define NO_WOLFSSH_CLIENT
#define WOLFSSH_NO_AES_CBC
#define WOLFSSH_NO_TIMESTAMP
#define DEFAULT_WINDOW_SZ       4096
#define DEFAULT_MAX_PACKET_SZ   4096

/* The generator, which can only take what random.c gives it */
#define HAVE_HASHDRBG
#define WC_RNG_SEED_CB

char *strtok_r(char *s, const char *delim, char **save);    /* see ssh.c */

#endif
