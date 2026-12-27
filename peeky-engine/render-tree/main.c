#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

//makes the render tree :O

#include "common/render-tree.h"

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: render-tree <cssom-dump> <dom-dump>\n");
        return 1;
    }

    FILE *f = open_input(argv[1]);
    read_dump(f);
    if (f != stdin)
        fclose(f);
    int i = 0;
    parse_css_level(0, &i);

    for (int k = 0; k < line_n; k++)
        free(lines[k].content);
    free(lines);
    lines = NULL;
    line_n = 0;
    line_cap = 0;
    f = open_input(argv[2]);
    read_dump(f);
    if (f != stdin)
        fclose(f);
    DomNode *doc = dom_parse();
    for (int k = 0; k < doc->kid_n; k++) prog_total += count_dom(doc->kids[k]);

    puts("#render-tree");
    for (int k = 0; k < doc->kid_n; k++)
        render_node(doc->kids[k], 0, NULL);
    progress_at(prog_total, prog_total);

    for (int k = 0; k < line_n; k++)
        free(lines[k].content);
    free(lines);
    for (int k = 0; k < rule_n; k++) {
        Rule *r = &rules[k];
        for (int c = 0; c < r->compiled.n; c++)
            free(r->compiled.complexes[c].parts);
        free(r->compiled.complexes);
        free(r->selector);
        for (int d = 0; d < r->decl_n; d++) {
            free(r->decls[d].prop);
            free(r->decls[d].value);
        }
        free(r->decls);
    }
    free(rules);
    return 0;
}
