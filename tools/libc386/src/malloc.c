#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>

/* 96 KB stack headroom below initial ESP (0x001FFFF0) */
#define HEAP_LIMIT 0x001E8000U

extern unsigned char _end[];

typedef struct block_hdr {
    uint32_t size;
    uint32_t free;
    struct block_hdr *next;
    struct block_hdr *prev;
} block_hdr_t;

static block_hdr_t *g_heap_head = NULL;
static uintptr_t    g_heap_start = 0;

static void heap_init(void) {
    uintptr_t start = ((uintptr_t)_end + 15U) & ~(uintptr_t)15U;
    g_heap_start = start;
    if (start + sizeof(block_hdr_t) + 16U <= HEAP_LIMIT) {
        block_hdr_t *b = (block_hdr_t *)start;
        b->size = (uint32_t)(HEAP_LIMIT - start - sizeof(block_hdr_t));
        b->free = 1U;
        b->next = NULL;
        b->prev = NULL;
        g_heap_head = b;
    }
}

static void split_block(block_hdr_t *b, uint32_t req) {
    if (b->size >= req + sizeof(block_hdr_t) + 16U) {
        block_hdr_t *nb = (block_hdr_t *)((uint8_t *)(b + 1) + req);
        nb->size = b->size - req - sizeof(block_hdr_t);
        nb->free = 1U;
        nb->prev = b;
        nb->next = b->next;
        if (b->next) {
            b->next->prev = nb;
        }
        b->next = nb;
        b->size = req;
    }
}

static block_hdr_t *coalesce(block_hdr_t *b) {
    if (b->next && b->next->free) {
        block_hdr_t *nx = b->next;
        b->size += (uint32_t)sizeof(block_hdr_t) + nx->size;
        b->next = nx->next;
        if (b->next) {
            b->next->prev = b;
        }
    }
    if (b->prev && b->prev->free) {
        block_hdr_t *pr = b->prev;
        pr->size += (uint32_t)sizeof(block_hdr_t) + b->size;
        pr->next = b->next;
        if (b->next) {
            b->next->prev = pr;
        }
        b = pr;
    }
    return b;
}

void *malloc(size_t size) {
    if (!g_heap_head && g_heap_start == 0) {
        heap_init();
    }
    if (!g_heap_head) {
        errno = ENOMEM;
        return NULL;
    }
    if (size == 0) {
        size = 1;
    }
    if (size > HEAP_LIMIT - sizeof(block_hdr_t)) {
        errno = ENOMEM;
        return NULL;
    }
    uint32_t req = ((uint32_t)size + 15U) & ~15U;

    for (block_hdr_t *b = g_heap_head; b != NULL; b = b->next) {
        if (b->free && b->size >= req) {
            split_block(b, req);
            b->free = 0U;
            return (void *)(b + 1);
        }
    }
    errno = ENOMEM;
    return NULL;
}

void free(void *ptr) {
    if (!ptr) return;
    uintptr_t p = (uintptr_t)ptr;
    if (p < g_heap_start + sizeof(block_hdr_t) || p >= HEAP_LIMIT) {
        return;
    }
    block_hdr_t *b = ((block_hdr_t *)ptr) - 1;
    if (b->free) return;
    b->free = 1U;
    (void)coalesce(b);
}

void *calloc(size_t nmemb, size_t size) {
    if (nmemb != 0 && size > SIZE_MAX / nmemb) {
        errno = ENOMEM;
        return NULL;
    }
    size_t total = nmemb * size;
    void *ptr = malloc(total);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void *realloc(void *ptr, size_t size) {
    if (!ptr) {
        return malloc(size);
    }
    if (size == 0) {
        free(ptr);
        return NULL;
    }
    if (size > HEAP_LIMIT - sizeof(block_hdr_t)) {
        errno = ENOMEM;
        return NULL;
    }
    uint32_t req = ((uint32_t)size + 15U) & ~15U;
    block_hdr_t *b = ((block_hdr_t *)ptr) - 1;

    if (b->size >= req) {
        split_block(b, req);
        if (b->next && b->next->free) {
            (void)coalesce(b->next);
        }
        return ptr;
    }

    if (b->next && b->next->free &&
        b->size + (uint32_t)sizeof(block_hdr_t) + b->next->size >= req) {
        block_hdr_t *nx = b->next;
        b->size += (uint32_t)sizeof(block_hdr_t) + nx->size;
        b->next = nx->next;
        if (b->next) {
            b->next->prev = b;
        }
        split_block(b, req);
        return ptr;
    }

    void *new_ptr = malloc(size);
    if (!new_ptr) {
        return NULL;
    }
    size_t copy_len = (size < b->size) ? size : (size_t)b->size;
    memcpy(new_ptr, ptr, copy_len);
    free(ptr);
    return new_ptr;
}
