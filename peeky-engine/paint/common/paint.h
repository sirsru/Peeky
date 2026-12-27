#ifndef PAINT_H
#define PAINT_H

#include <stddef.h>
#include <stdint.h>

#include "common/common.h"

#define MAX_COLORS 256

#define GROW(a, n, cap)                         \
    do {                                        \
        if ((n) >= (cap)) {                     \
            (cap) = (cap) ? (cap) * 2 : 16;     \
            (a)   = xrealloc((a), (cap)*sizeof *(a)); \
        }                                       \
    } while (0)

typedef uint32_t Color;                 // 0xRRGGBB
#define COLOR_R(c) (((c) >> 16) & 0xff)
#define COLOR_G(c) (((c) >>  8) & 0xff)
#define COLOR_B(c) ((c) & 0xff)
#define RGB(r,g,b) ((((uint32_t)(r) & 0xff) << 16) | \
                    (((uint32_t)(g) & 0xff) << 8)  | \
                    ((uint32_t)(b) & 0xff))

#define BG_DEFAULT  RGB(255,255,255)
#define FG_DEFAULT  RGB(0,0,0)

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);

extern const char *const BLOCKS[16];
int luma(Color c);
const char *ascii_glyph(unsigned char ch);

int find_color(const char *val, Color *out);

typedef struct Box {
    int is_text; //1 is text, 0 is elemt
    char *label; //name or content
    int x, y, w, h;
    Color fg; //inherit text color
    Color bg;             /* background color (elements only) */
    int has_fg, has_bg;
    int has_border; //1 is border width or color
    float border_w; //actual width
    Color border_color; //you guessed it! The color!!!1!!
    char *image_src;
    struct Box **kids;
    int kid_n, kid_cap;
} Box;

Box *read_dump(FILE *fp, int *out_w, int *out_h);
void free_boxes(Box *b);

extern Color *fb; //width * height, row major
extern int fb_w, fb_h;
void fb_init(int w, int h);
void fb_fill_rect(Color c, int x, int y, int w, int h);
Color down2(int sx, int sy);

extern long prog_done, prog_total;
long count_boxes(Box *n);
void paint_boxes(Box *b, Color inherit_fg, Color inherit_bg);

typedef struct {
    const char *glyph;
    Color fg, bg;
    char glyph_buf[8];
} Cell;

extern Cell *grid; //cols*rows
extern int  g_cols, g_rows;
void build_grid(void);

void overlay_text(Box *b, Color fg, Color bg);
void draw_rect_border(int x0, int y0, int x1, int y1, Color fg, Color bg);
void place_alt_text(int x0, int y0, int x1, int y1, const char *text, Color fg, Color bg);

extern char *g_base_dir;
extern int g_dither;
void overlay_replaced(Box *b);

Color xterm_rgb(int i);
int xterm_index(Color c);
void emit_grid(void);
void emit_ansi(void);

#endif
