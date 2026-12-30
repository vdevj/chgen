#include "lex.h"

#include "mem.h"
#include "scan.h"

#include <stdlib.h>
#include <string.h>

typedef struct lexer {
    const char *s;
    uint32_t len;
    uint32_t i;
    uint32_t row;
    bool in_directive; /**< The last token is a directive that hasn't ended. */
    bool line_blank;  /**< Only spaces so far on this line. */
    bool run_open;    /**< No tokens since the last marker macro. */
    uint32_t depth;
    uint32_t *saved; /**< Depth at each open #if. */
    size_t saved_count;
    size_t saved_cap;
    size_t token_cap;
    lex_result out;
    size_t macro_cap;
    size_t comment_cap;
} lexer;

static bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v';
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool is_word_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c) || c == '_' ||
           (unsigned char)c >= 0x80;
}

static char peek(const lexer *l, uint32_t ahead) {
    return ahead < l->len - l->i ? l->s[l->i + ahead] : '\0';
}

/** Length of a backslash-newline at the current position, or 0. */
static uint32_t splice_len(const lexer *l) {
    if (peek(l, 0) != '\\') return 0;
    if (peek(l, 1) == '\n') return 2;
    if (peek(l, 1) == '\r' && peek(l, 2) == '\n') return 3;
    return 0;
}

static bool skip_splice(lexer *l) {
    uint32_t n = splice_len(l);
    if (!n) return false;
    l->i += n;
    l->row++;
    return true;
}

static void skip_block_comment(lexer *l) {
    l->i += 2;
    while (l->i < l->len) {
        if (peek(l, 0) == '*' && peek(l, 1) == '/') {
            l->i += 2;
            return;
        }
        if (l->s[l->i++] == '\n') l->row++;
    }
}

static unsigned comment_marks(const char *s, size_t n) {
    while (n && is_space(*s)) s++, n--;
    while (n && is_space(s[n - 1])) n--;
    if (n != 4) return 0;
    if (!memcmp(s, "@pub", 4)) return MARK_PUB;
    if (!memcmp(s, "@pkg", 4)) return MARK_PKG;
    if (!memcmp(s, "@pvt", 4)) return MARK_PVT;
    return 0;
}

static void add_comment(lexer *l, comment_token c) {
    c.end = l->i;
    lex_result *o = &l->out;
    o->comments = mem_grow(o->comments, o->comment_count, &l->comment_cap, sizeof c);
    o->comments[o->comment_count++] = c;
}

static void line_comment(lexer *l) {
    comment_token c = {.start = l->i, .alone = l->line_blank};
    while (l->i < l->len && l->s[l->i] != '\n') {
        if (!skip_splice(l)) l->i++;
    }
    c.marks = comment_marks(l->s + c.start + 2, l->i - c.start - 2);
    add_comment(l, c);
}

static void block_comment(lexer *l) {
    comment_token c = {.start = l->i, .alone = l->line_blank};
    skip_block_comment(l);
    if (l->i - c.start >= 4) c.marks = comment_marks(l->s + c.start + 2, l->i - c.start - 4);
    add_comment(l, c);
}

static void skip_quoted(lexer *l, char quote) {
    l->i++;
    // An unclosed quote ends with the line, as in: #error don't
    while (l->i < l->len && l->s[l->i] != '\n') {
        if (skip_splice(l)) continue;
        char c = l->s[l->i++];
        if (c == quote) return;
        if (c == '\\' && l->i < l->len && l->s[l->i] != '\n') l->i++;
    }
}

static void skip_number(lexer *l) {
    while (is_word_char(peek(l, 0)) || peek(l, 0) == '.' ||
           (peek(l, 0) == '\'' && is_word_char(peek(l, 1)))) {
        l->i++;
    }
}

