#include "private/net/forms.h"
#include "chgen_macros.h"

/// Two lines
/// of docs.
PUB int plain;
PUB int one = 1, *two, three[] = {1, 2, 3};

// An ordinary comment isn't copied.
PUB [[maybe_unused]] int attribute = 4;
PUB __attribute__((aligned(16))) int aligned = 5;
PUB const char *const names[2] = {"a;b", "{"};
PUB int (*callback)(int) = 0;
PUB extern int declared_only;

/** Not this one, there is a blank line. */

PUB int spaced(void);
PUB int prototype(int a), (*mixed)(void) = 0;
[[maybe_unused]] static int unrelated; /** Not this one, it follows other code. */
PUB int brace_after_comment(void) // why
{
    return 0;
}
PUB int
split(int a, /* first */
      int b)
{
    return a + b;
}
PUB void (*get(int a))(int) { (void)a; return 0; }

/** Documented macro. */
#define /* @pub */ TWICE(x) \
    ((x) * 2)
/** Documented include. */
#include <stddef.h> // @pub
#define /* @pkg */ A 1
#define B 2 // kept
#define /* @pkg */ C "// @pub"

/** Has a conditional field. */
PKG typedef struct node {
    struct node *next; ///< Next.
#if A
    size_t size;
#endif
} node;
PKG union number { int i; float f; };
PKG enum color : int { RED, GREEN };

PVT static int hidden = 3;
PVT static inline int helper(node n) { return n.size > 0 ? hidden : 0; }
PKG int use(node n) { return helper(n); }

/** Marked before its name. */
#define /* @pub */ BEFORE_NAME 5
#define /* @pkg */ BEFORE_MULTI(a, b) \
    ((a) + \
     (b)) // kept
#define/* @pkg */NO_SPACES 7 /* kept too */
# define	/*@pub*/	TABS
#define \
    /* @pkg */ \
    SPLIT 8
#define /* a note */ /* @pkg */ WITH_NOTE 9
