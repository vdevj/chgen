#include "files.h"
#include "gen.h"
#include "scan.h"
#include "version.h" // Made by src/version.sh.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_item(const char *path, const item *it) {
    bool directive = it->kind == ITEM_INCLUDE || it->kind == ITEM_DEFINE;
    char marks[16] = "";
    if (it->marks & MARK_PUB) strcat(marks, directive ? "@pub" : "PUB ");
    if (it->marks & MARK_OPQ) strcat(marks, "OPQ ");
    if (it->marks & MARK_PKG) strcat(marks, directive ? "@pkg" : "PKG ");
    if (it->marks & MARK_PVT) strcat(marks, directive ? "@pvt" : "PVT ");
    printf("%s:%-4u %-12s %-9s %s\n", path, it->line, marks, item_kind_name(it->kind),
           it->name ? it->name : "(no name)");
}

static int scan_files(const config *c, char **paths, int count) {
    int status = 0;
    for (int i = 0; i < count; i++) {
        uint32_t len;
        char *text = file_read(paths[i], &len);
        if (!text) return 2;
        scan_result r = scan_source(text, len, c);
        problems_print(&r.problems, paths[i], text, stderr);
        for (size_t k = 0; k < r.count; k++) {
            if (r.items[k].marks) print_item(paths[i], &r.items[k]);
        }
        if (r.problems.count) status = 1;
        scan_result_free(&r);
        free(text);
    }
    return status;
}

static const char usage[] =
    "usage: chgen               write headers for the .c files\n"
    "       chgen --check       fail if any header isn't up to date\n"
    "       chgen init [NAME]   set up a project; NAME is the public folder\n"
    "       chgen init --app    set up a project with no public headers\n"
    "       chgen scan FILE...  list the marked items in files\n"
    "       chgen --version     show the commit chgen was built from\n";

int main(int argc, char **argv) {
    const char *command = argc > 1 ? argv[1] : "";
    if (argc == 2 && (!strcmp(command, "--help") || !strcmp(command, "-h"))) {
        fputs(usage, stdout);
        return 0;
    }
    if (argc == 2 && !strcmp(command, "--version")) {
        puts("chgen " CHGEN_VERSION);
        return 0;
    }
    if (!strcmp(command, "init") && argc <= 3) {
        const char *name = argc == 3 ? argv[2] : NULL;
        bool app = name && !strcmp(name, "--app");
        return config_init(app ? NULL : name, app);
    }
    bool check = argc == 2 && !strcmp(command, "--check");
    bool scan = argc > 2 && !strcmp(command, "scan");
    if (argc > 1 && !check && !scan) {
        fputs(usage, stderr);
        return 2;
    }
    config c;
    int status = 2;
    if (config_load(&c)) status = scan ? scan_files(&c, argv + 2, argc - 2) : generate(&c, check);
    config_free(&c);
    return status;
}
