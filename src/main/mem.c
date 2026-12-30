#include "mem.h"

#include <stdckdint.h>
#include <stdio.h>
#include <stdlib.h>

void *mem_resize(void *p, size_t count, size_t size) {
    size_t bytes;
    void *q = ckd_mul(&bytes, count, size) ? NULL : realloc(p, bytes ? bytes : 1);
    if (!q) {
        fputs("chgen: out of memory\n", stderr);
        exit(2);
    }
    return q;
}

void *mem_grow(void *p, size_t count, size_t *cap, size_t size) {
    if (count < *cap) return p;
    *cap = *cap ? *cap * 2 : 16;
    return mem_resize(p, *cap, size);
}
