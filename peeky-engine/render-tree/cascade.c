#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/render-tree.h"

//cascade

typedef struct {
    int important, spec, order;
    char *prop, *val;
} Cand;

static Cand *cands;
static int cand_n, cand_cap;

static void add_cand(int important, int spec, int order, const char *prop,
                     const char *val) {
    if (is_font_prop(prop))
        return;
    GROW(cands, cand_n, cand_cap);
    cands[cand_n].important = important;
    cands[cand_n].spec = spec;
    cands[cand_n].order = order;
    cands[cand_n].prop = xstrdup(prop);
    cands[cand_n].val = xstrdup(val);
    cand_n++;
}

static int cand_cmp(const void *a, const void *b) {
    const Cand *x = a, *y = b;
    if (x->important != y->important)
        return x->important - y->important;
    if (x->spec != y->spec)
        return x->spec - y->spec;
    return x->order - y->order;
}

//expand shorthand

static void expand_margin(const char *val) {
    float v[4] = {0,0,0,0};
    int n = 0;
    const char *p = val;
    while (*p && n < 4) {
        while (*p == ' ') p++;
        if (!*p) break;
        char *end;
        v[n++] = strtof(p, &end);
        if (end == p) break;
        p = end;
        while (*p && !isspace((unsigned char)*p)) p++;
    }
    if (n == 1) { v[1] = v[2] = v[3] = v[0]; }
    else if (n == 2) { v[2] = v[0]; v[3] = v[1]; }
    else if (n == 3) { v[3] = v[1]; }
    const char *sides[] = {"margin-top", "margin-right", "margin-bottom", "margin-left"};
    for (int i = 0; i < 4; i++) {
        char buf[32];
        snprintf(buf, sizeof buf, "%gpx", v[i]);
        add_cand(0, 0, 0, sides[i], buf);
    }
}

static void expand_padding(const char *val) {
    float v[4] = {0,0,0,0};
    int n = 0;
    const char *p = val;
    while (*p && n < 4) {
        while (*p == ' ') p++;
        if (!*p) break;
        char *end;
        v[n++] = strtof(p, &end);
        if (end == p) break;
        p = end;
        while (*p && !isspace((unsigned char)*p)) p++;
    }
    if (n == 1) { v[1] = v[2] = v[3] = v[0]; }
    else if (n == 2) { v[2] = v[0]; v[3] = v[1]; }
    else if (n == 3) { v[3] = v[1]; }
    const char *sides[] = {"padding-top", "padding-right", "padding-bottom", "padding-left"};
    for (int i = 0; i < 4; i++) {
        char buf[32];
        snprintf(buf, sizeof buf, "%gpx", v[i]);
        add_cand(0, 0, 0, sides[i], buf);
    }
}

static void expand_border(const char *val) {
    const char *p = val;
    while (*p == ' ') p++;
    if (isdigit((unsigned char)*p) || *p == '.') {
        char *end;
        float w = strtof(p, &end);
        if (end != p) {
            char buf[32];
            snprintf(buf, sizeof buf, "%gpx", w);
            add_cand(0, 0, 0, "border-width", buf);
            p = end;
            while (*p && !isspace((unsigned char)*p)) p++;
        }
    } else if (*p == '0') {
        add_cand(0, 0, 0, "border-width", "0px");
        p++;
    }
    while (*p == ' ') p++;
    //check style
    if (!strncmp(p, "solid", 5) || !strncmp(p, "dashed", 6) ||
        !strncmp(p, "dotted", 6) || !strncmp(p, "double", 6) ||
        !strncmp(p, "none", 4) || !strncmp(p, "hidden", 6) ||
        !strncmp(p, "outset", 6) || !strncmp(p, "inset", 5) ||
        !strncmp(p, "groove", 6) || !strncmp(p, "ridge", 5)) {
        size_t slen = strcspn(p, " ");
        char *style = xstrndup(p, slen);
        add_cand(0, 0, 0, "border-style", style);
        free(style);
        p += slen;
    }
    while (*p == ' ') p++;
    //check COLOR
    if (*p) {
        add_cand(0, 0, 0, "border-color", p);
    }
}

static void expand_background(const char *val) {
    if (strstr(val, "url(")) {
        const char *url = strstr(val, "url(");
        url += 4;
        while (*url == ' ') url++;
        if (*url == '"' || *url == '\'') url++;
        const char *end = url;
        while (*end && *end != ')' && *end != '"' && *end != '\'') end++;
        char *img = xstrndup(url, (size_t)(end - url));
        add_cand(0, 0, 0, "background-image", img);
        free(img);
    } else {
        add_cand(0, 0, 0, "background-color", val);
    }
}

