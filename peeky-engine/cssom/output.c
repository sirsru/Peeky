#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/cssom.h"
#include "common/common.h"

//output

static void print_q(const char *s) {
    putchar('"');
    for (; *s; s++) {
        switch (*s) {
            case '"':  fputs("\\\"", stdout); break;
            case '\\': fputs("\\\\", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:   putchar(*s);
        }
    }
    putchar('"');
}

static void indent(int depth) {
    fputs("| ", stdout);
    for (int i = 0; i < depth * 2; i++) putchar(' ');
}

long prog_nodes_done, prog_nodes_total;
long count_css_nodes(const Node *n) {
    long c = 1;
    for (int i = 0; i < n->kid_n; i++) c += count_css_nodes(n->kids[i]);
    return c;
}

void print_node(const Node *n, int depth) {
    prog_nodes_done++;
    progress_at(85 + (prog_nodes_total ? prog_nodes_done * 15 / prog_nodes_total : 15), 100);
    switch (n->type) {
        case N_RULE:
            indent(depth);
            fputs("<rule ", stdout);
            print_q(n->text);
            fputs(">\n", stdout);
            break;
        case N_AT:
            indent(depth);
            fputs("<at ", stdout);
            print_q(n->text);
            if (n->arg && *n->arg) {
                putchar(' ');
                print_q(n->arg);
            }
            fputs(">\n", stdout);
            break;
        case N_DECL:
            indent(depth);
            fputs("<decl ", stdout);
            print_q(n->text);
            putchar(' ');
            print_q(n->arg ? n->arg : "");
            fputs(">\n", stdout);
            return;
    }
    for (int i = 0; i < n->kid_n; i++)
        print_node(n->kids[i], depth + 1);
}
