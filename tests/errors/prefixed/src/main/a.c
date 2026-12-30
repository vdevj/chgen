#include "private/a.h"
#include "chgen_macros.h"
PUB int f(void) { return 0; }
PUB OPQ struct s { int x; };
CHG_PVT int not_static;
CHG_OPQ struct t { int x; };
int g(void) { return 0; }
struct u { int x; };
CHG_PUB int h(struct u *u) { return u->x; }

// PUB is only wrong where a marker goes.
enum { PUB, PKG = 2 };
PVT(x);
static int uses(void) { return PUB; }
CHG_PUB int fine(void) { return uses(); }
