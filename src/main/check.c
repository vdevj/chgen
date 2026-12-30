#include "check.h"

#include "buf.h"
#include "lex.h"
#include "mem.h"

#include <stdlib.h>
#include <string.h>

/** A name defined in the file, and how visible it is. */
typedef struct definition {
    const symbol *name;
    const item *item;
} definition;

typedef struct checker {
    problems *problems;
    const config *config;
    const scan_result *scan;
    definition *defs; /**< Sorted by kind and name, then position. */
    size_t def_count;
    size_t def_cap;
} checker;

static const char *marks_name(unsigned marks) {
    switch (marks) {
    case MARK_PUB: return "PUB";
    case MARK_PKG: return "PKG";
    case MARK_PVT: return "PVT";
    case MARK_PUB | MARK_OPQ: return "PUB OPQ";
    case MARK_PKG | MARK_OPQ: return "PKG OPQ";
    case MARK_PUB | MARK_OPQ | MARK_PKG: return "PUB OPQ PKG";
    default: return "marked";
    }
}

static const char *comment_name(unsigned mark) {
    return mark == MARK_PUB ? "/* @pub */" : mark == MARK_PKG ? "/* @pkg */" : "/* @pvt */";
}

static int compare_names(const symbol *a, const symbol *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    return strcmp(a->text, b->text);
}

static int compare_definitions(const void *a, const void *b) {
    const definition *x = a, *y = b;
    int order = compare_names(x->name, y->name);
    if (order) return order;
    return (x->item->start > y->item->start) - (x->item->start < y->item->start);
}

static void collect_definitions(checker *k) {
    for (size_t i = 0; i < k->scan->count; i++) {
        const item *it = &k->scan->items[i];
        // An unmarked prototype or struct s; doesn't say how visible the name is.
        if (!it->marks && !it->is_definition) continue;
        for (size_t n = 0; n < it->defines.count; n++) {
            k->defs = mem_grow(k->defs, k->def_count, &k->def_cap, sizeof *k->defs);
            k->defs[k->def_count++] = (definition){&it->defines.list[n], it};
        }
    }
    if (k->def_count) qsort(k->defs, k->def_count, sizeof *k->defs, compare_definitions);
}

static const definition *find_definition(const checker *k, symbol_kind kind, const char *text) {
    const symbol want = {.kind = kind, .text = (char *)text};
    size_t low = 0, high = k->def_count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (compare_names(k->defs[mid].name, &want) < 0) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    bool found = low < k->def_count && !compare_names(k->defs[low].name, &want);
    return found ? &k->defs[low] : NULL;
}

/** A name must have the same marker everywhere in the file. */
static void check_same_marker(checker *k) {
    for (size_t i = 1; i < k->def_count; i++) {
        const definition *d = &k->defs[i];
        const definition *first = find_definition(k, d->name->kind, d->name->text);
        if (first->item->marks == d->item->marks) continue;
        const char *text = d->name->text;
        const char *was = marks_name(first->item->marks);
        unsigned line = first->item->line;
        if (!d->item->marks) {
            problems_add(k->problems, d->item->start, "%s has no marker here but is %s on line %u",
                         text, was, line);
        } else if (!first->item->marks) {
            problems_add(k->problems, first->item->start,
                         "%s has no marker here but is %s on line %u", text,
                         marks_name(d->item->marks), d->item->line);
        } else {
            problems_add(k->problems, d->item->start, "%s is %s here but %s on line %u", text,
                         marks_name(d->item->marks), was, line);
        }
    }
}

static bool has_word(const char *text, const char *word) {
    size_t n = strlen(word);
    for (const char *s = text; (s = strstr(s, word)); s += n) {
        if ((s == text || !is_word_char(s[-1])) && !is_word_char(s[n])) return true;
    }
    return false;
}

typedef enum linkage { LINKAGE_SHARED, LINKAGE_STATIC, LINKAGE_UNKNOWN } linkage;

/** Works out if an item is static, which a macro in front of it may decide. */
static linkage find_linkage(const checker *k, const item *it) {
    if (it->is_static) return LINKAGE_STATIC;
    linkage result = LINKAGE_SHARED;
    for (size_t i = 0; i < it->macros.count; i++) {
        const symbol *macro = &it->macros.list[i];
        const definition *d = find_definition(k, SYMBOL_MACRO, macro->text);
        if (!d) result = LINKAGE_UNKNOWN; // Defined in another file.
        for (; d && d < k->defs + k->def_count && !compare_names(d->name, macro); d++) {
            if (has_word(d->item->text, "static")) return LINKAGE_STATIC;
        }
    }
    return result;
}

