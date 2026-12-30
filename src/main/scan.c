#include "scan.h"

#include "buf.h"
#include "decl.h"
#include "lex.h"
#include "mem.h"

#include <stdlib.h>
#include <string.h>

const TSLanguage *tree_sitter_c(void);

typedef struct scanner {
    const char *text;
    const config *config;
    lex_result lex;
    scan_result out;
    size_t item_cap;
} scanner;

void symbol_list_add(symbol_list *l, symbol_kind kind, const char *text, size_t n, uint32_t offset) {
    buf b = {0};
    buf_add(&b, text, n);
    l->list = mem_grow(l->list, l->count, &l->cap, sizeof *l->list);
    l->list[l->count++] = (symbol){kind, b.s, offset};
}

void symbol_list_free(symbol_list *l) {
    for (size_t i = 0; i < l->count; i++) free(l->list[i].text);
    free(l->list);
    *l = (symbol_list){0};
}

static void add_item(scanner *s, item it) {
    s->out.items = mem_grow(s->out.items, s->out.count, &s->item_cap, sizeof it);
    s->out.items[s->out.count++] = it;
}

static bool is_blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static char *copy(const char *text, uint32_t start, uint32_t end) {
    buf b = {0};
    buf_add(&b, text + start, end - start);
    return b.s;
}

/** True if there is only space, and at most one newline, from a to b. */
static bool touches(const char *text, uint32_t a, uint32_t b) {
    unsigned lines = 0;
    for (; a < b; a++) {
        if (text[a] == '\n') {
            lines++;
        } else if (!is_blank(text[a])) {
            return false;
        }
    }
    return lines <= 1;
}

static bool starts_with(const char *s, size_t n, const char *prefix) {
    size_t len = strlen(prefix);
    return n >= len && !memcmp(s, prefix, len);
}

/** Returns the doc comment directly above an offset, or NULL. */
static char *doc_above(const scanner *s, uint32_t below) {
    uint32_t start = 0, end = 0;
    bool found = false;
    for (size_t i = s->lex.comment_count; i--;) {
        const comment_token *c = &s->lex.comments[i];
        if (c->start >= below) continue;
        if (!c->alone || c->end > below || !touches(s->text, c->end, below)) break;

        const char *p = s->text + c->start;
        size_t n = c->end - c->start;
        bool line = starts_with(p, n, "///") && !starts_with(p, n, "////") &&
                    !starts_with(p, n, "///<");
        bool block = starts_with(p, n, "/**") && n > 4 && !starts_with(p, n, "/***") &&
                     !starts_with(p, n, "/**<");
        // A marker comment can sit between the doc comment and a directive.
        if (!line && !(block && !found) && !(c->marks && !found)) break;
        below = c->start;
        if (c->marks) continue;
        if (!found) end = c->end;
        found = true;
        start = c->start;
        if (block) break;
    }
    return found ? copy(s->text, start, end) : NULL;
}

static void scan_marks(scanner *s, const macro_mark *m) {
    unsigned visibility = m->marks & ~MARK_OPQ;
    if ((m->marks & MARK_PUB) && !s->config->allow_public) {
        problems_add(&s->out.problems, m->start, "this project has no public headers: use PKG");
    } else if (m->repeated) {
        problems_add(&s->out.problems, m->start, "the same marker is used twice");
    } else if (!visibility) {
        problems_add(&s->out.problems, m->start, s->config->allow_public ? "OPQ needs PUB or PKG" : "OPQ needs PKG");
    } else if (m->marks == (MARK_PVT | MARK_OPQ)) {
        problems_add(&s->out.problems, m->start, "OPQ can't be used with PVT");
    } else if ((visibility & (visibility - 1)) && m->marks != (MARK_PUB | MARK_OPQ | MARK_PKG)) {
        problems_add(&s->out.problems, m->start,
                    "use one of PUB, PKG or PVT; only PUB OPQ PKG can be combined");
    }
}

