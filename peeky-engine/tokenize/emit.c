#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tokenize.h"

void emit_line(const char *label, const char *s, size_t n) {
    fputs(label, stdout);
    putchar(' ');
    print_escaped(s, n);
    putchar('\n');
}
void emit_text(const char *s, size_t n) {
    if (n == 0) return;
    size_t dlen;
    char *dec = decode_entities(s, n, &dlen);
    if (!dec) return;
    fputs("TEXT ", stdout);
    print_escaped(dec, dlen);
    fputc('\n', stdout);
    free(dec);
}
//My code probably doesnt even work
void emit_text_raw(const char *s, size_t n) {
    if (n == 0) return;
    char */* Named: &amp; &lt; &gt; &quot; &#39; &apos; etc. */
buf = malloc(n * 4 + 1);
    if (!buf) return;
    size_t w = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\0') {
            memcpy(buf + w, "\xEF\xBF\xBD", 3);
            w += 3;
        } else {
            buf[w++] = s[i];
        }
    }
    fputs("TEXT ", stdout);
    print_escaped(buf, w);
    fputc('\n', stdout);
    free(buf);
}
