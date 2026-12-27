#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "layout.h"

int g_list_counter = 0;
int g_li_ordinal = 0;
int g_list_is_ol = 0;
static RenderNode **g_tmp_nodes = NULL;
static size_t g_tmp_n = 0, g_tmp_cap = 0;

void tmp_node_track(RenderNode *n) {
    if (g_tmp_n >= g_tmp_cap) {
        g_tmp_cap = g_tmp_cap ? g_tmp_cap * 2 : 16;
        g_tmp_nodes = realloc(g_tmp_nodes, g_tmp_cap * sizeof(RenderNode *));
    }
    g_tmp_nodes[g_tmp_n++] = n;
}

void tmp_nodes_free(void) {
    for (size_t i = 0; i < g_tmp_n; i++)
        free_render_node(g_tmp_nodes[i]);
    free(g_tmp_nodes);
    g_tmp_nodes = NULL;
    g_tmp_n = 0;
    g_tmp_cap = 0;
}

LayoutBox *box_new(RenderNode *n, float x, float y, float w, float h) {
    LayoutBox *b = calloc(1, sizeof *b);
    b->node = n; b->display = DISPLAY_BLOCK;
    b->bounds = (LayoutRect){x, y, w, h};
    return b;
}

void push_child(LayoutBox *box, LayoutBox *c) {
    c->parent = box;
    box->children = realloc(box->children, sizeof(LayoutBox *) * (box->child_count + 1));
    box->children[box->child_count++] = c;
}

void shift_box(LayoutBox *b, float dx, float dy) {
    b->bounds.x += dx;
    b->bounds.y += dy;
    for (size_t i = 0; i < b->child_count; i++)
        shift_box(b->children[i], dx, dy);
}

float natural_width(LayoutBox *b) {
    float mx = b->bounds.x + b->bounds.width;
    for (size_t i = 0; i < b->child_count; i++) {
        float cw = natural_width(b->children[i]);
        if (cw > mx) mx = cw;
    }
    return mx;
}

float natural_height(LayoutBox *b) {
    float my = b->bounds.y + b->bounds.height;
    for (size_t i = 0; i < b->child_count; i++) {
        float ch = natural_height(b->children[i]);
        if (ch > my) my = ch;
    }
    return my;
}

long prog_done, prog_total;
long count_render(RenderNode *n) {
    if (!n) return 0;
    long c = 1;
    for (int i = 0; i < n->kid_n; i++) c += count_render(n->kids[i]);
    return c;
}
