#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/cssom.h"
#include "common/common.h"

//CSSOM tree

static Node **all_nodes;
static size_t all_n, all_cap;

static Node *node_new(NodeType t) {
    Node *n = xcalloc(1, sizeof *n);
    n->type = t;
    GROW(all_nodes, all_n, all_cap);
    all_nodes[all_n++] = n;
    return n;
}

static void add_kid(Node *parent, Node *kid) {
    GROW(parent->kids, parent->kid_n, parent->kid_cap);
    parent->kids[parent->kid_n++] = kid;
}

void free_all_nodes(void) {
    for (size_t i = 0; i < all_n; i++) {
        Node *n = all_nodes[i];
        free(n->text);
        free(n->arg);
        free(n->kids);
        free(n);
    }
    free(all_nodes);
}

const char *src;
static int tok_i;

static char *strip_comments(const char *a, const char *b) {
    char *out = xcalloc(1, (size_t)(b - a) + 1);
    size_t w = 0;
    const char *p = a;
    while (p < b) {
        if (*p == '"' || *p == '\'') {
            char q = *p;
            out[w++] = *p++;
            while (p < b && *p != q) {
                if (*p == '\\' && p + 1 < b) out[w++] = *p++;
                out[w++] = *p++;
            }
            if (p < b) out[w++] = *p++;
        } else if (*p == '/' && p + 1 < b && p[1] == '*') {
            p += 2;
            while (p < b && !(p[0] == '*' && p[1] == '/')) p++;
            if (p < b) p += 2;
        } else {
            if (*p == '\\' && p + 1 == b) {
                out[w++] = '\xEF'; out[w++] = '\xBF'; out[w++] = '\xBD';
                p++;
            } else {
                out[w++] = *p++;
            }
        }
    }
    out[w] = '\0';
    return out;
}

static char *slice_trim(const char *a, const char *b) {
    while (a < b && is_ws_ch(*a)) a++;
    while (b > a && is_ws_ch(b[-1])) b--;
    return strip_comments(a, b);
}

static TokType cur(void) {
    return toks[tok_i].type;
}

void parse_rules(Node *parent);
static void parse_declarations(Node *parent);
static void parse_at(Node *parent);

static void parse_qualified(Node *parent) {
    int start = tok_i, depth = 0;
    while (tok_i < tok_n) {
        TokType t2 = cur();
        if (depth == 0 && (t2 == T_LBRACE || t2 == T_SEMI || t2 == T_RBRACE || t2 == T_EOF)) break;
        if (t2 == T_FUNC || t2 == T_LPAREN || t2 == T_LBRACK) depth++;
        else if ((t2 == T_RPAREN || t2 == T_RBRACK) && depth > 0) depth--;
        tok_i++;
    }
    if (tok_i >= tok_n || cur() != T_LBRACE) { 
        if (tok_i < tok_n && cur() == T_SEMI) tok_i++;
        return;
    }
    Node *n = node_new(N_RULE);
    n->text = slice_trim(toks[start].start, toks[tok_i].start);
    tok_i++;
    parse_declarations(n);
    if (tok_i < tok_n && cur() == T_RBRACE) tok_i++;
    add_kid(parent, n);
}


static void parse_at(Node *parent) {
    Tok *t = &toks[tok_i++];
    Node *n = node_new(N_AT);
    n->text = xstrndup(t->start + 1, t->len - 1);
    int prelude_start = tok_i;
    int depth = 0;
    while (tok_i < tok_n) {
        TokType t2 = cur();
        if (depth == 0 && (t2 == T_SEMI || t2 == T_LBRACE || t2 == T_EOF)) break;
        if (t2 == T_LPAREN || t2 == T_LBRACK) depth++;
        else if ((t2 == T_RPAREN || t2 == T_RBRACK) && depth > 0) depth--;
        tok_i++;
    }
    if (cur() == T_EOF) {
        n->arg = slice_trim(toks[prelude_start].start, toks[tok_n - 1].start);
        add_kid(parent, n);
        return;
    }
    if (cur() == T_SEMI) {
        n->arg = slice_trim(toks[prelude_start].start, toks[tok_i].start);
        tok_i++;
        add_kid(parent, n);
        return;
    }
    n->arg = slice_trim(toks[prelude_start].start, toks[tok_i].start);
    tok_i++;
    parse_declarations(n);
    if (tok_i < tok_n && cur() == T_RBRACE) tok_i++;
    add_kid(parent, n);
}

