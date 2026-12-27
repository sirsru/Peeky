#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/render-tree.h"

//render tree!!!1!!

static const char *NON_RENDERING[] = {
    "head",   "script", "style",  "meta",   "link",
    "title",  "base",   "basefont", "noscript", "template", NULL};

static int name_in(const char *name, const char **list) {
    for (int i = 0; list[i]; i++)
        if (!strcasecmp(name, list[i]))
            return 1;
    return 0;
}

static void indent(int depth) {
    fputs("| ", stdout);
    for (int i = 0; i < depth; i++)
        fputs("  ", stdout);
}

static void print_esc(const char *s) {
    for (; *s; s++) {
        switch (*s) {
        case '"': fputs("\\\"", stdout); break;
        case '\\': fputs("\\\\", stdout); break;
        case '\n': fputs("\\n", stdout); break;
        case '\r': fputs("\\r", stdout); break;
        case '\t': fputs("\\t", stdout); break;
        default: putchar((unsigned char)*s);
        }
    }
}

static int all_ws(const char *s) {
    for (; *s; s++)
        if (!is_ws_ch(*s))
            return 0;
    return 1;
}


long prog_done, prog_total;
long count_dom(const DomNode *n) {
    long c = 1;
    for (int i = 0; i < n->kid_n; i++) c += count_dom(n->kids[i]);
    return c;
}

void render_node(DomNode *n, int depth, Map *parent_style) {
    prog_done++;
    progress_at(prog_done, prog_total);
    if (n->type == D_TEXT) {
        if (!all_ws(n->text)) {
            indent(depth);
            putchar('"');
            print_esc(n->text);
            puts("\"");
        }
        return;
    }
    if (name_in(n->name, NON_RENDERING)) {
        prog_done += count_dom(n) - 1;
        progress_at(prog_done, prog_total);
        return;
    }

    Map style = {0};
    compute_style(n, parent_style, &style);
    const char *disp = map_get(&style, "display");
    if (disp && !strcmp(disp, "none")) {
        map_free(&style);
        prog_done += count_dom(n) - 1;
        progress_at(prog_done, prog_total);
        return;
    }
    if (!disp && attr_get(n, "hidden")) {
        map_free(&style);
        prog_done += count_dom(n) - 1;
        progress_at(prog_done, prog_total);
        return;
    }

    int is_contents = disp && !strcmp(disp, "contents");
    if (!is_contents) {
        indent(depth);
        if (!strcmp(n->ns, "svg"))
            printf("<svg %s>\n", n->name);
        else if (!strcmp(n->ns, "math"))
            printf("<math %s>\n", n->name);
        else
            printf("<%s>\n", n->name);

        for (int i = 0; i < style.n; i++) {
            if (is_custom_prop(style.p[i].prop))
                continue;
            indent(depth + 1);
            printf("%s: ", style.p[i].prop);
            print_esc(style.p[i].val);
            putchar('\n');
        }
    }
    int child_depth = is_contents ? depth : depth + 1;
    for (int i = 0; i < n->kid_n; i++)
        render_node(n->kids[i], child_depth, &style);
    map_free(&style);
}

FILE *open_input(const char *arg) {
    if (!strcmp(arg, "-"))
        return stdin;
    FILE *fp = fopen(arg, "r");
    if (!fp) {
        fprintf(stderr, "render-tree: cannot open %s\n", arg);
        exit(1);
    }
    return fp;
}