static int is_number_tok(const char *t) {
    char *end;
    strtof(t, &end);
    return end != t && *end == '\0';
}

static void expand_flex(const char *val) {
    char *v = xstrdup(val);
    const char *tok[3] = {NULL, NULL, NULL};
    int n = 0;
    for (char *p = strtok(v, " \t"); p && n < 3; p = strtok(NULL, " \t"))
        tok[n++] = p;

    const char *grow = "1", *shrink = "1", *basis = "auto";
    if (n == 1 && !strcmp(tok[0], "none")) {
        grow = "0"; shrink = "0";
    } else if (n == 1 && (!strcmp(tok[0], "initial") || !strcmp(tok[0], "unset"))) {
        grow = "0";
    } else if (n == 1 && !strcmp(tok[0], "auto")) {
    } else {
        int nums = 0;
        basis = (n == 1 && is_number_tok(tok[0])) ||
                (n == 2 && is_number_tok(tok[0]) && is_number_tok(tok[1])) ? "0%" : "0px";
        for (int i = 0; i < n; i++) {
            if (is_number_tok(tok[i])) {
                if (nums == 0) grow = tok[i];
                else if (nums == 1) shrink = tok[i];
                else basis = "0px";
                nums++;
            } else {
                basis = tok[i];
            }
        }
    }
    add_cand(0, 0, 0, "flex-grow", grow);
    add_cand(0, 0, 0, "flex-shrink", shrink);
    add_cand(0, 0, 0, "flex-basis", basis);
    free(v);
}

static void expand_shorthand(const char *prop, const char *val) {
    if (!strcmp(prop, "margin")) expand_margin(val);
    else if (!strcmp(prop, "padding")) expand_padding(val);
    else if (!strcmp(prop, "border")) expand_border(val);
    else if (!strcmp(prop, "background")) expand_background(val);
    else if (!strcmp(prop, "flex")) expand_flex(val);
    else if (!strcmp(prop, "border-top")) expand_border(val);
    else if (!strcmp(prop, "border-right")) expand_border(val);
    else if (!strcmp(prop, "border-bottom")) expand_border(val);
    else if (!strcmp(prop, "border-left")) expand_border(val);
}

static void collect_ua(DomNode *e) {
    const char *v;
    if (!strcmp(e->name, "center"))
        add_cand(0, -2, -2, "text-align", "center");
    if ((v = attr_get(e, "align")) && (!strcasecmp(v, "center") || !strcasecmp(v, "right")))
        add_cand(0, -1, -1, "text-align", v);
    if (!strcmp(e->name, "body")) {
        add_cand(0, -4, -4, "margin", "8px");
    }
    if (!strcmp(e->name, "h1")) {
        add_cand(0, -4, -4, "font-size", "2em");
        add_cand(0, -4, -4, "margin", "0.67em 0");
    }
    if (!strcmp(e->name, "h2")) {
        add_cand(0, -4, -4, "font-size", "1.5em");
        add_cand(0, -4, -4, "margin", "0.83em 0");
    }
    if (!strcmp(e->name, "h3")) {
        add_cand(0, -4, -4, "font-size", "1.17em");
        add_cand(0, -4, -4, "margin", "1em 0");
    }
    if (!strcmp(e->name, "h4")) {
        add_cand(0, -4, -4, "font-size", "1em");
        add_cand(0, -4, -4, "margin", "1.33em 0");
    }
    if (!strcmp(e->name, "h5")) {
        add_cand(0, -4, -4, "font-size", "0.83em");
        add_cand(0, -4, -4, "margin", "1.67em 0");
    }
    if (!strcmp(e->name, "h6")) {
        add_cand(0, -4, -4, "font-size", "0.67em");
        add_cand(0, -4, -4, "margin", "2.33em 0");
    }
    if (!strcmp(e->name, "ul") || !strcmp(e->name, "ol")) {
        add_cand(0, -4, -4, "padding-left", "40px");
    }
    if (!strcmp(e->name, "li")) {
        add_cand(0, -4, -4, "display", "list-item");
    }
    if (!strcmp(e->name, "a")) {
        add_cand(0, -4, -4, "color", "blue");
        add_cand(0, -4, -4, "text-decoration", "underline");
    }
    if (!strcmp(e->name, "a:visited")) {
        add_cand(0, -4, -4, "color", "purple");
    }
    if (!strcmp(e->name, "input")) {
        add_cand(0, -4, -4, "border", "1px solid");
        add_cand(0, -4, -4, "padding", "1px");
    }
    if (!strcmp(e->name, "table")) {
        add_cand(0, -4, -4, "border-collapse", "collapse");
    }
    if (!strcmp(e->name, "td") || !strcmp(e->name, "th")) {
        add_cand(0, -4, -4, "border", "1px solid");
        add_cand(0, -4, -4, "padding", "1px");
    }
    if (!strcmp(e->name, "blockquote")) {
        add_cand(0, -4, -4, "margin-left", "40px");
        add_cand(0, -4, -4, "margin-right", "40px");
        add_cand(0, -4, -4, "border-left", "3px solid");
        add_cand(0, -4, -4, "padding-left", "10px");
    }
    if (!strcmp(e->name, "pre")) {
        add_cand(0, -4, -4, "white-space", "pre");
    }
    if (!strcmp(e->name, "hr")) {
        add_cand(0, -4, -4, "border-top", "1px solid");
    }
    if (!strcmp(e->name, "nav") || !strcmp(e->name, "header") ||
        !strcmp(e->name, "footer") || !strcmp(e->name, "section") ||
        !strcmp(e->name, "article") || !strcmp(e->name, "main") ||
        !strcmp(e->name, "aside") || !strcmp(e->name, "figure") ||
        !strcmp(e->name, "figcaption") || !strcmp(e->name, "details") ||
        !strcmp(e->name, "summary") || !strcmp(e->name, "dialog")) {
        add_cand(0, -4, -4, "display", "block");
    }
}