static int at_is_custom(const char *text) {
    return text[0] == '-' && text[1] == '-';
}

static void parse_declarations(Node *parent) {
    for (;;) {
        if (tok_i >= tok_n) return;
        TokType ty = cur();
        if (ty == T_RBRACE || ty == T_EOF) return;
        if (ty == T_SEMI || ty == T_CDO || ty == T_CDC) { tok_i++; continue; }
        if (ty == T_AT) { parse_at(parent); continue; }

        int name_start = tok_i;
        int custom = 0;
        int name_end_idx = -1;
        if (ty == T_IDENT && tok_i + 1 < tok_n && toks[tok_i + 1].type == T_COLON) {
            name_end_idx = tok_i + 1;
            custom = at_is_custom(toks[tok_i].start);
        } else if (ty == T_DELIM && tok_i + 2 < tok_n &&
                   toks[tok_i + 1].type == T_IDENT && toks[tok_i + 2].type == T_COLON) {
            name_end_idx = tok_i + 2;
            custom = at_is_custom(toks[tok_i + 1].start);
        }

        if (name_end_idx >= 0) {
            int j = name_end_idx + 1;
            int depth = 0;
            for (; j < tok_n; j++) {
                TokType t2 = toks[j].type;
                if (depth == 0 && (t2 == T_SEMI || t2 == T_RBRACE || t2 == T_EOF)) break;
                if (depth == 0 && t2 == T_LBRACE && !custom) break;   /* nested rule */
                if (t2 == T_FUNC || t2 == T_LPAREN || t2 == T_LBRACK || t2 == T_LBRACE) depth++;
                else if ((t2 == T_RPAREN || t2 == T_RBRACK || t2 == T_RBRACE) && depth > 0) depth--;
            }
            if (j < tok_n && toks[j].type == T_LBRACE) {
                //what am I even doing atp
                Node *r = node_new(N_RULE);
                r->text = slice_trim(toks[name_start].start, toks[j].start);
                tok_i = j + 1;
                parse_declarations(r);
                if (tok_i < tok_n && cur() == T_RBRACE) tok_i++;
                add_kid(parent, r);
                continue;
            }
            Node *d = node_new(N_DECL);
            d->text = slice_trim(toks[name_start].start, toks[name_end_idx].start);
            tok_i = name_end_idx + 1;
            d->arg = slice_trim(toks[tok_i].start, toks[j].start);
            if (j < tok_n && toks[j].type == T_SEMI) tok_i = j + 1;
            else tok_i = j;
            add_kid(parent, d);
            continue;
        }

        //surprised this much of my code works
        int j = tok_i, depth = 0;
        while (j < tok_n) {
            TokType t2 = toks[j].type;
            if (depth == 0 && (t2 == T_LBRACE || t2 == T_SEMI || t2 == T_RBRACE || t2 == T_EOF)) break;
            if (t2 == T_FUNC || t2 == T_LPAREN || t2 == T_LBRACK) depth++;
            else if ((t2 == T_RPAREN || t2 == T_RBRACK) && depth > 0) depth--;
            j++;
        }
        if (j >= tok_n || toks[j].type == T_RBRACE || toks[j].type == T_EOF) return;
        if (toks[j].type == T_SEMI) { tok_i = j + 1; continue; }

        Node *r = node_new(N_RULE);
        r->text = slice_trim(toks[tok_i].start, toks[j].start);
        tok_i = j + 1;
        parse_declarations(r);
        if (tok_i < tok_n && cur() == T_RBRACE) tok_i++;
        add_kid(parent, r);
    }
}

void parse_rules(Node *parent) {
    for (;;) {
        if (tok_i >= tok_n) return;
        progress_at(tok_n ? 50 + (long)tok_i * 35 / tok_n : 85, 100);
        TokType ty = cur();
        if (ty == T_EOF) return;
        if (ty == T_RBRACE) { tok_i++; continue; }
        if (ty == T_CDO || ty == T_CDC) { tok_i++; continue; }
        if (ty == T_AT) parse_at(parent);
        else parse_qualified(parent);
    }
}
