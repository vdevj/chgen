#include "private/macros.h"
#include "chgen_macros.h"

#define /* @pub */ API __attribute__((visibility("default")))
#define /* @pub */ COLD __attribute__((cold))
#define /* @pub */ PRINTF(a, b) __attribute__((format(printf, a, b)))
#define /* @pub */ NOTHROW __attribute__((nothrow))
#define /* @pub */ ALIGNED(n) __attribute__((aligned(n)))
#define FOREACH(i, n) for (int i = 0; i < (n); i++)
#define /* @pub */ UNUSED

PUB typedef struct vec { int x; } vec;

PUB API COLD int two(void) { return 0; }
PUB API COLD PRINTF(1, 2) int three(const char *f, ...) { return f != 0; }
PUB API vec own_type(vec a) { return a; }
PUB vec *UNUSED middle(vec *a) { return a; }
PUB API extern int declared;
PUB API int value = 1, other = 2;
PUB int late ALIGNED(16) = 3; // after the name
PUB int gnu __attribute__((aligned(16))) = 4;
PUB struct ALIGNED(16) aligned { int x; };
PUB typedef struct ALIGNED(16) wide { int x; } wide;
PUB int parameter(UNUSED int a) { return a; }

// The body uses a macro that doesn't parse as C.
PUB int loop(int n) {
    int sum = 0;
    FOREACH(i, n) { sum += i; }
    FOREACH(i, n) sum -= i;
    return sum;
}
static int odd(int n) { FOREACH(i, n) if (i) { return i; } return 0; }
PUB API int after(int n) { return odd(n); }

PUB enum one_word : unsigned { ONE_WORD };
PUB enum two_words : unsigned char { TWO_WORDS };
PUB struct bits { unsigned a : 3; enum one_word b : 2; };