static void collect_presentational(DomNode *e) {
    const char *v;
    if ((v = attr_get(e, "bgcolor")))
        add_cand(0, -1, -1, "background-color", v);
    if (!strcmp(e->name, "font") && (v = attr_get(e, "color")))
        add_cand(0, -1, -1, "color", v);
    if (!strcmp(e->name, "body") && (v = attr_get(e, "text")))
        add_cand(0, -1, -1, "color", v);
    if (!strcmp(e->name, "hr") && (v = attr_get(e, "color")))
        add_cand(0, -1, -1, "background-color", v);
    if (!strcmp(e->name, "img")) {
        char b[48];
        if ((v = attr_get(e, "width")) && !strchr(v, '%')) {
            snprintf(b, sizeof b, "%spx", v); add_cand(0, -1, -1, "width", b);
        }
        if ((v = attr_get(e, "height")) && !strchr(v, '%')) {
            snprintf(b, sizeof b, "%spx", v); add_cand(0, -1, -1, "height", b);
        }
        if ((v = attr_get(e, "src"))) {
            add_cand(0, -1, -1, "image-src", v);
        }
    }
    if (!strcmp(e->name, "frame")) {
        if ((v = attr_get(e, "src")))
            add_cand(0, -1, -1, "image-src", v);
    }
}

static void collect_inline(DomNode *e) {
    const char *s = attr_get(e, "style");
    if (!s) return;
    char *buf = xstrdup(s);
    char *p = buf;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (!*p) break;
        char *decl_start = p;
        while (*p && *p != ';') p++;
        int decl_len = (int)(p - decl_start);
        if (*p == ';') p++;
        char *colon = NULL;
        for (int i = 0; i < decl_len; i++) {
            if (decl_start[i] == ':') { colon = decl_start + i; break; }
        }
        if (!colon) continue;
        int prop_len = (int)(colon - decl_start);
        char *prop = xstrndup(decl_start, (size_t)prop_len);
        char *val = xstrndup(colon + 1, (size_t)(decl_len - prop_len - 1));
        char *pe = prop + prop_len - 1;
        while (pe >= prop && (isspace((unsigned char)*pe) || *pe == ' ')) *pe-- = '\0';
        char *vs = val;
        while (*vs == ' ' || *vs == '\t') vs++;
        char *ve = vs + strlen(vs) - 1;
        while (ve > vs && (*ve == ' ' || *ve == '\t' || *ve == '\r' || *ve == '\n')) *ve-- = '\0';
        int important = 0;
        size_t vlen = strlen(vs);
        if (vlen > 9 && !strcmp(vs + vlen - 9, "!important")) {
            important = 1;
            vs[vlen - 9] = '\0';
            ve = vs + strlen(vs) - 1;
            while (ve > vs && (*ve == ' ' || *ve == '\t')) *ve-- = '\0';
        }
        if (!strcmp(prop, "margin") || !strcmp(prop, "padding") ||
            !strcmp(prop, "border") || !strcmp(prop, "background") ||
            !strcmp(prop, "flex") ||
            !strcmp(prop, "border-top") || !strcmp(prop, "border-right") ||
            !strcmp(prop, "border-bottom") || !strcmp(prop, "border-left")) {
            expand_shorthand(prop, vs);
        } else {
            add_cand(important, 1000, 0, prop, vs);
        }
        free(prop);
        free(val);
    }
    free(buf);
}

