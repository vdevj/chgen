#include "cycles.h"

#include "mem.h"

#include <stdlib.h>
#include <string.h>

typedef struct search {
    const include_graph *graph;
    bool *done;         /**< For the first edge of each header: no need to visit it again. */
    size_t *stack;      /**< Edges from the start to the current header. */
    size_t depth;
    FILE *err;
} search;

void include_graph_add(include_graph *g, include_edge e) {
    g->edges = mem_grow(g->edges, g->count, &g->cap, sizeof e);
    g->edges[g->count++] = e;
}

void include_graph_free(include_graph *g) {
    for (size_t i = 0; i < g->count; i++) {
        free(g->edges[i].from);
        free(g->edges[i].to);
        free(g->edges[i].source);
    }
    free(g->edges);
    *g = (include_graph){0};
}

static int compare(const void *a, const void *b) {
    const include_edge *x = a, *y = b;
    int order = strcmp(x->from, y->from);
    if (!order) order = strcmp(x->to, y->to);
    if (!order) order = (x->line > y->line) - (x->line < y->line);
    return order;
}

/** Index of the first edge from a header, or the edge count if there is none. */
static size_t first_edge(const include_graph *g, const char *from) {
    size_t low = 0, high = g->count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (strcmp(g->edges[mid].from, from) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low < g->count && !strcmp(g->edges[low].from, from) ? low : g->count;
}

/** Prints the cycle made by the edges on the stack from start on. */
static void warn(const search *s, size_t start) {
    const include_edge *edges = s->graph->edges;
    const include_edge *last = &edges[s->stack[s->depth - 1]];
    fprintf(s->err, "%s:%u:%u: warning: circular include: %s", last->source, last->line,
            last->column, last->to);
    for (size_t i = start; i < s->depth; i++) fprintf(s->err, " -> %s", edges[s->stack[i]].to);
    fputc('\n', s->err);
}

static void visit(search *s, size_t first) {
    const include_edge *edges = s->graph->edges;
    for (size_t i = first; i < s->graph->count && !strcmp(edges[i].from, edges[first].from); i++) {
        // The same #include can be in two branches of an #if.
        if (i > first && !strcmp(edges[i].to, edges[i - 1].to)) continue;
        s->stack[s->depth++] = i;
        size_t start = 0;
        while (start < s->depth && strcmp(edges[s->stack[start]].from, edges[i].to)) start++;
        size_t next = first_edge(s->graph, edges[i].to);
        if (start < s->depth) {
            warn(s, start);
        } else if (next < s->graph->count && !s->done[next]) {
            visit(s, next);
        }
        s->depth--;
    }
    s->done[first] = true;
}

void include_graph_warn(include_graph *g, FILE *err) {
    if (!g->count) return;
    qsort(g->edges, g->count, sizeof *g->edges, compare);
    search s = {.graph = g, .err = err};
    s.done = mem_resize(NULL, g->count, sizeof *s.done);
    memset(s.done, 0, g->count * sizeof *s.done);
    s.stack = mem_resize(NULL, g->count, sizeof *s.stack);
    for (size_t i = 0; i < g->count; i++) {
        bool first = !i || strcmp(g->edges[i].from, g->edges[i - 1].from);
        if (first && !s.done[i]) visit(&s, i);
    }
    free(s.done);
    free(s.stack);
}
