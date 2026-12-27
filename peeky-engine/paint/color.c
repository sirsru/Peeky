#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


#include "common/paint.h"

//color parsing

static const struct { const char *name; Color c; } NAMED[] = {
    {"black",   RGB(0,0,0)},   {"silver",   RGB(192,192,192)},
    {"gray",    RGB(128,128,128)}, {"white",  RGB(255,255,255)},
    {"maroon",  RGB(128,0,0)}, {"red",      RGB(255,0,0)},
    {"purple",  RGB(128,0,128)}, {"fuchsia", RGB(255,0,255)},
    {"green",   RGB(0,128,0)}, {"lime",     RGB(0,255,0)},
    {"olive",   RGB(128,128,0)}, {"yellow", RGB(255,255,0)},
    {"navy",    RGB(0,0,128)}, {"blue",     RGB(0,0,255)},
    {"teal",    RGB(0,128,128)}, {"aqua",   RGB(0,255,255)},
    {"orange",  RGB(255,165,0)}, {"pink",   RGB(255,192,203)},
    {"brown",   RGB(165,42,42)}, {"cyan",   RGB(0,255,255)},
    {NULL, 0}
};

static int hexdigit(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

//more color parsing
static int parse_hsl(const char *s, Color *out) {
    const char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, "hsl", 3)) return 0;
    p += 3;
    if (*p == 'a') p++;
    if (*p != '(') return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    float h = strtof(p, (char **)&p);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != ',') return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    float s_val = strtof(p, (char **)&p);
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '%') { p++; }
    if (s_val > 100) s_val = 100;
    s_val /= 100.0f;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != ',') return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    float l = strtof(p, (char **)&p);
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '%') { p++; }
    if (l > 100) l = 100;
    l /= 100.0f;

    float c = (1 - fabsf(2 * l - 1)) * s_val;
    float x = c * (1 - fabsf(fmodf(h / 60.0f, 2) - 1));
    float m = l - c / 2;
    float r1, g1, b1;
    if (h < 60) { r1 = c; g1 = x; b1 = 0; }
    else if (h < 120) { r1 = x; g1 = c; b1 = 0; }
    else if (h < 180) { r1 = 0; g1 = c; b1 = x; }
    else if (h < 240) { r1 = 0; g1 = x; b1 = c; }
    else if (h < 300) { r1 = x; g1 = 0; b1 = c; }
    else { r1 = c; g1 = 0; b1 = x; }
    uint8_t r = (uint8_t)((r1 + m) * 255 + 0.5f);
    uint8_t g = (uint8_t)((g1 + m) * 255 + 0.5f);
    uint8_t b = (uint8_t)((b1 + m) * 255 + 0.5f);
    *out = RGB(r, g, b);
    return 1;
}

//wowie even more colors
static int parse_rgba(const char *s, Color *out) {
    const char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, "rgba(", 5)) return 0;
    p += 5;
    uint8_t v[4] = {0,0,0,255};
    for (int k = 0; k < 4; k++) {
        while (*p == ' ' || *p == ',') p++;
        if (k == 3) {
            float a = strtof(p, (char **)&p);
            if (a < 0) a = 0;
            if (a > 1) a = 1;
            v[3] = (uint8_t)(a * 255 + 0.5f);
        } else {
            int val = atoi(p);
            while (*p >= '0' && *p <= '9') p++;
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '%') { p++; val = val * 255 / 100; }
            if (val > 255) val = 255;
            v[k] = (uint8_t)val;
        }
    }
    *out = RGB(v[0], v[1], v[2]);
    return 1;
}

//More colors!1!
static int parse_color(const char *s, Color *out) {
    while (*s == ' ' || *s == '\t') s++;
    if (s[0] == '#') {
        const char *p = s + 1;
        int n = 0;
        while (hexdigit(p[n]) >= 0) n++;
        if (isalnum((unsigned char)p[n])) return 0;
        if (n == 3 || n == 4) { //rgb and rgba
            *out = RGB(hexdigit(p[0]) * 17, hexdigit(p[1]) * 17, hexdigit(p[2]) * 17);
            return 1;
        }
        if (n == 6 || n == 8) { // #rrggbb and #rrggbbaa
            *out = RGB(hexdigit(p[0]) * 16 + hexdigit(p[1]),
                       hexdigit(p[2]) * 16 + hexdigit(p[3]),
                       hexdigit(p[4]) * 16 + hexdigit(p[5]));
            return 1;
        }
        return 0;
    }
    if (!strncmp(s, "rgb(", 4)) {
        const char *p = s + 4;
        while (*p == ' ' || *p == ',') p++;
        int ok = 1;
        uint8_t v[3] = {0,0,0};
        for (int k = 0; k < 3; k++) {
            while (*p == ' ' || *p == ',') p++;
            if (*p >= '0' && *p <= '9') {
                int val = atoi(p);
                while (*p >= '0' && *p <= '9') p++;
                while (*p == ' ' || *p == '\t') p++;
                if (*p == '%') { p++; if (val > 100) val = 100; val = val * 255 / 100; }
                if (val > 255) val = 255;
                v[k] = (uint8_t)val;
            } else if (*p == '%') {
                int val = atoi(p);
                if (val > 100) val = 100;
                v[k] = (uint8_t)(val * 255 / 100);
                while (*p >= '0' && *p <= '9') p++;
                if (*p == '%') p++;
            } else { ok = 0; break; }
        }
        if (ok) { *out = RGB(v[0], v[1], v[2]); return 1; }
        return 0;
    }
    
    if (!strncmp(s, "rgba(", 5)) return parse_rgba(s, out);
    if (!strncmp(s, "hsl", 3)) return parse_hsl(s, out);
    
    for (int i = 0; NAMED[i].name; i++) {
        size_t n = strlen(NAMED[i].name);
        if (!strncasecmp(s, NAMED[i].name, n) && (s[n] == ' ' || s[n] == '\0' || s[n] == ',' || s[n] == ')')) {
            *out = NAMED[i].c;
            return 1;
        }
    }
    return 0;
}

//colors yet again
int find_color(const char *val, Color *out) {
    if (parse_color(val, out)) return 1;
    //try to find a color
    for (const char *p = val; *p; p++) {
        if (*p == '#' || !strncmp(p, "rgb(", 4) || !strncmp(p, "rgba(", 5) || !strncmp(p, "hsl(", 4)) {
            if (parse_color(p, out)) return 1;
        }
    }
    //try keywords
    for (int i = 0; NAMED[i].name; i++) {
        const char *p = val;
        while ((p = strcasestr(p, NAMED[i].name)) != NULL) {
            size_t n = strlen(NAMED[i].name);
            int ok = 1;
            if (p > val && p[-1] != ' ' && p[-1] != '\t' && p[-1] != '(' && p[-1] != ',' && p[-1] != ')' && p[-1] != ';' && p[-1] != '{' && p[-1] != '}') ok = 0;
            if (p[n] && p[n] != ' ' && p[n] != '\t' && p[n] != '(' && p[n] != ',' && p[n] != ')' && p[n] != ';' && p[n] != '{' && p[n] != '}') ok = 0;
            if (ok) { *out = NAMED[i].c; return 1; }
            p++;
        }
    }
    return 0;
}
