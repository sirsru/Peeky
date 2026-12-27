#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

RenderNode *node_new(const char *tag, const char *text) {
    RenderNode *n = calloc(1, sizeof(RenderNode));
    n->tag = tag ? strdup(tag) : NULL;
    n->text = text ? strdup(text) : NULL;
    return n;
}

static void add_prop(RenderNode *n, const char *prop, const char *value) {
    if (n->prop_n >= n->prop_cap) {
        n->prop_cap = n->prop_cap ? n->prop_cap * 2 : 4;
        n->props = realloc(n->props, (size_t)n->prop_cap * sizeof(char *));
        n->values = realloc(n->values, (size_t)n->prop_cap * sizeof(char *));
    }
    n->props[n->prop_n] = strdup(prop);
    n->values[n->prop_n] = strdup(value);
    n->prop_n++;
}

static void add_kid(RenderNode *parent, RenderNode *child) {
    if (parent->kid_n >= parent->kid_cap) {
        parent->kid_cap = parent->kid_cap ? parent->kid_cap * 2 : 4;
        parent->kids = realloc(parent->kids, (size_t)parent->kid_cap * sizeof(RenderNode *));
    }
    parent->kids[parent->kid_n++] = child;
}

static void unescape_text(char *s) {
    char *r = s, *w = s;
    for (; *r; r++) {
        if (*r == '\\' && r[1]) {
            r++;
            switch (*r) {
                case 'n': *w++ = '\n'; break;
                case 'r': *w++ = '\r'; break;
                case 't': *w++ = '\t'; break;
                case '\\': *w++ = '\\'; break;
                case '"': *w++ = '"'; break;
                default: *w++ = *r; break;
            }
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';
}

RenderNode *parse_render_tree(FILE *fp) {
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;

    RenderNode *root = node_new(NULL, NULL);
    size_t stack_cap = 32;
    RenderNode **stack = malloc(sizeof(RenderNode *) * stack_cap);
    int top = 0;
    stack[top++] = root;

    int in_tree = 0;
    while ((len = getline(&line, &cap, fp)) != -1) {
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';

        if (!in_tree) {
            if (!strncmp(line, "#render-tree", 12)) in_tree = 1;
            continue;
        }
        if (len == 0) continue;
        if (line[0] != '|') continue;

        int depth = 0;
        char *p = line + 1;
        while (*p == ' ') { depth++; p++; }
        depth /= 2;

        if (depth > top) depth = top;
        RenderNode *parent = stack[depth];

        char *content = p;
        if (!*content) continue;

        int content_len = (int)strlen(content);
        if (content_len == 0) continue;
        if (content[0] == '<' && content[content_len - 1] == '>') {
            if (content[1] == '/') continue;
            char *tag = malloc(content_len);
            memcpy(tag, content + 1, content_len - 2);
            tag[content_len - 2] = '\0';
            RenderNode *n = node_new(tag, NULL);
            free(tag);
            add_kid(parent, n);
            if ((size_t)depth + 2 > stack_cap) {
                while ((size_t)depth + 2 > stack_cap) stack_cap *= 2;
                stack = realloc(stack, sizeof(RenderNode *) * stack_cap);
            }
            stack[depth + 1] = n;
            top = depth + 1;
        } else if (content[0] == '"' && content[content_len - 1] == '"') {
            char *txt = malloc(content_len);
            memcpy(txt, content + 1, content_len - 2);
            txt[content_len - 2] = '\0';
            unescape_text(txt);
            RenderNode *n = node_new(NULL, txt);
            free(txt);
            add_kid(parent, n);
        } else {
            char *colon = strchr(content, ':');
            if (colon && colon > content) {
                *colon = '\0';
                char *prop = content;
                char *val = colon + 1;
                while (*val == ' ') val++;
                add_prop(parent, prop, val);
                *colon = ':';
            }
        }
    }
    free(line);
    free(stack);
    return root;
}

void free_render_node(RenderNode *n) {
    if (!n) return;
    free(n->tag);
    free(n->text);
    for (int i = 0; i < n->prop_n; i++) {
        free(n->props[i]);
        free(n->values[i]);
    }
    free(n->props);
    free(n->values);
    for (int i = 0; i < n->kid_n; i++)
        free_render_node(n->kids[i]);
    free(n->kids);
    free(n);
}
