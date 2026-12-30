#pragma once

#include <stdarg.h>
#include <stddef.h>

/** A growable string. Always ends with '\0' once something is added. */
typedef struct buf {
    char *s;
    size_t len;
    size_t cap;
} buf;

/** Adds n bytes, turning "\r\n" into "\n". */
void buf_add(buf *b, const char *s, size_t n);

void buf_str(buf *b, const char *s);

void buf_free(buf *b);

/** Like sprintf, but returns a new string. */
[[gnu::format(printf, 1, 2)]]
char *format(const char *fmt, ...);

[[gnu::format(printf, 1, 0)]]
char *vformat(const char *fmt, va_list args);
