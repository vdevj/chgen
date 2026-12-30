#include "config.h"

#include "buf.h"
#include "files.h"
#include "gen.h"
#include "lex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct setting {
    const char *key;
    bool *flag;   /**< Set for true or false settings. */
    char **text;  /**< Set for the others. */
    bool is_path; /**< May have more than one folder, such as src/main. */
    const char *value;   /**< The default, as written in the file. */
    const char *comment; /**< For the file made by chgen init. */
} setting;

enum { SETTING_COUNT = 11 };

static void list_settings(config *c, setting out[SETTING_COUNT]) {
    const setting all[SETTING_COUNT] = {
        {"allow_public", &c->allow_public, NULL, false, "true",
         "false: no public headers, for apps"},
        {"prefixed_macros", &c->prefixed_macros, NULL, false, "false",
         "true: CHG_PUB, CHG_PKG, CHG_PVT, CHG_OPQ"},
        {"require_package_includes", &c->require_package_includes, NULL, false, "true",
         ".c files must use package/, not public/"},
        {"require_all_markers", &c->require_all_markers, NULL, false, "true",
         "false: static items and types don't need markers"},
        {"require_include_markers", &c->require_include_markers, NULL, false, "false",
         "true: every #include needs a marker"},
        {"source_dir", NULL, &c->source_dir, true, "src/main", "your .c files"},
        {"gen_dir", NULL, &c->gen_dir, true, "gen", "add this to the include path"},
        {"public_dir", NULL, &c->public_dir, false, "public", "these three are inside gen_dir"},
        {"package_dir", NULL, &c->package_dir, false, "package", NULL},
        {"private_dir", NULL, &c->private_dir, false, "private", NULL},
        {"macros_header", NULL, &c->macros_header, false, "chgen_macros.h", "also inside gen_dir"},
    };
    memcpy(out, all, sizeof all);
}

/** True for a relative path made of plain folder names. */
static bool valid_path(const char *s, bool many) {
    if (!*s) return false;
    while (*s) {
        size_t n = 0;
        while (is_word_char(s[n]) || s[n] == '-' || s[n] == '.' || s[n] == ' ') n++;
        if (!n || s[0] == '.' || s[0] == '-' || s[0] == ' ' || s[n - 1] == ' ') return false;
        s += n;
        if (!*s) return true;
        if (*s != '/' || !many || !s[1]) return false;
        s++;
    }
    return true;
}

static bool valid_header(const char *s) {
    size_t n = strlen(s);
    return valid_path(s, false) && n > 2 && !strcmp(s + n - 2, ".h");
}

/** True if inner is the same as outer, or a folder inside it. */
static bool contains(const char *outer, const char *inner) {
    size_t n = strlen(outer);
    return !strncmp(outer, inner, n) && (!inner[n] || inner[n] == '/');
}

static bool fail(unsigned line, const char *message, const char *detail) {
    fprintf(stderr, CONFIG_FILE ":%u: error: ", line);
    fprintf(stderr, message, detail);
    fputc('\n', stderr);
    return false;
}

static char *skip_spaces(char *s) { return s + strspn(s, " \t\r"); }

/** Reads the value after "key =". */
static bool parse_value(const setting *to, char *s, unsigned line) {
    char *end;
    if (to->flag) {
        bool yes = !strncmp(s, "true", 4);
        if (!yes && strncmp(s, "false", 5)) return fail(line, "%s must be true or false", to->key);
        *to->flag = yes;
        end = s + (yes ? 4 : 5);
    } else {
        char *close = *s == '"' ? strchr(s + 1, '"') : NULL;
        if (!close) return fail(line, "%s must be in double quotes", to->key);
        *close = '\0';
        if (!strcmp(to->key, "macros_header")) {
            if (!valid_header(s + 1)) {
                return fail(line, "%s must be a plain file name ending in .h", to->key);
            }
        } else if (!valid_path(s + 1, to->is_path)) {
            return fail(line,
                        to->is_path ? "%s must be a plain path inside the project"
                                    : "%s must be a plain folder name",
                        to->key);
        }
        free(*to->text);
        *to->text = format("%s", s + 1);
        end = close + 1;
    }
    end = skip_spaces(end);
    if (*end && *end != '#') return fail(line, "unexpected text after the value of %s", to->key);
    return true;
}

static bool parse_line(setting settings[SETTING_COUNT], unsigned seen[SETTING_COUNT], char *s,
                       unsigned line) {
    s = skip_spaces(s);
    if (!*s || *s == '#') return true;
    if (*s == '[') return fail(line, "sections aren't supported%s", "");
    size_t n = 0;
    while (is_word_char(s[n]) || s[n] == '-') n++;
    char *equals = skip_spaces(s + n);
    if (!n || *equals != '=') return fail(line, "expected key = value%s", "");
    s[n] = '\0';
    for (size_t i = 0; i < SETTING_COUNT; i++) {
        if (strcmp(settings[i].key, s)) continue;
        if (seen[i]) return fail(line, "%s is set twice", s);
        seen[i] = line;
        return parse_value(&settings[i], skip_spaces(equals + 1), line);
    }
    return fail(line, "unknown setting %s", s);
}

