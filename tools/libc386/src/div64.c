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
