#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "render-tree.h"

//reader

Line *lines;
int line_n, line_cap;

//probably some newline fuckery
void read_dump(FILE *fp) {
    char *buf = NULL;
    size_t cap = 0;
    ssize_t len;
    int cont = 0; // 1 ends with " and 2 ends with -->

    while ((len = getline(&buf, &cap, fp)) != -1) {
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
            buf[--len] = '\0';

        if (cont) {
            Line *prev = &lines[line_n - 1];
            size_t old = strlen(prev->content);
            prev->content = xrealloc(prev->content, old + len + 2);
            prev->content[old] = '\n';
            memcpy(prev->content + old + 1, buf, (size_t)len + 1);
            if ((cont == 1 && len > 0 && buf[len - 1] == '"') ||
                (cont == 2 && len >= 3 && !strcmp(buf + len - 3, "-->")))
                cont = 0;
            continue;
        }

        if (!strncmp(buf, "#document", 9) || !strncmp(buf, "#stylesheet", 11))
            continue;
        if (strncmp(buf, "| ", 2))
            continue;

        const char *p = buf + 2;
        int spaces = 0;
        while (*p == ' ') {
            spaces++;
            p++;
        }
        GROW(lines, line_n, line_cap);
        lines[line_n].depth = spaces / 2;
        lines[line_n].content = xstrdup(p);
        line_n++;

        const char *c = lines[line_n - 1].content;
        size_t cl = strlen(c);
        if (!strncmp(c, "<!--", 4)) {
            if (cl < 3 || strcmp(c + cl - 3, "-->"))
                cont = 2;
        } else {
            const char *eq = strchr(c, '=');
            if ((c[0] == '"' || (eq && eq[1] == '"')) &&
                (!cl || c[cl - 1] != '"'))
                cont = 1;
        }
    }
    free(buf);
}

//unqoute stuff
char *unquote(const char **p) {
    while (**p == ' ')
        (*p)++;
    if (**p != '"')
        return NULL;
    (*p)++;
    size_t n = 0, cap = 16;
    char *out = xcalloc(cap, 1);
    while (**p && **p != '"') {
        char e;
        if (**p == '\\' && (*p)[1]) {
            (*p)++;
            switch (**p) {
            case 'n': e = '\n'; break;
            case 'r': e = '\r'; break;
            case 't': e = '\t'; break;
            default: e = **p;
            }
            (*p)++;
        } else {
            e = **p;
            (*p)++;
        }
        if (n + 1 >= cap) {
            cap *= 2;
            out = xrealloc(out, cap);
        }
        out[n++] = e;
    }
    if (**p == '"')
        (*p)++;
    out[n] = '\0';
    return out;
}
