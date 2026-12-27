#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/render-tree.h"

//selector matching

static const char *sel_name_end(const char *p, const char *end) {
    while (p < end && *p != '.' && *p != '#' && *p != '[' && *p != ':' &&
           *p != ' ')
        p++;
    return p;
}

static int tag_matches_len(DomNode *e, const char *s, size_t len) {
    return e->name_len == len && !strncasecmp(s, e->name, len);
}

static int id_matches_len(DomNode *e, const char *s, size_t len) {
    return e->id_val && e->id_len == len && !memcmp(s, e->id_val, len);
}

static int class_has_len(DomNode *e, const char *cl, size_t n) {
    const char *v = e->class_val;
    if (!v)
        return 0;
    const char *p = v;
    while (*p) {
        while (*p == ' ')
            p++;
        const char *st = p;
        while (*p && *p != ' ')
            p++;
        if ((size_t)(p - st) == n && !strncmp(st, cl, n))
            return 1;
    }
    return 0;
}

static const char *attr_get_len(DomNode *e, const char *name, size_t len) {
    for (int i = 0; i < e->attr_n; i++)
        if (strlen(e->anames[i]) == len && !strncmp(e->anames[i], name, len))
            return e->avalues[i];
    return NULL;
}

static int is_first_child(DomNode *e) {
    DomNode *parent = e->parent;
    if (!parent) return 0;
    for (int i = 0; i < parent->kid_n; i++) {
        if (parent->kids[i] == e)
            return i == 0;
    }
    return 0;
}

static int is_empty(DomNode *e) {
    return e->kid_n == 0;
}

static int pseudo_match_len(DomNode *e, const char *pseudo, size_t len,
                            int is_element);

static int match_compound_len(const char *s, size_t len, DomNode *e) {
    if (e->type != D_ELEMENT)
        return 0;
    const char *p = s;
    const char *end = s + len;
    int matched = 0;
    while (p < end) {
        while (p < end && *p == ' ')
            p++;
        if (p >= end)
            break;
        if (*p == '*') {
            p++;
            matched = 1;
        } else if (*p == '.') {
            p++;
            const char *st = p;
            p = sel_name_end(p, end);
            if (!class_has_len(e, st, (size_t)(p - st)))
                return 0;
            matched = 1;
        } else if (*p == '#') {
            p++;
            const char *st = p;
            p = sel_name_end(p, end);
            if (!id_matches_len(e, st, (size_t)(p - st)))
                return 0;
            matched = 1;
        } else if (*p == ':') {
            p++;
            int is_element = 0;
            if (p < end && *p == ':') {
                p++;
                is_element = 1;
            }
            const char *st = p;
            p = sel_name_end(p, end);
            size_t plen = (size_t)(p - st);
            if (plen > 0) {
                if (pseudo_match_len(e, st, plen, is_element))
                    matched = 1;
                else if (!is_element)
                    return 0;
            } else {
                if (!is_element)
                    return 0;
            }
        } else if (*p == '[') {
            p++;
            const char *ast = p;
            while (p < end && *p != ']' && *p != '=' && *p != '~' && *p != '|' &&
                   *p != '^' && *p != '$' && *p != '*')
                p++;
            const char *have = attr_get_len(e, ast, (size_t)(p - ast));
            int ok = 0;
            if (have) {
                if (p < end && *p == '=') {
                    p++;
                    const char *vst = p;
                    while (p < end && *p != ']')
                        p++;
                    size_t wn = (size_t)(p - vst);
                    char *want = xstrndup(vst, wn);
                    if (wn >= 2 && want[0] == '"' && want[wn - 1] == '"') {
                        want[wn - 1] = '\0';
                        memmove(want, want + 1, wn - 2);
                        want[wn - 2] = '\0';
                        wn -= 2;
                    }
                    ok = strlen(have) == wn && !memcmp(want, have, wn);
                    free(want);
                } else {
                    ok = 1;
                }
            }
            if (p < end && *p == ']')
                p++;
            if (!ok)
                return 0;
            matched = 1;
        } else if (isalpha((unsigned char)*p)) {
            const char *st = p;
            p = sel_name_end(p, end);
            if (!tag_matches_len(e, st, (size_t)(p - st)))
                return 0;
            matched = 1;
        } else {
            p++; //no idea what the fuck this would be
        }
    }
    return matched;
}

