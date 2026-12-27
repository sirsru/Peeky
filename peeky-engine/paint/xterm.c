#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

Color xterm_rgb(int i) {
    static const int lv[6] = {0, 95, 135, 175, 215, 255};
    if (i >= 232) { int v = 8 + 10 * (i - 232); return RGB(v, v, v); }
    i -= 16;
    return RGB(lv[i / 36], lv[(i / 6) % 6], lv[i % 6]);
}

static int sqd(Color a, Color b) {
    int dr = COLOR_R(a) - COLOR_R(b), dg = COLOR_G(a) - COLOR_G(b), db = COLOR_B(a) - COLOR_B(b);
    return 3 * dr * dr + 4 * dg * dg + 2 * db * db;
}

int xterm_index(Color c) {
    static const int lv[6] = {0, 95, 135, 175, 215, 255};
    int ch[3] = {COLOR_R(c), COLOR_G(c), COLOR_B(c)}, q[3];
    for (int k = 0; k < 3; k++) {
        int bi = 0, bd = 1 << 30;
        for (int i = 0; i < 6; i++) {
            int d = abs(ch[k] - lv[i]);
            if (d < bd) { bd = d; bi = i; }
        }
        q[k] = bi;
    }
    int cube = 16 + 36 * q[0] + 6 * q[1] + q[2];
    int avg3 = (ch[0] + ch[1] + ch[2]) / 3;
    int gi = (avg3 - 8 + 5) / 10;
    if (gi < 0) gi = 0;
    if (gi > 23) gi = 23;
    int gray = 232 + gi;
    return sqd(c, xterm_rgb(gray)) < sqd(c, xterm_rgb(cube)) ? gray : cube;
}

void emit_grid(void) {
    static unsigned char used[256];
    int n = 0;
    for (int i = 0; i < g_cols * g_rows; i++) {
        int f = xterm_index(grid[i].fg), b = xterm_index(grid[i].bg);
        if (!used[f]) { used[f] = 1; n++; }
        if (!used[b]) { used[b] = 1; n++; }
    }
    printf("#palette %d\n", n);
    for (int i = 16; i < 256; i++)
        if (used[i]) {
            Color c = xterm_rgb(i);
            printf("%d %d %d %d\n", i, COLOR_R(c), COLOR_G(c), COLOR_B(c));
        }
    printf("#paint %d %d\n", g_cols, g_rows);
    for (int r = 0; r < g_rows; r++) {
        for (int c = 0; c < g_cols; c++) {
            Cell *cell = &grid[(size_t)r * g_cols + c];
            printf("%s|%d|%d", cell->glyph, xterm_index(cell->fg), xterm_index(cell->bg));
            if (c + 1 < g_cols) putchar(' ');
        }
        putchar('\n');
    }
}

//palette and outpuet
static Color palette[MAX_COLORS];
static int   palette_n;

static int palette_lookup(Color c) {
    for (int i = 0; i < palette_n; i++)
        if (palette[i] == c) return i;
    return -1;
}

//nearest palette color
static int palette_nearest(Color c) {
    int best = 0, bestd = INT_MAX;
    for (int i = 0; i < palette_n; i++) {
        int dr = COLOR_R(c) - COLOR_R(palette[i]);
        int dg = COLOR_G(c) - COLOR_G(palette[i]);
        int db = COLOR_B(c) - COLOR_B(palette[i]);
        int d = (3 * dr * dr + 4 * dg * dg + 2 * db * db);
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

static int palette_add(Color c) {
    int id = palette_lookup(c);
    if (id >= 0) return id;
    if (palette_n < MAX_COLORS) {
        palette[palette_n] = c;
        return palette_n++;
    }
    return palette_nearest(c);
}

//ansi fuckery
void emit_ansi(void) {
    for (int r = 0; r < g_rows; r++) {
        for (int c = 0; c < g_cols; c++) {
            Cell *cell = &grid[(size_t)r * g_cols + c];
            Color fg = cell->fg, bg = cell->bg;
            int fg_eq_bg = (fg == bg);
            const char *g = cell->glyph;
            if (fg_eq_bg) {
                printf("\033[48;2;%d;%d;%dm ", COLOR_R(bg), COLOR_G(bg), COLOR_B(bg));
            } else {
                printf("\033[38;2;%d;%d;%dm\033[48;2;%d;%d;%dm%s",
                       COLOR_R(fg), COLOR_G(fg), COLOR_B(fg),
                       COLOR_R(bg), COLOR_G(bg), COLOR_B(bg), g);
            }
        }
        fputs("\033[0m\n", stdout);
    }
}
