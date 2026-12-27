#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//layout box tree

static Box *new_box(int is_text, const char *label) {
    Box *b = xmalloc(sizeof *b);
    memset(b, 0, sizeof *b);
    b->is_text = is_text;
    b->label = strdup(label ? label : "");
    b->fg = FG_DEFAULT; b->bg = BG_DEFAULT;
    b->has_border = 0; b->border_w = 0; b->border_color = BG_DEFAULT;
    return b;
}

static void add_kid(Box *p, Box *k) {
    GROW(p->kids, p->kid_n, p->kid_cap);
    p->kids[p->kid_n++] = k;
}

void free_boxes(Box *b);

static char *read_value(char **pp) {
    char *p = *pp;
    while (*p == ' ' || *p == '\t') p++;
    char *out;
    if (*p == '"') {
        p++;
        const char *st = p;
        while (*p && *p != '"') p++;
        out = xmalloc((size_t)(p - st) + 1);
        memcpy(out, st, (size_t)(p - st));
        out[p - st] = '\0';
        if (*p == '"') p++;
        *pp = p;
    } else {
        const char *st = p;
        int depth = 0;
        while (*p && ((*p != ' ' && *p != '\t') || depth > 0)) {
            if (*p == '(') depth++;
            else if (*p == ')') depth--;
            p++;
        }
        out = xmalloc((size_t)(p - st) + 1);
        memcpy(out, st, (size_t)(p - st));
        out[p - st] = '\0';
        *pp = p;
    }
    return out;
}

//parse one line
static Box *parse_line(char *content) {
    char *p = content;
    while (*p == ' ' || *p == '\t') p++;

    Box *b;
    if (*p == '<') {
        char *ge = strchr(p, '>');
        if (!ge) return NULL;
        size_t n = (size_t)(ge - p - 1);
        char *tag = xmalloc(n + 1);
        memcpy(tag, p + 1, n);
        tag[n] = '\0';
        b = new_box(0, tag);
        free(tag);
        p = ge + 1;
    } else if (*p == '"') {
        p++;
        size_t cap = 16, n = 0;
        char *buf = xmalloc(cap);
        while (*p && *p != '"') {
            char c;
            if (*p == '\\' && p[1]) { p++; c = *p;
                if (c == 'n') c = '\n'; else if (c == 'r') c = '\r'; else if (c == 't') c = '\t';
            } else c = *p;
            if (n + 1 >= cap) { cap *= 2; buf = xrealloc(buf, cap); }
            buf[n++] = c;
            p++;
        }
        if (*p == '"') p++;
        buf[n] = '\0';
        b = new_box(1, buf);
        free(buf);
    } else {
        return NULL;
    }

    while (*p == ' ' || *p == '\t') p++;
    if (*p == '{') {
        p++;
        float v[4] = {0,0,0,0};
        for (int i = 0; i < 4; i++) {
            while (*p == ' ' || *p == '\t') p++;
            v[i] = strtof(p, &p);
        }
        while (*p && *p != '}') p++;
        if (*p == '}') p++;
        b->x = (int)lroundf(v[0]); b->y = (int)lroundf(v[1]);
        b->w = (int)lroundf(v[2]); b->h = (int)lroundf(v[3]);
    }

    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "fg=", 3)) {
            p += 3;
            char *val = read_value(&p);
            Color c;
            if (find_color(val, &c)) { b->fg = c; b->has_fg = 1; }
            free(val);
        } else if (!strncmp(p, "bg=", 3)) {
            p += 3;
            char *val = read_value(&p);
            Color c;
            if (find_color(val, &c)) { b->bg = c; b->has_bg = 1; }
            free(val);
        } else if (!strncmp(p, "image-src=", 10)) {
            p += 10;
            char *val = read_value(&p);
            b->image_src = val;
        } else if (!strncmp(p, "border-width=", 13)) {
            p += 13;
            char *val = read_value(&p);
            char *end = NULL;
            b->border_w = strtof(val, &end);
            b->has_border = 1;
            free(val);
        } else if (!strncmp(p, "border-color=", 13)) {
            p += 13;
            char *val = read_value(&p);
            if (find_color(val, &b->border_color)) b->has_border = 1;
            free(val);
        } else {
            p++;
        }
    }
    return b;
}

//read layout dump :3
Box *read_dump(FILE *fp, int *out_w, int *out_h) {
    char *line = NULL; size_t cap = 0; ssize_t len;
    Box *stack[256] = {0}; int sp = 0;
    Box *root = NULL;
    int first = 1;
    while ((len = getline(&line, &cap, fp)) != -1) {
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r'))
            line[--len] = '\0';
        if (len == 0) continue;
        if (first) {
            first = 0;
            continue;
        }
        if (line[0] != '|') continue;
        char *p = line + 1;
        int spaces = 0;
        while (*p == ' ') { spaces++; p++; }
        int depth = spaces / 2;
        while (depth + 1 < sp) sp--;
        Box *b = parse_line(p);
        if (!b) continue;
        if (depth == 0 && !root) {
            root = b;
            *out_w = b->w; *out_h = b->h;
            stack[0] = b; sp = 1;
            stack[1] = b; sp = 2;
        } else {
            Box *parent = (sp > 0) ? stack[depth] : NULL;
            if (!parent) {
                //if ts happens my shitass code got screwed somewhere earlier
                free_boxes(b);
                continue;
            }
            add_kid(parent, b);
            if (depth + 1 < 256) { stack[depth + 1] = b; sp = depth + 2; }
        }
    }
    free(line);
    return root;
}

void free_boxes(Box *b) {
    if (!b) return;
    for (int i = 0; i < b->kid_n; i++) free_boxes(b->kids[i]);
    free(b->kids);
    free(b->label);
    free(b);
}
