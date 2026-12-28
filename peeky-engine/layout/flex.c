#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

static float longest_word_w(const char *t) {
    if (!t) return 0.0f;
    size_t best = 0, cur = 0;
    for (const char *p = t;; p++) {
        if (*p && *p != ' ') {
            cur++;
            continue;
        }
        if (cur > best) best = cur;
        cur = 0;
        if (!*p) break;
    }
    return g_css_per_cell * (float)best;
}

static int is_replaced_tag(RenderNode *n) {
    return n->tag && (!strcmp(n->tag, "img") || !strcmp(n->tag, "input") ||
                      !strcmp(n->tag, "textarea") || !strcmp(n->tag, "select"));
}

static float min_content(RenderNode *n) {
    if (!n) return 0.0f;
    if (!n->tag) return longest_word_w(n->text);
    if (is_replaced_tag(n)) {
        float w = parse_len(n, "width", 1e6f);
        return w > 0.0f ? w : 0.0f;
    }
    float extras = parse_prop_f(n, "padding-left") + parse_prop_f(n, "padding-right") +
                   parse_prop_f(n, "border-left-width") + parse_prop_f(n, "border-right-width") +
                   parse_prop_f(n, "margin-left") + parse_prop_f(n, "margin-right");
    float acc = 0.0f, best = 0.0f;
    for (int i = 0; i < n->kid_n; i++) {
        RenderNode *k = n->kids[i];
        if (node_display(k) == DISPLAY_NONE) continue;
        if (node_display(k) == DISPLAY_INLINE) {
            acc += min_content(k);
        } else {
            if (acc > best) best = acc;
            acc = 0.0f;
            float kw = min_content(k);
            if (kw > best) best = kw;
        }
    }
    if (acc > best) best = acc;
    return best + extras;
}

static float measure_content_w(RenderNode *k, float cw) {
    LayoutBox *m = build_box(k, 0, 0, cw);
    float nw = natural_width(m);
    if (node_display(k) != DISPLAY_INLINE) {
        float cnw = 0.0f;
        for (size_t ci = 0; ci < m->child_count; ci++) {
            float w = natural_width(m->children[ci]);
            if (w > cnw) cnw = w;
        }
        nw = cnw;
    }
    free_layout_box(m);
    return nw;
}

typedef struct {
    RenderNode *k;
    float base;    // base size
    float extras;  // margin and padding and stuff
    float min_w;   // minimum vro
    float grow, shrink;
    int basis_set;
    LayoutBox *box;
    float ih;
} FlexItem;

typedef struct { int start, end; } FlexLine;

static void shrink_line(FlexItem *items, int start, int end, float overflow, int *frozen) {
    for (int pass = 0; pass <= end - start + 2 && overflow > 0.05f; pass++) {
        float scaled = 0.0f;
        for (int a = start; a <= end; a++) {
            if (frozen[a]) continue;
            if (items[a].shrink <= 0.0f || items[a].base <= items[a].min_w) {
                frozen[a] = 1;
                continue;
            }
            scaled += items[a].shrink * items[a].base;
        }
        if (scaled <= 0.0f) break;
        float removed = 0.0f;
        int froze = 0;
        for (int a = start; a <= end; a++) {
            if (frozen[a]) continue;
            float red = overflow * items[a].shrink * items[a].base / scaled;
            float nb = items[a].base - red;
            if (nb < items[a].min_w) {
                nb = items[a].min_w;
                frozen[a] = 1;
                froze = 1;
            }
            removed += items[a].base - nb;
            items[a].base = nb;
        }
        overflow -= removed;
        if (!froze) break;
    }
}