static void check_linkage(checker *k, const item *it) {
    if (it->kind != ITEM_FUNCTION && it->kind != ITEM_VARIABLE) return;
    unsigned shared = it->marks & (MARK_PUB | MARK_PKG);
    linkage link = find_linkage(k, it);
    if (!it->marks) {
        bool is_main = it->kind == ITEM_FUNCTION && it->name && !strcmp(it->name, "main");
        if (!it->is_definition || is_main) return;
        const char *pub = k->config->allow_public ? "PUB, " : "";
        if (link == LINKAGE_SHARED) {
            problems_add(k->problems, it->start, "%s has no marker: use %sPKG%s", it->name, pub,
                         k->config->require_all_markers ? " or PVT static"
                                                        : ", PVT static or static");
        } else if (k->config->require_all_markers) {
            const char *use = link == LINKAGE_UNKNOWN ? "PKG or PVT" : "PVT";
            problems_add(k->problems, it->start, "%s has no marker: use %s%s", it->name,
                         link == LINKAGE_UNKNOWN ? pub : "", use);
        }
    } else if (it->marks == MARK_PVT && link == LINKAGE_SHARED) {
        problems_add(k->problems, it->start, "%s is PVT but not static", it->name);
    } else if (shared && link == LINKAGE_STATIC) {
        problems_add(k->problems, it->start, "%s is %s but static", it->name,
                     marks_name(it->marks));
    } else if (shared && it->is_inline) {
        problems_add(k->problems, it->start, "PUB and PKG inline functions are not supported");
    }
}

static void check_type_marker(checker *k, const item *it) {
    const char *keyword = it->kind == ITEM_STRUCT    ? "struct "
                          : it->kind == ITEM_UNION   ? "union "
                          : it->kind == ITEM_ENUM    ? "enum "
                          : it->kind == ITEM_TYPEDEF ? "typedef "
                                                     : NULL;
    if (!k->config->require_all_markers || !keyword || it->marks || !it->is_definition) return;
    problems_add(k->problems, it->start, "%s%s has no marker: use %sPKG or PVT", keyword,
                 it->name ? it->name : "without a name",
                 k->config->allow_public ? "PUB, " : "");
}

/** True if a name with these marks can be used in the header for mark. */
static bool visible_in(unsigned marks, unsigned mark) {
    if (mark == MARK_PUB) return marks & MARK_PUB;
    if (mark == MARK_PKG) return marks & (MARK_PUB | MARK_PKG);
    return marks != 0;
}

/** The header with the full text of an item, or 0 if no header has it. */
static unsigned full_text_mark(const item *it) {
    if (!it->marks || (it->marks == MARK_PVT && it->kind == ITEM_VARIABLE)) return 0;
    if (!it->stub) return it->marks;
    return it->marks == (MARK_PUB | MARK_OPQ | MARK_PKG) ? MARK_PKG : 0;
}

/** Checks a type or constant used by an item. */
static void check_use(checker *k, const item *it, unsigned mark, symbol_kind kind, const char *text,
                      uint32_t offset) {
    const definition *d = find_definition(k, kind, text);
    if (!d || visible_in(d->item->marks, mark)) return;
    const char *keyword = "";
    if (kind == SYMBOL_TAG) {
        // For a typedef, the item's kind doesn't say which it is.
        const char *def = d->item->text ? d->item->text : "";
        keyword = strstr(def, "enum") ? "enum " : strstr(def, "union") ? "union " : "struct ";
        if (d->item->kind == ITEM_STRUCT) keyword = "struct ";
        if (d->item->kind == ITEM_UNION) keyword = "union ";
        if (d->item->kind == ITEM_ENUM) keyword = "enum ";
    }
    const char *user = it->name ? it->name : "this";
    if (d->item->marks) {
        problems_add(k->problems, offset, "%s is %s but uses %s%s, which is %s", user,
                     marks_name(mark), keyword, text, marks_name(d->item->marks));
    } else {
        problems_add(k->problems, offset, "%s is %s but uses %s%s, which has no marker", user,
                     marks_name(mark), keyword, text);
    }
}

static bool is_macro_parameter(const item *it, const char *word, size_t n) {
    const char *s = strstr(it->text, it->name);
    if (!s || s[strlen(it->name)] != '(') return false;
    s += strlen(it->name) + 1;
    while (*s && *s != ')') {
        size_t len = 0;
        while (is_word_char(s[len])) len++;
        if (len == n && !memcmp(s, word, n)) return true;
        s += len ? len : 1;
    }
    return false;
}

