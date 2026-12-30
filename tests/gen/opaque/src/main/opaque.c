#include "private/opaque.h"
#include "chgen_macros.h"

#define /* @pkg */ PACKED __attribute__((packed))

PUB OPQ typedef struct a { int x; } a, *a_ptr;
PUB OPQ PKG typedef union b { int x; float y; } b;
PKG OPQ struct c { int x; };
PUB OPQ PKG struct PACKED d { char c; int x; };
PUB OPQ enum e : unsigned char { E1, E2 };
PUB OPQ PKG typedef enum f : int { F1 } f;
#ifdef COND_A
/** In a branch. */
PUB OPQ PKG struct g { int x; };
#endif
PUB a *a_get(void) { static a one; return &one; }
