#include <stdint.h>

uint64_t __udivmoddi4(uint64_t a, uint64_t b, uint64_t *rem) {
    if (b == 0) {
        if (rem) *rem = 0;
        return 0;
    }
    if ((a >> 32) == 0 && (b >> 32) == 0) {
        uint32_t ua = (uint32_t)a;
        uint32_t ub = (uint32_t)b;
        if (rem) *rem = (uint64_t)(ua % ub);
        return (uint64_t)(ua / ub);
    }
    if (a < b) {
        if (rem) *rem = a;
        return 0;
    }
    uint64_t q = 0;
    uint64_t r = 0;
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((a >> i) & 1ULL);
        if (r >= b) {
            r -= b;
            q |= (1ULL << i);
        }
    }
    if (rem) *rem = r;
    return q;
}

uint64_t __udivdi3(uint64_t a, uint64_t b) {
    return __udivmoddi4(a, b, (uint64_t *)0);
}

uint64_t __umoddi3(uint64_t a, uint64_t b) {
    uint64_t rem = 0;
    (void)__udivmoddi4(a, b, &rem);
    return rem;
}

int64_t __divdi3(int64_t a, int64_t b) {
    int neg = 0;
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    if (a < 0) {
        ua = 0ULL - ua;
        neg = !neg;
    }
    if (b < 0) {
        ub = 0ULL - ub;
        neg = !neg;
    }
    uint64_t q = __udivmoddi4(ua, ub, (uint64_t *)0);
    return neg ? (int64_t)(0ULL - q) : (int64_t)q;
}

int64_t __moddi3(int64_t a, int64_t b) {
    int neg = (a < 0);
    uint64_t ua = neg ? (0ULL - (uint64_t)a) : (uint64_t)a;
    uint64_t ub = (b < 0) ? (0ULL - (uint64_t)b) : (uint64_t)b;
    uint64_t rem = 0;
    (void)__udivmoddi4(ua, ub, &rem);
    return neg ? (int64_t)(0ULL - rem) : (int64_t)rem;
}

/* Signed quotient and remainder in one call: gcc 13 emits this for a / and
 * % of the same int64_t operands. */
int64_t __divmoddi4(int64_t a, int64_t b, int64_t *rem) {
    uint64_t ua = (a < 0) ? (0ULL - (uint64_t)a) : (uint64_t)a;
    uint64_t ub = (b < 0) ? (0ULL - (uint64_t)b) : (uint64_t)b;
    uint64_t r = 0;
    uint64_t q = __udivmoddi4(ua, ub, &r);
    if (rem) *rem = (int64_t)((a < 0) ? (0ULL - r) : r);
    return (int64_t)(((a < 0) != (b < 0)) ? (0ULL - q) : q);
}

/* Bit counting. Written without loops or builtins that gcc could turn back
 * into a call to one of these helpers. */
int __popcountsi2(uint32_t x) {
    x -= (x >> 1) & 0x55555555U;
    x = (x & 0x33333333U) + ((x >> 2) & 0x33333333U);
    x = (x + (x >> 4)) & 0x0F0F0F0FU;
    return (int)((x * 0x01010101U) >> 24);
}

int __popcountdi2(uint64_t x) {
    return __popcountsi2((uint32_t)x) + __popcountsi2((uint32_t)(x >> 32));
}

int __ctzdi2(uint64_t x) { /* undefined for 0, as in libgcc */
    uint32_t lo = (uint32_t)x;
    return lo ? __builtin_ctz(lo) : 32 + __builtin_ctz((uint32_t)(x >> 32));
}

int __clzdi2(uint64_t x) { /* undefined for 0, as in libgcc */
    uint32_t hi = (uint32_t)(x >> 32);
    return hi ? __builtin_clz(hi) : 32 + __builtin_clz((uint32_t)x);
}