static void add_declaration(scanner *s, const decl *d, size_t first, const macro_mark *m) {
    const token *t = &s->lex.tokens[first];
    add_item(s, (item){.kind = d->kind,
                       .marks = m ? m->marks : 0,
                       .name = d->name,
                       .text = d->text,
                       .stub = d->stub,
                       .doc = m ? doc_above(s, m->start) : NULL,
                       .start = t->start,
                       .end = d->end,
                       .line = t->row + 1,
                       .is_static = d->is_static,
                       .is_inline = d->is_inline,
                       .is_definition = d->is_definition,
                       .defines = d->defines,
                       .uses = d->uses,
                       .macros = d->macros});
}

/** Index of the first token after an offset. */
static size_t token_after(const scanner *s, size_t i, uint32_t offset) {
    while (i < s->lex.token_count && s->lex.tokens[i].start < offset) i++;
    return i;
}

/** Skips something that can't be parsed, but not past the next marker. */
static size_t skip_declaration(const scanner *s, size_t i, size_t next_marked) {
    for (; i < s->lex.token_count; i++) {
        if (i == next_marked) return i;
        const token *t = &s->lex.tokens[i];
        char c = t->kind == TOKEN_PUNCT ? s->text[t->start] : '\0';
        if ((c == ';' && !t->depth) || (c == '}' && t->depth <= 1)) return i + 1;
    }
    return i;
}

/** True if the file defines a macro itself. */
static bool defines_macro(const scanner *s, const char *word, size_t n) {
    for (size_t i = 0; i < s->lex.token_count; i++) {
        const token *t = &s->lex.tokens[i];
        uint32_t at;
        if (t->kind != TOKEN_DIRECTIVE ||
            directive_parse(s->text, t->start, t->end, &at) != DIRECTIVE_DEFINE) {
            continue;
        }
        if (t->end - at > n && !memcmp(s->text + at, word, n) && !is_word_char(s->text[at + n])) {
            return true;
        }
    }
    return false;
}

/** Reports a marker from the other set, such as PUB in a project that uses CHG_PUB. */
static bool is_wrong_marker(scanner *s, size_t i) {
    const token *t = &s->lex.tokens[i];
    bool prefixed = s->config->prefixed_macros;
    const char *word = s->text + t->start;
    size_t n = t->end - t->start;
    // Markers are followed by a declaration, but PUB(x) or PUB = 1 is something else.
    if (t->kind != TOKEN_WORD || !marker_parse(word, n, !prefixed) ||
        i + 1 >= s->lex.token_count || s->lex.tokens[i + 1].kind != TOKEN_WORD ||
        defines_macro(s, word, n)) {
        return false;
    }
    problems_add_exact(&s->out.problems, t->start,
                       prefixed ? format("found %.3s, but this project uses CHG_%.3s", word, word)
                                : format("found %.7s, but this project uses %.3s", word, word + 4));
    return true;
}

/** Scans every file-scope declaration. */
static void scan_declarations(scanner *s, TSParser *parser) {
    const macro_mark *m = s->lex.macros;
    const macro_mark *marks_end = m + s->lex.macro_count;
    for (size_t i = 0; i < s->lex.token_count || m < marks_end;) {
        bool marked = m < marks_end && m->next <= i;
        if (!marked && (s->lex.tokens[i].kind == TOKEN_DIRECTIVE || s->lex.tokens[i].depth)) {
            i++;
            continue;
        }
        if (marked) {
            scan_marks(s, m);
            bool nested = m->next < i ||
                          (i < s->lex.token_count && s->lex.tokens[i].depth);
            if (nested) {
                problems_add(&s->out.problems, m->start,
                             "markers must come first on a file-scope declaration");
                m++;
                continue;
            }
        }
        if (!marked && is_wrong_marker(s, i)) {
            while (i < s->lex.token_count && s->lex.tokens[i].kind == TOKEN_WORD &&
                   marker_parse(s->text + s->lex.tokens[i].start,
                                s->lex.tokens[i].end - s->lex.tokens[i].start,
                                !s->config->prefixed_macros)) {
                i++;
            }
            const size_t limit = m < marks_end ? m->next : s->lex.token_count;
            i = skip_declaration(s, i, limit);
            continue;
        }
        decl d = decl_parse(parser, s->text, &s->lex, i, marked ? m->marks : 0);
        const macro_mark *later = marked ? m + 1 : m;
        size_t limit = later < marks_end ? later->next : s->lex.token_count;
        size_t next = d.end ? token_after(s, i, d.end) : skip_declaration(s, i, limit);
        // An unmarked struct s {...} x; has a problem, but is still valid C.
        if (d.end && (!d.problem || !marked)) {
            add_declaration(s, &d, i, marked ? m : NULL);
            free(d.problem);
        } else {
            if (marked) problems_add(&s->out.problems, m->start, "%s", d.problem);
            decl_free(&d);
        }
        if (marked) m++;
        i = next;
    }
}

