#include "decl.h"

#include "buf.h"
#include "mem.h"
#include "render.h"

#include <stdlib.h>
#include <string.h>

/** How many unknown macros chgen looks past in one declaration. */
#define MAX_MACROS 3

/** Limits on parses of one declaration, so that nonsense fails quickly. */
#define MAX_PARSES 1000
#define MAX_PARSES_UNMARKED 50

/** Part of a source file that may be one declaration. */
typedef struct slice {
    bool found;
    uint32_t end;
    uint32_t body_start; /**< The part between a function's braces. */
    uint32_t body_end;
} slice;

/** A word, or a word with arguments, that may be a macro. */
typedef struct unknown {
    uint32_t start;
    uint32_t end;
    size_t word; /**< Which word it is, as WORD and WORD(...) are both tried. */
} unknown;

typedef struct attempt {
    TSParser *parser;
    const char *original; /**< Starts at the declaration, like text. */
    char *text;
    uint32_t len;
    bool function;
    const unknown *unknowns;
    size_t count;
    unsigned *parses_left;
    // Set on success.
    TSTree *tree;
    TSNode node;
    decl found;
} attempt;

static bool is(TSNode n, const char *type) { return !strcmp(ts_node_type(n), type); }

static TSNode field(TSNode n, const char *name) {
    return ts_node_child_by_field_name(n, name, (uint32_t)strlen(name));
}

/** Adds a node's text to name, which may be NULL, after ", " if it isn't empty. */
static char *join_name(char *name, const char *text, TSNode n) {
    uint32_t start = ts_node_start_byte(n);
    size_t add = ts_node_end_byte(n) - start;
    size_t old = name ? strlen(name) : 0;
    size_t sep = old ? 2 : 0;
    name = mem_resize(name, old + sep + add + 1, 1);
    memcpy(name + old, ", ", sep);
    memcpy(name + old + sep, text + start, add);
    name[old + sep + add] = '\0';
    return name;
}

/**
 * Finds the name inside a declarator. Sets *function if the name is a function,
 * which is when the innermost thing around it is a parameter list.
 */
static TSNode declarator_name(TSNode n, bool *function) {
    *function = false;
    while (!ts_node_is_null(n)) {
        if (is(n, "identifier") || is(n, "type_identifier") || is(n, "primitive_type") ||
            is(n, "field_identifier")) {
            break;
        }
        if (is(n, "function_declarator")) {
            *function = true;
        } else if (is(n, "pointer_declarator") || is(n, "array_declarator")) {
            *function = false;
        }
        TSNode next = field(n, "declarator");
        // Parentheses and attributes have no field for what they contain.
        for (uint32_t i = 0; ts_node_is_null(next) && i < ts_node_named_child_count(n); i++) {
            TSNode c = ts_node_named_child(n, i);
            const char *type = ts_node_type(c);
            size_t len = strlen(type);
            bool declarator = len > 11 && !strcmp(type + len - 11, "_declarator");
            if (declarator || is(c, "identifier") || is(c, "type_identifier") ||
                is(c, "field_identifier")) {
                next = c;
            }
        }
        n = next;
    }
    return n;
}

