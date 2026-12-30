#include "problems.h"

#include "buf.h"
#include "lex.h"
#include "mem.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static char *add_prefixes(char *message) {
    static const char *const markers[] = {"PUB", "PKG", "PVT", "OPQ"};
    buf out = {0};
    for (const char *s = message; *s;) {
        size_t n = 0;
        while (is_word_char(s[n])) n++;
        for (size_t i = 0; n == 3 && i < 4; i++) {
            if (!memcmp(s, markers[i], 3)) buf_str(&out, "CHG_");
        }
        if (!n) n = 1;
        buf_add(&out, s, n);
        s += n;
    }
    free(message);
    return out.s;
}

void problems_add(problems *p, uint32_t offset, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char *message = vformat(fmt, args);
    va_end(args);
    problems_add_exact(p, offset, p->prefixed ? add_prefixes(message) : message);
}

void problems_add_exact(problems *p, uint32_t offset, char *message) {
    for (size_t i = 0; i < p->count; i++) {
        if (p->list[i].offset == offset && !strcmp(p->list[i].message, message)) {
            free(message);
            return;
        }
    }
    p->list = mem_grow(p->list, p->count, &p->cap, sizeof *p->list);
    p->list[p->count++] = (source_problem){offset, message};
}

static int compare(const void *a, const void *b) {
    const source_problem *x = a, *y = b;
    if (x->offset != y->offset) return x->offset < y->offset ? -1 : 1;
    return strcmp(x->message, y->message);
}

void problems_print(problems *p, const char *path, const char *text, FILE *err) {
    if (p->count) qsort(p->list, p->count, sizeof *p->list, compare);
    uint32_t at = 0, line = 1, column = 1;
    for (size_t i = 0; i < p->count; i++) {
        for (; at < p->list[i].offset; at++) {
            column = text[at] == '\n' ? 1 : column + 1;
            if (text[at] == '\n') line++;
        }
        fprintf(err, "%s:%u:%u: error: %s\n", path, line, column, p->list[i].message);
    }
}

void problems_free(problems *p) {
    for (size_t i = 0; i < p->count; i++) free(p->list[i].message);
    free(p->list);
    *p = (problems){0};
}
