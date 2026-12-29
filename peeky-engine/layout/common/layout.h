#ifndef LAYOUT_H
#define LAYOUT_H

#include <stdio.h>

#include "common/common.h"

typedef struct RenderNode {
    char *tag;
    char *text;
    char **props;
    char **values;
    int prop_n, prop_cap;
    struct RenderNode **kids;
    int kid_n, kid_cap;
} RenderNode;

typedef struct {
    float x, y, width, height;
} LayoutRect;

typedef enum {
    DISPLAY_BLOCK,
    DISPLAY_INLINE,
    DISPLAY_NONE,
    DISPLAY_UNKNOWN
} DisplayType;

typedef enum { POS_STATIC, POS_RELATIVE, POS_ABSOLUTE, POS_FIXED } PositionType;
typedef enum { FLOAT_NONE, FLOAT_LEFT, FLOAT_RIGHT } FloatType;

typedef struct LayoutBox {
    LayoutRect bounds;
    LayoutRect content; // padding box
    RenderNode *node;
    DisplayType display;
    PositionType position;
    FloatType ftype;
    float top, left, bottom, right;
    struct LayoutBox *parent;
    struct LayoutBox **children;
    size_t child_count;
} LayoutBox;

RenderNode *parse_render_tree(FILE *fp);
void free_render_node(RenderNode *n);

LayoutBox *layout_tree(FILE *fp, float viewport_w, float viewport_h);
void free_layout_box(LayoutBox *box);

DisplayType node_display(RenderNode *n);

#define SCALE 1.0f //use css px instead
#define TEXT_CHAR_W 7.0f
#define TEXT_LINE_H 18.0f
#define CELL_ASPECT 2.0f
#define MAX_PAGE_H 16000.0f

//Nobody looking at my code anyways so might as well put some absolute bs in here

extern float g_kx, g_ky;
extern float g_flex_override_w;
extern float g_css_per_cell;
extern float g_viewport_h;
extern int g_list_counter;
extern int g_li_ordinal;
extern int g_list_is_ol;

typedef struct { float v; int is_rel; int is_pct; float min_v; } Track;

void tmp_node_track(RenderNode *n);
void tmp_nodes_free(void);
LayoutBox *box_new(RenderNode *n, float x, float y, float w, float h);
void push_child(LayoutBox *box, LayoutBox *c);
void shift_box(LayoutBox *b, float dx, float dy);
float natural_width(LayoutBox *b);
float natural_height(LayoutBox *b);

RenderNode *node_new(const char *tag, const char *text);

const char *node_prop(RenderNode *n, const char *prop);
float parse_len(RenderNode *n, const char *prop, float base);
float parse_prop_f(RenderNode *n, const char *prop);
int prop_is(RenderNode *n, const char *p, const char *val);
int node_align(RenderNode *n);
PositionType node_position(RenderNode *n);
FloatType node_float(RenderNode *n);
int is_flex(RenderNode *n);
int is_grid(RenderNode *n);

int parse_track_list(const char *s, float avail, Track **out);
void split_tracks(float total, Track *tr, int n, float **out);
LayoutBox *build_frameset_box(RenderNode *n, float x, float y, float w, float h);

float layout_inline_run(LayoutBox *box, RenderNode *n, int i0, int i1,
                        float x0, float y, float w, int align);

void place_positioned(LayoutBox *c, LayoutBox *box);
void layout_block_children(LayoutBox *box, RenderNode *n,
                           float cx, float cy, float cw, int align,
                           float h_prop, float pt, float pb,
                           float bt, float bb);

LayoutBox *build_box(RenderNode *n, float x, float y, float avail_w);
void layout_flex(LayoutBox *box, RenderNode *n, float cx, float cy,
                 float cw, float h_prop, float pt, float pb,
                 float bt, float bb);
void layout_grid(LayoutBox *box, RenderNode *n, float cx, float cy,
                 float cw, float h_prop, float pt, float pb,
                 float bt, float bb);

extern long prog_done, prog_total;
long count_render(RenderNode *n);

void print_layout(LayoutBox *box, int depth, const char *inh_fg);

#endif
