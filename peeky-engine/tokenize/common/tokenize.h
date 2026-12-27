#ifndef TOKENIZE_H
#define TOKENIZE_H

#include <stddef.h>

#define IS_WS(c) ((c) == ' ' || (c) == '\t' || (c) == '\n' || (c) == '\r' || (c) == '\f')

char *decode_entities(const char *s, size_t n, size_t *outlen);
void print_lower(const char *s, size_t n);
void print_escaped(const char *s, size_t n);

void emit_line(const char *label, const char *s, size_t n);
void emit_text(const char *s, size_t n);
void emit_text_raw(const char *s, size_t n);

int is_void(const char *name);
int is_rawtext(const char *name);
int is_rcdata(const char *name);
int starts_markup(const char *p);
const char *parse_attrs(const char *p, int emit, int *self_close);
const char *find_close(const char *p, size_t len, const char *name);

#endif
