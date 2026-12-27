#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

static void print_esc(const char *s) {
    for (; *s; s++) {
        switch (*s) {
        case '"':  fputs("\\\"", stdout); break;
        case '\\': fputs("\\\\", stdout); break;
        case '\n': fputs("\\n", stdout);  break;
        case '\r': fputs("\\r", stdout);  break;
        case '\t': fputs("\\t", stdout);  break;
        default: putchar((unsigned char)*s);
        }
    }
}

//output

static void indent(int depth) {
    fputs("| ", stdout);
    for (int i = 0; i < depth; i++)
        fputs("  ", stdout);
}


static const char *bg_from_shorthand(const char *v) {
    if (!v) return NULL;
    if (strchr(v, ' ') || strstr(v, "url(")) return NULL;
    return v;
}

 //one box per line. Uncolored stuff fall back to defaults
void print_layout(LayoutBox *box, int depth, const char *inh_fg) {
    if (box->display == DISPLAY_NONE) return;

    indent(depth);
    RenderNode *n = box->node;
    if (n) {
        if (n->tag)
            printf("<%s>", n->tag);
        else if (n->text) {
            putchar('"');
            print_esc(n->text);
            putchar('"');
        } else
            fputs("<root>", stdout);
    } else {
        fputs("<root>", stdout);
    }
    printf(" {%g %g %g %g}",
           box->bounds.x * g_kx, box->bounds.y * g_ky,
           box->bounds.width * g_kx, box->bounds.height * g_ky);

    const char *fg = node_prop(n, "color");
    if (!fg) fg = inh_fg;
    const char *bg = node_prop(n, "background-color");
    if (!bg) bg = bg_from_shorthand(node_prop(n, "background"));
    const char *img_src = node_prop(n, "image-src");
    const char *bw = node_prop(n, "border-width");
    const char *bc = node_prop(n, "border-color");

    if (fg) printf(" fg=\"%s\"", fg);
    if (bg) printf(" bg=\"%s\"", bg);
    if (img_src) printf(" image-src=\"%s\"", img_src);
    if (bw && bw[0] && strcmp(bw, "0") && strcmp(bw, "0px")) printf(" border-width=\"%s\"", bw);
    if (bc && bc[0]) printf(" border-color=\"%s\"", bc);
    putchar('\n');

    for (size_t i = 0; i < box->child_count; i++)
        print_layout(box->children[i], depth + 1, fg);
}
