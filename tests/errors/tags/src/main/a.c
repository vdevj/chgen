#include "private/a.h"
#include "chgen_macros.h"

PUB typedef struct { int x; } t;
PUB typedef enum { A, B } *u;
PUB enum { C, D };
PUB struct s { int kind; union { int i; float f; } as; };
PUB struct deep { struct in { struct { int x; } *list[2]; } in; };
PKG struct k { enum { E, F } kind; };
PKG struct k2 { enum { G, H }; };
PUB struct ok { union { int i; float f; }; struct named { int x; } n; enum ok_kind { I } kind; };
typedef struct { int x; } unmarked_is_fine;
