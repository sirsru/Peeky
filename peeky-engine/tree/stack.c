#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//stack

Node **open_els;
int open_n, open_cap;
Node **afe;
int afe_n, afe_cap;
Mode *tmpl_modes;
int tmpl_n, tmpl_cap;

Node *cur(void) {
    return open_n ? open_els[open_n - 1] : NULL;
}

void push(Node *n) {
    GROW(open_els, open_n, open_cap);
    open_els[open_n++] = n;
}

Node *pop(void) {
    return open_n ? open_els[--open_n] : NULL;
}

static int stack_index(const Node *n) {
    for (int i = open_n - 1; i >= 0; i--)
        if (open_els[i] == n) return i;
    return -1;
}

static void stack_remove_at(int i) {
    memmove(&open_els[i], &open_els[i + 1], sizeof(Node *) * (size_t)(open_n - i - 1));
    open_n--;
}

void stack_remove(const Node *n) {
    int i = stack_index(n);
    if (i >= 0) stack_remove_at(i);
}

static void stack_insert_at(int i, Node *n) {
    GROW(open_els, open_n, open_cap);
    memmove(&open_els[i + 1], &open_els[i], sizeof(Node *) * (size_t)(open_n - i));
    open_els[i] = n;
    open_n++;
}

void pop_until_html(const char *name) {
    while (open_n) {
        Node *n = pop();
        if (is_html(n, name)) break;
    }
}

void pop_until_html_in(const char *const *list) {
    while (open_n) {
        Node *n = pop();
        if (is_html_in(n, list)) break;
    }
}

int has_template(void) {
    for (int i = 0; i < open_n; i++)
        if (is_html(open_els[i], "template")) return 1;
    return 0;
}

//scopes

static int scope_boundary(const Node *n, Scope sc) {
    if (sc == SC_SELECT) return !(is_html(n, "optgroup") || is_html(n, "option"));
    if (sc == SC_TABLE) return n->ns == NS_HTML && name_in(n->name, L_TABLE_SCOPE);
    switch (n->ns) {
        case NS_HTML:
            if (name_in(n->name, L_SCOPE_HTML)) return 1;
            if (sc == SC_LIST_ITEM && (!strcmp(n->name, "ol") || !strcmp(n->name, "ul"))) return 1;
            if (sc == SC_BUTTON && !strcmp(n->name, "button")) return 1;
            return 0;
        case NS_MATHML: return name_in(n->name, L_SPECIAL_MATHML);
        case NS_SVG:    return name_in(n->name, L_SPECIAL_SVG);
    }
    return 0;
}

int has_in_scope(const char *name, Scope sc) {
    for (int i = open_n - 1; i >= 0; i--) {
        const Node *n = open_els[i];
        if (is_html(n, name)) return 1;
        if (scope_boundary(n, sc)) return 0;
    }
    return 0;
}

int has_in_scope_list(const char *const *list, Scope sc) {
    for (int i = open_n - 1; i >= 0; i--) {
        const Node *n = open_els[i];
        if (is_html_in(n, list)) return 1;
        if (scope_boundary(n, sc)) return 0;
    }
    return 0;
}

int has_node_in_scope(const Node *target, Scope sc) {
    for (int i = open_n - 1; i >= 0; i--) {
        const Node *n = open_els[i];
        if (n == target) return 1;
        if (scope_boundary(n, sc)) return 0;
    }
    return 0;
}

void gen_implied(const char *except) {
    for (;;) {
        Node *n = cur();
        if (!is_html_in(n, L_IMPLIED)) break;
        if (except && !strcmp(n->name, except)) break;
        pop();
    }
}

void gen_implied_thorough(void) {
    for (;;) {
        Node *n = cur();
        if (!is_html_in(n, L_IMPLIED) && !is_html_in(n, L_IMPLIED_THOROUGH)) break;
        pop();
    }
}

void close_p(void) {
    gen_implied("p");
    pop_until_html("p");
}

static int afe_index(const Node *n) {
    for (int i = afe_n - 1; i >= 0; i--)
        if (afe[i] == n) return i;
    return -1;
}

static void afe_remove_at(int i) {
    memmove(&afe[i], &afe[i + 1], sizeof(Node *) * (size_t)(afe_n - i - 1));
    afe_n--;
}

void afe_remove(const Node *n) {
    int i = afe_index(n);
    if (i >= 0) afe_remove_at(i);
}

static void afe_insert_at(int i, Node *n) {
    GROW(afe, afe_n, afe_cap);
    memmove(&afe[i + 1], &afe[i], sizeof(Node *) * (size_t)(afe_n - i));
    afe[i] = n;
    afe_n++;
}

void afe_marker(void) {
    GROW(afe, afe_n, afe_cap);
    afe[afe_n++] = NULL;
}

void afe_clear_to_marker(void) {
    while (afe_n > 0) {
        Node *e = afe[--afe_n];
        if (!e) break;
    }
}

static int same_element(const Node *a, const Node *b) {
    if (a->ns != b->ns || strcmp(a->name, b->name) || a->attr_n != b->attr_n) return 0;
    for (int i = 0; i < a->attr_n; i++) {
        int found = 0;
        for (int j = 0; j < b->attr_n && !found; j++) {
            const Attr *x = &a->attrs[i], *y = &b->attrs[j];
            found = !strcmp(x->name, y->name) && !strcmp(x->value, y->value) &&
                    ((!x->prefix && !y->prefix) || (x->prefix && y->prefix && !strcmp(x->prefix, y->prefix)));
        }
        if (!found) return 0;
    }
    return 1;
}

