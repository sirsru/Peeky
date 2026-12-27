#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//main :333333333333

Node *document;

int main(void) {
    document = node_new(N_DOCUMENT);
    mode = M_INITIAL;

    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    const char *pt_env = getenv("PEEKY_TOTAL");
    long pt_total = pt_env ? atol(pt_env) : 0;
    long bytes_read = 0;

    while ((len = getline(&line, &cap, stdin)) != -1) {
        bytes_read += len;
        progress_at(bytes_read, pt_total);
        if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
        if (len == 0) continue;

        char *label = line;
        char *arg = strchr(line, ' ');
        size_t arglen;
        if (arg) {
            *arg++ = '\0';
            arglen = (size_t)(line + len - arg);
        } else {
            arg = line + len;
            arglen = 0;
        }

        if (!strcmp(label, "ATTRIBUTE")) {
            if (!pending) continue;
            char *value = memchr(arg, ' ', arglen);
            size_t nlen = value ? (size_t)(value - arg) : arglen;
            char *name = xstrndup(arg, nlen);
            if (!attr_get(pending->attrs, pending->attr_n, name)) {
                char *v = value ? unescape(value + 1, arglen - nlen - 1, NULL, 1) : xstrdup("");
                attrs_add(&pending->attrs, &pending->attr_n, &pending->attr_cap, NULL, name, v);
                free(v);
            }
            free(name);
            continue;
        }

        flush_pending();

        if (!strcmp(label, "START_TAG") || !strcmp(label, "VOID_TAG") || !strcmp(label, "SELF_CLOSE")) {
            pending = xcalloc(1, sizeof *pending);
            pending->type = T_START;
            pending->name = unescape(arg, arglen, NULL, 1);
            pending->self_closing = !strcmp(label, "SELF_CLOSE");
        } else if (!strcmp(label, "END_TAG")) {
            feed_simple(T_END, arg, arglen);
        } else if (!strcmp(label, "TEXT")) {
            feed_simple(T_CHAR, arg, arglen);
        } else if (!strcmp(label, "COMMENT")) {
            feed_simple(T_COMMENT, arg, arglen);
        } else if (!strcmp(label, "DOCTYPE")) {
            feed_simple(T_DOCTYPE, arg, arglen);
        } else if (!strcmp(label, "UNTERMINATED")) {
        } else {
            fprintf(stderr, "unknown token '%s'\n", label);
        }
    }
    flush_pending();

    Token eof;
    memset(&eof, 0, sizeof eof);
    eof.type = T_EOF;
    feed(&eof);

    puts("#document");
    print_node(document, 0);
    progress_at(pt_total, pt_total);

    free(line);
    free(ptc);
    free(open_els);
    free(afe);
    free(tmpl_modes);
    free_all_nodes();
    return 0;
}
