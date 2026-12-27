#define _GNU_SOURCE
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tokenize.h"
#include "common/common.h"

int main(void) {
    char *buf = read_all();
    if (!buf) { fprintf(stderr, "out of memory\n"); return 1; }
    const char *p = buf;
    const char *buf_end = p + g_buf_len;

    while (p < buf_end) {
        progress_at((long)(p - buf), (long)g_buf_len);
        if (starts_markup(p)) {
            //comments
            if (p + 3 < buf_end && !memcmp(p, "<!--", 4)) {
                const char *start = p + 4;
                size_t remain = buf_end - start;
                const char *end = memmem(start, remain, "-->", 3);
                if (end) {
                    emit_line("COMMENT", start, (size_t)(end - start));
                    p = end + 3;
                } else {
                    emit_line("COMMENT", start, remain);
                    break;
                }
                continue;
            }

            if (p + 1 < buf_end && p[1] == '!' && p + 8 < buf_end && !strncasecmp(p + 2, "doctype", 7)) {
                const char *start = p + 9;
                while (start < buf_end && IS_WS(*start)) start++;
                const char *end = start;
                while (end < buf_end && *end != '>') end++;
                if (end < buf_end) {
                    emit_line("DOCTYPE", start, (size_t)(end - start));
                    p = end + 1;
                } else {
                    emit_line("DOCTYPE", start, (size_t)(buf_end - start));
                    break;
                }
                continue;
            }

            if (p + 1 < buf_end && (p[1] == '!' || p[1] == '?')) {
                const char *start = p + (p[1] == '!' ? 2 : 1);
                const char *end = start;
                while (end < buf_end && *end != '>') end++;
                if (end < buf_end) {
                    emit_line("COMMENT", start, (size_t)(end - start));
                    p = end + 1;
                } else {
                    emit_line("COMMENT", start, (size_t)(buf_end - start));
                    break;
                }
                continue;
            }

            //start and end tags
            int is_end = (p[1] == '/');
            const char *ns = p + 1 + is_end;
            const char *ne = ns;
            while (ne < buf_end && !IS_WS(*ne) && *ne != '/' && *ne != '>') ne++;

            char name[256];
            size_t nl = (size_t)(ne - ns);
            if (nl > 255) nl = 255;
            for (size_t i = 0; i < nl; i++) name[i] = (char)tolower((unsigned char)ns[i]);
            name[nl] = '\0';

            int self_close;
            const char *end = parse_attrs(ne, 0, &self_close);
            if (!end) {
                printf("UNTERMINATED\n");
                break;
            }

            const char *label;
            if (is_end) {
                label = "END_TAG";
            } else if (is_void(name)) {
                label = "VOID_TAG";
            } else if (self_close) {
                label = "SELF_CLOSE";
            } else {
                label = "START_TAG";
            }
            printf("%s %s\n", label, name);
            if (!is_end) parse_attrs(ne, 1, &self_close);
            p = end;
            
            if (!is_end && (is_rawtext(name) || is_rcdata(name))) {
                size_t remain = buf_end - p;
                const char *close = find_close(p, remain, name);
                if (!close) close = buf_end;
                if (is_rcdata(name)) emit_text(p, (size_t)(close - p));
                else emit_text_raw(p, (size_t)(close - p));
                p = close;
            }
            continue;
        }
        const char *q = p + 1;
        while (q < buf_end && !starts_markup(q)) q++;
        emit_text(p, (size_t)(q - p));
        p = q;
    }

    progress_at((long)g_buf_len, (long)g_buf_len);
    free(buf);
    return 0;
}
