#include "private/draw.h"
#include "chgen_macros.h"
#include "public/shape.h" // @pub
#include "package/shape.h"

PVT struct node {
    struct shape shape;
    struct node *next;
};

PVT static int draw_node(const struct node *n) {
    return shape_area(n->shape);
}

/** Draws a shape and returns the number of cells filled. */
PUB int draw(struct shape s) {
    struct node n = {.shape = s};
    return draw_node(&n);
}
