// A library user: older C, public headers only, no chgen_macros.h.
#include "public/vec.h"

int main(void) {
    vec a = {1, 2};
    vec b = {3, 4};
    vec c = vec_add(a, b);
    vec_print(c);
    return !(c.x == 4 && c.y == 6 && vec_steps[0] == 1);
}
