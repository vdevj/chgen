#include "private/a.h"
#include "chgen_macros.h"

#ifdef W
PUB int f(int a) { return a; }
PUB struct s { int x; };
#define /* @pub */ LIMIT 1
PVT static int g(void) { return 1; }
#else
PKG int f(int a) { return a; }
struct s { int y; };
#define LIMIT 2
static int g(void) { return 1; }
#endif
struct t;
PUB struct t { int x; };
PKG struct vec { int x; };
PUB int vec;
PUB OPQ struct o { int x; };
#ifdef W
PUB struct o2 { int x; };
#else
PUB OPQ struct o2 { int x; };
#endif
