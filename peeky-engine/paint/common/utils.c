#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "paint.h"

//Utils

static void die(const char *msg) {
    fputs(msg, stderr);
    putc('\n', stderr);
    exit(1);
}

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) die("out of memory");
    return p;
}

void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) die("out of memory");
    return q;
}

char *xstrdup(const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char *p = xmalloc(n);
    memcpy(p, s, n);
    return p;
}

//Glyphs to render images with

const char *const BLOCKS[16] = {
    " ", "\xe2\x96\x97", "\xe2\x96\x96", "\xe2\x96\x84",
    "\xe2\x96\x9d", "\xe2\x96\x90", "\xe2\x96\x9e", "\xe2\x96\x9f",
    "\xe2\x96\x98", "\xe2\x96\x9a", "\xe2\x96\x8c", "\xe2\x96\x99",
    "\xe2\x96\x80", "\xe2\x96\x9c", "\xe2\x96\x9b", "\xe2\x96\x88",
};

int luma(Color c) {
    return (int)(0.299 * COLOR_R(c) + 0.587 * COLOR_G(c) + 0.114 * COLOR_B(c));
}
