#include "private/vec.h"
#include "chgen_macros.h"
#include <stdint.h> // @pub
#include <stdio.h>

#define /* @pub */ VEC_DIMS 2

#define /* @pkg */ VEC_SQUARE(x) \
    ((x) * (x))

/** A 2D vector. */
PUB typedef struct vec {
    int32_t x; /**< Horizontal. */
    int32_t y; /**< Vertical. */
} vec;

/** Default step for each axis. */
PUB int vec_steps[] = {1, 1};

/** Counts calls to vec_add(). */
PKG struct vec_stats {
    int adds;
};

PKG struct vec_stats vec_stats = {0};

/** Adds two vectors. */
PUB vec vec_add(vec a, vec b) {
    count_add();
    return (vec){a.x + b.x, a.y + b.y};
}

PKG int vec_length_squared(vec v) {
    return VEC_SQUARE(v.x) + VEC_SQUARE(v.y);
}

PVT static void count_add(void) {
    vec_stats.adds++;
}

PVT static void print_one(int n) {
    printf("%d\n", n);
}

/** Prints a vector to stdout. */
PUB void vec_print(vec v) {
    print_one(v.x);
    print_one(v.y);
}
