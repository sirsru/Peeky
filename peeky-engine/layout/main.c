#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

float g_kx = 1.0f, g_ky = 1.0f;
float g_css_per_cell;
float g_viewport_h;

LayoutBox *layout_tree(FILE *fp, float viewport_w, float viewport_h) {
    RenderNode *root = parse_render_tree(fp);
    prog_total = count_render(root);
    float scale_w = viewport_w * SCALE;
    float scale_h = viewport_h * SCALE;
    g_viewport_h = scale_h;

    LayoutBox *layout = calloc(1, sizeof(LayoutBox));
    layout->node = root;
    layout->children = NULL;
    layout->child_count = 0;

    layout->bounds.x = 0;
    layout->bounds.y = 0;
    layout->bounds.width = scale_w;
    layout->bounds.height = scale_h;
    layout->content = (LayoutRect){0, 0, scale_w, scale_h};

    float current_y = 0;
    LayoutBox **poskids = NULL; int pn = 0, pcap = 0;
    for (int i = 0; i < root->kid_n; i++) {
        if (node_display(root->kids[i]) == DISPLAY_NONE) continue;
        if (node_position(root->kids[i]) == POS_ABSOLUTE ||
            node_position(root->kids[i]) == POS_FIXED) {
            LayoutBox *c = build_box(root->kids[i], 0, 0, scale_w);
            if (pn >= pcap) { pcap = pcap ? pcap * 2 : 4;
                poskids = realloc(poskids, sizeof(LayoutBox *) * (size_t)pcap); }
            poskids[pn++] = c;
            continue;
        }
        float cm_t = parse_prop_f(root->kids[i], "margin-top");
        float cm_b = parse_prop_f(root->kids[i], "margin-bottom");
        LayoutBox *child = build_box(root->kids[i], 0, current_y, scale_w);
        layout->children = realloc(layout->children, sizeof(LayoutBox *) * (layout->child_count + 1));
        layout->children[layout->child_count++] = child;
        current_y += cm_t + child->bounds.height + cm_b;
    }
    for (int a = 0; a < pn; a++) {
        push_child(layout, poskids[a]);
        place_positioned(poskids[a], layout);
    }
    free(poskids);

    float content_h = current_y;
    if (content_h > MAX_PAGE_H) content_h = MAX_PAGE_H;
    if (content_h > scale_h) {
        float rows_f = content_h * g_ky / 4.0f;
        int r = (int)rows_f;
        if ((float)r < rows_f) r++;
        layout->bounds.height = (float)r * 4.0f / g_ky;
    }
    return layout;
}

void free_layout_box(LayoutBox *box) {
    if (!box) return;
    for (size_t i = 0; i < box->child_count; i++)
        free_layout_box(box->children[i]);
    free(box->children);
    free(box);
}

static FILE *open_input(const char *arg) {
    if (!strcmp(arg, "-"))
        return stdin;
    FILE *fp = fopen(arg, "r");
    if (!fp) {
        fprintf(stderr, "layout: cannot open %s\n", arg);
        exit(1);
    }
    return fp;
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: layout <browser-w> <cols> <rows> [render-tree-dump]\n");
        return 1;
    }
    float bw = strtof(argv[1], NULL);
    int cols = atoi(argv[2]);
    int rows = atoi(argv[3]);
    if (bw > cols * TEXT_CHAR_W) bw = cols * TEXT_CHAR_W;
    g_kx = cols * 4.0f / bw;
    g_ky = g_kx / CELL_ASPECT;
    g_css_per_cell = bw / (float)cols;
    float bh = rows * 4.0f / g_ky;
    FILE *fp = (argc >= 5) ? open_input(argv[4]) : stdin;

    LayoutBox *layout = layout_tree(fp, bw, bh);

    puts("#layout");
    print_layout(layout, 0, NULL);
    progress_at(prog_total, prog_total);
    tmp_nodes_free();

    RenderNode *root = layout->node;
    free_layout_box(layout);
    free_render_node(root);
    if (fp != stdin)
        fclose(fp);
    return 0;
}