/**
 * Checks the macros in one item's header text, ignoring comments and strings. For a #define,
 * also checks types and constants. it is the item that needs the text: in or something inside it.
 */
static void check_words(checker *k, const item *it, unsigned mark, const item *in) {
    lex_result lex = lex_source(in->text, (uint32_t)strlen(in->text), false);
    // Directives are single tokens, so go through their text here.
    const char *s = in->text;
    size_t comment = 0;
    char previous[2] = "";
    bool after_tag = false;
    for (uint32_t i = 0; s[i];) {
        if (comment < lex.comment_count && i >= lex.comments[comment].start) {
            i = lex.comments[comment++].end;
            continue;
        }
        if (s[i] == '"' || s[i] == '\'') {
            char quote = s[i++];
            while (s[i] && s[i] != quote && s[i] != '\n') i += s[i] == '\\' && s[i + 1] ? 2 : 1;
            if (s[i]) i++;
            continue;
        }
        if (!is_word_char(s[i])) {
            if (!strchr(" \t\n\\", s[i])) {
                previous[0] = previous[1];
                previous[1] = s[i];
                after_tag = false;
            }
            i++;
            continue;
        }
        uint32_t start = i;
        while (is_word_char(s[i])) i++;
        char *word = format("%.*s", (int)(i - start), s + start);
        const definition *d = find_definition(k, SYMBOL_MACRO, word);
        bool parameter = in->kind == ITEM_DEFINE && is_macro_parameter(in, word, i - start);
        if (d && !visible_in(d->item->marks, mark) && !parameter) {
            const char *why = it->name ? it->name : "a type";
            problems_add(k->problems, in->start, "%s needs %s, because %s is %s", word,
                         comment_name(mark), why, marks_name(mark));
        }
        if (in->kind == ITEM_DEFINE && !parameter) {
            bool member = previous[1] == '.' || (previous[0] == '-' && previous[1] == '>');
            if (after_tag) {
                check_use(k, it, mark, SYMBOL_TAG, word, in->start);
            } else if (!member) {
                check_use(k, it, mark, SYMBOL_TYPE, word, in->start);
                check_use(k, it, mark, SYMBOL_CONSTANT, word, in->start);
            }
        }
        after_tag = !strcmp(word, "struct") || !strcmp(word, "union") || !strcmp(word, "enum");
        previous[0] = previous[1] = '\0';
        free(word);
    }
    lex_result_free(&lex);
}

/** Checks that each header can see the names it uses. */
static void check_visibility(checker *k) {
    const item **around = NULL; // The #if and #else lines around the current item.
    size_t depth = 0, cap = 0;
    for (size_t i = 0; i < k->scan->count; i++) {
        const item *it = &k->scan->items[i];
        if (it->kind == ITEM_ENDIF) {
            while (depth && around[--depth]->kind != ITEM_IF) {}
            continue;
        }
        if (it->kind == ITEM_IF || it->kind == ITEM_ELSE) {
            around = mem_grow(around, depth, &cap, sizeof *around);
            around[depth++] = it;
            continue;
        }
        if (it->marks == MARK_PVT && it->kind == ITEM_VARIABLE) continue;
        for (unsigned mark = MARK_PUB; mark <= MARK_PVT; mark <<= 1) {
            if (!(it->marks & mark)) continue;
            for (size_t n = 0; n < depth; n++) check_words(k, it, mark, around[n]);
        }
        unsigned mark = full_text_mark(it);
        if (!mark) continue;
        check_words(k, it, mark, it);
        for (size_t n = 0; n < it->uses.count; n++) {
            const symbol *use = &it->uses.list[n];
            check_use(k, it, mark, use->kind, use->text, use->offset);
            // sizeof(t) looks like it uses a constant.
            if (use->kind == SYMBOL_CONSTANT) {
                check_use(k, it, mark, SYMBOL_TYPE, use->text, use->offset);
            }
        }
    }
    free(around);
}

/** If path is "dir/name.h", returns "name.h". */
static const char *inside(const char *path, const char *dir) {
    size_t n = strlen(dir);
    if (path[0] != '"' || strncmp(path + 1, dir, n) || path[1 + n] != '/') return NULL;
    return path + n + 2;
}

/** True if header, such as net/tcp.h", is generated from source, such as net/tcp.c. */
static bool made_from(const char *header, const char *source) {
    size_t n = strlen(source) - 1;
    return !strncmp(header, source, n) && !strcmp(header + n, "h\"");
}

