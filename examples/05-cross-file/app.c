#include "public/draw.h"

int main(void) {
    struct shape s = {3, 4};
    return draw(s) != 12;
}
