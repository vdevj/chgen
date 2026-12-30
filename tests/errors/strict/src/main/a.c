#include "private/a.h"
#include "chgen_macros.h"
#include <stdio.h>
#include <stdlib.h> // @pvt
#define UNMARKED_IS_FINE 1
static int f(void) { return 0; }
static int v;
constexpr int c = 1;
int shared(void) { return 0; }
MACRO int maybe(void) { return 0; }
struct s { int x; };
union u { int x; };
enum e { A };
enum { B };
typedef int number;

struct forward;
static int prototype(void);
extern int elsewhere;
PVT static int fine(void) { static int x; struct local { int y; }; return x; }
int main(void) { return 0; }
