#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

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

    // parse gap properties
    float gap = parse_len(n, "gap", cw);
    float row_gap = parse_len(n, "row-gap", cw);
    float col_gap = parse_len(n, "column-gap", cw);
    if (row_gap == 0.0f) row_gap = gap;
    if (col_gap == 0.0f) col_gap = gap;

    // parse flex wrap
    const char *fw = node_prop(n, "flex-wrap");
    int wrap = 0;
    if (fw && (!strcmp(fw, "wrap") || !strcmp(fw, "wrap-reverse"))) wrap = 1;

    typedef struct { RenderNode *k; float w, h, grow; } FlexItem;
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
        float kw = parse_len(k, "width", cw);
        float kh = parse_len(k, "height", 0);
        LayoutBox *m = build_box(k, 0, 0, cw);
        float nw = natural_width(m), nh = natural_height(m);
        float m_l = parse_prop_f(k, "margin-left");
        float m_r = parse_prop_f(k, "margin-right");
        if (kw == 0.0f && node_display(k) != DISPLAY_INLINE) {
            float content_nw = 0.0f;
            for (size_t ci = 0; ci < m->child_count; ci++) {
                float cnw = natural_width(m->children[ci]);
                if (cnw > content_nw) content_nw = cnw;
            }
            if (content_nw > 0.0f) nw = content_nw;
        }
        free_layout_box(m);
        float w = kw > 0 ? kw : nw + m_l + m_r;
        float h = kh > 0 ? kh : nh;
        float gr = 0.0f;
        const char *g = node_prop(k, "flex-grow");
        if (g) gr = strtof(g, NULL);
        if (in >= icap) { icap = icap ? icap * 2 : 4;
            items = realloc(items, sizeof(FlexItem) * (size_t)icap); }
        items[in] = (FlexItem){k, w, h, gr};
        in++;
        i++;
    }

    typedef struct { int start, end; float total_w, grow_sum, max_h; } FlexLine;
    FlexLine *lines = NULL; int ln = 0, lcap = 0;

    if (wrap && in > 0) {
        int line_start = 0;
        float line_w = 0.0f, line_grow = 0.0f, line_max_h = 0.0f;
        for (int a = 0; a < in; a++) {
            float item_w = items[a].w;
            float would_fit = line_w + item_w + (a > line_start ? col_gap : 0.0f);
            if (a > line_start && would_fit > cw) {
                // Start new line
                if (ln >= lcap) { lcap = lcap ? lcap * 2 : 4;
                    lines = realloc(lines, sizeof(FlexLine) * (size_t)lcap); }
                lines[ln] = (FlexLine){line_start, a - 1, line_w, line_grow, line_max_h};
                ln++;
                line_start = a;
                line_w = item_w;
                line_grow = items[a].grow;
                line_max_h = items[a].h;
            } else {
                line_w = would_fit;
                line_grow += items[a].grow;
                if (items[a].h > line_max_h) line_max_h = items[a].h;
            }
        }
        // last line
        if (ln >= lcap) { lcap = lcap ? lcap * 2 : 4;
            lines = realloc(lines, sizeof(FlexLine) * (size_t)lcap); }
        lines[ln] = (FlexLine){line_start, in - 1, line_w, line_grow, line_max_h};
        ln++;
    } else {
        // single line
        if (in > 0) {
            float total_w = 0.0f, grow_sum = 0.0f, max_h = 0.0f;
            for (int a = 0; a < in; a++) {
                total_w += items[a].w;
                grow_sum += items[a].grow;
                if (items[a].h > max_h) max_h = items[a].h;
            }
            if (ln >= lcap) { lcap = lcap ? lcap * 2 : 4;
                lines = realloc(lines, sizeof(FlexLine) * (size_t)lcap); }
            lines[ln] = (FlexLine){0, in - 1, total_w, grow_sum, max_h};
            ln++;
        }
    }

    float ypos = cy;
    float content_h = h_prop > 0.0f ? h_prop : 0.0f;
    float total_content_h = 0.0f;

    for (int li = 0; li < ln; li++) {
        FlexLine *line = &lines[li];
        int line_count = line->end - line->start + 1;
        float freespace = cw - line->total_w;
        float xoff = 0.0f;
        float line_gap = 0.0f;

        if (line->grow_sum > 0.0f && freespace > 0.0f) {
            //stupid chud free space
            for (int a = line->start; a <= line->end; a++)
                items[a].w += freespace * (items[a].grow / line->grow_sum);
            freespace = 0.0f;
        } else if (justify == 1) {
            xoff = freespace / 2.0f;
        } else if (justify == 2) {
            xoff = freespace;
        } else if (justify == 3 && line_count > 1) {
            line_gap = freespace / (float)(line_count - 1);
        }

        float cxpos = cx + xoff;
        float line_h = line->max_h;
        if (h_prop > 0.0f && ait == 0) line_h = content_h; // stretch

        for (int a = line->start; a <= line->end; a++) {
            float ih = items[a].h;
            if (h_prop > 0.0f && ait == 0) ih = content_h; // stretch
            LayoutBox *c = build_box(items[a].k, cxpos, ypos, items[a].w);
            c->bounds.height = ih;
            float iy = ypos;
            if (ait == 1) iy = ypos;
            else if (ait == 2) iy = ypos + (line_h - ih) / 2.0f;
            else if (ait == 3) iy = ypos + line_h - ih;
            shift_box(c, 0, iy - c->bounds.y);
            push_child(box, c);
            cxpos += items[a].w + (a < line->end ? (justify == 3 ? line_gap : col_gap) : 0.0f);
        }

        ypos += line_h;
        total_content_h += line_h;
        if (li < ln - 1) {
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
    free(items); free(poskids); free(lines);
}
