#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//token intake

int skip_lf;

void feed(Token *t) {
    if (skip_lf) {
        skip_lf = 0;
        if (t->type == T_CHAR && t->len && t->data[0] == '\n') {
            t->data++;
            t->len--;
            if (!t->len) return;
        }
    }
    process_token(t);
}

static CharKind char_kind(char c) {
    if (c == '\0') return CK_NUL;
    return is_ws(c) ? CK_WS : CK_OTHER;
}

static void feed_text(const char *s, size_t n) {
    size_t i = 0;
    while (i < n) {
        CharKind k = char_kind(s[i]);
        size_t j = i + 1;
        while (k != CK_NUL && j < n && char_kind(s[j]) == k) j++;
        Token t;
        memset(&t, 0, sizeof t);
        t.type = T_CHAR;
        t.data = s + i;
        t.len = j - i;
        t.ck = k;
        feed(&t);
        i = j;
    }
}

char *unescape(const char *s, size_t n, size_t *outlen, int replace_nul) {
    char *out = xcalloc(1, n * 3 + 1);
    size_t w = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) {
            i++;
            switch (s[i]) {
                case 'n': out[w++] = '\n'; break;
                case 'r': out[w++] = '\r'; break;
                case '0':
                    if (replace_nul) { memcpy(out + w, "\xEF\xBF\xBD", 3); w += 3; }
                    else out[w++] = '\0';
                    break;
                default: out[w++] = s[i];
            }
        } else {
            out[w++] = s[i];
        }
    }
    out[w] = '\0';
    if (outlen) *outlen = w;
    return out;
}

Token *pending;

void flush_pending(void) {
    if (!pending) return;
    Token *t = pending;
    pending = NULL;
    feed(t);
    token_free(t);
    free(t);
}

void feed_simple(TokType type, const char *arg, size_t n) {
    size_t len;
    char *text = unescape(arg, n, &len, type != T_CHAR);
    Token t;
    memset(&t, 0, sizeof t);
    t.type = type;
    if (type == T_CHAR) {
        feed_text(text, len);
    } else if (type == T_END) {
        t.name = text;
        text = NULL;
        feed(&t);
    } else if (type == T_COMMENT) {
        t.data = text;
        t.len = len;
        feed(&t);
    } else if (type == T_DOCTYPE) {
        parse_doctype(&t, text, len);
        feed(&t);
    }
    free(text);
    token_free(&t);
}
