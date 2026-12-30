#include "private/a.h"
#include "chgen_macros.h"

int add(int a) { return a; }
int variable;
int with_value = 1;
extern int declared;
extern int defined = 1;
int prototype(int a);
static int hidden(void) { return 0; }
constexpr int constant = 3;
struct both { int x; } instance;
MODULE_LICENSE("GPL");
int main(void) { return 0; }

PVT int f(int a) { return a; }
PVT int v;
PUB static int g(int a) { return a; }
PKG static int w;
PUB constexpr int limit = 3;
PUB inline int fast(void) { return 0; }
PKG inline int faster(void) { return 0; }
PVT static inline int fine(void) { return 0; }
static PUB int late(void) { return 0; }

#ifdef _MSC_VER
#define LOCAL static __inline
#else
#define LOCAL static inline
#endif
#define /* @pub */ EXPORT __attribute__((visibility("default")))
LOCAL int macro_static(void) { return 0; }
PVT LOCAL int macro_private(void) { return 0; }
PUB LOCAL int macro_public(void) { return 0; }
EXPORT int macro_shared(void) { return 0; }
FROM_A_HEADER int unknown(void) { return 0; }
PVT FROM_A_HEADER int unknown_private(void) { return 0; }
