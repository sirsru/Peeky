#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//fwamebuffew

Color *fb; //width * height, row major
int fb_w, fb_h;

void fb_init(int w, int h) {
    fb_w = w; fb_h = h;
    fb = xmalloc((size_t)fb_w * fb_h * sizeof *fb);
    for (int i = 0; (size_t)i < (size_t)fb_w * fb_h; i++)
        fb[i] = BG_DEFAULT;
}

void fb_fill_rect(Color c, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > fb_w) w = fb_w - x;
    if (y + h > fb_h) h = fb_h - y;
    if (w <= 0 || h <= 0) return;
    for (int yy = y; yy < y + h; yy++) {
        Color *row = fb + (size_t)yy * fb_w + x;
        for (int xx = 0; xx < w; xx++) row[xx] = c;
    }
}

static Color fb_sample(int x, int y) {
    if (x < 0) x = 0;
    if (x >= fb_w) x = fb_w - 1;
    if (y < 0) y = 0;
    if (y >= fb_h) y = fb_h - 1;
    return fb[(size_t)y * fb_w + x];
}

//Nearest neighbor strikes again
Color down2(int sx, int sy) {
    return fb_sample(sx*2, sy*2);
}
