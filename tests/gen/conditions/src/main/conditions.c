#include "private/conditions.h"
#include "chgen_macros.h"
#include <stddef.h> // @pub
#ifdef COND_A
#include <stdint.h> // @pub
#include <limits.h> // @pkg
#endif

#if defined(COND_A) && \
    defined(COND_B)
/** Both. */
PUB int both(void) { return 2; }
#elif defined(COND_A) // only COND_A
PKG int only_a(void) { return 1; }
#else
PUB int neither(void) { return 0; }
#  ifdef COND_B
PUB int nested = 1;
PKG int nested_package = 1;
#  endif
PUB int after_nested(void) { return 0; }
#endif

#ifdef NEVER
static int nothing_marked;
#endif

PUB int body(int x) {
#ifdef COND_A
    if (x) {
#else
    {
#endif
        x++;
    }
    return x;
}

static int unmarked(int x) {
#ifdef COND_A
    if (x) {
#else
    {
#endif
        return x;
    }
    return 0;
}
PUB int last(void) { return unmarked(1); }
