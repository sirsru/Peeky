#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tokenize.h"

//utf8 ;-;
static size_t utf8(uint32_t cp, char *buf) {
    if (cp <= 0x7F)      { buf[0] = (char)cp; return 1; }
    if (cp <= 0x7FF)     { buf[0] = 0xC0 | (cp >> 6);  buf[1] = 0x80 | (cp & 0x3F); return 2; }
    if (cp <= 0xFFFF)    { buf[0] = 0xE0 | (cp >> 12); buf[1] = 0x80 | ((cp >> 6) & 0x3F); buf[2] = 0x80 | (cp & 0x3F); return 3; }
    buf[0] = 0xF0 | (cp >> 18); buf[1] = 0x80 | ((cp >> 12) & 0x3F);
    buf[2] = 0x80 | ((cp >> 6) & 0x3F); buf[3] = 0x80 | (cp & 0x3F);
    return 4;
}

char *decode_entities(const char *s, size_t n, size_t *outlen) {
    char *out = malloc(n * 3 + 1);
    if (!out) return NULL;
    size_t w = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '&') {
            const char *ent = s + i;
            const char *semi = memchr(ent, ';', n - i);
            size_t elen = semi ? (size_t)(semi - ent) : 0;
            if (elen > 2 && elen <= 32) {
                uint32_t cp = 0;
                int found = 0;
                if (!strncmp(ent, "&amp;", 5))    { cp = '&';  found = 1; }
                else if (!strncmp(ent, "&lt;", 4))   { cp = '<';  found = 1; }
                else if (!strncmp(ent, "&gt;", 4))   { cp = '>';  found = 1; }
                else if (!strncmp(ent, "&quot;", 6)) { cp = '"';  found = 1; }
                else if (!strncmp(ent, "&#39;", 5))  { cp = '\''; found = 1; }
                else if (!strncmp(ent, "&apos;", 6)) { cp = '\''; found = 1; }
                else if (!strncmp(ent, "&nbsp;", 6)) { cp = 0xA0; found = 1; }
                else if (!strncmp(ent, "&copy;", 6)) { cp = 0xA9; found = 1; }
                else if (!strncmp(ent, "&reg;", 5))  { cp = 0xAE; found = 1; }
                else if (!strncmp(ent, "&times;", 7)) { cp = 0xD7; found = 1; }
                else if (!strncmp(ent, "&divide;", 8)) { cp = 0xF7; found = 1; }
                else {
                    if (ent[1] == '#' && elen > 2) {
                        const char *num = ent + 2;
                        if (num[0] == 'x' || num[0] == 'X') {
                            for (size_t k = 1; k < elen - 1; k++) {
                                int d = (num[k] >= '0' && num[k] <= '9') ? num[k] - '0' :
                                        (num[k] >= 'a' && num[k] <= 'f') ? num[k] - 'a' + 10 :
                                        (num[k] >= 'A' && num[k] <= 'F') ? num[k] - 'A' + 10 : -1;
                                if (d < 0) break;
                                cp = (cp << 4) | (uint32_t)d;
                                if (++found == (int)(elen - 2)) { found = 1; break; }
                            }
                            if (found) found = 1;
                        } else {
                            cp = 0; found = 0;
                            for (size_t k = 0; k < elen - 1; k++) {
                                int d = (num[k] >= '0' && num[k] <= '9') ? num[k] - '0' : -1;
                                if (d < 0) break;
                                cp = cp * 10 + (uint32_t)d;
                                found = 1;
                            }
                        }
                    }
                }
                if (found && cp > 0 && cp != 0xFFFD) {
                    if (cp >= 0xD800 && cp <= 0xDFFF) { cp = 0xFFFD; }
                    if (cp > 0x10FFFF) { cp = 0xFFFD; }
                    char tmp[4];
                    size_t clen = utf8(cp, tmp);
                    memcpy(out + w, tmp, clen);
                    w += clen;
                    i += elen;
                    continue;
                }
            }
        }
        out[w++] = s[i];
    }
    out[w] = '\0';
    if (outlen) *outlen = w;
    return out;
}

void print_lower(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) putchar(tolower((unsigned char)s[i]));
}

void print_escaped(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        switch (s[i]) {
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\\': fputs("\\\\", stdout); break;
            default:   putchar(s[i]);
        }
    }
}
