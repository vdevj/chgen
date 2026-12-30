#include "private/p.h"
#include "chgen_macros.h"
enum { PUB = 1 };
CHG_PUB CHG_OPQ CHG_PKG struct s { int x; };
CHG_PVT static int own(void) { return PUB; }
CHG_PUB int p(void) { return own(); }
