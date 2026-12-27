#include <stdio.h>
#include <stdlib.h>

#include "common/common.h"

size_t g_buf_len;  //Might have NULs

char *read_all(void) {
    size_t cap = 65536, n = 0;
    char *buf = malloc(cap + 1);
    if (!buf) return NULL;
    for (;;) {
        size_t r = fread(buf + n, 1, cap - n, stdin);
        n += r;
        if (n < cap) break;
        cap *= 2;
        char *nb = realloc(buf, cap + 1);
        if (!nb) { free(buf); return NULL; }
        buf = nb;
    }
    g_buf_len = n;
    buf[n] = '\0';
    return buf;
}
