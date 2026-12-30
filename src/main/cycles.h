#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/** One generated header including another. */
typedef struct include_edge {
    char *from; /**< Such as public/a.h. */
    char *to;
    char *source; /**< The .c file with the #include. */
    uint32_t line;
    uint32_t column;
} include_edge;

typedef struct include_graph {
    include_edge *edges;
    size_t count;
    size_t cap;
} include_graph;

/** Adds an edge. Takes ownership of the strings. */
void include_graph_add(include_graph *g, include_edge e);

/** Prints a warning for circular includes. If there are any, prints at least one. */
void include_graph_warn(include_graph *g, FILE *err);

void include_graph_free(include_graph *g);