/** Fills in kind and name. Returns false if n isn't a declaration chgen understands. */
static bool describe(const char *text, TSNode n, decl *d) {
    static const struct {
        const char *type;
        item_kind kind;
    } tagged[] = {
        {"struct_specifier", ITEM_STRUCT},
        {"union_specifier", ITEM_UNION},
        {"enum_specifier", ITEM_ENUM},
    };
    for (size_t i = 0; i < sizeof tagged / sizeof *tagged; i++) {
        if (!is(n, tagged[i].type)) continue;
        TSNode name = field(n, "name");
        d->kind = tagged[i].kind;
        if (!ts_node_is_null(name)) d->name = join_name(NULL, text, name);
        return true;
    }

    bool definition = is(n, "function_definition");
    if (is(n, "type_definition")) {
        d->kind = ITEM_TYPEDEF;
    } else if (definition || is(n, "declaration")) {
        d->kind = ITEM_VARIABLE;
    } else {
        return false;
    }
    TSNode type = field(n, "type");
    if (ts_node_is_null(type)) return false;
    if (d->kind == ITEM_VARIABLE && !ts_node_is_null(field(type, "body"))) {
        d->problem = format("declare the type and the name after it separately, or if that name "
                            "is a macro, put it before the type's name");
    }

    TSTreeCursor cur = ts_tree_cursor_new(n);
    bool all_functions = true;
    bool more = ts_tree_cursor_goto_first_child(&cur);
    for (; more; more = ts_tree_cursor_goto_next_sibling(&cur)) {
        const char *f = ts_tree_cursor_current_field_name(&cur);
        if (!f || strcmp(f, "declarator")) continue;
        bool function;
        TSNode name = declarator_name(ts_tree_cursor_current_node(&cur), &function);
        if (ts_node_is_null(name)) continue;
        if (!function) all_functions = false;
        d->name = join_name(d->name, text, name);
    }
    ts_tree_cursor_delete(&cur);

    // In int f(void), x; the x still needs extern, which is also fine for f.
    if (d->kind == ITEM_VARIABLE && all_functions) d->kind = ITEM_FUNCTION;

    // An unknown macro can make a struct look like a function with no parameters.
    return d->name && (!definition || d->kind == ITEM_FUNCTION);
}

/** Finds static, inline and extern. */
static void find_specifiers(const char *text, TSNode n, bool function, decl *d) {
    bool is_extern = false, has_value = false;
    for (uint32_t i = 0; i < ts_node_child_count(n); i++) {
        TSNode c = ts_node_child(n, i);
        const char *s = text + ts_node_start_byte(c);
        size_t len = ts_node_end_byte(c) - ts_node_start_byte(c);
        if (is(c, "init_declarator")) has_value = true;
        // constexpr variables are always static.
        if (is(c, "type_qualifier") && len == 9 && !memcmp(s, "constexpr", 9)) d->is_static = true;
        if (!is(c, "storage_class_specifier")) continue;
        if (len == 6 && !memcmp(s, "static", 6)) d->is_static = true;
        if (len == 6 && !memcmp(s, "extern", 6)) is_extern = true;
        if ((len == 6 && !memcmp(s, "inline", 6)) || (len > 7 && !memcmp(s, "__inline", 8))) {
            d->is_inline = true;
        }
    }
    switch (d->kind) {
    case ITEM_FUNCTION: d->is_definition = function; break;
    case ITEM_VARIABLE: d->is_definition = !is_extern || has_value; break;
    case ITEM_TYPEDEF: d->is_definition = true; break;
    default: d->is_definition = !ts_node_is_null(field(n, "body")); break;
    }
}

static void add_name(symbol_list *l, symbol_kind kind, const char *text, TSNode n, uint32_t base) {
    uint32_t start = ts_node_start_byte(n);
    symbol_list_add(l, kind, text + start, ts_node_end_byte(n) - start, base + start);
}

/** Finds the tags, types and constants inside a declaration. */
static void walk_names(const char *text, TSNode parent, uint32_t base, decl *d) {
    const char *parent_type = ts_node_type(parent);
    size_t parent_len = strlen(parent_type);
    bool in_declarator = parent_len > 11 && !strcmp(parent_type + parent_len - 11, "_declarator");
    TSTreeCursor cur = ts_tree_cursor_new(parent);
    bool more = ts_tree_cursor_goto_first_child(&cur);
    for (; more; more = ts_tree_cursor_goto_next_sibling(&cur)) {
        TSNode n = ts_tree_cursor_current_node(&cur);
        const char *f = ts_tree_cursor_current_field_name(&cur);
        if (!f) f = "";
        // Values aren't copied to headers, and only macros matter in attributes and #if.
        if (!strcmp(f, "condition") || is(n, "attribute_specifier") ||
            is(n, "attribute_declaration") ||
            (is(parent, "init_declarator") && !strcmp(f, "value"))) {
            continue;
        }
        if (is(n, "struct_specifier") || is(n, "union_specifier") || is(n, "enum_specifier")) {
            TSNode tag = field(n, "name");
            bool body = !ts_node_is_null(field(n, "body"));
            if (!ts_node_is_null(tag)) {
                add_name(body ? &d->defines : &d->uses, SYMBOL_TAG, text, tag, base);
            }
            walk_names(text, n, base, d);
        } else if (is(n, "enumerator")) {
            add_name(&d->defines, SYMBOL_CONSTANT, text, field(n, "name"), base);
            walk_names(text, n, base, d);
        } else if (is(n, "type_identifier")) {
            if (!strcmp(f, "type") || !strcmp(f, "underlying_type")) {
                add_name(&d->uses, SYMBOL_TYPE, text, n, base);
            }
        } else if (is(n, "identifier")) {
            bool names_something = !strcmp(f, "declarator") || !strcmp(f, "name") ||
                                   (in_declarator && strcmp(f, "size"));
            if (!names_something) add_name(&d->uses, SYMBOL_CONSTANT, text, n, base);
        } else {
            walk_names(text, n, base, d);
        }
    }
    ts_tree_cursor_delete(&cur);
}

