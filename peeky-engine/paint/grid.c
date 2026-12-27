#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//nearest neighbor TTwTT

static Color brightest(Color *p, int n) {
    int best = 0, best_l = -1;
    for (int i = 0; i < n; i++) {
        int l = luma(p[i]);
        if (l > best_l) { best_l = l; best = i; }
    }
    return p[best];
}

static Color darkest(Color *p, int n) {
    int best = 0, best_l = 256;
    for (int i = 0; i < n; i++) {
        int l = luma(p[i]);
        if (l < best_l) { best_l = l; best = i; }
    }
    return p[best];
}

//character grid

Cell *grid; //cols*rows
int  g_cols, g_rows;

static void cell_from_source(Cell *c, int cx, int cy) {
    int sx0 = cx * 2, sy0 = cy * 2;
    Color q[4];
    q[0] = down2(sx0,     sy0);
    q[1] = down2(sx0 + 1, sy0);
    q[2] = down2(sx0,     sy0 + 1);
    q[3] = down2(sx0 + 1, sy0 + 1);
    int lums[4];
    for (int i = 0; i < 4; i++) lums[i] = luma(q[i]);
    int mean = (lums[0]+lums[1]+lums[2]+lums[3]) / 4;

    Color bright[4]; int bn = 0;
    Color dark[4];   int dn = 0;
    for (int i = 0; i < 4; i++) {
        if (lums[i] > mean) bright[bn++] = q[i];
        else                 dark[dn++]   = q[i];
    }

    c->fg = bn ? brightest(bright, bn) : brightest(q, 4);
    c->bg = dn ? darkest(dark,   dn)   : darkest(q, 4);

    unsigned idx = 0;
    if (lums[0] > mean) idx |= 8;
    if (lums[1] > mean) idx |= 4;
    if (lums[2] > mean) idx |= 2;
    if (lums[3] > mean) idx |= 1;
    c->glyph = BLOCKS[idx];
}

void build_grid(void) {
    int s_w = fb_w / 2, s_h = fb_h / 2;
    g_cols = s_w / 2;
    g_rows = s_h / 2;
    if (g_cols < 1) g_cols = 1;
    if (g_rows < 1) g_rows = 1;
    grid = xmalloc((size_t)g_cols * g_rows * sizeof *grid);
    for (int r = 0; r < g_rows; r++)
        for (int c = 0; c < g_cols; c++)
            cell_from_source(&grid[(size_t)r * g_cols + c], c, r);
}
