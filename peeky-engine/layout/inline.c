#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

static void align_line(LayoutBox *box, size_t from, float used, float w, int align) {
    float slack = w - used;
    if (!align || slack <= 0) return;
    float dx = (align == 1) ? slack / 2 : slack;
    for (size_t i = from; i < box->child_count; i++)
        shift_box(box->children[i], dx, 0);
}

//inline text stuff
static float layout_text_words(LayoutBox *box, RenderNode *k, float x0, float y, float w,
                               float *line_x, float *line_h, size_t *line_start, int align) {
    const char *t = k->text;
    size_t n = strlen(t), i = 0;
    float cm_l = parse_prop_f(k, "margin-left");
    float cm_r = parse_prop_f(k, "margin-right");
    while (i < n) {
        while (i < n && t[i] == ' ') {
            *line_x += g_css_per_cell;
            i++;
        }
        size_t start = i;
        while (i < n && t[i] != ' ') i++;
        size_t wlen = i - start;
        if (wlen == 0) continue;
        float wd = g_css_per_cell * (float)wlen;
        float bx = *line_x;
        if (bx > x0 && bx + cm_l + wd + cm_r > x0 + w) {
            align_line(box, *line_start, bx - x0, w, align);
            y += *line_h;
            *line_x = x0; *line_h = 0; *line_start = box->child_count;
            bx = x0;
        }
        char *word = malloc(wlen + 1);
        memcpy(word, t + start, wlen);
        word[wlen] = '\0';
        RenderNode *wn = node_new(NULL, word);
        free(word);
        tmp_node_track(wn);
        LayoutBox *cb = calloc(1, sizeof *cb);
        cb->node = wn;
        cb->display = DISPLAY_INLINE;
        cb->bounds.x = bx;
        cb->bounds.y = y;
        cb->bounds.width = wd;
        cb->bounds.height = TEXT_LINE_H;
        push_child(box, cb);
        if (TEXT_LINE_H > *line_h) *line_h = TEXT_LINE_H;
        *line_x = bx + cm_l + wd + cm_r;
    }
    return y;
}

float layout_inline_run(LayoutBox *box, RenderNode *n, int i0, int i1,
                               float x0, float y, float w, int align) {
    size_t line_start = box->child_count;
    float line_x = x0, line_h = 0;
    for (int i = i0; i < i1; i++) {
        RenderNode *k = n->kids[i];
        if (node_display(k) == DISPLAY_NONE) continue;
        if (k->tag && !strcmp(k->tag, "br")) {
            LayoutBox *b = calloc(1, sizeof *b);
            b->node = k;
            b->display = DISPLAY_INLINE;
            b->bounds.x = line_x;
            b->bounds.y = y;
            push_child(box, b);
            align_line(box, line_start, line_x - x0, w, align);
            y += line_h > 0 ? line_h : TEXT_LINE_H;
            line_x = x0; line_h = 0;
            line_start = box->child_count;
            continue;
        }
        if (!k->tag && k->text) {
            y = layout_text_words(box, k, x0, y, w, &line_x, &line_h, &line_start, align);
            continue;
        }
        float cm_l = parse_prop_f(k, "margin-left");
        float cm_r = parse_prop_f(k, "margin-right");
        float bx = line_x, by = y;
        LayoutBox *c = build_box(k, line_x, y, w);
        if (line_x > x0 && line_x + cm_l + c->bounds.width + cm_r > x0 + w) {
            align_line(box, line_start, line_x - x0, w, align);
            y += line_h;
            line_x = x0; line_h = 0;
            line_start = box->child_count;
            shift_box(c, x0 - bx, y - by);
        }
        push_child(box, c);
        if (c->bounds.height > line_h) line_h = c->bounds.height;
        line_x += cm_l + c->bounds.width + cm_r;
    }
    align_line(box, line_start, line_x - x0, w, align);
    return y + line_h;
}
