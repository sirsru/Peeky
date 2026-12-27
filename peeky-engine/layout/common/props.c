#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "layout.h"

float parse_len(RenderNode *n, const char *prop, float base) {
    const char *v = node_prop(n, prop);
    if (!v) return 0.0f;
    char *end = NULL;
    float x = strtof(v, &end);
    if (end == v) return 0.0f;
    if (*end == '%') return x * base / 100.0f;
    return x * SCALE;
}

float parse_prop_f(RenderNode *n, const char *prop) {
    for (int i = 0; i < n->prop_n; i++) {
        if (!strcmp(n->props[i], prop)) {
            char *end = NULL;
            float v = strtof(n->values[i], &end);
            if (end != n->values[i]) return v * SCALE;
        }
    }
    return 0.0f;
}

static const char *INLINE_TAGS[] = {"span","a","b","i","u","em","strong","small",
    "big","font","code","cite","label","abbr","sub","sup","img","input",
    "select","button","textarea","br",NULL};

int prop_is(RenderNode *n, const char *p, const char *val) {
    const char *v = node_prop(n, p);
    return v && !strcmp(v, val);
}

int node_align(RenderNode *n) {            //0 is left, 1 is center, 2 is right
    const char *v = node_prop(n, "text-align");
    if (!v) return 0;
    if (!strcmp(v, "center")) return 1;
    if (!strcmp(v, "right") || !strcmp(v, "end")) return 2;
    return 0;
}

DisplayType node_display(RenderNode *n) {
    if (!n) return DISPLAY_UNKNOWN;
    if (n->tag) {
        for (int i = 0; INLINE_TAGS[i]; i++)
            if (!strcmp(n->tag, INLINE_TAGS[i])) return DISPLAY_INLINE;
    }
    for (int i = 0; i < n->prop_n; i++) {
        if (!strcmp(n->props[i], "display")) {
            if (!strcmp(n->values[i], "inline")) return DISPLAY_INLINE;
            if (!strcmp(n->values[i], "inline-block")) return DISPLAY_INLINE;
            if (!strcmp(n->values[i], "none")) return DISPLAY_NONE;
            return DISPLAY_BLOCK;
        }
    }
    if (!n->tag) return DISPLAY_INLINE;
    return DISPLAY_BLOCK;
}

PositionType node_position(RenderNode *n) {
    const char *v = node_prop(n, "position");
    if (!v) return POS_STATIC;
    if (!strcmp(v, "relative")) return POS_RELATIVE;
    if (!strcmp(v, "absolute")) return POS_ABSOLUTE;
    if (!strcmp(v, "fixed")) return POS_FIXED;
    return POS_STATIC;
}

FloatType node_float(RenderNode *n) {
    const char *v = node_prop(n, "float");
    if (!v) return FLOAT_NONE;
    if (!strcmp(v, "left")) return FLOAT_LEFT;
    if (!strcmp(v, "right")) return FLOAT_RIGHT;
    return FLOAT_NONE;
}

int is_flex(RenderNode *n) {
    return prop_is(n, "display", "flex") || prop_is(n, "display", "inline-flex");
}

int is_grid(RenderNode *n) {
    return prop_is(n, "display", "grid") || prop_is(n, "display", "inline-grid");
}

const char *node_prop(RenderNode *n, const char *prop) {
    const char *found = NULL;
    if (!n) return NULL;
    for (int i = 0; i < n->prop_n; i++)
        if (!strcmp(n->props[i], prop))
            found = n->values[i];
    return found;
}