unsigned marker_parse(const char *s, size_t n, bool prefixed) {
    if (prefixed) {
        if (n < 4 || memcmp(s, "CHG_", 4)) return 0;
        s += 4;
        n -= 4;
    }
    if (n != 3) return 0;
    if (!memcmp(s, "PUB", 3)) return MARK_PUB;
    if (!memcmp(s, "PKG", 3)) return MARK_PKG;
    if (!memcmp(s, "PVT", 3)) return MARK_PVT;
    if (!memcmp(s, "OPQ", 3)) return MARK_OPQ;
    return 0;
}

/** Records a marker macro, and replaces it with spaces. */
static void add_mark(lexer *l, unsigned mark, uint32_t start) {
    lex_result *o = &l->out;
    memset(o->text + start, ' ', l->i - start);
    if (!l->run_open) {
        o->macros = mem_grow(o->macros, o->macro_count, &l->macro_cap, sizeof *o->macros);
        o->macros[o->macro_count++] = (macro_mark){.start = start, .next = o->token_count};
    }
    macro_mark *m = &o->macros[o->macro_count - 1];
    m->repeated |= (m->marks & mark) != 0;
    m->marks |= mark;
    l->run_open = true;
}

static void add_token(lexer *l, token_kind kind, uint32_t start, uint32_t row) {
    lex_result *o = &l->out;
    token t = {.kind = kind, .start = start, .end = l->i, .row = row};
    char c = l->s[start];
    if (kind == TOKEN_PUNCT && c == '{') l->depth++;
    t.depth = l->depth;
    if (kind == TOKEN_PUNCT && c == '}' && l->depth) l->depth--;
    o->tokens = mem_grow(o->tokens, o->token_count, &l->token_cap, sizeof t);
    o->tokens[o->token_count++] = t;
    l->run_open = false;
}

/** Skips spaces, continued lines and block comments inside a directive. */
static uint32_t skip_blanks(const char *text, uint32_t i, uint32_t end) {
    while (i < end) {
        if (text[i] == ' ' || text[i] == '\t') {
            i++;
        } else if (text[i] == '\\' && i + 1 < end && text[i + 1] == '\n') {
            i += 2;
        } else if (text[i] == '\\' && i + 2 < end && text[i + 1] == '\r' && text[i + 2] == '\n') {
            i += 3;
        } else if (text[i] == '/' && i + 1 < end && text[i + 1] == '*') {
            i += 2;
            while (i < end && !(text[i] == '*' && i + 1 < end && text[i + 1] == '/')) i++;
            i = i < end ? i + 2 : end;
        } else {
            break;
        }
    }
    return i;
}

directive_kind directive_parse(const char *text, uint32_t start, uint32_t end, uint32_t *rest) {
    uint32_t i = start + 1;
    while (i < end && (text[i] == ' ' || text[i] == '\t')) i++;
    uint32_t name = i;
    while (i < end && is_word_char(text[i])) i++;
    size_t n = i - name;
    *rest = skip_blanks(text, i, end);

    static const struct {
        const char *name;
        directive_kind kind;
    } known[] = {
        {"if", DIRECTIVE_IF},          {"ifdef", DIRECTIVE_IF},
        {"ifndef", DIRECTIVE_IF},      {"else", DIRECTIVE_ELSE},
        {"elif", DIRECTIVE_ELSE},      {"elifdef", DIRECTIVE_ELSE},
        {"elifndef", DIRECTIVE_ELSE},  {"endif", DIRECTIVE_ENDIF},
        {"include", DIRECTIVE_INCLUDE}, {"define", DIRECTIVE_DEFINE},
    };
    for (size_t k = 0; k < sizeof known / sizeof *known; k++) {
        if (strlen(known[k].name) == n && !memcmp(known[k].name, text + name, n)) {
            return known[k].kind;
        }
    }
    return DIRECTIVE_OTHER;
}

static void end_directive(lexer *l) {
    if (!l->in_directive) return;
    l->in_directive = false;
    token *t = &l->out.tokens[l->out.token_count - 1];
    t->end = l->i;

    // Branches of one #if can each open the same brace, so start each at the same depth.
    uint32_t rest;
    switch (directive_parse(l->s, t->start, t->end, &rest)) {
    case DIRECTIVE_IF:
        l->saved = mem_grow(l->saved, l->saved_count, &l->saved_cap, sizeof *l->saved);
        l->saved[l->saved_count++] = l->depth;
        break;
    case DIRECTIVE_ELSE:
        if (l->saved_count) l->depth = l->saved[l->saved_count - 1];
        break;
    case DIRECTIVE_ENDIF:
        if (l->saved_count) l->saved_count--;
        break;
    default: break;
    }
}

