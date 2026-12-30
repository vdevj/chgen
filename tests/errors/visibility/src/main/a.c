#include "private/a.h"
#include "chgen_macros.h"

#define HAS_NAME 1
#define /* @pkg */ PACKAGE_ONLY 2
#define SIZE 4
struct t { int x; };
PKG struct p { int x; };
PVT typedef struct q { int x; } q;
enum { COUNT = 3 };
typedef int number;
PKG union un { int x; };

PUB void f(struct t *p);
PUB void g(struct p *p);
PKG void h(q *p);
PUB int array[COUNT];
PUB int sized[SIZE];
PUB int measured[sizeof(number)];
PUB union un *get(void) { return 0; }
PUB struct user {
    int id;
#if HAS_NAME
    char *name;
#endif
    q *next;
    unsigned bits : COUNT;
};
#if PACKAGE_ONLY > 1
PUB int guarded;
PKG int guarded_fine;
#elif HAS_NAME
PKG int needs_name;
#endif
#define /* @pub */ DOUBLE(x) ((x) * SIZE)
#define /* @pub */ NEW_T() ((struct t *)0)
#define /* @pub */ FIELD(number, p) ((number) + (p)->q)

// None of these are errors.
PUB int parameter(int number, int COUNT);
PUB struct members { int number; int q; };
PUB int body(void) { struct t t = {SIZE}; return t.x + COUNT; }
PUB int value = SIZE;
PUB int list[] = {COUNT, SIZE};
PUB OPQ struct hidden { struct t t; number n[SIZE]; };
PVT static number secret = SIZE;
PVT static int uses_package(struct p *a, q *b) { return a->x + b->x; }
/** Mentions HAS_NAME and SIZE. */
PUB const char *text = "SIZE"; // SIZE
PUB struct other_file *elsewhere(void) { return 0; }
