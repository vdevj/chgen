#include "buf.h"

#include "mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void push(buf *b, char c) {
    b->s = mem_grow(b->s, b->len + 1, &b->cap, 1);
    b->s[b->len++] = c;
    b->s[b->len] = '\0';
}

void buf_add(buf *b, const char *s, size_t n) {
    if (!b->s) {
        b->s = mem_grow(b->s, 0, &b->cap, 1);
        b->s[0] = '\0';
    }
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\r' && i + 1 < n && s[i + 1] == '\n') continue;
        push(b, s[i]);
    }
}

void buf_str(buf *b, const char *s) { buf_add(b, s, strlen(s)); }

void buf_free(buf *b) {
    free(b->s);
    *b = (buf){0};
}

char *vformat(const char *fmt, va_list args) {
    va_list again;
    va_copy(again, args);
    int n = vsnprintf(NULL, 0, fmt, args);
    size_t size = n < 0 ? 1 : (size_t)n + 1;
    char *s = mem_resize(NULL, size, 1);
    s[0] = '\0';
    vsnprintf(s, size, fmt, again);
    va_end(again);
    return s;
}

char *format(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char *s = vformat(fmt, args);
    va_end(args);
    return s;
}
