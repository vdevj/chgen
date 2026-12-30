#include "private/file.h"
#include "chgen_macros.h"

#define /* @pub */ FILE_HAS_NAME 1

/** An open file. */
PUB struct file {
    int id;
#if FILE_HAS_NAME
    const char *name;
#endif
};

#ifdef _WIN32
PVT static int win_error(void) {
    return -2;
}

/** Opens a file. */
PUB int file_open(const char *path) {
    return path ? 1 : win_error();
}
#else
/** Opens a file. */
PUB int file_open(const char *path) {
    return path ? 1 : -1;
}

PUB int file_sync(int id) {
    return id;
}
#endif
