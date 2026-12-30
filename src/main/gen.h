#pragma once

#include "config.h"

/**
 * Writes the headers for every .c file, and removes headers it wrote for files that are
 * gone. If anything is wrong, prints why and changes nothing.
 * With check_only, never changes anything, and fails if there was something to change.
 * Returns the exit status: 0 for success, 1 for errors in the source, 2 for others.
 */
int generate(const config *c, bool check_only);

/** Returns the text of chgen_macros.h. Free the result. */
char *macro_header(const config *c);