static bool check_folders(const config *c) {
    const char *problem = NULL;
    if (contains(c->source_dir, c->gen_dir) || contains(c->gen_dir, c->source_dir)) {
        problem = "source_dir and gen_dir can't be inside each other";
    } else if (!strcmp(c->public_dir, c->package_dir) || !strcmp(c->public_dir, c->private_dir) ||
               !strcmp(c->package_dir, c->private_dir)) {
        problem = "public_dir, package_dir and private_dir must be different";
    } else if (!strcmp(c->public_dir, c->macros_header) ||
               !strcmp(c->package_dir, c->macros_header) ||
               !strcmp(c->private_dir, c->macros_header)) {
        problem = "macros_header can't have the same name as a folder";
    }
    if (problem) fprintf(stderr, CONFIG_FILE ": error: %s\n", problem);
    return !problem;
}

static void set_defaults(config *c, setting settings[SETTING_COUNT]) {
    *c = (config){0};
    list_settings(c, settings);
    for (size_t i = 0; i < SETTING_COUNT; i++) {
        if (settings[i].flag) {
            *settings[i].flag = !strcmp(settings[i].value, "true");
        } else {
            *settings[i].text = format("%s", settings[i].value);
        }
    }
}

bool config_load(config *c) {
    setting settings[SETTING_COUNT];
    set_defaults(c, settings);
    if (!file_exists(CONFIG_FILE)) return true;

    uint32_t len;
    char *text = file_read(CONFIG_FILE, &len);
    if (!text) return false;
    buf copy = {0};
    buf_add(&copy, text, len);
    free(text);

    bool ok = true;
    if (strlen(copy.s) != copy.len) ok = fail(1, "this isn't a text file%s", "");
    unsigned seen[SETTING_COUNT] = {0};
    unsigned line = 1;
    for (char *s = copy.s; ok && s; line++) {
        char *end = strchr(s, '\n');
        if (end) *end = '\0';
        ok = parse_line(settings, seen, s, line);
        s = end ? end + 1 : NULL;
    }
    buf_free(&copy);
    return ok && check_folders(c);
}

void config_free(config *c) {
    free(c->source_dir);
    free(c->gen_dir);
    free(c->public_dir);
    free(c->package_dir);
    free(c->private_dir);
    free(c->macros_header);
    *c = (config){0};
}

static char *config_text(const config *c, const setting settings[SETTING_COUNT]) {
    buf out = {0};
    for (size_t i = 0; i < SETTING_COUNT; i++) {
        const setting *s = &settings[i];
        if (s->text == &c->source_dir) buf_str(&out, "\n");
        char *line = s->flag ? format("%s = %s", s->key, *s->flag ? "true" : "false")
                             : format("%s = \"%s\"", s->key, *s->text);
        char *full = s->comment ? format("%-33s # %s\n", line, s->comment) : format("%s\n", line);
        buf_str(&out, full);
        free(line);
        free(full);
    }
    return out.s;
}

int config_init(const char *name, bool app) {
    config c;
    setting settings[SETTING_COUNT];
    set_defaults(&c, settings);
    c.allow_public = !app;
    char *header = format("%s/%s", c.gen_dir, c.macros_header);
    int status = 2;

    if (name && (!valid_path(name, false) || !strcmp(name, c.package_dir) ||
                 !strcmp(name, c.private_dir) || !strcmp(name, c.macros_header))) {
        fprintf(stderr, "chgen: %s can't be used as the public folder's name\n", name);
    } else if (file_exists(CONFIG_FILE) || file_exists(header)) {
        fprintf(stderr, "chgen: %s already exists, so nothing was changed\n",
                file_exists(CONFIG_FILE) ? CONFIG_FILE : header);
    } else {
        if (name) {
            free(c.public_dir);
            c.public_dir = format("%s", name);
        }
        char *settings_text = config_text(&c, settings);
        char *header_text = macro_header(&c);
        if (folder_create(c.source_dir) &&
            file_write(header, header_text, strlen(header_text)) &&
            file_write(CONFIG_FILE, settings_text, strlen(settings_text))) {
            printf("created " CONFIG_FILE "\ncreated %s\ncreated %s/\n\n"
                   "Add -I%s to your compiler flags, put .c files in %s/, then run chgen.\n",
                   header, c.source_dir, c.gen_dir, c.source_dir);
            status = 0;
        }
        free(settings_text);
        free(header_text);
    }
    free(header);
    config_free(&c);
    return status;
}