void afe_push(Node *n) {
    int count = 0, first = -1;
    for (int i = afe_n - 1; i >= 0 && afe[i]; i--) {
        if (same_element(afe[i], n)) { count++; first = i; }
    }
    if (count >= 3) afe_remove_at(first);
    GROW(afe, afe_n, afe_cap);
    afe[afe_n++] = n;
}

static Node *clone_and_insert(const Node *old) {
    return insert_el(old->ns, old->name, old->attrs, old->attr_n);
}

void reconstruct_afe(void) {
    if (afe_n == 0) return;
    int i = afe_n - 1;
    if (!afe[i] || stack_index(afe[i]) >= 0) return;
    while (i > 0) {
        Node *e = afe[i - 1];
        if (!e || stack_index(e) >= 0) break;
        i--;
    }
    for (; i < afe_n; i++) afe[i] = clone_and_insert(afe[i]);
}

static void afe_remove_adjust(int idx, int *bookmark) {
    afe_remove_at(idx);
    if (idx < *bookmark) (*bookmark)--;
}

int adoption_agency(const char *subject) {
    Node *c = cur();
    if (is_html(c, subject) && afe_index(c) < 0) {
        pop();
        return 1;
    }

    for (int outer = 0; outer < 8; outer++) {
        Node *fe = NULL;
        int fe_afe = -1;
        for (int i = afe_n - 1; i >= 0; i--) {
            if (!afe[i]) break;
            if (afe[i]->ns == NS_HTML && !strcmp(afe[i]->name, subject)) {
                fe = afe[i];
                fe_afe = i;
                break;
            }
        }
        if (!fe) return 0;

        int fe_stack = stack_index(fe);
        if (fe_stack < 0) {
            afe_remove_at(fe_afe);
            return 1;
        }
        if (!has_node_in_scope(fe, SC_DEFAULT)) return 1;

        Node *fb = NULL;
        int fb_idx = -1;
        for (int i = fe_stack + 1; i < open_n; i++) {
            if (is_special(open_els[i])) { fb = open_els[i]; fb_idx = i; break; }
        }
        if (!fb) {
            open_n = fe_stack;
            afe_remove(fe);
            return 1;
        }

        Node *common = open_els[fe_stack - 1];
        int bookmark = fe_afe;
        Node *last = fb;
        int idx = fb_idx;
        int inner = 0;

        for (;;) {
            inner++;
            idx--;
            Node *node = open_els[idx];
            if (node == fe) break;
            if (inner > 3 && afe_index(node) >= 0) afe_remove_adjust(afe_index(node), &bookmark);
            int ai = afe_index(node);
            if (ai < 0) {
                stack_remove_at(idx);
                continue;
            }
            Node *nn = create_element(node->ns, node->name, node->attrs, node->attr_n);
            afe[ai] = nn;
            open_els[idx] = nn;
            node = nn;
            if (last == fb) bookmark = ai + 1;
            node_insert(node, last, NULL);
            last = node;
        }

        Loc l = approp_place(common);
        node_insert(l.parent, last, l.before);

        Node *nf = create_element(fe->ns, fe->name, fe->attrs, fe->attr_n);
        while (fb->kid_n) node_insert(nf, fb->kids[0], NULL);
        node_insert(fb, nf, NULL);

        afe_remove_adjust(afe_index(fe), &bookmark);
        afe_insert_at(bookmark, nf);

        stack_remove(fe);
        stack_insert_at(stack_index(fb) + 1, nf);
    }
    return 1;
}

void clear_to_context(const char *const *ctx) {
    while (open_n && !is_html_in(cur(), ctx)) pop();
}

void reset_mode(void) {
    int last = 0;
    for (int i = open_n - 1; i >= 0; i--) {
        Node *n = open_els[i];
        if (i == 0) last = 1;

        if (is_html(n, "select")) {
            if (!last) {
                for (int j = i - 1; j >= 0; j--) {
                    Node *a = open_els[j];
                    if (is_html(a, "template")) break;
                    if (is_html(a, "table")) { mode = M_IN_SELECT_IN_TABLE; return; }
                }
            }
            mode = M_IN_SELECT;
            return;
        }
        if ((is_html(n, "td") || is_html(n, "th")) && !last) { mode = M_IN_CELL; return; }
        if (is_html(n, "tr")) { mode = M_IN_ROW; return; }
        if (is_html_in(n, L_TABLE_SECTION)) { mode = M_IN_TABLE_BODY; return; }
        if (is_html(n, "caption")) { mode = M_IN_CAPTION; return; }
        if (is_html(n, "colgroup")) { mode = M_IN_COLUMN_GROUP; return; }
        if (is_html(n, "table")) { mode = M_IN_TABLE; return; }
        if (is_html(n, "template")) { mode = tmpl_modes[tmpl_n - 1]; return; }
        if (is_html(n, "head") && !last) { mode = M_IN_HEAD; return; }
        if (is_html(n, "body")) { mode = M_IN_BODY; return; }
        if (is_html(n, "frameset")) { mode = M_IN_FRAMESET; return; }
        if (is_html(n, "html")) { mode = head_ptr ? M_AFTER_HEAD : M_BEFORE_HEAD; return; }
        if (last) { mode = M_IN_BODY; return; }
    }
    mode = M_IN_BODY;
}
