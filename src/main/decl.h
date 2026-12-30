#pragma once

#include "lex.h"
#include "scan.h"

#include <tree_sitter/api.h>

/** A parsed declaration. The strings are owned by whoever asked for it. */
typedef struct decl {
    item_kind kind;
    char *name;    /**< Several names are joined with ", ". */
    char *text;    /**< What to write in a header. */
    char *stub;    /**< The same for OPQ, or NULL if there was no OPQ. */
    uint32_t end;  /**< Offset after the declaration, including a function's body. */
    bool is_static;
    bool is_inline;
    bool is_definition;
    symbol_list defines;
    symbol_list uses;
    symbol_list macros;
    char *problem; /**< Why it can't be used, or NULL. */
} decl;

/**
 * Parses the declaration that starts at a token.
 * If marks is 0, less effort is made to look past unknown macros.
 */
decl decl_parse(TSParser *parser, const char *text, const lex_result *lex, size_t first,
                unsigned marks);

void decl_free(decl *d);
