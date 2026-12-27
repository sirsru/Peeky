#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "common/paint.h"

int g_dither = 1;

static char *resolve_path(const char *src) {
    if (!src) return NULL;
    if (src[0] == '/' || (src[0] && src[1] == ':')) return xstrdup(src);
    if (!g_base_dir) return xstrdup(src);
    size_t n = strlen(g_base_dir) + 1 + strlen(src) + 1;
    char *out = xmalloc(n);
    snprintf(out, n, "%s/%s", g_base_dir, src);
    return out;
}

static void cell_rect(Box *b, int *c0, int *r0, int *c1, int *r1) {
    *c0 = b->x / 4;  *r0 = b->y / 4;
    *c1 = (b->x + b->w + 3) / 4;  *r1 = (b->y + b->h + 3) / 4;
}

static float s2l[256];
static int s2l_init;
static void init_lut(void) {
    if (s2l_init) return;
    for (int i = 0; i < 256; i++) {
        float c = i / 255.0f;
        s2l[i] = c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
    }
    s2l_init = 1;
}
static uint8_t l2s(float l) {
    if (l < 0) l = 0;
    if (l > 1) l = 1;
    float c = l <= 0.0031308f ? l * 12.92f : 1.055f * powf(l, 1 / 2.4f) - 0.055f;
    return (uint8_t)(c * 255.0f + 0.5f);
}

static Color sample_area(const unsigned char *d, int w, int h, float u0, float v0, float u1, float v1) {
    int x = (int)lroundf(((u0 + u1) / 2.0f) * w);
    int y = (int)lroundf(((v0 + v1) / 2.0f) * h);
    if (x < 0) x = 0;
    if (x >= w) x = w - 1;
    if (y < 0) y = 0;
    if (y >= h) y = h - 1;
    const unsigned char *p = d + ((size_t)y * w + x) * 4;
    float a = p[3] / 255.0f;
    float r = s2l[p[0]] * a + (1 - a);
    float g = s2l[p[1]] * a + (1 - a);
    float b = s2l[p[2]] * a + (1 - a);
    return RGB(l2s(r), l2s(g), l2s(b));
}

static Color avg(Color *p, int n) {
    long r = 0, g = 0, b = 0;
    for (int i = 0; i < n; i++) { r += COLOR_R(p[i]); g += COLOR_G(p[i]); b += COLOR_B(p[i]); }
    return RGB(r / n, g / n, b / n);
}

static float clampf255(float v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static const int BAYER4[4][4] = {
    { 0,  8,  2, 10}, {12,  4, 14,  6},
    { 3, 11,  1,  9}, {15,  7, 13,  5}
};

static float mix_ratio(Color c, Color a, Color b) {
    float dx = (float)COLOR_R(b) - COLOR_R(a);
    float dy = (float)COLOR_G(b) - COLOR_G(a);
    float dz = (float)COLOR_B(b) - COLOR_B(a);
    float len2 = dx*dx + dy*dy + dz*dz;
    if (len2 < 1) return 0;
    float t = (((float)COLOR_R(c) - COLOR_R(a)) * dx +
               ((float)COLOR_G(c) - COLOR_G(a)) * dy +
               ((float)COLOR_B(c) - COLOR_B(a)) * dz) / len2;
    return t < 0 ? 0 : t > 1 ? 1 : t;
}

// nearest palette color p1, plus the palette color on the opposite side of c
static void mix_plan(Color c, Color *p1, Color *p2) {
    *p1 = xterm_rgb(xterm_index(c));
    int r = (int)clampf255(2.0f * COLOR_R(c) - COLOR_R(*p1));
    int g = (int)clampf255(2.0f * COLOR_G(c) - COLOR_G(*p1));
    int b = (int)clampf255(2.0f * COLOR_B(c) - COLOR_B(*p1));
    *p2 = xterm_rgb(xterm_index(RGB(r, g, b)));
}

static void render_image(Box *b) {
    if (!b->image_src) return;
    init_lut();
    char *path = resolve_path(b->image_src);
    if (!path) return;
    int cc0, rr0, cc1, rr1;
    cell_rect(b, &cc0, &rr0, &cc1, &rr1);
    int full_w = cc1 - cc0, full_h = rr1 - rr0;
    if (full_w <= 0 || full_h <= 0) { free(path); return; }

    int w, h, ch;
    unsigned char *data = stbi_load(path, &w, &h, &ch, 4);
    free(path);
    if (!data) return;

    int dw = full_w * 2, dh = full_h * 2;
    Color *resized = xmalloc((size_t)dw * dh * sizeof *resized);
    for (int dy = 0; dy < dh; dy++) {
        int sy0 = (dy * h) / dh;
        int sy1 = ((dy + 1) * h) / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > h) sy1 = h;
        for (int dx = 0; dx < dw; dx++) {
            int sx0 = (dx * w) / dw;
            int sx1 = ((dx + 1) * w) / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > w) sx1 = w;
            long r = 0, g = 0, b = 0; int n = 0;
            for (int yy = sy0; yy < sy1; yy++)
                for (int xx = sx0; xx < sx1; xx++) {
                    const unsigned char *p = data + ((size_t)yy * w + xx) * 4;
                    r += p[0]; g += p[1]; b += p[2]; n++;
                }
            resized[(size_t)dy * dw + dx] = RGB(r / n, g / n, b / n);
        }
    }
    for (int cy = rr0; cy < rr1; cy++) {
        if (cy < 0 || cy >= g_rows) continue;
        for (int cx = cc0; cx < cc1; cx++) {
            if (cx < 0 || cx >= g_cols) continue;
            int ox = (cx - cc0) * 2;
            int oy = (cy - rr0) * 2;
            Color q[4];
            q[0] = resized[(size_t)oy * dw + ox];
            q[1] = resized[(size_t)oy * dw + ox + 1];
            q[2] = resized[(size_t)(oy + 1) * dw + ox];
            q[3] = resized[(size_t)(oy + 1) * dw + ox + 1];
            int lums[4];
            for (int i = 0; i < 4; i++) lums[i] = luma(q[i]);
            int mean = (lums[0] + lums[1] + lums[2] + lums[3]) / 4;
            Color bright[4], dark[4];
            int bn = 0, dn = 0;
            for (int i = 0; i < 4; i++) {
                if (lums[i] > mean) bright[bn++] = q[i];
                else                dark[dn++] = q[i];
            }
            Cell *cell = &grid[(size_t)cy * g_cols + cx];
            int lo = 255, hi = 0;
            for (int i = 0; i < 4; i++) {
                if (lums[i] < lo) lo = lums[i];
                if (lums[i] > hi) hi = lums[i];
            }

            if (g_dither && hi - lo <= 40) {
                Color m = avg(q, 4), p1, p2;
                mix_plan(m, &p1, &p2);
                float r = mix_ratio(m, p1, p2);
                unsigned idx = 0;
                static const unsigned bit[4] = {8, 4, 2, 1};
                for (int k = 0; k < 4; k++) {
                    int sx = cx * 2 + (k & 1), sy = cy * 2 + (k >> 1);
                    float thr = (BAYER4[sy & 3][sx & 3] + 0.5f) / 16.0f;
                    if (r > thr) idx |= bit[k];
                }
                cell->fg = p2;
                cell->bg = p1;
                cell->glyph = BLOCKS[idx];
            } else {
                cell->fg = bn ? avg(bright, bn) : avg(q, 4);
                cell->bg = dn ? avg(dark,   dn) : avg(q, 4);
                unsigned idx = 0;
                if (lums[0] > mean) idx |= 8;
                if (lums[1] > mean) idx |= 4;
                if (lums[2] > mean) idx |= 2;
                if (lums[3] > mean) idx |= 1;
                cell->glyph = BLOCKS[idx];
            }
        }
    }
    free(resized);
    stbi_image_free(data);
}

