#include "render.h"

#include "buf.h"

#include <string.h>

static bool is(TSNode n, const char *type) { return !strcmp(ts_node_type(n), type); }

static TSNode field(TSNode n, const char *name) {
    return ts_node_child_by_field_name(n, name, (uint32_t)strlen(name));
}

/** End of the last thing in a range that isn't a space or comment. */
static uint32_t code_end(const char *text, uint32_t start, uint32_t end) {
    uint32_t last = start;
    uint32_t i = start;
    while (i < end) {
        char c = text[i];
        char next = i + 1 < end ? text[i + 1] : '\0';
        if (c == '/' && next == '/') {
            while (i < end && text[i] != '\n') i++;
        } else if (c == '/' && next == '*') {
            i += 2;
            while (i < end && !(text[i - 1] == '*' && text[i] == '/')) i++;
            i++;
        } else if (c == '"' || c == '\'') {
            for (i++; i < end && text[i] != c; i++) {
                if (text[i] == '\\') i++;
            }
            last = ++i;
        } else {
            i++;
            if (!strchr(" \t\r\n", c)) last = i;
        }
    }
    return last < end ? last : end;
}

static bool has_extern(const char *text, TSNode n) {
    for (uint32_t i = 0; i < ts_node_child_count(n); i++) {
        TSNode c = ts_node_child(n, i);
        if (is(c, "storage_class_specifier") &&
            !strncmp(text + ts_node_start_byte(c), "extern", 6)) {
            return true;
        }
    }
    return false;
}

static void render_variable(buf *out, const char *text, uint32_t len, TSNode n) {
    uint32_t at = 0;
    bool need_extern = !has_extern(text, n);
    for (uint32_t i = 0; i < ts_node_child_count(n); i++) {
        TSNode c = ts_node_child(n, i);
        // [[...]] has to stay in front of extern.
        if (need_extern && !is(c, "attribute_declaration") && !is(c, "comment")) {
            uint32_t start = ts_node_start_byte(c);
            buf_add(out, text + at, start - at);
            buf_str(out, "extern ");
            at = start;
            need_extern = false;
        }
        if (!is(c, "init_declarator")) continue;
        for (uint32_t k = 0; k < ts_node_child_count(c); k++) {
            TSNode equals = ts_node_child(c, k);
            if (!is(equals, "=")) continue;
            buf_add(out, text + at, code_end(text, at, ts_node_start_byte(equals)) - at);
            at = ts_node_end_byte(c);
        }
    }
    buf_add(out, text + at, len - at);
}

char *render_declaration(const char *text, uint32_t len, TSNode n, item_kind kind) {
    buf out = {0};
    if (kind == ITEM_VARIABLE) {
        render_variable(&out, text, len, n);
    } else if (is(n, "function_definition")) {
        buf_add(&out, text, code_end(text, 0, ts_node_start_byte(field(n, "body"))));
        buf_str(&out, ";");
    } else {
        buf_add(&out, text, len);
    }
    return out.s;
}

char *render_stub(const char *text, TSNode n, item_kind kind, char **problem) {
    TSNode type = kind == ITEM_TYPEDEF ? field(n, "type") : n;
    const char *keyword = is(type, "struct_specifier")  ? "struct "
                          : is(type, "union_specifier") ? "union "
                          : is(type, "enum_specifier")  ? "enum "
                                                        : NULL;
    if (!keyword) {
        *problem = format("OPQ only works on structs, unions and enums");
        return NULL;
    }
    TSNode name = field(type, "name");
    if (ts_node_is_null(name)) {
        *problem = format("OPQ needs a name after struct, union or enum");
        return NULL;
    }
    if (is(type, "enum_specifier") && ts_node_is_null(field(type, "underlying_type"))) {
        *problem = format("an OPQ enum needs an underlying type, such as enum e : uint8_t");
        return NULL;
    }

    uint32_t name_start = ts_node_start_byte(name);
    uint32_t name_end = ts_node_end_byte(name);
    buf out = {0};
    if (is(type, "enum_specifier")) {
        // C only allows the underlying type here in a declaration of its own.
        TSNode body = field(type, "body");
        uint32_t end = ts_node_is_null(body)
                           ? ts_node_end_byte(type)
                           : code_end(text, name_start, ts_node_start_byte(body));
        buf_str(&out, keyword);
        buf_add(&out, text + name_start, end - name_start);
        buf_str(&out, ";");
        if (kind != ITEM_TYPEDEF) return out.s;
        buf_str(&out, "\n");
    }
    if (kind == ITEM_TYPEDEF) buf_str(&out, "typedef ");
    buf_str(&out, keyword);
    buf_add(&out, text + name_start, name_end - name_start);
    if (kind == ITEM_TYPEDEF) {
        uint32_t after = ts_node_end_byte(type);
        buf_add(&out, text + after, ts_node_end_byte(n) - after);
    } else {
        buf_str(&out, ";");
    }
    return out.s;
}
