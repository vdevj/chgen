#include "private/shape.h"
#include "chgen_macros.h"

PUB struct shape {
    int width;
    int height;
};

// Same name as the struct in draw.c. They never meet.
PVT struct node {
    int value;
};

PVT static int node_value(struct node n) {
    return n.value;
}

PKG int shape_area(struct shape s) {
    return node_value((struct node){s.width * s.height});
}
