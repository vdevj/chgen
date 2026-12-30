#define _POSIX_C_SOURCE 200809L

#include "files.h"

#include "buf.h"
#include "mem.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char *join(const char *a, const char *b) {
    buf out = {0};
    buf_str(&out, a);
    if (*a && *b) buf_str(&out, "/");
    buf_str(&out, b);
    return out.s;
}

static bool find(const char *root, const char *sub, const char *ending, path_list *out) {
    size_t ending_len = strlen(ending);
    char *dir_path = join(root, sub);
    DIR *dir = opendir(dir_path);
    bool ok = dir != NULL;
    if (!ok) fprintf(stderr, "chgen: can't open %s: %s\n", dir_path, strerror(errno));

    for (struct dirent *e; ok && (e = readdir(dir));) {
        if (e->d_name[0] == '.') continue;
        char *rel = join(sub, e->d_name);
        char *full = join(root, rel);
        size_t len = strlen(rel);
        struct stat st;
        // Linked folders are skipped, because they can loop.
        if (lstat(full, &st)) {
            fprintf(stderr, "chgen: can't read %s: %s\n", full, strerror(errno));
            ok = false;
        } else if (S_ISDIR(st.st_mode)) {
            ok = find(root, rel, ending, out);
        } else if (len > ending_len && !strcmp(rel + len - ending_len, ending)) {
            out->paths = mem_grow(out->paths, out->count, &out->cap, sizeof *out->paths);
            out->paths[out->count++] = rel;
            rel = NULL;
        }
        free(rel);
        free(full);
    }
    if (dir) closedir(dir);
    free(dir_path);
    return ok;
}

static int compare(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

bool files_find(const char *dir, const char *ending, path_list *out) {
    bool ok = find(dir, "", ending, out);
    if (out->count) qsort(out->paths, out->count, sizeof *out->paths, compare);
    return ok;
}

void path_list_free(path_list *l) {
    for (size_t i = 0; i < l->count; i++) free(l->paths[i]);
    free(l->paths);
    *l = (path_list){0};
}

char *file_read(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb");
    char *text = NULL;
    size_t size = 0, cap = 0;
    bool ok = f != NULL;
    while (ok) {
        text = mem_grow(text, size, &cap, 1);
        size_t n = fread(text + size, 1, cap - size, f);
        size += n;
        if (!n) break;
    }
    if (!f || ferror(f)) {
        fprintf(stderr, "chgen: can't read %s: %s\n", path, strerror(errno));
        ok = false;
    } else if (size > INT32_MAX) {
        fprintf(stderr, "chgen: %s is too large\n", path);
        ok = false;
    }
    if (f) fclose(f);
    if (!ok) {
        free(text);
        return NULL;
    }
    *len = (uint32_t)size;
    return text;
}

bool file_exists(const char *path) {
    struct stat st;
    return !lstat(path, &st);
}

static bool make_parents(char *path) {
    for (char *p = path + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        bool ok = !mkdir(path, 0777) || errno == EEXIST;
        *p = '/';
        if (!ok) return false;
    }
    return true;
}

bool folder_create(const char *path) {
    char *with_slash = format("%s/", path);
    bool ok = make_parents(with_slash);
    if (!ok) fprintf(stderr, "chgen: can't create %s: %s\n", path, strerror(errno));
    free(with_slash);
    return ok;
}

bool file_remove(const char *root, const char *path) {
    if (remove(path)) {
        fprintf(stderr, "chgen: can't remove %s: %s\n", path, strerror(errno));
        return false;
    }
    char *dir = format("%s", path);
    for (char *slash; (slash = strrchr(dir, '/'));) {
        *slash = '\0';
        // rmdir only removes empty folders.
        if (strlen(dir) <= strlen(root) || rmdir(dir)) break;
    }
    free(dir);
    return true;
}

bool file_write(const char *path, const char *text, size_t len) {
    buf tmp = {0};
    buf_str(&tmp, path);
    buf_str(&tmp, ".chgen-tmp");
    FILE *f = make_parents(tmp.s) ? fopen(tmp.s, "wb") : NULL;
    bool ok = f && fwrite(text, 1, len, f) == len;
    if (f && fclose(f)) ok = false;
    ok = ok && !rename(tmp.s, path);
    if (!ok) {
        fprintf(stderr, "chgen: can't write %s: %s\n", path, strerror(errno));
        if (f) remove(tmp.s);
    }
    buf_free(&tmp);
    return ok;
}
