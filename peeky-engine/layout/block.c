#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

typedef struct { float x, y, w, h; int side; } FloatPlaced;

static void float_usage(FloatPlaced *fls, int n, float y, float h,
                        float *left_w, float *right_w) {
    *left_w = 0; *right_w = 0;
    float y1 = y + h;
    for (int i = 0; i < n; i++) {
        if (fls[i].y >= y1 || fls[i].y + fls[i].h <= y) continue;
        if (fls[i].side == FLOAT_LEFT) *left_w += fls[i].w;
        else *right_w += fls[i].w;
    }
}

static LayoutBox *containing_block(LayoutBox *b) {
    LayoutBox *p = b->parent;
    while (p) {
        if (p->position != POS_STATIC) return p;
        p = p->parent;
    }
    return NULL;
}

void place_positioned(LayoutBox *c, LayoutBox *box) {
    LayoutBox *cb = containing_block(c);
    LayoutRect cbr = cb ? cb->content : box->content;
    float cbx = cbr.x, cby = cbr.y, cbw = cbr.width, cbh = cbr.height;
    float top = parse_len(c->node, "top", cbh);
    float left = parse_len(c->node, "left", cbw);
    float bottom = parse_len(c->node, "bottom", cbh);
    float right = parse_len(c->node, "right", cbw);
    int has_l = node_prop(c->node, "left") != NULL;
    int has_r = node_prop(c->node, "right") != NULL;
    int has_t = node_prop(c->node, "top") != NULL;
    int has_b = node_prop(c->node, "bottom") != NULL;
    float x, y;
    if (has_l) x = cbx + left;
    else if (has_r) x = cbx + cbw - right - c->bounds.width;
    else x = cbx;
    if (has_t) y = cby + top;
    else if (has_b) y = cby + cbh - bottom - c->bounds.height;
    else y = cby;
    shift_box(c, x - c->bounds.x, y - c->bounds.y);
}

void layout_block_children(LayoutBox *box, RenderNode *n,
                                  float cx, float cy, float cw, int align,
                                  float h_prop, float pt, float pb,
                                  float bt, float bb) {
    FloatPlaced *fls = NULL; int fl_n = 0, fl_cap = 0;
    float fc_l = cy, fc_r = cy;
    LayoutBox **poskids = NULL; int pn = 0, pcap = 0;
    float y = cy;
    int i = 0;
    if (n->tag && (!strcmp(n->tag, "ol") || !strcmp(n->tag, "ul")))
        g_list_counter = 0;
    while (i < n->kid_n) {
        RenderNode *k = n->kids[i];
        if (node_display(k) == DISPLAY_NONE) { i++; continue; }
        PositionType kp = node_position(k);
        FloatType kfl = node_float(k);
        if (kp == POS_ABSOLUTE || kp == POS_FIXED) {
            LayoutBox *c = build_box(k, 0, 0, cw);
            if (pn >= pcap) { pcap = pcap ? pcap * 2 : 4;
                poskids = realloc(poskids, sizeof(LayoutBox *) * (size_t)pcap); }
            poskids[pn++] = c;
            i++;
            continue;
        }
        if (kfl != FLOAT_NONE) {
            LayoutBox *c = build_box(k, 0, 0, cw);
            float fy = (kfl == FLOAT_LEFT) ? fc_l : fc_r;
            float fx = (kfl == FLOAT_LEFT) ? cx : cx + cw - c->bounds.width;
            shift_box(c, fx - c->bounds.x, fy - c->bounds.y);
            push_child(box, c);
            if (fl_n >= fl_cap) { fl_cap = fl_cap ? fl_cap * 2 : 4;
                fls = realloc(fls, sizeof(FloatPlaced) * (size_t)fl_cap); }
            fls[fl_n] = (FloatPlaced){fx, fy, c->bounds.width, c->bounds.height, kfl};
            if (kfl == FLOAT_LEFT) { if (fy + c->bounds.height > fc_l) fc_l = fy + c->bounds.height; }
            else { if (fy + c->bounds.height > fc_r) fc_r = fy + c->bounds.height; }
            fl_n++;
            i++;
            continue;
        }
        float lw = 0, rw = 0;
        float_usage(fls, fl_n, y, 0.0f, &lw, &rw);
        float avail = cw - lw - rw; if (avail < 0) avail = 0;
        float bx = cx + lw;
        if (node_display(k) == DISPLAY_INLINE) {
            int j = i;
            while (j < n->kid_n && node_display(n->kids[j]) != DISPLAY_BLOCK) j++;
            y = layout_inline_run(box, n, i, j, cx + lw, y, avail, align);
            i = j;
            continue;
        }
        if (k->tag && !strcmp(k->tag, "li")) {
            g_list_counter++;
            g_li_ordinal = g_list_counter;
            g_list_is_ol = n->tag && !strcmp(n->tag, "ol");
        }
        float cm_t = parse_prop_f(k, "margin-top");
        float cm_b = parse_prop_f(k, "margin-bottom");
        LayoutBox *c = build_box(k, bx, y, avail);
        if (kp == POS_RELATIVE) {
            float dx = parse_len(k, "left", c->bounds.width);
            float dy = parse_len(k, "top", c->bounds.height);
            if (!node_prop(k, "left")) dx = -parse_len(k, "right", c->bounds.width);
            if (!node_prop(k, "top")) dy = -parse_len(k, "bottom", c->bounds.height);
            shift_box(c, dx, dy);
        }
        push_child(box, c);
        y += cm_t + c->bounds.height + cm_b;
        i++;
    }
    if (h_prop <= 0)
        box->bounds.height = box->child_count
            ? (y - cy) + pt + pb + bt + bb
            : pt + pb + bt + bb + 20.0f;
    box->content = (LayoutRect){cx, cy, cw, box->bounds.height - bt - bb - pt - pb};
    if (box->content.height < 0.0f) box->content.height = 0.0f;

    for (int a = 0; a < pn; a++) {
        push_child(box, poskids[a]);
        place_positioned(poskids[a], box);
    }
    free(fls); free(poskids);
}
