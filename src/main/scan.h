#pragma once

#include "config.h"
#include "problems.h"

#include <stddef.h>
#include <stdint.h>

enum : unsigned {
    MARK_PUB = 1u << 0,
    MARK_PKG = 1u << 1,
    MARK_PVT = 1u << 2,
    MARK_OPQ = 1u << 3,
};

typedef enum item_kind {
    ITEM_INCLUDE,
    ITEM_DEFINE,
    ITEM_FUNCTION,
    ITEM_VARIABLE,
    ITEM_STRUCT,
    ITEM_UNION,
    ITEM_ENUM,
    ITEM_TYPEDEF,
    // Every ITEM_IF has a matching ITEM_ENDIF.
    ITEM_IF,
    ITEM_ELSE, /**< Also #elif and similar. */
    ITEM_ENDIF,
} item_kind;

typedef enum symbol_kind {
    SYMBOL_TAG,      /**< After struct, union or enum. */
    SYMBOL_TYPE,     /**< From a typedef. */
    SYMBOL_VALUE,    /**< A function or variable. */
    SYMBOL_CONSTANT, /**< In an enum. */
    SYMBOL_MACRO,
} symbol_kind;

typedef struct symbol {
    symbol_kind kind;
    char *text;
    uint32_t offset;
} symbol;

typedef struct symbol_list {
    symbol *list;
    size_t count;
    size_t cap;
} symbol_list;

/** Adds a copy of n bytes of text. */
void symbol_list_add(symbol_list *l, symbol_kind kind, const char *text, size_t n, uint32_t offset);

void symbol_list_free(symbol_list *l);

/** A file-scope declaration or directive. */
typedef struct item {
    item_kind kind;
    unsigned marks; /**< 0 if it has no marker. */
    char *name;     /**< Several names are joined with ", ". NULL if there is none. */
    char *text;     /**< What to write in a header. */
    char *stub;     /**< What to write instead where OPQ hides the contents, or NULL. */
    char *doc;      /**< Doc comment, or NULL. */
    uint32_t start; /**< Byte offset, after the marker. */
    uint32_t end;
    uint32_t line; /**< From 1. */
    bool is_static;
    bool is_inline;
    bool is_definition; /**< Not a prototype, extern variable or forward declaration. */
    symbol_list defines;
    /** Types and constants the header text needs. Constants may be other identifiers. */
    symbol_list uses;
    symbol_list macros; /**< Unknown macros that were ignored to parse it. */
} item;

typedef struct scan_result {
    item *items;
    size_t count;
    problems problems;
} scan_result;

/**
 * Finds the file-scope declarations and directives in a C file, in source order.
 * Unmarked declarations that can't be parsed are left out.
 */
scan_result scan_source(const char *text, uint32_t len, const config *c);

void scan_result_free(scan_result *r);

const char *item_kind_name(item_kind kind);
