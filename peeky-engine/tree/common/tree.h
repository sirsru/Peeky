#ifndef TREE_H
#define TREE_H

#include <stddef.h>

#include "common/common.h"

#define GROW(arr, n, cap)                                                         \
    do {                                                                          \
        if ((n) >= (cap)) {                                                       \
            (cap) = (cap) ? (cap) * 2 : 8;                                        \
            (arr) = xrealloc((arr), sizeof(*(arr)) * (size_t)(cap));              \
        }                                                                         \
    } while (0)

void *xcalloc(size_t n, size_t size);
void *xrealloc(void *old, size_t size);
char *xstrndup(const char *s, size_t n);
char *xstrdup(const char *s);
int is_ws(int c);
int name_in(const char *s, const char *const *list);
int starts_ci(const char *s, const char *prefix);

typedef enum { NS_HTML, NS_SVG, NS_MATHML } Ns;
typedef enum { N_DOCUMENT, N_FRAGMENT, N_ELEMENT, N_TEXT, N_COMMENT, N_DOCTYPE } NodeType;

typedef struct {
    char *prefix; //namespace designator
    char *name; //local name
    char *value;
} Attr;

typedef struct Node {
    NodeType type;
    Ns ns;
    char *name;
    char *data;
    size_t len;
    char *pubid, *sysid;
    Attr *attrs;
    int attr_n, attr_cap;
    struct Node **kids;
    int kid_n, kid_cap;
    struct Node *parent;
    struct Node *content;
} Node;

typedef enum { T_START, T_END, T_CHAR, T_COMMENT, T_DOCTYPE, T_EOF } TokType;
typedef enum { CK_WS, CK_NUL, CK_OTHER } CharKind;

typedef struct {
    TokType type;
    char *name;
    Attr *attrs;
    int attr_n, attr_cap;
    int self_closing;
    const char *data;
    size_t len;
    CharKind ck;
    char *dt_name, *dt_pub, *dt_sys;
    int dt_force_quirks;
} Token;

void token_free(Token *t);
int tok_is_start(const Token *t, const char *n);
int tok_start_in(const Token *t, const char *const *l);
int tok_end_in(const Token *t, const char *const *l);
int tok_ws(const Token *t);

extern const char *const L_IMPLIED[];
extern const char *const L_IMPLIED_THOROUGH[];
extern const char *const L_SPECIAL_HTML[];
extern const char *const L_SPECIAL_MATHML[];
extern const char *const L_SPECIAL_SVG[];
extern const char *const L_SCOPE_HTML[];
extern const char *const L_TABLE_SCOPE[];
extern const char *const L_HEAD_START[];
extern const char *const L_BLOCK_P[];
extern const char *const L_HEADINGS[];
extern const char *const L_END_BLOCK[];
extern const char *const L_FORMATTING[];
extern const char *const L_FMT_SIMPLE[];
extern const char *const L_VOID_BODY[];
extern const char *const L_PARAM[];
extern const char *const L_BODY_IGNORE[];
extern const char *const L_TABLE_CTX[];
extern const char *const L_TBODY_CTX[];
extern const char *const L_ROW_CTX[];
extern const char *const L_TEXT_TABLE[];
extern const char *const L_TABLE_SECTION[];
extern const char *const L_CELLS[];
extern const char *const L_BREAKOUT[];
extern const char *const L_MATHML_TEXT_IP[];

int is_special(const Node *n);

typedef enum {
    M_INITIAL, M_BEFORE_HTML, M_BEFORE_HEAD, M_IN_HEAD, M_AFTER_HEAD, M_IN_BODY, M_TEXT,
    M_IN_TABLE, M_IN_TABLE_TEXT, M_IN_CAPTION, M_IN_COLUMN_GROUP, M_IN_TABLE_BODY, M_IN_ROW,
    M_IN_CELL, M_IN_SELECT, M_IN_SELECT_IN_TABLE, M_IN_TEMPLATE, M_AFTER_BODY, M_IN_FRAMESET,
    M_AFTER_FRAMESET, M_AFTER_AFTER_BODY, M_AFTER_AFTER_FRAMESET
} Mode;

//state of parser

extern Node *document;
extern Node **open_els;
extern int open_n, open_cap;
extern Node **afe;
extern int afe_n, afe_cap;
extern Mode mode, orig_mode;
extern Mode *tmpl_modes;
extern int tmpl_n, tmpl_cap;
extern Node *head_ptr, *form_ptr;
extern int frameset_ok, quirks, foster, skip_lf;
extern char *ptc;
extern size_t ptc_len, ptc_cap;
extern int ptc_nonws;

Node *node_new(NodeType t);
void attrs_add(Attr **a, int *n, int *cap, const char *prefix, const char *name,
               const char *value);
void attrs_free(Attr *a, int n);
void free_all_nodes(void);
void node_detach(Node *n);
void node_insert(Node *parent, Node *child, Node *before);
Node *create_element(Ns ns, const char *name, const Attr *attrs, int n);
int is_el(const Node *n, Ns ns, const char *name);
int is_html(const Node *n, const char *name);
int is_html_in(const Node *n, const char *const *list);
const char *attr_get(const Attr *a, int n, const char *name);

Node *cur(void);
void push(Node *n);
Node *pop(void);
void stack_remove(const Node *n);
void pop_until_html(const char *name);
void pop_until_html_in(const char *const *list);
int has_template(void);
typedef enum { SC_DEFAULT, SC_LIST_ITEM, SC_BUTTON, SC_TABLE, SC_SELECT } Scope;
int has_in_scope(const char *name, Scope sc);
int has_in_scope_list(const char *const *list, Scope sc);
int has_node_in_scope(const Node *target, Scope sc);
void gen_implied(const char *except);
void gen_implied_thorough(void);
void close_p(void);
void clear_to_context(const char *const *ctx);
void reset_mode(void);
void afe_remove(const Node *n);
void afe_marker(void);
void afe_clear_to_marker(void);
void afe_push(Node *n);
void reconstruct_afe(void);
int adoption_agency(const char *subject);

typedef struct {
    Node *parent;
    Node *before;   //insert before, null causes append
} Loc;

Loc approp_place(Node *override);
Node *insert_el(Ns ns, const char *name, const Attr *attrs, int an);
Node *insert_html(const Token *t);
Node *insert_html_named(const char *name);
void insert_chars(const char *s, size_t n);
void add_comment(Node *parent, Node *before, const char *s, size_t n);
void insert_comment_tok(const Token *t);
void generic_raw(const Token *t);
void tmpl_push(Mode m);
void tmpl_pop(void);
Node *insert_foreign(const Token *t, Ns ns);
int is_mathml_text_ip(const Node *n);
int is_html_ip(const Node *n);
void add_missing_attrs(Node *e, const Token *t);

int doctype_is_quirks(const Token *t);
void parse_doctype(Token *t, const char *s, size_t n);

void process_token(Token *t);

void feed(Token *t);
char *unescape(const char *s, size_t n, size_t *outlen, int replace_nul);
void flush_pending(void);
void feed_simple(TokType type, const char *arg, size_t n);
extern Token *pending;

void print_node(const Node *n, int depth);

#endif
