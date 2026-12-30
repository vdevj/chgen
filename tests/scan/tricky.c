// Markers that must be ignored: PUB PKG "PVT"
/* PUB int no(void); */
#define NOT_A_MARKER PUB
const char *text = "PUB int no(void); // @pub";
char quote = '"'; int big = 1'000'000;
#if 0
#error don't stop here
#endif
int PUBLIC, xPUB;

PUB
int split_line(void);
PUB int *pointer(void) { return 0; }
PUB void (*get(int a))(int) { return 0; }
PUB void (*callback)(int);
PUB int (*table[2])(void), count = 3;
PUB int a = 1, *b, c[] = {1, 2};
PUB int (parens)(void) { return 0; }
PUB typedef int (*handler)(void);
PUB typedef struct { int x; } untagged;
PUB enum color : unsigned char { RED };
PUB union number { int i; float f; };
PUB __attribute__((pure)) int attr(int x) { return x; }
PUB [[nodiscard]] int nodiscard(void) { return 0; }
PUB struct point { int x; } origin;
PVT static inline int twice(int x) { return x * 2; }

#define /* @pub */ ONE 1
#define /* @pkg */ TWO(x) \
    ((x) * 2)
#define /* @pvt */ THREE \
    3
#include "public/a.h" // @pub

#ifdef A
PUB int in_if;
# if B
PKG int nested;
# endif
#elif defined(C)
PUB int in_elif;
#else
PUB int in_else;
#include <stdio.h> // @pkg
#endif
