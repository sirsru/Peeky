#ifndef RENDER_TREE_H
#define RENDER_TREE_H

#include <stddef.h>

#include "common/common.h"

#define GROW(a, n, cap)                      \
    do {                                     \
        if ((n) == (cap)) {                  \
            (cap) = (cap) ? (cap) * 2 : 16;  \
            (a) = xrealloc((a), (cap) * sizeof *(a)); \
        }                                    \
    } while (0)

void *xcalloc(size_t n, size_t sz);
void *xrealloc(void *p, size_t n);
char *xstrndup(const char *s, size_t n);
char *xstrdup(const char *s);
int is_ws_ch(char c);

typedef struct {
    int depth;
    char *content;
} Line;

extern Line *lines;
extern int line_n, line_cap;

void read_dump(FILE *fp);
char *unquote(const char **p);

typedef struct {
    char *prop, *value;
    int important;
} Decl;

typedef struct {
    const char *comp;
    size_t len;
    int child;
} SelPart;

typedef struct {
    const char *s;
    size_t len;
} Slice;

typedef struct {
    SelPart *parts;
    int n;
    int spec;
    Slice req_tag, req_id, req_class;
} SelComplex;

typedef struct {
    SelComplex *complexes;
    int n;
} CompiledSelector;

typedef struct {
    char *selector;
    Decl *decls;
    int decl_n, decl_cap;
    CompiledSelector compiled;
} Rule;

extern Rule *rules;
extern int rule_n, rule_cap;

int is_font_prop(const char *prop);
void parse_css_level(int depth, int *i);

void compile_selector(char *selector, CompiledSelector *out);

enum { D_DOCUMENT, D_ELEMENT, D_TEXT };

typedef struct DomNode {
    int type;
    char *ns;    //html, svg, math
    char *name;  //tag name
    char *text;  //raw text
    char **anames, **avalues;
    int attr_n, attr_cap;
    struct DomNode **kids;
    int kid_n, kid_cap;
    struct DomNode *parent;
    const char *id_val, *class_val;
    size_t name_len, id_len;
} DomNode;

const char *attr_get(DomNode *n, const char *name);
DomNode *dom_parse(void);
int match_complex_compiled(SelComplex *cx, DomNode *e);

typedef struct {
    char *prop, *val;
    int borrowed;
} Pair;

typedef struct {
    Pair *p;
    int n, cap;
} Map;

const char *map_get(Map *m, const char *prop);
void map_free(Map *m);
int is_custom_prop(const char *prop);
void compute_style(DomNode *e, Map *parent, Map *out);

extern long prog_done, prog_total;
long count_dom(const DomNode *n);
void render_node(DomNode *n, int depth, Map *parent_style);
FILE *open_input(const char *arg);

#endif