static void find_names(const char *text, TSNode n, uint32_t base, decl *d) {
    uint32_t offset = base + ts_node_start_byte(n);
    if (d->kind == ITEM_STRUCT || d->kind == ITEM_UNION || d->kind == ITEM_ENUM) {
        if (d->name) symbol_list_add(&d->defines, SYMBOL_TAG, d->name, strlen(d->name), offset);
    } else {
        symbol_kind kind = d->kind == ITEM_TYPEDEF ? SYMBOL_TYPE : SYMBOL_VALUE;
        for (const char *s = d->name; s && *s;) {
            size_t len = strcspn(s, ",");
            symbol_list_add(&d->defines, kind, s, len, offset);
            s += len;
            s += strspn(s, ", ");
        }
    }
    walk_names(text, n, base, d);
}

/** Parses the text as it is now. It must be exactly one declaration. */
static bool try_parse(attempt *a) {
    --*a->parses_left;
    TSTree *tree = ts_parser_parse_string(a->parser, NULL, a->text, a->len);
    if (!tree) return false;
    TSNode root = ts_tree_root_node(tree);
    uint32_t count = 0;
    TSNode only = {0};
    for (uint32_t i = 0; i < ts_node_child_count(root); i++) {
        TSNode c = ts_node_child(root, i);
        uint32_t start = ts_node_start_byte(c);
        bool semicolon = ts_node_end_byte(c) == start + 1 && a->text[start] == ';';
        if (semicolon || is(c, "comment")) continue;
        only = c;
        count++;
    }
    decl d = {0};
    if (!ts_node_has_error(root) && count == 1 &&
        is(only, "function_definition") == a->function && describe(a->original, only, &d)) {
        a->tree = tree;
        a->node = only;
        a->found = d;
        return true;
    }
    decl_free(&d);
    ts_tree_delete(tree);
    return false;
}

/** Tries every way to blank out n unknown words, starting with the leftmost. */
static bool try_without(attempt *a, size_t n, size_t first) {
    if (!*a->parses_left) return false;
    if (!n) return try_parse(a);
    for (size_t i = first; i < a->count; i++) {
        const unknown *u = &a->unknowns[i];
        memset(a->text + u->start, ' ', u->end - u->start);
        size_t next = i + 1;
        while (next < a->count && a->unknowns[next].start < u->end) next++;
        if (next < a->count && a->unknowns[next].word == u->word) next++;
        bool ok = try_without(a, n - 1, next);
        if (ok) return true;
        memcpy(a->text + u->start, a->original + u->start, u->end - u->start);
    }
    return false;
}

static bool is_keyword(const char *s, size_t n) {
    static const char *const words[] = {
        "alignas",  "auto",     "bool",     "char",         "const",    "constexpr", "double",
        "enum",     "extern",   "float",    "inline",       "int",      "long",      "register",
        "restrict", "short",    "signed",   "static",       "struct",   "typedef",   "typeof",
        "union",    "unsigned", "void",     "volatile",     "_Alignas", "_Atomic",   "_Bool",
        "_Complex", "_Noreturn", "_BitInt", "_Thread_local", "thread_local",
    };
    for (size_t i = 0; i < sizeof words / sizeof *words; i++) {
        if (strlen(words[i]) == n && !memcmp(words[i], s, n)) return true;
    }
    return false;
}

static bool is_char(const char *text, const token *t, char c) {
    return t->kind == TOKEN_PUNCT && text[t->start] == c;
}

