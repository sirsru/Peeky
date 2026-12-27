#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//output

static void indent(int depth) {
    fputs("| ", stdout);
    for (int i = 0; i < depth * 2; i++) putchar(' ');
}

typedef struct {
    char *disp;
    const Attr *a;
} AttrRef;

static int attr_ref_cmp(const void *x, const void *y) {
    return strcmp(((const AttrRef *)x)->disp, ((const AttrRef *)y)->disp);
}


static void print_kids(const Node *n, int depth) {
    for (int i = 0; i < n->kid_n; i++) print_node(n->kids[i], depth);
}

void print_node(const Node *n, int depth) {
    switch (n->type) {
        case N_DOCUMENT:
        case N_FRAGMENT:
            print_kids(n, depth);
            return;
        case N_DOCTYPE:
            indent(depth);
            printf("<!DOCTYPE %s", n->name);
            if ((n->pubid && *n->pubid) || (n->sysid && *n->sysid))
                printf(" \"%s\" \"%s\"", n->pubid ? n->pubid : "", n->sysid ? n->sysid : "");
            puts(">");
            return;
        case N_COMMENT:
            indent(depth);
            fputs("<!-- ", stdout);
            fwrite(n->data, 1, n->len, stdout);
            puts(" -->");
            return;
        case N_TEXT:
            indent(depth);
            putchar('"');
            fwrite(n->data, 1, n->len, stdout);
            puts("\"");
            return;
        case N_ELEMENT: {
            indent(depth);
            printf("<%s%s>\n", n->ns == NS_SVG ? "svg " : n->ns == NS_MATHML ? "math " : "", n->name);
            AttrRef *refs = xcalloc((size_t)n->attr_n + 1, sizeof *refs);
            for (int i = 0; i < n->attr_n; i++) {
                const Attr *a = &n->attrs[i];
                size_t l = strlen(a->name) + (a->prefix ? strlen(a->prefix) + 1 : 0);
                refs[i].disp = xcalloc(1, l + 1);
                if (a->prefix) sprintf(refs[i].disp, "%s %s", a->prefix, a->name);
                else strcpy(refs[i].disp, a->name);
                refs[i].a = a;
            }
            qsort(refs, (size_t)n->attr_n, sizeof *refs, attr_ref_cmp);
            for (int i = 0; i < n->attr_n; i++) {
                indent(depth + 1);
                printf("%s=\"%s\"\n", refs[i].disp, refs[i].a->value);
                free(refs[i].disp);
            }
            free(refs);
            if (n->content) {
                indent(depth + 1);
                puts("content");
                print_kids(n->content, depth + 2);
            } else {
                print_kids(n, depth + 1);
            }
            return;
        }
    }
}
