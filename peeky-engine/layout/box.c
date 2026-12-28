#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

float g_flex_override_w = 0.0f;

LayoutBox *build_box(RenderNode *n, float x, float y, float avail_w) {
    prog_done++;
    progress_at(prog_done, prog_total);
    LayoutBox *box = calloc(1, sizeof(LayoutBox));
    box->node = n;
    box->children = NULL;
    box->child_count = 0;

    float override_w = g_flex_override_w;
    g_flex_override_w = 0.0f;

    box->display = node_display(n);
    if (box->display == DISPLAY_NONE) return box;
    if (n->tag && !strcmp(n->tag, "frameset")) {
        LayoutBox *fb = build_frameset_box(n, x, y, avail_w, g_viewport_h);
        free(box);
        return fb;
    }

    if (!n->tag && n->text) {
        box->bounds.x = x;
        box->bounds.y = y;
        box->bounds.width = g_css_per_cell * (float)strlen(n->text);
        box->bounds.height = TEXT_LINE_H;
        return box;
    }

    float m_l = parse_prop_f(n, "margin-left");
    float m_r = parse_prop_f(n, "margin-right");
    float m_t = parse_prop_f(n, "margin-top");
    float b_l = parse_prop_f(n, "border-left-width");
    float b_r = parse_prop_f(n, "border-right-width");
    float b_t = parse_prop_f(n, "border-top-width");
    float b_b = parse_prop_f(n, "border-bottom-width");
    float p_l = parse_prop_f(n, "padding-left");
    float p_r = parse_prop_f(n, "padding-right");
    float p_t = parse_prop_f(n, "padding-top");
    float p_b = parse_prop_f(n, "padding-bottom");
    float w_prop = override_w > 0.0f ? override_w : parse_len(n, "width", avail_w - m_l - m_r);
    float h_prop = parse_len(n, "height", 0.0f);
    
    float content_w = avail_w - m_l - m_r - b_l - b_r - p_l - p_r;
    if (content_w < 0) content_w = 0;

    float width = (w_prop > 0) ? w_prop : content_w;
    float height = h_prop > 0 ? h_prop : 20.0f;

    box->bounds.x = x + m_l;
    box->bounds.y = y + m_t;
    box->bounds.width = width;
    box->bounds.height = height;

    float child_x = box->bounds.x + b_l + p_l;
    float child_y = y + m_t + b_t + p_t;
    float child_w = width - b_l - b_r - p_l - p_r;
    if (child_w < 0) child_w = 0;

    float marker_w = 0.0f;
    float marker_x = child_x;
    char mbuf[16] = {0};
    int is_li = n->tag && !strcmp(n->tag, "li");
    if (is_li) {
        if (g_list_is_ol)
            snprintf(mbuf, sizeof mbuf, "%d. ", g_li_ordinal);
        else
            snprintf(mbuf, sizeof mbuf, "* ");
        marker_w = g_css_per_cell * (float)strlen(mbuf);
        child_x += marker_w;
        child_w -= marker_w;
        if (child_w < 0) child_w = 0;
        marker_x = child_x - marker_w;
    }

    int is_replaced = n->tag && (!strcmp(n->tag, "img") || !strcmp(n->tag, "input") ||
                             !strcmp(n->tag, "textarea") || !strcmp(n->tag, "select"));
    if (is_replaced && (w_prop > 0 || h_prop > 0)) {
        float rw = w_prop > 0 ? w_prop : h_prop * (4.0f / 3.0f);
        float rh = h_prop > 0 ? h_prop : w_prop * 0.75f;
        if (rw > content_w && rw > 0) { rh *= content_w / rw; rw = content_w; }
        box->bounds.x = x + m_l;
        box->bounds.y = y + m_t;
        box->bounds.width = rw;
        box->bounds.height = rh;
        return box;
    }

    //Tables work now !11!
    if (n->tag && !strcmp(n->tag, "tr")) {
        int *cell_idx = malloc(sizeof(int) * (size_t)n->kid_n);
        int cell_n = 0;
        for (int i = 0; i < n->kid_n; i++) {
            RenderNode *k = n->kids[i];
            if (!k->tag) continue;
            if (!strcmp(k->tag, "td") || !strcmp(k->tag, "th"))
                cell_idx[cell_n++] = i;
        }
        float *cw = malloc(sizeof(float) * (size_t)cell_n);
        float fixed_total = 0.0f;
        int auto_n = 0;
        for (int ci = 0; ci < cell_n; ci++) {
            float wp = parse_len(n->kids[cell_idx[ci]], "width", child_w);
            if (wp > 0) { cw[ci] = wp; fixed_total += wp; }
            else { cw[ci] = -1.0f; auto_n++; }
        }
        float auto_w = auto_n > 0 ? (child_w - fixed_total) / (float)auto_n : 0.0f;
        if (auto_w < 0.0f) auto_w = 0.0f;
        for (int ci = 0; ci < cell_n; ci++)
            if (cw[ci] < 0.0f) cw[ci] = auto_w;
        float cur_x = child_x;
        float max_h = 0;
        for (int ci = 0; ci < cell_n; ci++) {
            RenderNode *k = n->kids[cell_idx[ci]];
            LayoutBox *c = build_box(k, cur_x, child_y, cw[ci]);
            push_child(box, c);
            if (c->bounds.height > max_h) max_h = c->bounds.height;
            cur_x += cw[ci];
        }
        free(cw);
        free(cell_idx);
        box->bounds.height = max_h + p_t + p_b + b_t + b_b;
        return box;
    }

    if (is_flex(n)) {
        layout_flex(box, n, child_x, child_y, child_w, h_prop,
                    p_t, p_b, b_t, b_b);
        return box;
    }
    if (is_grid(n)) {
        layout_grid(box, n, child_x, child_y, child_w, h_prop,
                    p_t, p_b, b_t, b_b);
        return box;
    }

    int all_inline = n->kid_n > 0;
    for (int i = 0; i < n->kid_n && all_inline; i++) {
        if (node_display(n->kids[i]) != DISPLAY_INLINE) all_inline = 0;
    }

    if (w_prop > 0 && w_prop < content_w) {
        float slack = content_w - w_prop;
        int la = prop_is(n, "margin-left", "auto"), ra = prop_is(n, "margin-right", "auto");
        if (la && ra) m_l += slack / 2;
        else if (la) m_l += slack;
    }

    if (box->display == DISPLAY_INLINE) {
        int align = node_align(n);
        float end_y = layout_inline_run(box, n, 0, n->kid_n, child_x, child_y, child_w, align);
        box->bounds.height = (end_y - child_y) + p_t + p_b + b_t + b_b;
        float mx = child_x;
        for (size_t i = 0; i < box->child_count; i++) {
            float ex = box->children[i]->bounds.x + box->children[i]->bounds.width;
            if (ex > mx) mx = ex;
        }
        box->bounds.width = mx - child_x;
        if (box->bounds.width < 0.0f) box->bounds.width = 0.0f;
        box->content = (LayoutRect){child_x, child_y,
            box->bounds.width, box->bounds.height - p_t - p_b - b_t - b_b};
        if (box->content.height < 0.0f) box->content.height = 0.0f;
    } else {
        int align = node_align(n);
        layout_block_children(box, n, child_x, child_y, child_w, align,
                              h_prop, p_t, p_b, b_t, b_b);
    }

    if (is_li && marker_w > 0) {
        RenderNode *mn = node_new(NULL, mbuf);
        tmp_node_track(mn);
        LayoutBox *mb = calloc(1, sizeof *mb);
        mb->node = mn;
        mb->display = DISPLAY_INLINE;
        mb->bounds.x = marker_x;
        mb->bounds.y = child_y;
        mb->bounds.width = marker_w;
        mb->bounds.height = TEXT_LINE_H;
        push_child(box, mb);
    }
    return box;
}
