#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tree.h"

//Utils

static void die_oom(void) {
    fprintf(stderr, "out of memory\n");
    exit(1);
}

void *xcalloc(size_t n, size_t size) {
    void *p = calloc(n, size);
    if (!p) die_oom();
    return p;
}

void *xrealloc(void *old, size_t size) {
    void *p = realloc(old, size);
    if (!p) die_oom();
    return p;
}

char *xstrndup(const char *s, size_t n) {
    char *p = xcalloc(1, n + 1);
    memcpy(p, s, n);
    return p;
}

char *xstrdup(const char *s) {
    return xstrndup(s, strlen(s));
}

int is_ws(int c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r';
}

int name_in(const char *s, const char *const *list) {
    for (; *list; list++)
        if (!strcmp(*list, s)) return 1;
    return 0;
}

int starts_ci(const char *s, const char *prefix) {
    return !strncasecmp(s, prefix, strlen(prefix));
}
