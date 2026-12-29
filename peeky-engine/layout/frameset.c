#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "common/layout.h"

LayoutBox *build_frameset_box(RenderNode *n, float x, float y, float w, float h) {
    LayoutBox *box = box_new(n, x, y, w, h);
    Track *rows = NULL, *cols = NULL;
    int rn = parse_track_list(node_prop(n, "rows") ?: "100%", h, &rows);
    int cn = parse_track_list(node_prop(n, "cols") ?: "100%", w, &cols);
    float *rs = NULL, *cs = NULL;
    split_tracks(h, rows, rn, &rs);
    split_tracks(w, cols, cn, &cs);
    int ki = 0;
    float cy = y;
    for (int r = 0; r < rn; r++) {
        float cx = x;
        for (int c = 0; c < cn; c++) {
            while (ki < n->kid_n && (!n->kids[ki] || !n->kids[ki]->tag)) ki++;
            if (ki >= n->kid_n) break;
            RenderNode *k = n->kids[ki++];
            LayoutBox *cb = !strcmp(k->tag, "frameset")
                ? build_frameset_box(k, cx, cy, cs[c], rs[r])
                : box_new(k, cx, cy, cs[c], rs[r]);
            push_child(box, cb);
            cx += cs[c];
        }
        cy += rs[r];
    }
    free(rows); free(cols); free(rs); free(cs);
    return box;
}
