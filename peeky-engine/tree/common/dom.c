#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tree.h"

//DOM


static Node **all_nodes;
static size_t all_n, all_cap;

Node *node_new(NodeType t) {
    Node *n = xcalloc(1, sizeof *n);
    n->type = t;
    GROW(all_nodes, all_n, all_cap);
    all_nodes[all_n++] = n;
    return n;
}

void attrs_add(Attr **a, int *n, int *cap, const char *prefix, const char *name,
                      const char *value) {
    GROW(*a, *n, *cap);
    (*a)[*n].prefix = prefix ? xstrdup(prefix) : NULL;
    (*a)[*n].name = xstrdup(name);
    (*a)[*n].value = xstrdup(value);
    (*n)++;
}

void attrs_free(Attr *a, int n) {
    for (int i = 0; i < n; i++) {
        free(a[i].prefix);
        free(a[i].name);
        free(a[i].value);
    }
    free(a);
}

void free_all_nodes(void) {
    for (size_t i = 0; i < all_n; i++) {
        Node *n = all_nodes[i];
        attrs_free(n->attrs, n->attr_n);
        free(n->kids);
        free(n->name);
        free(n->data);
        free(n->pubid);
        free(n->sysid);
        free(n);
    }
    free(all_nodes);
}

void node_detach(Node *n) {
    Node *p = n->parent;
    if (!p) return;
    for (int i = 0; i < p->kid_n; i++) {
        if (p->kids[i] == n) {
            memmove(&p->kids[i], &p->kids[i + 1], sizeof(Node *) * (size_t)(p->kid_n - i - 1));
            p->kid_n--;
            break;
        }
    }
    n->parent = NULL;
}

void node_insert(Node *parent, Node *child, Node *before) {
    node_detach(child);
    GROW(parent->kids, parent->kid_n, parent->kid_cap);
    int at = parent->kid_n;
    if (before) {
        for (int i = 0; i < parent->kid_n; i++)
            if (parent->kids[i] == before) { at = i; break; }
    }
    memmove(&parent->kids[at + 1], &parent->kids[at], sizeof(Node *) * (size_t)(parent->kid_n - at));
    parent->kids[at] = child;
    parent->kid_n++;
    child->parent = parent;
}

Node *create_element(Ns ns, const char *name, const Attr *attrs, int n) {
    Node *e = node_new(N_ELEMENT);
    e->ns = ns;
    e->name = xstrdup(name);
    for (int i = 0; i < n; i++)
        attrs_add(&e->attrs, &e->attr_n, &e->attr_cap, attrs[i].prefix, attrs[i].name, attrs[i].value);
    if (ns == NS_HTML && !strcmp(name, "template")) e->content = node_new(N_FRAGMENT);
    return e;
}

int is_el(const Node *n, Ns ns, const char *name) {
    return n && n->type == N_ELEMENT && n->ns == ns && !strcmp(n->name, name);
}

int is_html(const Node *n, const char *name) {
    return is_el(n, NS_HTML, name);
}

int is_html_in(const Node *n, const char *const *list) {
    return n && n->type == N_ELEMENT && n->ns == NS_HTML && name_in(n->name, list);
}

const char *attr_get(const Attr *a, int n, const char *name) {
    for (int i = 0; i < n; i++)
        if (!a[i].prefix && !strcmp(a[i].name, name)) return a[i].value;
    return NULL;
}
