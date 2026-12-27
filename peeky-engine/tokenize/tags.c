#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tokenize.h"

int is_void(const char *name) {
    static const char *voids[] = {
        "area", "base", "br", "col", "embed", "hr", "img", "input",
        "link", "meta", "param", "source", "track", "wbr", NULL
    };
    for (int i = 0; voids[i]; i++)
        if (!strcmp(name, voids[i])) return 1;
    return 0;
}

//RAWTEXT elements
int is_rawtext(const char *name) {
    return !strcmp(name, "script") || !strcmp(name, "style") ||
           !strcmp(name, "iframe") || !strcmp(name, "noembed") ||
           !strcmp(name, "noscript") || !strcmp(name, "xmp") ||
           !strcmp(name, "plaintext");
}

//RCDATA elements
int is_rcdata(const char *name) {
    return !strcmp(name, "title") || !strcmp(name, "textarea");
}

//what am I even doing atp?
int starts_markup(const char *p) {
    if (p[0] != '<') return 0;
    if (isalpha((unsigned char)p[1])) return 1;
    if (p[1] == '!' || p[1] == '?') return 1;
    if (p[1] == '/' && isalpha((unsigned char)p[2])) return 1;
    return 0;
}
//I should probably start testing it
const char *parse_attrs(const char *p, int emit, int *self_close) {
    *self_close = 0;
    for (;;) {
        while (IS_WS(*p)) p++;
        if (!*p) return NULL;
        if (*p == '>') return p + 1;
        if (*p == '/') {
            p++;
            if (*p == '>') { *self_close = 1; return p + 1; }
            continue;
        }

        const char *ns = p++;
        while (*p && !IS_WS(*p) && *p != '=' && *p != '>' && *p != '/') p++;
        const char *ne = p;
        const char *vs = p;
        size_t vl = 0;

        while (IS_WS(*p)) p++;
        if (*p == '=') {
            p++;
            while (IS_WS(*p)) p++;
            if (*p == '"' || *p == '\'') {
                char q = *p++;
                vs = p;
                while (*p && *p != q) p++;
                if (!*p) return NULL;
                vl = (size_t)(p - vs);
                p++;
            } else {
                vs = p;
                while (*p && !IS_WS(*p) && *p != '>') p++;
                vl = (size_t)(p - vs);
            }
        } else {
            p = ne;
        }

        if (emit) {
            size_t dlen;
            char *dec = decode_entities(vs, vl, &dlen);
            fputs("ATTRIBUTE ", stdout);
            print_lower(ns, (size_t)(ne - ns));
            putchar(' ');
            if (dec) {
                print_escaped(dec, dlen);
                free(dec);
            } else {
                print_escaped(vs, vl);
            }
            putchar('\n');
        }
    }
}

const char *find_close(const char *p, size_t len, const char *name) {
    size_t nl = strlen(name);
    const char *end = p + len;
    for (; p + 2 + nl <= end; p++) {
        if (p[0] == '<' && p[1] == '/' &&
            strncasecmp(p + 2, name, nl) == 0) {
            char c = p[2 + nl];
            if (IS_WS(c) || c == '/' || c == '>') return p;
        }
    }
    return NULL;
}
