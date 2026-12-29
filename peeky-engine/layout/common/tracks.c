#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "layout.h"

#define MAX_REPEATS 1024

typedef struct { Track *t; int n, cap; } TrackVec;

static void tv_push(TrackVec *v, Track t) {
    if (v->n >= v->cap) {
        v->cap = v->cap ? v->cap * 2 : 8;
        v->t = realloc(v->t, sizeof(Track) * (size_t)v->cap);
    }
    v->t[v->n++] = t;
}

static int ci_starts_with(const char *p, const char *pre) {
    size_t n = strlen(pre);
    for (size_t i = 0; i < n; i++)
        if (tolower((unsigned char)p[i]) != pre[i]) return 0;
    return 1;
}

static void skip_ws(const char **pp) {
    while (**pp == ' ' || **pp == '\t' || **pp == '\n' || **pp == '\r') (*pp)++;
}

static int parse_size_tok(const char *st, size_t len, Track *t) {
    char tok[33];
    if (len >= sizeof tok) len = sizeof tok - 1;
    for (size_t i = 0; i < len; i++) tok[i] = (char)tolower((unsigned char)st[i]);
    tok[len] = '\0';
    if (!len) return 0;
    Track tr = {0};
    if (len > 2 && !strcmp(tok + len - 2, "fr")) {
        tok[len - 2] = '\0';
        tr.v = strtof(tok, NULL);
        if (tr.v < 0) tr.v = 0;
        tr.is_rel = 1;
    } else if (tok[len - 1] == '%') {
        tok[len - 1] = '\0';
        tr.v = strtof(tok, NULL);
        tr.is_pct = 1;
    } else if (tok[len - 1] == '*') {
        tok[len - 1] = '\0';
        tr.v = strtof(tok, NULL);
        if (tr.v <= 0) tr.v = 1;
        tr.is_rel = 1;
    } else if (!strcmp(tok, "auto") || !strcmp(tok, "min-content") ||
               !strcmp(tok, "max-content") || !strcmp(tok, "none")) {
        tr.v = 0; // still cant measure it because Im a chud
    } else {
        tr.v = strtof(tok, NULL);
    }
    *t = tr;
    return 1;
}

static void parse_size_at(const char **pp, Track *t) {
    skip_ws(pp);
    const char *st = *pp;
    while (**pp && **pp != ',' && **pp != ')' && **pp != ' ' &&
           **pp != '\t' && **pp != '\n' && **pp != '\r')
        (*pp)++;
    if (!parse_size_tok(st, (size_t)(*pp - st), t))
        *t = (Track){0};
}

static int parse_track(const char **pp, float avail, TrackVec *out, int depth) {
    const char *p = *pp;

    if (ci_starts_with(p, "repeat(")) {
        p += 7;
        skip_ws(&p);
        long count = -1; // auto fill
        if (isdigit((unsigned char)*p)) {
            count = strtol(p, (char **)&p, 10);
            if (count < 0) count = 0;
            if (count > MAX_REPEATS) count = MAX_REPEATS;
        } else if (ci_starts_with(p, "auto-fill") || ci_starts_with(p, "auto-fit")) {
            while (*p && *p != ',' && *p != ')') p++;
        } else {
            while (*p && *p != ',' && *p != ')') p++;
        }
        skip_ws(&p);
        if (*p == ',') { p++; skip_ws(&p); }
        TrackVec inner = {0};
        while (*p && *p != ')') {
            if (*p == ',') { p++; continue; }
            if (!parse_track(&p, avail, &inner, depth + 1)) { if (*p) p++; }
        }
        if (*p == ')') p++;
        if (!inner.n) { *pp = p; return 1; }
        if (depth > 0 && count < 0) count = 1;
        long reps = count;
        if (count < 0) {
            float group_w = 0; int has_flex = 0;
            for (int i = 0; i < inner.n; i++) {
                if (inner.t[i].is_rel) has_flex = 1;
                else if (inner.t[i].is_pct) group_w += inner.t[i].v / 100.0f * avail;
                else group_w += inner.t[i].v;
            }
            reps = (!has_flex && group_w > 0 && avail > 0)
                ? (long)(avail / group_w) : 1;
            if (reps < 1) reps = 1;
            if (reps > MAX_REPEATS) reps = MAX_REPEATS;
        }
        for (long r = 0; r < reps; r++)
            for (int i = 0; i < inner.n; i++)
                tv_push(out, inner.t[i]);
        free(inner.t);
        *pp = p;
        return 1;
    }

    if (ci_starts_with(p, "minmax(")) {
        p += 7;
        Track mn = {0}, mx = {0};
        parse_size_at(&p, &mn);
        skip_ws(&p);
        if (*p == ',') p++;
        parse_size_at(&p, &mx);
        skip_ws(&p);
        if (*p == ')') p++;
        Track t = mx;
        t.min_v = mn.is_pct ? 0 : mn.v;
        if (t.min_v < 0) t.min_v = 0;
        tv_push(out, t);
        *pp = p;
        return 1;
    }

    const char *st = p;
    while (*p && *p != ',' && *p != ')' && *p != ' ' &&
           *p != '\t' && *p != '\n' && *p != '\r')
        p++;
    if (p == st) return 0;
    Track t;
    if (parse_size_tok(st, (size_t)(p - st), &t))
        tv_push(out, t);
    *pp = p;
    return 1;
}

int parse_track_list(const char *s, float avail, Track **out) {
    TrackVec v = {0};
    const char *p = s ? s : "";
    while (*p) {
        if (*p == ',' || *p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') { p++; continue; }
        if (!parse_track(&p, avail, &v, 0)) p++;
    }
    if (!v.n) {
        Track def = {0};
        def.v = 100; def.is_pct = 1;
        tv_push(&v, def);
    }
    *out = v.t;
    return v.n;
}

void split_tracks(float total, Track *tr, int n, float **out) {
    float *sizes = malloc(sizeof(float) * (size_t)(n > 0 ? n : 1));
    float px_sum = 0, pct_sum = 0, rel_sum = 0, min_sum = 0;
    int rel_n = 0;
    for (int i = 0; i < n; i++) {
        if (tr[i].is_rel) {
            rel_sum += tr[i].v;
            rel_n++;
            min_sum += tr[i].min_v;
        } else if (tr[i].is_pct) {
            pct_sum += tr[i].v;
        } else {
            px_sum += tr[i].v;
        }
    }
    float remaining = total - px_sum - (pct_sum / 100.0f) * total;
    if (remaining < 0) remaining = 0;
    for (int i = 0; i < n; i++) {
        if (tr[i].is_rel) {
            float base = tr[i].min_v;
            if (min_sum > 0 && remaining < min_sum)
                base = tr[i].min_v * (remaining / min_sum); // sqaush
            else if (min_sum < remaining) {
                float extra = min_sum > 0 ? remaining - min_sum : remaining;
                base += extra * (rel_sum > 0 ? tr[i].v / rel_sum
                                             : 1.0f / (float)rel_n);
            }
            sizes[i] = base;
        } else if (tr[i].is_pct) {
            sizes[i] = tr[i].v / 100.0f * total;
            if (sizes[i] < tr[i].min_v) sizes[i] = tr[i].min_v;
        } else {
            sizes[i] = tr[i].v;
            if (sizes[i] < tr[i].min_v) sizes[i] = tr[i].min_v;
        }
    }
    *out = sizes;
}
