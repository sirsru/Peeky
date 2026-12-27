#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tree.h"

//tokens


void token_free(Token *t) {
    free(t->name);
    attrs_free(t->attrs, t->attr_n);
    free(t->dt_name);
    free(t->dt_pub);
    free(t->dt_sys);
}

int tok_is_start(const Token *t, const char *n) {
    return t->type == T_START && !strcmp(t->name, n);
}
int tok_start_in(const Token *t, const char *const *l) {
    return t->type == T_START && name_in(t->name, l);
}
int tok_end_in(const Token *t, const char *const *l) {
    return t->type == T_END && name_in(t->name, l);
}
int tok_ws(const Token *t) {
    return t->type == T_CHAR && t->ck == CK_WS;
}