static int pseudo_match_len(DomNode *e, const char *pseudo, size_t len,
                            int is_element) {
    if (!e || e->type != D_ELEMENT)
        return 0;
    if (is_element)
        return 0;
    if (len == 11 && !memcmp(pseudo, "first-child", 11))
        return is_first_child(e);
    if (len == 5 && !memcmp(pseudo, "empty", 5))
        return is_empty(e);
    if (len == 4 && !memcmp(pseudo, "root", 4))
        return e->parent && e->parent->type == D_DOCUMENT;
    return 0;
}

int match_complex_compiled(SelComplex *cx, DomNode *e) {
    if (!cx->n)
        return 0;
    if (cx->req_tag.s && !tag_matches_len(e, cx->req_tag.s, cx->req_tag.len))
        return 0;
    if (cx->req_id.s && !id_matches_len(e, cx->req_id.s, cx->req_id.len))
        return 0;
    if (cx->req_class.s &&
        !class_has_len(e, cx->req_class.s, cx->req_class.len))
        return 0;
    if (!match_compound_len(cx->parts[cx->n - 1].comp, cx->parts[cx->n - 1].len, e))
        return 0;
    int pi = cx->n - 2;
    DomNode *cur = e;
    while (pi >= 0 && cur) {
        if (cx->parts[pi + 1].child) {
            cur = cur->parent;
            if (!cur ||
                !match_compound_len(cx->parts[pi].comp, cx->parts[pi].len, cur))
                return 0;
        } else {
            DomNode *a = cur->parent;
            while (a &&
                   !match_compound_len(cx->parts[pi].comp, cx->parts[pi].len, a))
                a = a->parent;
            if (!a)
                return 0;
            cur = a;
        }
        pi--;
    }
    return pi < 0;
}

void compile_selector(char *selector, CompiledSelector *out) {
    out->complexes = NULL;
    out->n = 0;
    int cap = 0;
    const char *p = selector;
    while (*p) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        const char *ss = p;
        int depth = 0;
        while (*p && (*p != ',' || depth > 0)) {
            if (*p == '[')
                depth++;
            else if (*p == ']' && depth)
                depth--;
            p++;
        }
        const char *qend = ss + (p - ss);
        SelPart *parts = NULL;
        int np = 0, pcap = 0;
        int child = 0;
        const char *q = ss;
        while (q < qend) {
            while (q < qend && *q == ' ')
                q++;
            if (q >= qend)
                break;
            if (*q == '>') {
                child = 1;
                q++;
                continue;
            }
            const char *st = q;
            while (q < qend && *q != ' ' && *q != '>')
                q++;
            GROW(parts, np, pcap);
            parts[np].comp = st;
            parts[np].len = (size_t)(q - st);
            parts[np].child = child;
            child = 0;
            np++;
        }
        int spec = 0;
        for (int i = 0; i < np; i++) {
            const char *s = parts[i].comp;
            size_t slen = parts[i].len;
            if (slen && isalpha((unsigned char)*s))
                spec += 1;
            for (size_t j = 0; j < slen; j++) {
                char c = s[j];
                if (c == '#')
                    spec += 100;
                else if (c == ':') {
                    if (j + 1 < slen && s[j + 1] == ':') {
                        spec += 1;
                        j++;
                    } else
                        spec += 10;
                } else if (c == '.' || c == '[')
                    spec += 10;
            }
        }
        SelComplex cx = {0};
        cx.parts = parts;
        cx.n = np;
        cx.spec = spec;
        if (np > 0) {
            const char *s = parts[np - 1].comp;
            size_t slen = parts[np - 1].len;
            if (slen && (isalpha((unsigned char)*s) || *s == '*')) {
                size_t j = (size_t)(sel_name_end(s, s + slen) - s);
                if (!(j == 1 && s[0] == '*'))
                    cx.req_tag = (Slice){s, j};
            }
            int bdepth = 0;
            for (size_t j = 0; j < slen; j++) {
                char c = s[j];
                if (c == '[') bdepth++;
                else if (c == ']' && bdepth) bdepth--;
                else if (!bdepth && (c == '.' || c == '#')) {
                    size_t st = j + 1;
                    size_t k = (size_t)(sel_name_end(s + st, s + slen) - s);
                    if (k > st) {
                        if (c == '.' && !cx.req_class.s)
                            cx.req_class = (Slice){s + st, k - st};
                        if (c == '#' && !cx.req_id.s)
                            cx.req_id = (Slice){s + st, k - st};
                    }
                    j = k - 1;
                }
            }
        }
        GROW(out->complexes, out->n, cap);
        out->complexes[out->n++] = cx;
        if (*p == ',')
            p++;
    }
}
