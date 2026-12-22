#ifndef _STDLIB_H
#define _STDLIB_H

#include <stddef.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     32767

void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void *realloc(void *ptr, size_t size);
void  free(void *ptr);

int                atoi(const char *nptr);
long               atol(const char *nptr);
long long          atoll(const char *nptr);
long               strtol(const char *nptr, char **endptr, int base);
unsigned long      strtoul(const char *nptr, char **endptr, int base);
long long          strtoll(const char *nptr, char **endptr, int base);
unsigned long long strtoull(const char *nptr, char **endptr, int base);

int       abs(int j);
long      labs(long j);
long long llabs(long long j);

void  qsort(void *base, size_t nmemb, size_t size,
            int (*compar)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *));

void  exit(int status) __attribute__((noreturn));
void  _exit(int status) __attribute__((noreturn));
void  abort(void) __attribute__((noreturn));
char *getenv(const char *name);

#endif /* _STDLIB_H */