/** Lists the words before the body or value that may be macros. */
static unknown *find_unknowns(const char *text, const lex_result *lex, size_t first,
                              uint32_t end, size_t *count) {
    unknown *list = NULL;
    size_t cap = 0;
    uint32_t base = lex->tokens[first].start;
    *count = 0;
    for (size_t i = first; i < lex->token_count && lex->tokens[i].start < end; i++) {
        const token *t = &lex->tokens[i];
        if (is_char(text, t, '{') || is_char(text, t, '=') || is_char(text, t, ';')) break;
        if (t->kind != TOKEN_WORD || is_keyword(text + t->start, t->end - t->start)) continue;
        unknown u = {.start = t->start - base, .end = t->end - base, .word = i};
        list = mem_grow(list, *count, &cap, sizeof u);
        list[(*count)++] = u;

        size_t k = i + 1;
        if (k >= lex->token_count || !is_char(text, &lex->tokens[k], '(')) continue;
        for (unsigned open = 0; k < lex->token_count && lex->tokens[k].start < end; k++) {
            if (is_char(text, &lex->tokens[k], '(')) open++;
            if (is_char(text, &lex->tokens[k], ')') && !--open) {
                u.end = lex->tokens[k].end - base;
                list = mem_grow(list, *count, &cap, sizeof u);
                list[(*count)++] = u;
                break;
            }
        }
    }
    return list;
}

/** Finds where the declaration ends if it is a function, and if it isn't. */
static void find_ends(const char *text, const lex_result *lex, size_t first, slice *function,
                      slice *other, bool *split) {
    uint32_t outside = lex->tokens[first].depth;
    unsigned open_ifs = 0;
    for (size_t i = first; i < lex->token_count; i++) {
        const token *t = &lex->tokens[i];
        if (t->kind == TOKEN_DIRECTIVE) {
            uint32_t rest;
            directive_kind kind = directive_parse(text, t->start, t->end, &rest);
            bool conditional =
                kind == DIRECTIVE_IF || kind == DIRECTIVE_ELSE || kind == DIRECTIVE_ENDIF;
            if (conditional && (t->depth == outside || (kind != DIRECTIVE_IF && !open_ifs))) {
                *split = !function->found;
                return;
            }
            if (kind == DIRECTIVE_IF) open_ifs++;
            if (kind == DIRECTIVE_ENDIF) open_ifs--;
        } else if (is_char(text, t, '{') && t->depth == outside + 1 && !function->body_start) {
            function->body_start = t->end;
        } else if (is_char(text, t, '}') && t->depth == outside + 1 && !function->found) {
            *function = (slice){true, t->end, function->body_start, t->start};
        } else if (is_char(text, t, ';') && t->depth == outside) {
            *other = (slice){.found = true, .end = t->end};
            return;
        }
    }
}

static void start_attempt(attempt *a, const slice *s, uint32_t base, const lex_result *lex) {
    if (!s->found) return;
    a->len = s->end - base;
    a->text = mem_resize(NULL, (size_t)a->len + 1, 1);
    memcpy(a->text, lex->text + base, a->len);
    a->text[a->len] = '\0';
    // What's inside a function doesn't matter, and may use macros that don't parse.
    if (s->body_start) memset(a->text + (s->body_start - base), ' ', s->body_end - s->body_start);
}

/** Reports nested types that can't be repeated in a header, because they have no tag. */
static void check_nested_tags(const char *text, TSNode n, decl *d) {
    for (uint32_t i = 0; !d->problem && i < ts_node_named_child_count(n); i++) {
        TSNode c = ts_node_named_child(n, i);
        TSNode type = is(c, "field_declaration") ? field(c, "type") : (TSNode){0};
        bool untagged = !ts_node_is_null(type) && !ts_node_is_null(field(type, "body")) &&
                        ts_node_is_null(field(type, "name"));
        if (untagged) {
            const char *keyword = is(type, "struct_specifier")  ? "struct"
                                  : is(type, "union_specifier") ? "union"
                                                                : "enum";
            bool function;
            TSNode at = declarator_name(field(c, "declarator"), &function);
            if (ts_node_is_null(at)) at = field(c, "declarator");
            // An unnamed member is fine, unless it's an enum.
            if (!ts_node_is_null(at)) {
                char *name = join_name(NULL, text, at);
                d->problem = format("nested %s %s needs a tag, such as %s %s_%s", keyword, name,
                                    keyword, name, keyword);
                free(name);
            } else if (is(type, "enum_specifier")) {
                d->problem = format("nested enum needs a tag");
            }
        }
        check_nested_tags(text, c, d);
    }
}

