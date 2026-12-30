// @pub
#define ABOVE 1
/* @pkg */
#define BLOCK_ABOVE(x) (x)
#define AFTER /* @pvt */ 2
#define AT_END 3 /* @pkg */
#define /* @pub */ TWICE 4 // @pkg
#define /* @pub */ /* @pkg */ BOTH 5
#include /* @pub */ <stdio.h>
#define /* @pkg */
#define /* a note */ UNMARKED 6
int x; /* @pkg */
#define LINE_END 7 // @pkg
#define MULTI_END(x) \
    (x) // @pub
#define // @pkg
