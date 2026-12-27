#define _GNU_SOURCE

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <limits.h>


//turns layout into drawing :yipee:

#include "common/paint.h"

char *g_base_dir = NULL;

//claenup


FILE *open_input(const char *arg) {
    if (!strcmp(arg, "-")) return stdin;
    FILE *fp = fopen(arg, "r");
    if (!fp) { fprintf(stderr, "paint: cannot open %s\n", arg); exit(1); }
    return fp;
}

int main(int argc, char **argv) {
    int ansi = 0;
    const char *arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--ansi")) { ansi = 1; g_dither = 0; }
        else if (!strcmp(argv[i], "--base-dir") && i + 1 < argc) {
            g_base_dir = argv[++i];
        } else {
            arg = argv[i];
        }
    }
    FILE *fp = arg ? open_input(arg) : stdin;

    int vw = 0, vh = 0;
    Box *root = read_dump(fp, &vw, &vh);
    if (!root || vw <= 0 || vh <= 0) {
        fprintf(stderr, "paint: empty or malformed layout dump\n");
        return 1;
    }
    if (fp != stdin) fclose(fp);
    prog_total = count_boxes(root);

    fb_w = vw; if (fb_w % 2) fb_w--;
    fb_h = vh; if (fb_h % 2) fb_h--;
    if (fb_w < 2) fb_w = 2;
    if (fb_h < 2) fb_h = 2;
    fb_init(fb_w, fb_h);

    Color inherit_fg = (root->has_fg ? root->fg : FG_DEFAULT);
    Color inherit_bg = (root->has_bg ? root->bg : BG_DEFAULT);
    paint_boxes(root, inherit_fg, inherit_bg);
    build_grid();
    overlay_text(root, inherit_fg, inherit_bg);
    overlay_replaced(root);
    progress_at(prog_total, prog_total);

    if (ansi) emit_ansi();
    else      emit_grid();

    free(grid);
    free(fb);
    free_boxes(root);
    return 0;
}