static void check_tags(const char *text, TSNode n, decl *d) {
    TSNode type = d->kind == ITEM_TYPEDEF ? field(n, "type") : n;
    if (d->problem || ts_node_is_null(type)) return;
    const char *keyword = is(type, "struct_specifier")  ? "struct"
                          : is(type, "union_specifier") ? "union"
                          : is(type, "enum_specifier")  ? "enum"
                                                        : NULL;
    if (!keyword || ts_node_is_null(field(type, "body"))) return;
    if (!ts_node_is_null(field(type, "name"))) {
        check_nested_tags(text, field(type, "body"), d);
    } else if (d->name) {
        d->problem = format("marked %s %s needs a tag: typedef %s %s {...} %s;", keyword, d->name,
                            keyword, d->name, d->name);
    } else {
        d->problem = format("marked %s needs a tag: %s name {...};", keyword, keyword);
    }
}

decl decl_parse(TSParser *parser, const char *text, const lex_result *lex, size_t start,
                unsigned marks) {
    decl d = {0};
    const token *first = start < lex->token_count ? &lex->tokens[start] : NULL;
    if (!first || (first->kind != TOKEN_WORD && !is_char(text, first, '['))) {
        d.problem = format("can't parse this declaration");
        return d;
    }

    slice ends[2] = {0};
    bool split = false;
    find_ends(text, lex, start, &ends[0], &ends[1], &split);
    if (split) {
        d.problem =
            format("an #if splits this declaration: put whole declarations inside the #if");
        return d;
    }

    uint32_t base = first->start;
    uint32_t longest = ends[1].found ? ends[1].end : ends[0].end;
    size_t count;
    unknown *unknowns = find_unknowns(text, lex, start, longest, &count);
    unsigned parses_left = marks ? MAX_PARSES : MAX_PARSES_UNMARKED;
    attempt tries[2] = {0};
    const attempt *won = NULL;
    for (size_t i = 0; i < 2; i++) {
        tries[i] = (attempt){.parser = parser,
                             .original = text + base,
                             .function = i == 0,
                             .unknowns = unknowns,
                             .count = count,
                             .parses_left = &parses_left};
        start_attempt(&tries[i], &ends[i], base, lex);
    }
    for (size_t n = 0; !won && n <= MAX_MACROS; n++) {
        for (size_t i = 0; !won && i < 2; i++) {
            if (tries[i].text && try_without(&tries[i], n, 0)) won = &tries[i];
        }
    }

    if (won) {
        d = won->found;
        d.end = base + won->len;
        find_specifiers(won->original, won->node, won->function, &d);
        find_names(won->original, won->node, base, &d);
        for (size_t i = 0; i < count; i++) {
            const token *t = &lex->tokens[unknowns[i].word];
            uint32_t at = unknowns[i].start;
            if (won->text[at] != ' ' || (i && unknowns[i - 1].word == unknowns[i].word)) continue;
            symbol_list_add(&d.macros, SYMBOL_MACRO, text + t->start, t->end - t->start, t->start);
        }
        if (marks) check_tags(won->original, won->node, &d);
        if (!d.problem) d.text = render_declaration(won->original, won->len, won->node, d.kind);
        if (!d.problem && (marks & MARK_OPQ)) {
            d.stub = render_stub(won->original, won->node, d.kind, &d.problem);
        }
        ts_tree_delete(won->tree);
    } else {
        d.problem = format("can't parse this declaration");
    }
    for (size_t i = 0; i < 2; i++) free(tries[i].text);
    free(unknowns);
    return d;
}

void decl_free(decl *d) {
    free(d->name);
    free(d->text);
    free(d->stub);
    free(d->problem);
    symbol_list_free(&d->defines);
    symbol_list_free(&d->uses);
    symbol_list_free(&d->macros);
    *d = (decl){0};
}
