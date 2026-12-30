#include "private/counter.h"
#include "chgen_macros.h"

/** Other files only see the stub. */
PKG OPQ struct counter {
    int value;
};

PVT static struct counter shared = {0};

PKG struct counter *counter_get(void) {
    return &shared;
}

PKG int counter_next(struct counter *c) {
    return ++c->value;
}
