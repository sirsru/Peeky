#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//background stuff

static int is_replaced(Box *b) {
    if (b->is_text) return 0;
    return (strcmp(b->label, "img") == 0 ||
            strcmp(b->label, "input") == 0 ||
            strcmp(b->label, "textarea") == 0 ||
            strcmp(b->label, "select") == 0 ||
            strcmp(b->label, "frame") == 0);
}

long prog_done, prog_total;
long count_boxes(Box *n) {
    if (!n) return 0;
    long c = 1;
    for (int i = 0; i < n->kid_n; i++) c += count_boxes(n->kids[i]);
    return c;
}

void paint_boxes(Box *b, Color inherit_fg, Color inherit_bg) {
    prog_done++;
    progress_at(prog_done, prog_total);
    if (b->is_text) return;
    Color bg = b->has_bg ? b->bg : inherit_bg;
    Color fg = b->has_fg ? b->fg : inherit_fg;
    if (!b->is_text && !is_replaced(b)) {
        int x0 = b->x, y0 = b->y, x1 = b->x + b->w, y1 = b->y + b->h;
        if (b->has_bg) {
            if (b->w > 0 && x1 == x0) x1 = x0 + 1;
            if (b->h > 0 && y1 == y0) y1 = y0 + 1;
            x0 &= ~1; y0 &= ~1;
            x1 = (x1 + 1) & ~1; y1 = (y1 + 1) & ~1;
        }
        fb_fill_rect(bg, x0, y0, x1 - x0, y1 - y0);
    }
    if (!b->is_text && b->has_border && b->border_w > 0) {
        int x0 = b->x, y0 = b->y, x1 = b->x + b->w, y1 = b->y + b->h;
        int bw = (int)b->border_w;
        if (bw < 1) bw = 1;
        int x2 = x1 - bw, y2 = y1 - bw;
        if (x2 < x0) x2 = x0;
        if (y2 < y0) y2 = y0;
        fb_fill_rect(b->border_color, x0, y0, x1 - x0, bw); //top
        fb_fill_rect(b->border_color, x0, y2, x1 - x0, y1 - y2); // bottom
        fb_fill_rect(b->border_color, x0, y0, bw, y1 - y0); // left
        fb_fill_rect(b->border_color, x2, y0, x1 - x2, y1 - y0); // right
    }
    for (int i = 0; i < b->kid_n; i++)
        paint_boxes(b->kids[i], fg, bg);
}
