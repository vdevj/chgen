#pragma once

#include <stddef.h>

/** Like realloc for count elements of size, but exits if out of memory. */
void *mem_resize(void *p, size_t count, size_t size);

/** Grows *cap so that one more element fits after count. */
void *mem_grow(void *p, size_t count, size_t *cap, size_t size);
