#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/render-tree.h"

//DOM


static DomNode *node_new(int type) {
    DomNode *n = xcalloc(1, sizeof *n);
    n->type = type;
    return n;
}

static void add_kid(DomNode *n, DomNode *k) {
    GROW(n->kids, n->kid_n, n->kid_cap);
    n->kids[n->kid_n++] = k;
    k->parent = n;
}

static void add_attr(DomNode *n, const char *name, const char *value) {
    if (n->attr_n == n->attr_cap) {
        n->attr_cap = n->attr_cap ? n->attr_cap * 2 : 16;
        n->anames = xrealloc(n->anames, (size_t)n->attr_cap * sizeof *n->anames);
        n->avalues = xrealloc(n->avalues, (size_t)n->attr_cap * sizeof *n->avalues);
    }
    n->anames[n->attr_n] = xstrdup(name);
    n->avalues[n->attr_n] = xstrdup(value);
    if (!n->id_val && !strcmp(name, "id")) {
        n->id_val = n->avalues[n->attr_n];
        n->id_len = strlen(n->id_val);
    } else if (!n->class_val && !strcmp(name, "class")) {
        n->class_val = n->avalues[n->attr_n];
    }
    n->attr_n++;
}

const char *attr_get(DomNode *n, const char *name) {
    for (int i = 0; i < n->attr_n; i++)
        if (!strcmp(n->anames[i], name))
            return n->avalues[i];
    return NULL;
}

static DomNode *parse_element(const char *c) {
    const char *s = c + 1;
    size_t len = strlen(c);
    const char *end = (len && c[len - 1] == '>') ? c + len - 1 : c + len;
    while (s < end && is_ws_ch(*s))
        s++;
    const char *t1 = s;
    while (s < end && !is_ws_ch(*s))
        s++;
    const char *q = s;
    while (q < end && is_ws_ch(*q))
        q++;

    DomNode *n = node_new(D_ELEMENT);
    if (q < end) {
        n->ns = xstrndup(t1, (size_t)(s - t1));
        n->name = xstrndup(q, (size_t)(end - q));
    } else {
        n->ns = xstrdup("html");
        n->name = xstrndup(t1, (size_t)(s - t1));
    }
    n->name_len = strlen(n->name);
    return n;
}

DomNode *dom_parse(void) {
    DomNode *doc = node_new(D_DOCUMENT);
    DomNode **stack = NULL;
    int sp = 0, scap = 0;
    GROW(stack, sp, scap);
    stack[sp++] = doc;

    for (int i = 0; i < line_n; i++) {
        int d = lines[i].depth;
        char *c = lines[i].content;
        if (d + 1 >= scap) {
            scap = d + 2;
            stack = xrealloc(stack, (size_t)scap * sizeof *stack);
        }
        DomNode *parent = stack[d];
        if (!parent)
            continue;

        if (!strncmp(c, "<!--", 4) || !strncmp(c, "<!DOCTYPE", 9))
            continue;
        if (!strcmp(c, "content")) {
            while (i + 1 < line_n && lines[i + 1].depth > d)
                i++;
            continue;
        }
        if (c[0] == '<') {
            DomNode *e = parse_element(c);
            add_kid(parent, e);
            stack[d + 1] = e;
        } else if (c[0] == '"') {
            DomNode *t = node_new(D_TEXT);
            size_t n = strlen(c);
            const char *s = c + 1;
            if (n >= 2 && c[n - 1] == '"')
                n -= 2;
            else
                n -= 1;
            t->text = xstrndup(s, n);
            add_kid(parent, t);
        } else {
            char *eq = strchr(c, '=');
            if (eq && parent->type == D_ELEMENT) {
                *eq = '\0';
                char *name = xstrdup(c);
                char *v = eq + 1;
                size_t n = strlen(v);
                if (n >= 2 && v[0] == '"' && v[n - 1] == '"') {
                    v[n - 1] = '\0';
                    v++;
                }
                add_attr(parent, name, v);
                free(name);
            }
        }
    }
    free(stack);
    return doc;
}