void layout_flex(LayoutBox *box, RenderNode *n, float cx, float cy,
                        float cw, float h_prop, float pt, float pb,
                        float bt, float bb) {
    const char *jc = node_prop(n, "justify-content");
    int justify = 0; // 0 start, 1 center, 2 end, 3 space-between
    if (jc) {
        if (!strcmp(jc, "center")) justify = 1;
        else if (!strcmp(jc, "flex-end") || !strcmp(jc, "end")) justify = 2;
        else if (!strcmp(jc, "space-between")) justify = 3;
    }
    const char *ai = node_prop(n, "align-items");
    int ait = 0; // 0 stretch, 1 start, 2 center, 3 end
    if (ai) {
        if (!strcmp(ai, "flex-start") || !strcmp(ai, "start")) ait = 1;
        else if (!strcmp(ai, "center")) ait = 2;
        else if (!strcmp(ai, "flex-end") || !strcmp(ai, "end")) ait = 3;
    }

    float row_gap = 0.0f, col_gap = 0.0f;
    const char *gv = node_prop(n, "gap");
    if (gv) {
        char *end;
        float a = strtof(gv, &end);
        if (end != gv) {
            float b = a;
            while (*end == ' ') end++;
            char *end2;
            float b2 = strtof(end, &end2);
            if (end2 != end) b = b2;
            row_gap = a;
            col_gap = b;
        }
    }
    if (node_prop(n, "row-gap")) row_gap = parse_len(n, "row-gap", cw);
    if (node_prop(n, "column-gap")) col_gap = parse_len(n, "column-gap", cw);

    const char *fw = node_prop(n, "flex-wrap");
    int wrap = 0, wrap_rev = 0;
    if (fw) {
        if (!strcmp(fw, "wrap")) wrap = 1;
        else if (!strcmp(fw, "wrap-reverse")) { wrap = 1; wrap_rev = 1; }
    }

    FlexItem *items = NULL; int in = 0, icap = 0;
    LayoutBox **poskids = NULL; int pn = 0, pcap = 0;
    int i = 0;
    while (i < n->kid_n) {
        RenderNode *k = n->kids[i];
        if (node_display(k) == DISPLAY_NONE) { i++; continue; }
        if (node_position(k) == POS_ABSOLUTE || node_position(k) == POS_FIXED) {
            LayoutBox *c = build_box(k, 0, 0, cw);
            if (pn >= pcap) { pcap = pcap ? pcap * 2 : 4;
                poskids = realloc(poskids, sizeof(LayoutBox *) * (size_t)pcap); }
            poskids[pn++] = c;
            i++;
            continue;
        }

        float extras = parse_prop_f(k, "margin-left") + parse_prop_f(k, "margin-right") +
                       parse_prop_f(k, "border-left-width") + parse_prop_f(k, "border-right-width") +
                       parse_prop_f(k, "padding-left") + parse_prop_f(k, "padding-right");
        float kw = parse_len(k, "width", cw);
        const char *braw = node_prop(k, "flex-basis");
        int basis_set = braw && strcmp(braw, "auto") && strcmp(braw, "content");
        float base = basis_set ? parse_len(k, "flex-basis", cw)
                               : (kw > 0.0f ? kw : measure_content_w(k, cw));
        float min_w;
        const char *mw = node_prop(k, "min-width");
        if (mw && strcmp(mw, "auto"))
            min_w = parse_len(k, "min-width", cw);
        else
            min_w = min_content(k); //automatic min size
        float grow = 0.0f, shrink = 1.0f;
        const char *g = node_prop(k, "flex-grow");
        if (g) grow = strtof(g, NULL);
        const char *s = node_prop(k, "flex-shrink");
        if (s) shrink = strtof(s, NULL);

        if (in >= icap) { icap = icap ? icap * 2 : 4;
            items = realloc(items, sizeof(FlexItem) * (size_t)icap); }
        items[in] = (FlexItem){k, base, extras, min_w, grow, shrink, basis_set, NULL, 0.0f};
        in++;
        i++;
    }

    FlexLine *lines = NULL; int ln = 0, lcap = 0;
    if (in > 0) {
        int line_start = 0;
        float line_w = 0.0f; //outer sizes and gaps so far
        for (int a = 0; a < in; a++) {
            float outer = items[a].base + items[a].extras;
            float add = line_w > 0.0f ? col_gap + outer : outer;
            if (line_w > 0.0f && wrap && line_w + add > cw) {
                if (ln >= lcap) { lcap = lcap ? lcap * 2 : 4;
                    lines = realloc(lines, sizeof(FlexLine) * (size_t)lcap); }
                lines[ln++] = (FlexLine){line_start, a - 1};
                line_start = a;
                line_w = outer;
            } else {
                line_w += add;
            }
        }
        if (ln >= lcap) { lcap = lcap ? lcap * 2 : 4;
            lines = realloc(lines, sizeof(FlexLine) * (size_t)lcap); }
        lines[ln++] = (FlexLine){line_start, in - 1};
    }

    int *frozen = calloc((size_t)(in > 0 ? in : 1), sizeof(int));
    float ypos = cy;
    float content_h = h_prop > 0.0f ? h_prop : 0.0f;
    float total_content_h = 0.0f;

    for (int lidx = 0; lidx < ln; lidx++) {
        FlexLine *line = &lines[wrap_rev ? ln - 1 - lidx : lidx];
        int count = line->end - line->start + 1;
        float line_avail = cw - col_gap * (float)(count - 1);
        float total = 0.0f, grow_sum = 0.0f;
        for (int a = line->start; a <= line->end; a++) {
            total += items[a].base + items[a].extras;
            grow_sum += items[a].grow;
        }

        float fs = line_avail - total;
        if (fs > 0.0f && grow_sum > 0.0f) {
            for (int a = line->start; a <= line->end; a++)
                items[a].base += fs * items[a].grow / grow_sum;
        } else if (fs < 0.0f) {
            memset(frozen, 0, sizeof(int) * (size_t)in);
            shrink_line(items, line->start, line->end, -fs, frozen);
        }

        float free2 = line_avail; // free space vro
        for (int a = line->start; a <= line->end; a++)
            free2 -= items[a].base + items[a].extras;
        float xoff = 0.0f;
        float line_gap = col_gap;
        if (grow_sum <= 0.0f && free2 > 0.0f) {
            if (justify == 1) xoff = free2 / 2.0f;
            else if (justify == 2) xoff = free2;
            else if (justify == 3 && count > 1)
                line_gap = col_gap + free2 / (float)(count - 1);
        }

        float cxpos = cx + xoff;
        float line_h = 0.0f;
        for (int a = line->start; a <= line->end; a++) {
            g_flex_override_w = items[a].base;
            LayoutBox *c = build_box(items[a].k, cxpos, ypos,
                                     items[a].base + items[a].extras);
            items[a].box = c;
            float ih = c->bounds.height;
            if (h_prop > 0.0f && ait == 0) { // stretch
                ih = content_h;
                c->bounds.height = content_h;
            }
            items[a].ih = ih;
            if (ih > line_h) line_h = ih;
            cxpos += items[a].base + items[a].extras;
            if (a < line->end) cxpos += line_gap;
        }
        if (h_prop > 0.0f && ait == 0) line_h = content_h;

        for (int a = line->start; a <= line->end; a++) {
            float iy = ypos;
            if (ait == 2) iy = ypos + (line_h - items[a].ih) / 2.0f;
            else if (ait == 3) iy = ypos + line_h - items[a].ih;
            shift_box(items[a].box, 0.0f, iy - items[a].box->bounds.y);
            push_child(box, items[a].box);
        }

        ypos += line_h;
        total_content_h += line_h;
        if (lidx < ln - 1) {
            ypos += row_gap;
            total_content_h += row_gap;
        }
    }

    if (h_prop > 0.0f)
        box->bounds.height = h_prop + pt + pb + bt + bb;
    else
        box->bounds.height = total_content_h + pt + pb + bt + bb;
    box->content = (LayoutRect){cx, cy, cw, box->bounds.height - bt - bb - pt - pb};
    if (box->content.height < 0.0f) box->content.height = 0.0f;

    for (int a = 0; a < pn; a++) {
        push_child(box, poskids[a]);
        place_positioned(poskids[a], box);
    }
    free(items); free(poskids); free(lines); free(frozen);
}
