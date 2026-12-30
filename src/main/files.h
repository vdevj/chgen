#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct path_list {
    char **paths; /**< Relative to the folder that was searched. */
    size_t count;
    size_t cap;
} path_list;

/**
 * Finds every file with an ending, such as ".c", in a folder and its subfolders.
 * The result is sorted. Prints errors.
 */
bool files_find(const char *dir, const char *ending, path_list *out);

void path_list_free(path_list *l);

/** Reads a whole file. Returns NULL and prints why if it can't. */
char *file_read(const char *path, uint32_t *len);

bool file_exists(const char *path);

/** Creates a folder and the ones it's in. Prints errors. */
bool folder_create(const char *path);

/** Deletes a file, then the folders it was in that are now empty, up to root. */
bool file_remove(const char *root, const char *path);

/** Replaces a file in one step, creating folders as needed. Prints errors. */
bool file_write(const char *path, const char *text, size_t len);
