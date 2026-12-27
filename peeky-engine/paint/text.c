#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//text overlay...

const char *ascii_glyph(unsigned char ch) {
    static char glyphs[256][2];
    static int   inited = 0;
    if (!inited) {
        for (int i = 0; i < 256; i++) {
            glyphs[i][0] = (char)i;
            glyphs[i][1] = '\0';
        }
        inited = 1;
    }
    return glyphs[ch];
}

static int utf8_decode(const char **p, uint32_t *cp) {
    const unsigned char *s = (const unsigned char *)*p;
    unsigned char lead = s[0];
    int len = 1;
    uint32_t code = 0;
    if (lead <= 0x7F) {
        code = lead;
    } else if ((lead & 0xE0) == 0xC0) {
        len = 2; code = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        len = 3; code = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        len = 4; code = lead & 0x07;
    } else {
        code = 0xFFFD; len = 1; // invalid leading byte
    }
    for (int i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80) { len = i; code = 0xFFFD; break; } // truncated or invalid
        code = (code << 6) | (s[i] & 0x3F);
    }
    if (code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) code = 0xFFFD;
    *cp = code;
    *p += len;
    return len;
}

static void place_text_ascii(Box *b, Color fg, Color bg) {
    if (!b->is_text) return;
    const char *t = b->label;
    if (!*t) return;
    int cc0 = b->x / 4;
    int rr0 = b->y / 4;
    if (rr0 < 0) rr0 = 0;
    int ncells = (b->w > 0) ? (b->w / 4) : (int)strlen(t);
    int cc = cc0;
    int placed = 0;
    const char *tp = t;
    while (*tp && placed < ncells) {
        if (cc < 0 || cc >= g_cols) break;
        if (rr0 >= g_rows) break;
        uint32_t cp;
        int len = utf8_decode(&tp, &cp);
        Cell *c = &grid[(size_t)rr0 * g_cols + cc];
        c->fg = fg;
        c->bg = bg;
        if (cp < 32 || cp == 0x7F) {
            c->glyph = " ";
        } else if (cp <= 0x7F) {
            c->glyph = ascii_glyph((unsigned char)cp);
        } else {
            memcpy(c->glyph_buf, tp - len, (size_t)len);
            c->glyph_buf[len] = '\0';
            c->glyph = c->glyph_buf;
        }
        cc++;
        placed++;
    }
}

void overlay_text(Box *b, Color fg, Color bg) {
    if (!b->is_text) {
        if (b->has_fg) fg = b->fg;
        if (b->has_bg) bg = b->bg;
        for (int i = 0; i < b->kid_n; i++)
            overlay_text(b->kids[i], fg, bg);
        return;
    }
    place_text_ascii(b, b->has_fg ? b->fg : fg, bg);
}

void draw_rect_border(int x0, int y0, int x1, int y1, Color fg, Color bg) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= g_cols) x1 = g_cols - 1;
    if (y1 >= g_rows) y1 = g_rows - 1;
    if (x0 > x1 || y0 > y1) return;
    for (int x = x0; x <= x1; x++) {
        Cell *c = &grid[(size_t)y0 * g_cols + x];
        c->glyph = "\xe2\x94\x80"; c->fg = fg; c->bg = bg;
        c = &grid[(size_t)y1 * g_cols + x];
        c->glyph = "\xe2\x94\x80"; c->fg = fg; c->bg = bg;
    }
    for (int y = y0; y <= y1; y++) {
        Cell *c = &grid[(size_t)y * g_cols + x0];
        c->glyph = "\xe2\x94\x82"; c->fg = fg; c->bg = bg;
        c = &grid[(size_t)y * g_cols + x1];
        c->glyph = "\xe2\x94\x82"; c->fg = fg; c->bg = bg;
    }
    grid[(size_t)y0 * g_cols + x0].glyph = "\xe2\x94\x8c";
    grid[(size_t)y0 * g_cols + x1].glyph = "\xe2\x94\x90";
    grid[(size_t)y1 * g_cols + x0].glyph = "\xe2\x94\x94";
    grid[(size_t)y1 * g_cols + x1].glyph = "\xe2\x94\x98";
}

void place_alt_text(int x0, int y0, int x1, int y1, const char *text, Color fg, Color bg) {
    if (!text || !*text) text = "IMG";
    int cx = (x0 + x1) / 2;
    int cy = (y0 + y1) / 2;
    int len = strlen(text);
    int start_x = cx - len / 2;
    for (int i = 0; i < len; i++) {
        int x = start_x + i;
        if (x < x0 + 1 || x > x1 - 1) continue;
        if (cy < y0 || cy > y1) continue;
        Cell *c = &grid[(size_t)cy * g_cols + x];
        c->glyph = ascii_glyph((unsigned char)text[i]);
        c->fg = fg;
        c->bg = bg;
    }
}