/** End of the name in a #define, or of the path in an #include. */
static uint32_t directive_name_end(const char *text, uint32_t start, uint32_t end) {
    uint32_t i = start;
    if (i < end && (text[i] == '"' || text[i] == '<')) {
        char close = text[i] == '<' ? '>' : '"';
        for (i++; i < end; i++) {
            if (text[i] == close) return i + 1;
        }
        return start;
    }
    while (i < end && is_word_char(text[i])) i++;
    return i;
}

/**
 * Finds the marker for an #include or #define, and flags the ones it can't use. A #define is
 * marked before its name, an #include at the end of the line or on the line above.
 */
static const comment_token *directive_marker(scanner *s, const token *t, uint32_t name,
                                             bool is_define, bool *seen) {
    const comment_token *found = NULL;
    for (size_t i = 0; i < s->lex.comment_count; i++) {
        const comment_token *c = &s->lex.comments[i];
        bool inside = c->start > t->start && c->start < t->end;
        bool above = c->alone && c->end <= t->start && touches(s->text, c->end, t->start);
        bool block = s->text[c->start + 1] == '*';
        if (!c->marks || (!inside && !above)) continue;
        if (is_define ? c->start < t->start || c->start > name : block) {
            // Other block comments with a marker are reported by scan_source.
            if (!is_define) continue;
            seen[i] = true;
            const char *mark = c->marks == MARK_PUB ? "pub" : c->marks == MARK_PKG ? "pkg" : "pvt";
            uint32_t end = directive_name_end(s->text, name, t->end);
            problems_add(&s->out.problems, c->start,
                         "put the marker before the macro's name: #define /* @%s */ %.*s", mark,
                         end > name ? (int)(end - name) : 4, end > name ? s->text + name : "NAME");
            continue;
        }
        seen[i] = true;
        if (found) {
            problems_add(&s->out.problems, c->start, "this line already has a marker");
            return NULL;
        }
        found = c;
    }
    return found;
}

static void scan_directive(scanner *s, const token *t, bool *seen) {
    uint32_t name;
    directive_kind kind = directive_parse(s->text, t->start, t->end, &name);
    item it = {.start = t->start, .end = t->end, .line = t->row + 1};
    const comment_token *inline_marker = NULL;
    switch (kind) {
    case DIRECTIVE_IF: it.kind = ITEM_IF; break;
    case DIRECTIVE_ELSE: it.kind = ITEM_ELSE; break;
    case DIRECTIVE_ENDIF: it.kind = ITEM_ENDIF; break;
    case DIRECTIVE_INCLUDE: it.kind = ITEM_INCLUDE; break;
    case DIRECTIVE_DEFINE: it.kind = ITEM_DEFINE; break;
    case DIRECTIVE_OTHER: return;
    }
    if (it.kind == ITEM_INCLUDE || it.kind == ITEM_DEFINE) {
        if (t->depth) return;
        const comment_token *marker = directive_marker(s, t, name, it.kind == ITEM_DEFINE, seen);
        uint32_t name_end = directive_name_end(s->text, name, t->end);
        if (name_end == name) {
            if (marker) problems_add(&s->out.problems, t->start, "can't parse this line");
            return;
        }
        if (marker) {
            if (marker->start > name) it.end = marker->start;
            if (marker->start > t->start && marker->start < name) inline_marker = marker;
            it.marks = marker->marks;
            if ((it.marks & MARK_PUB) && !s->config->allow_public) {
                problems_add(&s->out.problems, marker->start,
                             it.kind == ITEM_DEFINE
                                 ? "this project has no public headers: use /* @pkg */"
                                 : "this project has no public headers: use // @pkg");
            }
        }
        it.name = copy(s->text, name, name_end);
        it.doc = doc_above(s, t->start);
        it.is_definition = true;
        if (it.kind == ITEM_DEFINE) {
            symbol_list_add(&it.defines, SYMBOL_MACRO, it.name, strlen(it.name), t->start);
        }
    }
    while (it.end > it.start && is_blank(s->text[it.end - 1])) it.end--;
    if (inline_marker) {
        // Leave the marker out of the header.
        buf b = {0};
        buf_add(&b, s->text + it.start, inline_marker->start - it.start);
        uint32_t rest = inline_marker->end;
        while (rest < it.end && is_blank(s->text[rest])) rest++;
        if (!is_blank(b.s[b.len - 1])) buf_str(&b, " ");
        buf_add(&b, s->text + rest, it.end - rest);
        it.text = b.s;
    } else {
        it.text = copy(s->text, it.start, it.end);
    }
    add_item(s, it);
}

