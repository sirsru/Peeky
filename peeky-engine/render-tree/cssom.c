#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/render-tree.h"

//CSSOM

Rule *rules;
int rule_n, rule_cap;

int is_font_prop(const char *prop) {
    return !strncmp(prop, "font", 4);
}

static void strip_important(char *v, int *imp) {
    size_t n = strlen(v);
    while (n && is_ws_ch(v[n - 1]))
        n--;
    v[n] = '\0';
    if (n >= 10 && !strcasecmp(v + n - 10, "!important")) {
        *imp = 1;
        n -= 10;
        while (n && is_ws_ch(v[n - 1]))
            n--;
        v[n] = '\0';
    }
}

void parse_css_level(int depth, int *i) {
    while (*i < line_n) {
        if (lines[*i].depth < depth)
            return;
        if (lines[*i].depth > depth) {
            (*i)++;
            continue;
        }
        const char *c = lines[*i].content;

        if (!strncmp(c, "<rule ", 6)) {
            const char *p = c + 6;
            char *sel = unquote(&p);
            Rule *r = NULL;
            if (sel && *sel) {
                GROW(rules, rule_n, rule_cap);
                r = &rules[rule_n++];
                r->selector = sel;
                r->decls = NULL;
                r->decl_n = r->decl_cap = 0;
                r->compiled.complexes = NULL;
                r->compiled.n = 0;
                compile_selector(sel, &r->compiled);
            } else {
                free(sel);
            }
            (*i)++;

            while (*i < line_n && lines[*i].depth == depth + 1 &&
                   !strncmp(lines[*i].content, "<decl ", 6)) {
                const char *q = lines[*i].content + 6;
                char *prop = unquote(&q);
                if (*q == ' ')
                    q++;
                char *val = unquote(&q);
                int imp = 0;
                if (val)
                    strip_important(val, &imp);
                if (r && prop && val && !is_font_prop(prop)) {
                    GROW(r->decls, r->decl_n, r->decl_cap);
                    r->decls[r->decl_n].prop = prop;
                    r->decls[r->decl_n].value = val;
                    r->decls[r->decl_n].important = imp;
                    r->decl_n++;
                    prop = val = NULL;
                }
                free(prop);
                free(val);
                (*i)++;
            }
            //nested stuff
            parse_css_level(depth + 1, i);

        } else if (!strncmp(c, "<at ", 4)) {
            const char *p = c + 4;
            char *name = unquote(&p);
            (*i)++;
            //skip fonts because... well I cant really render those can I?
            int skip = !name || !strncmp(name, "font", 4) ||
                       !strcmp(name, "page") ||
                       (strlen(name) >= 9 &&
                        !strcmp(name + strlen(name) - 9, "keyframes"));
            free(name);
            if (skip) {
                while (*i < line_n && lines[*i].depth > depth)
                    (*i)++;
            } else {
                parse_css_level(depth + 1, i);
            }
        } else {
            (*i)++;
        }
    }
}