void overlay_replaced(Box *b) {
    if (b->is_text) return;
    if (strcmp(b->label, "img") == 0) {
        if (b->image_src) {
            render_image(b);
        } else {
            int cc0, rr0, cc1, rr1;
            cell_rect(b, &cc0, &rr0, &cc1, &rr1);
            cc1--; rr1--;
            if (cc0 < 0) cc0 = 0;
            if (rr0 < 0) rr0 = 0;
            if (cc1 >= g_cols) cc1 = g_cols - 1;
            if (rr1 >= g_rows) rr1 = g_rows - 1;
            if (cc0 <= cc1 && rr0 <= rr1) {
                Color fg = b->has_fg ? b->fg : FG_DEFAULT;
                Color bg = b->has_bg ? b->bg : BG_DEFAULT;
                draw_rect_border(cc0, rr0, cc1, rr1, fg, bg);
                place_alt_text(cc0, rr0, cc1, rr1, b->label, fg, bg);
            }
        }
    } else if (!strcmp(b->label, "frame")) {
        int cc0, rr0, cc1, rr1;
        cell_rect(b, &cc0, &rr0, &cc1, &rr1);
        cc1--; rr1--;
        if (cc0 < 0) cc0 = 0;
        if (rr0 < 0) rr0 = 0;
        if (cc1 >= g_cols) cc1 = g_cols - 1;
        if (rr1 >= g_rows) rr1 = g_rows - 1;
        if (cc0 <= cc1 && rr0 <= rr1) {
            Color fg = b->has_border ? b->border_color : RGB(0x66, 0x66, 0x66);
            Color bg = b->has_bg ? b->bg : BG_DEFAULT;
            draw_rect_border(cc0, rr0, cc1, rr1, fg, bg);
            const char *label = b->image_src && *b->image_src ? b->image_src : "FRAME";
            place_alt_text(cc0, rr0, cc1, rr1, label, fg, bg);
        }
    } else if (!strcmp(b->label, "input") || !strcmp(b->label, "textarea") ||
               !strcmp(b->label, "select")) {
        int cc0, rr0, cc1, rr1;
        cell_rect(b, &cc0, &rr0, &cc1, &rr1);
        cc1--; rr1--;
        if (cc0 < 0) cc0 = 0;
        if (rr0 < 0) rr0 = 0;
        if (cc1 >= g_cols) cc1 = g_cols - 1;
        if (rr1 >= g_rows) rr1 = g_rows - 1;
        if (cc0 <= cc1 && rr0 <= rr1) {
            Color fg = b->has_border ? b->border_color : RGB(0x99, 0x99, 0x99);
            Color bg = b->has_bg ? b->bg : BG_DEFAULT;
            draw_rect_border(cc0, rr0, cc1, rr1, fg, bg);
        }
    }
    for (int i = 0; i < b->kid_n; i++)
        overlay_replaced(b->kids[i]);
}