static bool is_macros_header(const item *it, const config *c) {
    size_t n = strlen(c->macros_header);
    return strlen(it->name) == n + 2 && !memcmp(it->name + 1, c->macros_header, n);
}

static void check_include(checker *k, const item *it, const char *path, const path_list *sources,
                          const config *c) {
    const char *in_public = inside(it->name, c->public_dir);
    const char *in_package = inside(it->name, c->package_dir);
    const char *in_private = inside(it->name, c->private_dir);
    const char *header = in_public ? in_public : in_package ? in_package : in_private;
    int stem = (int)strlen(path) - 2;
    bool is_macros = is_macros_header(it, c);

    if (it->marks && (is_macros ||
                      (in_private && made_from(in_private, path)))) {
        problems_add(k->problems, it->start, "%s never needs a marker", it->name);
        return;
    }
    if (c->require_include_markers && !it->marks && !is_macros &&
        !(header && made_from(header, path))) {
        problems_add(k->problems, it->start, "%s has no marker: use %s// @pkg or // @pvt",
                     it->name, c->allow_public ? "// @pub, " : "");
    }
    if (!header) return;

    if (made_from(header, path)) {
        if (!in_private) {
            problems_add(k->problems, it->start, "include %s/%.*s.h instead, which includes this", c->private_dir,
                         stem, path);
        }
    } else if (in_private) {
        int n = (int)strcspn(in_private, "\"");
        if (n > 2) n -= 2;
        problems_add(k->problems, it->start, "only %s/%.*s.c can include %s/%.*s.h", c->source_dir,
                     n, in_private, c->private_dir, n, in_private);
    } else if (in_package && (it->marks & MARK_PUB)) {
        problems_add(k->problems, it->start, "a public header can't include a package header");
    } else if (in_public && !(it->marks & MARK_PUB) && c->require_package_includes) {
        for (size_t i = 0; i < sources->count; i++) {
            if (!made_from(in_public, sources->paths[i])) continue;
            int n = (int)strlen(sources->paths[i]) - 2;
            if (!c->allow_public) {
                problems_add(k->problems, it->start, "include %s/%.*s.h instead", c->package_dir, n,
                             sources->paths[i]);
                continue;
            }
            problems_add(k->problems, it->start,
                         "include %s/%.*s.h instead, or mark this // @pub if %s/%.*s.h needs it",
                         c->package_dir, n, sources->paths[i], c->public_dir, stem, path);
        }
    }
}

/** A file has to include the macros before it uses one. */
static void check_macros_included(checker *k, const config *c) {
    const item *user = NULL;
    for (size_t i = 0; i < k->scan->count; i++) {
        const item *it = &k->scan->items[i];
        if (it->kind == ITEM_INCLUDE && is_macros_header(it, c)) {
            if (user) {
                problems_add(k->problems, it->start, "include %s before using %s on line %u",
                             c->macros_header, marks_name(user->marks), user->line);
            }
            return;
        }
        // #include and #define lines are marked with comments, not macros.
        if (!user && it->marks && it->kind != ITEM_INCLUDE && it->kind != ITEM_DEFINE) user = it;
    }
    if (user) {
        problems_add(k->problems, user->start, "%s needs #include \"%s\" at the top of the file",
                     marks_name(user->marks), c->macros_header);
    }
}

static void check_includes(checker *k, const char *path, const path_list *sources,
                           const config *c) {
    const item *first = NULL;
    bool marked = false;
    for (size_t i = 0; i < k->scan->count; i++) {
        const item *it = &k->scan->items[i];
        if (it->marks) marked = true;
        if (it->kind != ITEM_INCLUDE) continue;
        if (!first) first = it;
        check_include(k, it, path, sources, c);
    }
    // Without markers, the file's own headers are empty.
    if (!marked) return;
    const char *own = first ? inside(first->name, c->private_dir) : NULL;
    if (!own || !made_from(own, path)) {
        problems_add(k->problems, first ? first->start : 0, "the first include must be %s/%.*s.h",
                     c->private_dir, (int)strlen(path) - 2, path);
    }
}

void check_file(scan_result *scan, const char *path, const path_list *sources, const config *c) {
    checker k = {.problems = &scan->problems, .config = c, .scan = scan};
    collect_definitions(&k);
    check_same_marker(&k);
    for (size_t i = 0; i < scan->count; i++) {
        check_linkage(&k, &scan->items[i]);
        check_type_marker(&k, &scan->items[i]);
    }
    check_visibility(&k);
    check_includes(&k, path, sources, c);
    check_macros_included(&k, c);
    free(k.defs);
}