static void collect_cands(DomNode *e) {
    collect_ua(e);
    collect_presentational(e);
    for (int i = 0; i < rule_n; i++) {
        Rule *r = &rules[i];
        int best = -1;
        for (int c = 0; c < r->compiled.n; c++) {
            if (match_complex_compiled(&r->compiled.complexes[c], e)) {
                int s = r->compiled.complexes[c].spec;
                if (s > best)
                    best = s;
            }
        }
        if (best < 0)
            continue;
        for (int k = 0; k < r->decl_n; k++) {
            const char *prop = r->decls[k].prop;
            const char *val = r->decls[k].value;
            if (!strcmp(prop, "margin") || !strcmp(prop, "padding") ||
                !strcmp(prop, "border") || !strcmp(prop, "background") ||
                !strcmp(prop, "flex") ||
                !strcmp(prop, "border-top") || !strcmp(prop, "border-right") ||
                !strcmp(prop, "border-bottom") || !strcmp(prop, "border-left")) {
                expand_shorthand(prop, val);
            } else {
                add_cand(r->decls[k].important, best, i, prop, val);
            }
        }
    }
    collect_inline(e);
}


static void pair_free(Pair *p) {
    if (!p->borrowed) {
        free(p->prop);
        free(p->val);
    }
}

static void pair_set_owned(Pair *p, char *owned_val) {
    if (p->borrowed)
        p->prop = xstrdup(p->prop);
    else
        free(p->val);
    p->val = owned_val;
    p->borrowed = 0;
}

static void map_append(Map *m, const char *prop, const char *val, int borrowed) {
    GROW(m->p, m->n, m->cap);
    m->p[m->n++] = (Pair){
        borrowed ? (char *)prop : xstrdup(prop),
        borrowed ? (char *)val : xstrdup(val),
        borrowed,
    };
}

static void map_set(Map *m, const char *prop, const char *val) {
    for (int i = 0; i < m->n; i++)
        if (!strcmp(m->p[i].prop, prop)) {
            pair_set_owned(&m->p[i], xstrdup(val));
            return;
        }
    map_append(m, prop, val, 0);
}

const char *map_get(Map *m, const char *prop) {
    for (int i = 0; i < m->n; i++)
        if (!strcmp(m->p[i].prop, prop))
            return m->p[i].val;
    return NULL;
}

void map_free(Map *m) {
    for (int i = 0; i < m->n; i++)
        pair_free(&m->p[i]);
    free(m->p);
}

int is_custom_prop(const char *prop) {
    return prop[0] == '-' && prop[1] == '-';
}

static int is_inherited(const char *prop);

static char *substitute_vars(const char *src, Map *cm, int depth) {
    if (depth > 8)
        return NULL; //I aint doing more than that vro
    size_t cap = strlen(src) * 2 + 16;
    char *out = xcalloc(1, cap);
    size_t w = 0;
    const char *p = src;
    while (*p) {
        if (!strncmp(p, "var(", 4)) {
            const char *start = p + 4;
            int d = 1;
            const char *q = start;
            while (*q && d > 0) {
                if (*q == '(') d++;
                else if (*q == ')') d--;
                q++;
            }
            if (d != 0) {
                if (w + 4 >= cap) { cap *= 2; out = xrealloc(out, cap); }
                memcpy(out + w, "var(", 4); w += 4;
                p += 4;
                continue;
            }
            size_t inner_len = (size_t)((q - 1) - start);
            char *inner = xstrndup(start, inner_len);
            char *name = inner;
            char *fallback = NULL;
            int pd = 0;
            for (char *c = inner; *c; c++) {
                if (*c == '(' || *c == '[') pd++;
                else if (*c == ')' || *c == ']') pd--;
                else if (*c == ',' && pd == 0) {
                    *c = '\0';
                    fallback = c + 1;
                    break;
                }
            }
            while (*name == ' ' || *name == '\t') name++;
            char *ne = name + strlen(name);
            while (ne > name && (ne[-1] == ' ' || ne[-1] == '\t' || ne[-1] == ','))
                *--ne = '\0';
            if (fallback)
                while (*fallback == ' ' || *fallback == '\t') fallback++;
            const char *repl = NULL;
            if (name[0] == '-' && name[1] == '-')
                repl = map_get(cm, name);
            char *final_repl = NULL;
            int ok = 0;
            if (repl) {
                final_repl = substitute_vars(repl, cm, depth + 1);
                ok = final_repl != NULL;
            } else if (fallback && *fallback) {
                final_repl = substitute_vars(fallback, cm, depth + 1);
                ok = final_repl != NULL;
            }
            free(inner);
            if (!ok) { free(out); return NULL; }
            size_t rl = strlen(final_repl);
            if (w + rl + 1 >= cap) { cap = (w + rl + 1) * 2; out = xrealloc(out, cap); }
            memcpy(out + w, final_repl, rl); w += rl;
            free(final_repl);
            p = q;
        } else {
            if (w + 1 >= cap) { cap *= 2; out = xrealloc(out, cap); }
            out[w++] = *p++;
        }
    }
    out[w] = '\0';
    return out;
}

