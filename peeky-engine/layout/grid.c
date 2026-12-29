#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

static void parse_grid_column(const char *v, int cn, int *start, int *span) {
    *start = -1; *span = 1;
    if (!v) return;
    char buf[64];
    size_t j = 0;
    for (size_t i = 0; v[i] && j < sizeof buf - 1; i++)
        if (v[i] != ' ' && v[i] != '\t') buf[j++] = (char)tolower((unsigned char)v[i]);
    buf[j] = '\0';
    char *right = strchr(buf, '/');
    if (right) *right++ = '\0';
    char *left = buf;

    int a = 0, span_v = 0;
    if (!strncmp(left, "span", 4)) { span_v = atoi(left + 4); }
    else if (strcmp(left, "auto")) { a = atoi(left); }

    if (right) {
        if (!strncmp(right, "span", 4)) {
            *span = atoi(right + 4);
        } else {
            int b = atoi(right);
            int end = b < 0 ? cn + 1 + b : b; // negative counts from end
            int st = a > 0 ? a : 1;
            *span = end - st;
        }
    } else if (span_v > 0) {
        *span = span_v;
    }
    if (a > 0) *start = a - 1;
    if (*span < 1) *span = 1;
    if (*span > cn) *span = cn;
    if (*start >= 0) {
        if (*start > cn - *span) *start = cn - *span;
        if (*start < 0) *start = 0;
    }
}

void layout_grid(LayoutBox *box, RenderNode *n, float cx, float cy,
                        float cw, float h_prop, float pt, float pb,
                        float bt, float bb) {
    const char *cols_s = node_prop(n, "grid-template-columns");
    Track *cols = NULL; int cn = 0;
    if (cols_s) cn = parse_track_list(cols_s, cw, &cols);
    if (cn == 0) { cols = calloc(1, sizeof(Track));
        cols[0].v = 100; cols[0].is_pct = 1; cn = 1; }
    float *colw = NULL; split_tracks(cw, cols, cn, &colw);
    free(cols);

    typedef struct { RenderNode *k; int row, col, span; float w, h; } GridItem;
    GridItem *items = NULL; int in = 0, icap = 0;
    float *row_h = NULL; int row_cap = 0, rows_n = 0;
    int max_rows = n->kid_n + 2;
    char *occ = calloc((size_t)max_rows * (size_t)cn, 1); //cell occupancy
    int flow_row = 0, flow_col = 0;
    int i = 0;
    while (i < n->kid_n) {
        RenderNode *k = n->kids[i];
        if (node_display(k) == DISPLAY_NONE) { i++; continue; }
        if (node_position(k) == POS_ABSOLUTE || node_position(k) == POS_FIXED) {
            i++;
            continue;
        }
        int start, span;
        parse_grid_column(node_prop(k, "grid-column"), cn, &start, &span);
        int col, row;
        if (start >= 0) {
            col = start;
            for (row = 0; row < max_rows; row++) {
                int free = 1;
                for (int c = col; c < col + span; c++)
                    if (occ[row * cn + c]) { free = 0; break; }
                if (free) break;
            }
        } else { // auto placement
            row = flow_row; col = flow_col;
            while (row < max_rows) {
                if (col + span > cn) { row++; col = 0; continue; }
                int free = 1;
                for (int c = col; c < col + span; c++)
                    if (occ[row * cn + c]) { free = 0; break; }
                if (free) break;
                col++;
            }
            flow_row = row; flow_col = col + span;
            if (flow_col >= cn) { flow_col = 0; flow_row = row + 1; }
        }
        if (row >= max_rows) row = max_rows - 1;
        for (int c = col; c < col + span && c < cn; c++)
            occ[row * cn + c] = 1;
        if (row >= row_cap) { int old_cap = row_cap; row_cap = row + 1;
            row_h = realloc(row_h, sizeof(float) * (size_t)row_cap);
            for (int a = old_cap; a < row_cap; a++) row_h[a] = 0.0f; }
        float cw_cell = 0.0f;
        for (int c = col; c < col + span && c < cn; c++) cw_cell += colw[c];
        LayoutBox *m = build_box(k, 0, 0, cw_cell);
        float nh = natural_height(m), nw = natural_width(m);
        free_layout_box(m);
        float kw = parse_len(k, "width", cw_cell);
        float w = kw > 0 ? kw : nw;
        if (nh > row_h[row]) row_h[row] = nh;
        if (in >= icap) { icap = icap ? icap * 2 : 4;
            items = realloc(items, sizeof(GridItem) * (size_t)icap); }
        items[in] = (GridItem){k, row, col, span, w, nh};
        in++;
        col++;
        i++;
    }
    rows_n = row_cap;

    float *row_y_arr = NULL;
    if (rows_n > 0) {
        row_y_arr = calloc(rows_n, sizeof(float));
        float ry = cy;
        for (int r = 0; r < rows_n; r++) { row_y_arr[r] = ry; ry += row_h[r]; }
    }
    float row_bot = cy;
    for (int a = 0; a < in; a++) {
        float ry = row_y_arr ? row_y_arr[items[a].row] : cy;
        float cx_cell = cx;
        for (int c = 0; c < items[a].col; c++) cx_cell += colw[c];
        float cw_cell = 0.0f;
        for (int c = items[a].col; c < items[a].col + items[a].span && c < cn; c++)
            cw_cell += colw[c];
        LayoutBox *c = build_box(items[a].k, cx_cell, ry, cw_cell);
        c->bounds.height = row_h[items[a].row]; //stretch to row height
        push_child(box, c);
        float bot = ry + row_h[items[a].row];
        if (bot > row_bot) row_bot = bot;
    }
    free(colw); free(row_h); free(row_y_arr); free(items);

    if (h_prop > 0.0f)
        box->bounds.height = h_prop + pt + pb + bt + bb;
    else
        box->bounds.height = (row_bot - cy) + pt + pb + bt + bb;
    box->content = (LayoutRect){cx, cy, cw, box->bounds.height - bt - bb - pt - pb};
    if (box->content.height < 0.0f) box->content.height = 0.0f;

    //positioned grid kids (placed after content is known)
    {
        LayoutBox **p2 = NULL; int pn2 = 0, pcap2 = 0;
        int i2 = 0;
        while (i2 < n->kid_n) {
            RenderNode *k = n->kids[i2];
            if (node_display(k) == DISPLAY_NONE) { i2++; continue; }
            if (node_position(k) == POS_ABSOLUTE || node_position(k) == POS_FIXED) {
                LayoutBox *c = build_box(k, 0, 0, cw);
                if (pn2 >= pcap2) { pcap2 = pcap2 ? pcap2 * 2 : 4;
                    p2 = realloc(p2, sizeof(LayoutBox *) * (size_t)pcap2); }
                p2[pn2++] = c;
            }
            i2++;
        }
        for (int a = 0; a < pn2; a++) {
            push_child(box, p2[a]);
            place_positioned(p2[a], box);
        }
        free(p2);
    }
}
