#pragma once

#define CONFIG_FILE "chgen.toml"

/** Project settings. docs/DESIGN.md describes each one. */
typedef struct config {
    bool allow_public;
    bool prefixed_macros;
    bool require_package_includes;
    bool require_all_markers;
    bool require_include_markers;
    char *source_dir;
    char *gen_dir;
    char *public_dir;
    char *package_dir;
    char *private_dir;
    char *macros_header; /**< File name, directly inside gen_dir. */
} config;

/**
 * Reads chgen.toml in the current folder, or uses the defaults if there is none.
 * Returns false and prints why if it's wrong. Free the result either way.
 */
bool config_load(config *c);

void config_free(config *c);

/**
 * Creates chgen.toml, chgen_macros.h and the source folder in the current folder.
 * name is the public folder, or NULL for the default. Returns the exit status.
 */
int config_init(const char *name, bool app);
