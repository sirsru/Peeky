#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/cssom.h"
#include "common/common.h"

//tokens


Tok *toks;
int tok_n, tok_cap;

static void emit(TokType t, const char *s, size_t n) {
    GROW(toks, tok_n, tok_cap);
    toks[tok_n].type = t;
    toks[tok_n].start = s;
    toks[tok_n].len = n;
    tok_n++;
}

static int ident_start(const char *s, size_t len, size_t i) {
    unsigned char c = (unsigned char)s[i];
    if (isalpha(c) || c == '_' || c >= 0x80 || c == '\\') return 1;
    if (c == '-' && i + 1 < len) {
        unsigned char d = (unsigned char)s[i + 1];
        return isalpha(d) || d == '_' || d >= 0x80 || d == '\\' || d == '-';
    }
    return 0;
}

static int ident_char(unsigned char c) {
    return isalnum(c) || c == '_' || c == '-' || c >= 0x80;
}

static size_t scan_ident(const char *s, size_t len, size_t i) {
    for (;;) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\\') {
            if (i + 1 >= len) break;
            i += 2;
            continue;
        }
        if (!ident_char(c)) break;
        i++;
    }
    //stupid chud comments
    while (i + 1 < len && s[i] == '/' && s[i + 1] == '*') {
        size_t j = i + 2;
        while (j + 1 < len && !(s[j] == '*' && s[j + 1] == '/')) j++;
        if (j + 1 >= len) break;
        j += 2;
        if (j >= len || !ident_start(s, len, j)) break;
        i = scan_ident(s, len, j);
    }
    return i;
}

static size_t skip_comment(const char *s, size_t len, size_t i) {
    //more stupid comments
    i += 2;
    while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/')) i++;
    return i + 2 <= len ? i + 2 : len;
}

void tokenize(const char *s, size_t len) {
    size_t i = 0;
    while (i < len) {
        progress_at((long)(i * 50 / len), 100);
        char c = s[i];
        if (is_ws_ch(c)) { i++; continue; }
        if (c == '\\' && i + 1 >= len) {
            emit(T_DELIM, s + i, 1);
            i++;
            continue;
        }
        if (c == '/' && i + 1 < len && s[i + 1] == '*') { i = skip_comment(s, len, i); continue; }
        if (c == '<') {
            if (i + 4 <= len && !memcmp(s + i, "<!--", 4)) { emit(T_CDO, s + i, 4); i += 4; }
            else { emit(T_DELIM, s + i, 1); i++; }
            continue;
        }
        if (c == '-' && i + 3 <= len && !memcmp(s + i, "-->", 3)) { emit(T_CDC, s + i, 3); i += 3; continue; }
        if (c == '@') {
            size_t j = i + 1;
            if (j < len && ident_start(s, len, j)) {
                j = scan_ident(s, len, j);
                emit(T_AT, s + i, j - i);
                i = j;
            } else {
                emit(T_DELIM, s + i, 1);
                i++;
            }
            continue;
        }
        if (c == '#') {
            size_t j = i + 1;
            if (j < len && (ident_start(s, len, j) || isdigit((unsigned char)s[j]))) {
                while (j < len) {
                    unsigned char d = (unsigned char)s[j];
                    if (d == '\\') { if (j + 1 >= len) break; j += 2; continue; }
                    if (!ident_char(d) && !isdigit(d)) break;
                    j++;
                }
                emit(T_HASH, s + i, j - i);
                i = j;
            } else {
                emit(T_DELIM, s + i, 1);
                i++;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            size_t j = i + 1;
            char q = c;
            while (j < len && s[j] != q) {
                if (s[j] == '\\' && j + 1 < len) { j += 2; continue; }
                if (s[j] == '\n') break; //dumbass string
                j++;
            }
            if (j < len) j++; //newline stuff
            emit(T_STRING, s + i, j - i);
            i = j;
            continue;
        }
        if ((c == 'u' || c == 'U') && i + 3 < len && !strncasecmp(s + i, "url", 3) &&
            s[i + 3] == '(' && (i == 0 || !ident_char((unsigned char)s[i - 1]))) {
            size_t j = i + 4;
            while (j < len && is_ws_ch(s[j])) j++;
            if (j < len && (s[j] == '"' || s[j] == '\'')) {
                char q = s[j++];
                while (j < len && s[j] != q) {
                    if (s[j] == '\\') j++;
                    j++;
                }
                if (j < len) j++;
                while (j < len && is_ws_ch(s[j])) j++;
            } else {
                while (j < len && s[j] != ')' && !is_ws_ch(s[j])) {
                    if (s[j] == '\\') { if (j + 1 >= len) break; j++; }
                    j++;
                }
                while (j < len && is_ws_ch(s[j])) j++;
            }
            if (j < len && s[j] == ')') j++;
            emit(T_URL, s + i, j - i);
            i = j;
            continue;
        }
        if (ident_start(s, len, i)) {
            size_t j = scan_ident(s, len, i);
            if (j < len && s[j] == '(') {
                emit(T_FUNC, s + i, j + 1 - i);
                i = j + 1;
            } else {
                emit(T_IDENT, s + i, j - i);
                i = j;
            }
            continue;
        }
        if (isdigit((unsigned char)c) ||
            (c == '.' && i + 1 < len && isdigit((unsigned char)s[i + 1])) ||
            ((c == '+' || c == '-') && i + 1 < len &&
             (isdigit((unsigned char)s[i + 1]) ||
              (s[i + 1] == '.' && i + 2 < len && isdigit((unsigned char)s[i + 2]))))) {
            size_t j = i;
            if (s[j] == '+' || s[j] == '-') j++;
            while (j < len && isdigit((unsigned char)s[j])) j++;
            if (j + 1 < len && s[j] == '.' && isdigit((unsigned char)s[j + 1])) {
                j++;
                while (j < len && isdigit((unsigned char)s[j])) j++;
            }
            if (j < len && (s[j] == 'e' || s[j] == 'E') && j + 1 < len &&
                (isdigit((unsigned char)s[j + 1]) ||
                 ((s[j + 1] == '+' || s[j + 1] == '-') && j + 2 < len &&
                  isdigit((unsigned char)s[j + 2])))) {
                j++;
                if (s[j] == '+' || s[j] == '-') j++;
                while (j < len && isdigit((unsigned char)s[j])) j++;
            }
            if (j < len && s[j] == '%') {
                emit(T_PERCENTAGE, s + i, j + 1 - i);
                i = j + 1;
            } else if (j < len && ident_start(s, len, j)) {
                j = scan_ident(s, len, j);
                emit(T_DIMENSION, s + i, j - i);
                i = j;
            } else {
                emit(T_NUMBER, s + i, j - i);
                i = j;
            }
            continue;
        }
        TokType t = T_DELIM;
        switch (c) {
            case '{': t = T_LBRACE; break;
            case '}': t = T_RBRACE; break;
            case '(': t = T_LPAREN; break;
            case ')': t = T_RPAREN; break;
            case '[': t = T_LBRACK; break;
            case ']': t = T_RBRACK; break;
            case ';': t = T_SEMI; break;
            case ':': t = T_COLON; break;
            case ',': t = T_COMMA; break;
        }
        emit(t, s + i, 1);
        i++;
    }
    emit(T_EOF, s + len, 0);
}
