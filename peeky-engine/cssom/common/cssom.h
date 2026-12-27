#ifndef CSSOM_H
#define CSSOM_H

#include <stddef.h>

#define GROW(arr, n, cap)                                                         \
    do {                                                                          \
        if ((n) >= (cap)) {                                                       \
            (cap) = (cap) ? (cap) * 2 : 8;                                      \
            (arr) = xrealloc((arr), sizeof(*(arr)) * (size_t)(cap));            \
        }                                                                         \
    } while (0)

void *xcalloc(size_t n, size_t size);
void *xrealloc(void *old, size_t size);
char *xstrndup(const char *s, size_t n);
int is_ws_ch(char c);

typedef enum {
    T_IDENT, T_FUNC, T_AT, T_HASH, T_STRING, T_NUMBER, T_DIMENSION,
    T_PERCENTAGE, T_URL, T_CDO, T_CDC, T_LBRACE, T_RBRACE, T_LPAREN,
    T_RPAREN, T_LBRACK, T_RBRACK, T_SEMI, T_COLON, T_COMMA, T_DELIM,
    T_EOF
} TokType;

typedef struct {
    TokType type;
    const char *start;
    size_t len;
} Tok;

extern Tok *toks;
extern int tok_n, tok_cap;

void tokenize(const char *s, size_t len);

typedef enum { N_RULE, N_AT, N_DECL } NodeType;

typedef struct Node {
    NodeType type;
    char *text; //rule selector
    char *arg;
    struct Node **kids;
    int kid_n, kid_cap;
} Node;

extern const char *src;

void parse_rules(Node *parent);
void free_all_nodes(void);

extern long prog_nodes_done, prog_nodes_total;
long count_css_nodes(const Node *n);
void print_node(const Node *n, int depth);

#endif