static int compare_items(const void *a, const void *b) {
    uint32_t x = ((const item *)a)->start, y = ((const item *)b)->start;
    return (x > y) - (x < y);
}

static void check_conditionals(scanner *s) {
    size_t *open = NULL;
    size_t count = 0, cap = 0;
    for (size_t i = 0; i < s->out.count; i++) {
        const item *it = &s->out.items[i];
        if (it->kind == ITEM_IF) {
            open = mem_grow(open, count, &cap, sizeof *open);
            open[count++] = i;
        } else if ((it->kind == ITEM_ELSE || it->kind == ITEM_ENDIF) && !count) {
            problems_add(&s->out.problems, it->start, "this has no matching #if");
        } else if (it->kind == ITEM_ENDIF) {
            count--;
        }
    }
    while (count) problems_add(&s->out.problems, s->out.items[open[--count]].start, "this #if has no #endif");
    free(open);
}

scan_result scan_source(const char *text, uint32_t len, const config *c) {
    scanner s = {.text = text, .config = c, .lex = lex_source(text, len, c->prefixed_macros)};
    s.out.problems.prefixed = c->prefixed_macros;
    TSParser *parser = ts_parser_new();
    if (!ts_parser_set_language(parser, tree_sitter_c())) {
        fputs("chgen: the C parser failed to start\n", stderr);
        exit(2);
    }
    scan_declarations(&s, parser);
    ts_parser_delete(parser);

    bool *seen = mem_resize(NULL, s.lex.comment_count, sizeof *seen);
    memset(seen, 0, s.lex.comment_count * sizeof *seen);
    for (size_t i = 0; i < s.lex.token_count; i++) {
        if (s.lex.tokens[i].kind == TOKEN_DIRECTIVE) scan_directive(&s, &s.lex.tokens[i], seen);
    }
    for (size_t i = 0; i < s.lex.comment_count; i++) {
        if (s.lex.comments[i].marks && !seen[i]) {
            problems_add(&s.out.problems, s.lex.comments[i].start,
                        "this must mark an #include or #define");
        }
    }
    free(seen);

    if (s.out.count) qsort(s.out.items, s.out.count, sizeof *s.out.items, compare_items);
    check_conditionals(&s);
    lex_result_free(&s.lex);
    return s.out;
}

void scan_result_free(scan_result *r) {
    for (size_t i = 0; i < r->count; i++) {
        free(r->items[i].name);
        free(r->items[i].text);
        free(r->items[i].stub);
        free(r->items[i].doc);
        symbol_list_free(&r->items[i].defines);
        symbol_list_free(&r->items[i].uses);
        symbol_list_free(&r->items[i].macros);
    }
    free(r->items);
    problems_free(&r->problems);
    *r = (scan_result){0};
}

const char *item_kind_name(item_kind kind) {
    switch (kind) {
    case ITEM_INCLUDE: return "include";
    case ITEM_DEFINE: return "define";
    case ITEM_FUNCTION: return "function";
    case ITEM_VARIABLE: return "variable";
    case ITEM_STRUCT: return "struct";
    case ITEM_UNION: return "union";
    case ITEM_ENUM: return "enum";
    case ITEM_TYPEDEF: return "typedef";
    case ITEM_IF: return "if";
    case ITEM_ELSE: return "else";
    case ITEM_ENDIF: return "endif";
    }
    return "?";
}
