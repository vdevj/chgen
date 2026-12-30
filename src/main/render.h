#pragma once

#include "scan.h"

#include <tree_sitter/api.h>

/**
 * Returns the header text for a declaration, without a final newline. Free the result.
 * Functions lose their body and variables lose their value.
 * text starts at the declaration, and may start with macros that aren't in the node.
 */
char *render_declaration(const char *text, uint32_t len, TSNode n, item_kind kind);

/**
 * Returns the header text that hides a type's contents. Free the result.
 * If the declaration can't be opaque, returns NULL and sets *problem.
 */
char *render_stub(const char *text, TSNode n, item_kind kind, char **problem);
