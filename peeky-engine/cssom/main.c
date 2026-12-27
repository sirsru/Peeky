#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/cssom.h"
#include "common/common.h"

//main >:3

int main(void) {
    char *buf = read_all();
    if (!buf) { fprintf(stderr, "out of memory\n"); return 1; }
    src = buf;

    tokenize(src, g_buf_len);

    Node root = {0};
    parse_rules(&root);
    for (int i = 0; i < root.kid_n; i++) prog_nodes_total += count_css_nodes(root.kids[i]);

    puts("#stylesheet");
    for (int i = 0; i < root.kid_n; i++)
        print_node(root.kids[i], 0);

    progress_at(100, 100);
    free(buf);
    free(toks);
    free(root.kids);
    free_all_nodes();
    return 0;
}
