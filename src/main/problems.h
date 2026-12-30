#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct source_problem {
    uint32_t offset;
    char *message;
} source_problem;

/** Errors found in one source file. */
typedef struct problems {
    source_problem *list;
    size_t count;
    size_t cap;
    bool prefixed; /**< Write markers in messages as CHG_PUB instead of PUB. */
} problems;

/** Records an error, unless the same one is already there. */
[[gnu::format(printf, 3, 4)]]
void problems_add(problems *p, uint32_t offset, const char *fmt, ...);

/** The same, but never changes the message, which it takes ownership of. */
void problems_add_exact(problems *p, uint32_t offset, char *message);

/** Prints the errors in source order. */
void problems_print(problems *p, const char *path, const char *text, FILE *err);

void problems_free(problems *p);