static bool is_punct(const lex_result *r, size_t i, char c) {
    return i < r->token_count && r->tokens[i].kind == TOKEN_PUNCT &&
           r->text[r->tokens[i].start] == c;
}

/**
 * Tree-sitter only accepts one word as an enum's type, and not "unsigned".
 * Writes "int" instead, as only the length of the text matters for parsing.
 */
static void simplify_enum_types(lex_result *r) {
    for (size_t i = 0; i < r->token_count; i++) {
        const token *t = &r->tokens[i];
        if (t->kind != TOKEN_WORD || t->end - t->start != 4 ||
            memcmp(r->text + t->start, "enum", 4)) {
            continue;
        }
        size_t colon = i + 1;
        while (colon < r->token_count && r->tokens[colon].kind == TOKEN_WORD) colon++;
        if (!is_punct(r, colon, ':')) continue;
        size_t end = colon + 1;
        while (end < r->token_count && r->tokens[end].kind == TOKEN_WORD) end++;
        // enum e field : WIDTH; is a bit-field, not a type.
        if (end == colon + 1 || !(is_punct(r, end, '{') ||
                                  (is_punct(r, end, ';') && colon <= i + 2))) {
            continue;
        }
        uint32_t from = r->tokens[colon + 1].start, to = r->tokens[end - 1].end;
        if (to - from < 3) continue;
        for (uint32_t k = from; k < to; k++) {
            if (r->text[k] != '\n') r->text[k] = ' ';
        }
        memcpy(r->text + from, "int", 3);
    }
}

lex_result lex_source(const char *text, uint32_t len, bool prefixed) {
    lexer l = {.s = text, .len = len, .line_blank = true};
    l.out.text = mem_resize(NULL, (size_t)len + 1, 1);
    if (len) memcpy(l.out.text, text, len);
    l.out.text[len] = '\0';

    while (l.i < len) {
        char c = text[l.i];
        if (skip_splice(&l)) continue;
        if (c == '\n') {
            end_directive(&l);
            l.i++;
            l.row++;
            l.line_blank = true;
            continue;
        }
        if (is_space(c)) {
            l.i++;
            continue;
        }
        if (c == '/' && peek(&l, 1) == '/') {
            line_comment(&l);
            continue;
        }
        if (c == '/' && peek(&l, 1) == '*') {
            // A comment doesn't stop a # after it from starting a directive.
            block_comment(&l);
            continue;
        }

        uint32_t start = l.i, row = l.row;
        token_kind kind = TOKEN_PUNCT;
        unsigned mark = 0;
        if (c == '"' || c == '\'') {
            skip_quoted(&l, c);
            kind = TOKEN_LITERAL;
        } else if (is_digit(c)) {
            skip_number(&l);
            kind = TOKEN_LITERAL;
        } else if (is_word_char(c)) {
            while (is_word_char(peek(&l, 0))) l.i++;
            kind = TOKEN_WORD;
            if (!l.in_directive) mark = marker_parse(text + start, l.i - start, prefixed);
        } else {
            l.i++;
        }

        if (mark) {
            add_mark(&l, mark, start);
        } else if (c == '#' && l.line_blank) {
            add_token(&l, TOKEN_DIRECTIVE, start, row);
            l.in_directive = true;
        } else if (!l.in_directive) {
            add_token(&l, kind, start, row);
        }
        l.line_blank = false;
    }
    end_directive(&l);
    free(l.saved);
    simplify_enum_types(&l.out);
    return l.out;
}

void lex_result_free(lex_result *r) {
    free(r->text);
    free(r->tokens);
    free(r->macros);
    free(r->comments);
    *r = (lex_result){0};
}
