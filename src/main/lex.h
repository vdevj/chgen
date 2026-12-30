#pragma once

#include <stddef.h>
#include <stdint.h>

typedef enum token_kind {
    TOKEN_WORD,
    TOKEN_PUNCT,     /**< One character. */
    TOKEN_LITERAL,   /**< A string, character or number. */
    TOKEN_DIRECTIVE, /**< A whole # line, including continued lines and comments. */
} token_kind;

typedef struct token {
    token_kind kind;
    uint32_t start;
    uint32_t end;
    uint32_t row;   /**< From 0. */
    uint32_t depth; /**< Braces around the token. Both { and } count as inside. */
} token;

/** One or more marker macros in a row, such as PUB OPQ. */
typedef struct macro_mark {
    unsigned marks;
    bool repeated;  /**< The same marker appears twice. */
    uint32_t start; /**< Offset of the first marker. */
    size_t next;    /**< Index of the first token after the markers. */
} macro_mark;

typedef struct comment_token {
    unsigned marks; /**< Set for marker comments, such as // @pub or a block comment with @pub. */
    uint32_t start;
    uint32_t end;
    bool alone; /**< Nothing is before it on the line. */
} comment_token;

typedef struct lex_result {
    char *text; /**< Copy of the source, adjusted so tree-sitter can parse it. */
    token *tokens;
    size_t token_count;
    macro_mark *macros;
    size_t macro_count;
    comment_token *comments;
    size_t comment_count;
} lex_result;

/**
 * Splits a source file into tokens, markers and comments. Marker macros are not
 * tokens, and are replaced by spaces in the text. Offsets are the same in both texts.
 */
lex_result lex_source(const char *text, uint32_t len, bool prefixed);

/** The marks for a marker macro, or 0. Prefixed markers start with CHG_. */
unsigned marker_parse(const char *s, size_t n, bool prefixed);

void lex_result_free(lex_result *r);

typedef enum directive_kind {
    DIRECTIVE_IF, /**< Also #ifdef and #ifndef. */
    DIRECTIVE_ELSE, /**< Also #elif, #elifdef and #elifndef. */
    DIRECTIVE_ENDIF,
    DIRECTIVE_INCLUDE,
    DIRECTIVE_DEFINE,
    DIRECTIVE_OTHER,
} directive_kind;

/** Classifies a directive. Sets *rest to the offset after its name, spaces and block comments. */
directive_kind directive_parse(const char *text, uint32_t start, uint32_t end, uint32_t *rest);

/** True for characters that can be in an identifier. */
bool is_word_char(char c);
