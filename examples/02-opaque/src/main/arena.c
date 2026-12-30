#include "private/arena.h"
#include "chgen_macros.h"
#include <stddef.h> // @pub
#include <stdint.h> // @pub
#include <stdlib.h>

/** Body stays in this file. */
PUB OPQ typedef struct arena {
    unsigned char *data;
    size_t used;
    size_t size;
} arena;

/** Stub is public, body is visible to the package. */
PUB OPQ PKG struct arena_pool {
    arena *items[4];
};

/** Opaque enums need an underlying type. */
PUB OPQ enum arena_state : uint8_t {
    ARENA_EMPTY,
    ARENA_IN_USE,
};

PUB arena *arena_new(size_t size) {
    arena *a = malloc(sizeof *a);
    if (!a) return NULL;
    *a = (arena){.data = malloc(size), .size = size};
    return a;
}

PUB void arena_free(arena *a) {
    if (!a) return;
    free(a->data);
    free(a);
}

PUB enum arena_state arena_get_state(const arena *a) {
    return a->used ? ARENA_IN_USE : ARENA_EMPTY;
}