static void substitute_map(Map *out, Map *parent) {
    for (int i = 0; i < out->n; i++) {
        const char *prop = out->p[i].prop;
        if (is_custom_prop(prop))
            continue; //custom props stay raw
        if (!strstr(out->p[i].val, "var("))
            continue; //nothing to substitute; borrowed stays borrowed
        char *sub = substitute_vars(out->p[i].val, out, 0);
        const char *inh = NULL;
        if (!sub && is_inherited(prop) && parent)
            inh = map_get(parent, prop);
        if (sub || inh) {
            pair_set_owned(&out->p[i], sub ? sub : xstrdup(inh));
            continue;
        }
        pair_free(&out->p[i]);
        memmove(&out->p[i], &out->p[i + 1], sizeof(Pair) * (size_t)(out->n - i - 1));
        out->n--;
        i--;
    }
}

static const char *INHERITED[] = {
    "color",          "direction",     "visibility",    "white-space",
    "text-align",     "text-indent",   "text-transform", "letter-spacing",
    "word-spacing",   "line-height",   "list-style-type", "list-style-position",
    "list-style-image", "cursor",      "tab-size",      "hyphens",
    "quotes",         "text-size-adjust", NULL};

static int is_inherited(const char *prop) {
    if (is_custom_prop(prop))
        return 1; //custom properties inherit down the tree
    for (int i = 0; INHERITED[i]; i++)
        if (!strcmp(INHERITED[i], prop))
            return 1;
    return 0;
}

void compute_style(DomNode *e, Map *parent, Map *out) {
    if (parent) {
        if (parent->n > out->cap) {
            out->cap = parent->n + 16;
            out->p = xrealloc(out->p, (size_t)out->cap * sizeof *out->p);
        }
        for (int i = 0; i < parent->n; i++) {
            const char *prop = parent->p[i].prop;
            if (is_inherited(prop))
                map_append(out, prop, parent->p[i].val, 1);
        }
    }
    const char *bgcolor = attr_get(e, "bgcolor");
    if (bgcolor) map_set(out, "background-color", bgcolor);
    const char *color = attr_get(e, "color");
    if (color) map_set(out, "color", color);
    const char *background = attr_get(e, "background");
    if (background) map_set(out, "background-image", background);
    const char *width = attr_get(e, "width");
    if (width) map_set(out, "width", width);
    const char *height = attr_get(e, "height");
    if (height) map_set(out, "height", height);
    const char *cols = attr_get(e, "cols");
    if (cols) map_set(out, "cols", cols);
    const char *rows = attr_get(e, "rows");
    if (rows) map_set(out, "rows", rows);
    const char *align = attr_get(e, "align");
    if (align) map_set(out, "text-align", align);
    const char *valign = attr_get(e, "valign");
    if (valign) map_set(out, "vertical-align", valign);
    const char *border = attr_get(e, "border");
    if (border) map_set(out, "border-width", border);
    const char *cellpadding = attr_get(e, "cellpadding");
    if (cellpadding) map_set(out, "padding", cellpadding);
    const char *cellspacing = attr_get(e, "cellspacing");
    if (cellspacing) map_set(out, "border-spacing", cellspacing);
    cand_n = 0;
    collect_cands(e);
    if (cand_n > 1)
        qsort(cands, (size_t)cand_n, sizeof *cands, cand_cmp);
    for (int i = 0; i < cand_n; i++) {
        map_set(out, cands[i].prop, cands[i].val);
        free(cands[i].prop);
        free(cands[i].val);
    }
    substitute_map(out, parent);
}
