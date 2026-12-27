#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//insertion modes

static void run_mode(Mode m, Token *t);

Mode mode, orig_mode;
int frameset_ok = 1, quirks, foster;
char *ptc;
size_t ptc_len, ptc_cap;
int ptc_nonws;

static void tok_set_name(Token *t, const char *name) {
    free(t->name);
    t->name = xstrdup(name);
}

static void mode_initial(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) return;
            break;
        case T_COMMENT:
            add_comment(document, NULL, t->data, t->len);
            return;
        case T_DOCTYPE: {
            Node *d = node_new(N_DOCTYPE);
            d->name = xstrdup(t->dt_name ? t->dt_name : "");
            d->pubid = t->dt_pub ? xstrdup(t->dt_pub) : NULL;
            d->sysid = t->dt_sys ? xstrdup(t->dt_sys) : NULL;
            node_insert(document, d, NULL);
            quirks = doctype_is_quirks(t);
            mode = M_BEFORE_HTML;
            return;
        }
        default:
            break;
    }
    quirks = 1;
    mode = M_BEFORE_HTML;
    process_token(t);
}

static void mode_before_html(Token *t) {
    switch (t->type) {
        case T_DOCTYPE:
            return;
        case T_COMMENT:
            add_comment(document, NULL, t->data, t->len);
            return;
        case T_CHAR:
            if (tok_ws(t)) return;
            break;
        case T_START:
            if (!strcmp(t->name, "html")) {
                Node *e = create_element(NS_HTML, "html", t->attrs, t->attr_n);
                node_insert(document, e, NULL);
                push(e);
                mode = M_BEFORE_HEAD;
                return;
            }
            break;
        case T_END:
            if (!name_in(t->name, (const char *const[]){"head", "body", "html", "br", NULL})) return;
            break;
        default:
            break;
    }
    Node *e = create_element(NS_HTML, "html", NULL, 0);
    node_insert(document, e, NULL);
    push(e);
    mode = M_BEFORE_HEAD;
    process_token(t);
}

static void mode_before_head(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) return;
            break;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(t->name, "head")) {
                head_ptr = insert_html(t);
                mode = M_IN_HEAD;
                return;
            }
            break;
        case T_END:
            if (!name_in(t->name, (const char *const[]){"head", "body", "html", "br", NULL})) return;
            break;
        default:
            break;
    }
    head_ptr = insert_html_named("head");
    mode = M_IN_HEAD;
    process_token(t);
}

static void mode_in_head(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) { insert_chars(t->data, t->len); return; }
            break;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_START: {
            const char *n = t->name;
            if (!strcmp(n, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(n, "base") || !strcmp(n, "basefont") || !strcmp(n, "bgsound") ||
                !strcmp(n, "link") || !strcmp(n, "meta")) {
                insert_html(t);
                pop();
                return;
            }
            if (!strcmp(n, "title") || !strcmp(n, "noscript") || !strcmp(n, "noframes") ||
                !strcmp(n, "style")) {
                generic_raw(t);
                return;
            }
            if (!strcmp(n, "script")) {
                insert_html(t);
                orig_mode = mode;
                mode = M_TEXT;
                return;
            }
            if (!strcmp(n, "template")) {
                insert_html(t);
                afe_marker();
                frameset_ok = 0;
                mode = M_IN_TEMPLATE;
                tmpl_push(M_IN_TEMPLATE);
                return;
            }
            if (!strcmp(n, "head")) return;
            break;
        }
        case T_END: {
            const char *n = t->name;
            if (!strcmp(n, "head")) {
                pop();
                mode = M_AFTER_HEAD;
                return;
            }
            if (!strcmp(n, "template")) {
                if (!has_template()) return;
                gen_implied_thorough();
                pop_until_html("template");
                afe_clear_to_marker();
                tmpl_pop();
                reset_mode();
                return;
            }
            if (strcmp(n, "body") && strcmp(n, "html") && strcmp(n, "br")) return;
            break;
        }
        default:
            break;
    }
    pop();
    mode = M_AFTER_HEAD;
    process_token(t);
}

static void mode_after_head(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) { insert_chars(t->data, t->len); return; }
            break;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_START: {
            const char *n = t->name;
            if (!strcmp(n, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(n, "body")) {
                insert_html(t);
                frameset_ok = 0;
                mode = M_IN_BODY;
                return;
            }
            if (!strcmp(n, "frameset")) {
                insert_html(t);
                mode = M_IN_FRAMESET;
                return;
            }
            if (name_in(n, L_HEAD_START)) {
                push(head_ptr);
                run_mode(M_IN_HEAD, t);
                stack_remove(head_ptr);
                return;
            }
            if (!strcmp(n, "head")) return;
            break;
        }
        case T_END: {
            const char *n = t->name;
            if (!strcmp(n, "template")) { run_mode(M_IN_HEAD, t); return; }
            if (strcmp(n, "body") && strcmp(n, "html") && strcmp(n, "br")) return;
            break;
        }
        default:
            break;
    }
    insert_html_named("body");
    mode = M_IN_BODY;
    process_token(t);
}

static void any_other_end_tag(const Token *t) {
    for (int i = open_n - 1; i >= 0; i--) {
        Node *n = open_els[i];
        if (is_html(n, t->name)) {
            gen_implied(t->name);
            open_n = i;
            return;
        }
        if (is_special(n)) return;
    }
}

static void in_body_start(Token *t);

static void in_body_end(Token *t) {
    const char *n = t->name;

    if (!strcmp(n, "template")) { run_mode(M_IN_HEAD, t); return; }
    if (!strcmp(n, "body")) {
        if (!has_in_scope("body", SC_DEFAULT)) return;
        mode = M_AFTER_BODY;
        return;
    }
    if (!strcmp(n, "html")) {
        if (!has_in_scope("body", SC_DEFAULT)) return;
        mode = M_AFTER_BODY;
        process_token(t);
        return;
    }
    if (name_in(n, L_VOID_BODY)) return;
    if (name_in(n, L_END_BLOCK)) {
        if (!has_in_scope(n, SC_DEFAULT)) return;
        gen_implied(NULL);
        pop_until_html(n);
        return;
    }
    if (!strcmp(n, "form")) {
        if (!has_template()) {
            Node *nd = form_ptr;
            form_ptr = NULL;
            if (!nd || !has_node_in_scope(nd, SC_DEFAULT)) return;
            gen_implied(NULL);
            stack_remove(nd);
        } else {
            if (!has_in_scope("form", SC_DEFAULT)) return;
            gen_implied(NULL);
            pop_until_html("form");
        }
        return;
    }
    if (!strcmp(n, "p")) {
        if (!has_in_scope("p", SC_BUTTON)) insert_html_named("p");
        close_p();
        return;
    }
    if (!strcmp(n, "li")) {
        if (!has_in_scope("li", SC_LIST_ITEM)) return;
        gen_implied("li");
        pop_until_html("li");
        return;
    }
    if (!strcmp(n, "dd") || !strcmp(n, "dt")) {
        if (!has_in_scope(n, SC_DEFAULT)) return;
        gen_implied(n);
        pop_until_html(n);
        return;
    }
    if (name_in(n, L_HEADINGS)) {
        if (!has_in_scope_list(L_HEADINGS, SC_DEFAULT)) return;
        gen_implied(NULL);
        pop_until_html_in(L_HEADINGS);
        return;
    }
    if (name_in(n, L_FORMATTING)) {
        if (!adoption_agency(n)) any_other_end_tag(t);
        return;
    }
    if (!strcmp(n, "applet") || !strcmp(n, "marquee") || !strcmp(n, "object")) {
        if (!has_in_scope(n, SC_DEFAULT)) return;
        gen_implied(NULL);
        pop_until_html(n);
        afe_clear_to_marker();
        return;
    }
    any_other_end_tag(t);
}

static void in_body_start(Token *t) {
    const char *n = t->name;

    if (!strcmp(n, "html")) {
        if (has_template()) return;
        add_missing_attrs(open_els[0], t);
        return;
    }
    if (name_in(n, L_HEAD_START)) { run_mode(M_IN_HEAD, t); return; }
    if (!strcmp(n, "body")) {
        if (open_n < 2 || !is_html(open_els[1], "body") || has_template()) return;
        frameset_ok = 0;
        add_missing_attrs(open_els[1], t);
        return;
    }
    if (!strcmp(n, "frameset")) {
        if (open_n < 2 || !is_html(open_els[1], "body")) return;
        if (!frameset_ok) return;
        node_detach(open_els[1]);
        open_n = 1;
        insert_html(t);
        mode = M_IN_FRAMESET;
        return;
    }
    if (name_in(n, L_BLOCK_P)) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        return;
    }
    if (name_in(n, L_HEADINGS)) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        if (is_html_in(cur(), L_HEADINGS)) pop();
        insert_html(t);
        return;
    }
    if (!strcmp(n, "pre") || !strcmp(n, "listing")) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        skip_lf = 1;
        frameset_ok = 0;
        return;
    }
    if (!strcmp(n, "form")) {
        if (form_ptr && !has_template()) return;
        if (has_in_scope("p", SC_BUTTON)) close_p();
        Node *e = insert_html(t);
        if (!has_template()) form_ptr = e;
        return;
    }
    if (!strcmp(n, "li")) {
        frameset_ok = 0;
        for (int i = open_n - 1; i >= 0; i--) {
            Node *nd = open_els[i];
            if (is_html(nd, "li")) {
                gen_implied("li");
                pop_until_html("li");
                break;
            }
            if (is_special(nd) && !is_html(nd, "address") && !is_html(nd, "div") && !is_html(nd, "p")) break;
        }
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        return;
    }
    if (!strcmp(n, "dd") || !strcmp(n, "dt")) {
        frameset_ok = 0;
        for (int i = open_n - 1; i >= 0; i--) {
            Node *nd = open_els[i];
            if (is_html(nd, "dd") || is_html(nd, "dt")) {
                gen_implied(nd->name);
                pop_until_html(nd->name);
                break;
            }
            if (is_special(nd) && !is_html(nd, "address") && !is_html(nd, "div") && !is_html(nd, "p")) break;
        }
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        return;
    }
    if (!strcmp(n, "plaintext")) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        return;
    }
    if (!strcmp(n, "button")) {
        if (has_in_scope("button", SC_DEFAULT)) {
            gen_implied(NULL);
            pop_until_html("button");
        }
        reconstruct_afe();
        insert_html(t);
        frameset_ok = 0;
        return;
    }
    if (!strcmp(n, "a")) {
        Node *ae = NULL;
        for (int i = afe_n - 1; i >= 0 && afe[i]; i--) {
            if (is_html(afe[i], "a")) { ae = afe[i]; break; }
        }
        if (ae) {
            adoption_agency("a");
            afe_remove(ae);
            stack_remove(ae);
        }
        reconstruct_afe();
        afe_push(insert_html(t));
        return;
    }
    if (name_in(n, L_FMT_SIMPLE)) {
        reconstruct_afe();
        afe_push(insert_html(t));
        return;
    }
    if (!strcmp(n, "nobr")) {
        reconstruct_afe();
        if (has_in_scope("nobr", SC_DEFAULT)) {
            adoption_agency("nobr");
            reconstruct_afe();
        }
        afe_push(insert_html(t));
        return;
    }
    if (!strcmp(n, "applet") || !strcmp(n, "marquee") || !strcmp(n, "object")) {
        reconstruct_afe();
        insert_html(t);
        afe_marker();
        frameset_ok = 0;
        return;
    }
    if (!strcmp(n, "table")) {
        if (!quirks && has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        frameset_ok = 0;
        mode = M_IN_TABLE;
        return;
    }
    if (name_in(n, L_VOID_BODY)) {
        reconstruct_afe();
        insert_html(t);
        pop();
        frameset_ok = 0;
        return;
    }
    if (!strcmp(n, "input")) {
        reconstruct_afe();
        insert_html(t);
        pop();
        const char *type = attr_get(t->attrs, t->attr_n, "type");
        if (!type || strcasecmp(type, "hidden")) frameset_ok = 0;
        return;
    }
    if (name_in(n, L_PARAM)) {
        insert_html(t);
        pop();
        return;
    }
    if (!strcmp(n, "hr")) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        insert_html(t);
        pop();
        frameset_ok = 0;
        return;
    }
    if (!strcmp(n, "image")) {
        tok_set_name(t, "img");
        in_body_start(t);
        return;
    }
    if (!strcmp(n, "textarea")) {
        insert_html(t);
        skip_lf = 1;
        orig_mode = mode;
        frameset_ok = 0;
        mode = M_TEXT;
        return;
    }
    if (!strcmp(n, "xmp")) {
        if (has_in_scope("p", SC_BUTTON)) close_p();
        reconstruct_afe();
        frameset_ok = 0;
        generic_raw(t);
        return;
    }
    if (!strcmp(n, "iframe")) {
        frameset_ok = 0;
        generic_raw(t);
        return;
    }
    if (!strcmp(n, "noembed") || !strcmp(n, "noscript")) {
        generic_raw(t);
        return;
    }
    if (!strcmp(n, "select")) {
        reconstruct_afe();
        insert_html(t);
        frameset_ok = 0;
        if (mode == M_IN_TABLE || mode == M_IN_CAPTION || mode == M_IN_TABLE_BODY ||
            mode == M_IN_ROW || mode == M_IN_CELL)
            mode = M_IN_SELECT_IN_TABLE;
        else
            mode = M_IN_SELECT;
        return;
    }
    if (!strcmp(n, "optgroup") || !strcmp(n, "option")) {
        if (is_html(cur(), "option")) pop();
        reconstruct_afe();
        insert_html(t);
        return;
    }
    if (!strcmp(n, "rb") || !strcmp(n, "rtc")) {
        if (has_in_scope("ruby", SC_DEFAULT)) gen_implied(NULL);
        insert_html(t);
        return;
    }
    if (!strcmp(n, "rp") || !strcmp(n, "rt")) {
        if (has_in_scope("ruby", SC_DEFAULT)) gen_implied("rtc");
        insert_html(t);
        return;
    }
    if (!strcmp(n, "math") || !strcmp(n, "svg")) {
        reconstruct_afe();
        insert_foreign(t, n[0] == 'm' ? NS_MATHML : NS_SVG);
        if (t->self_closing) pop();
        return;
    }
    if (name_in(n, L_BODY_IGNORE)) return;

    reconstruct_afe();
    insert_html(t);
}

static void mode_in_body(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (t->ck == CK_NUL) return;
            reconstruct_afe();
            insert_chars(t->data, t->len);
            if (t->ck == CK_OTHER) frameset_ok = 0;
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_EOF:
            if (tmpl_n > 0) run_mode(M_IN_TEMPLATE, t);
            return;
        case T_START:
            in_body_start(t);
            return;
        case T_END:
            in_body_end(t);
            return;
    }
}

static void mode_text(Token *t) {
    switch (t->type) {
        case T_CHAR:
            insert_chars(t->data, t->len);
            return;
        case T_EOF:
            pop();
            mode = orig_mode;
            process_token(t);
            return;
        case T_END:
            pop();
            mode = orig_mode;
            return;
        default:
            return;
    }
}

static void table_anything_else(Token *t) {
    foster = 1;
    run_mode(M_IN_BODY, t);
    foster = 0;
}

static void mode_in_table(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (is_html_in(cur(), L_TEXT_TABLE)) {
                ptc_len = 0;
                ptc_nonws = 0;
                orig_mode = mode;
                mode = M_IN_TABLE_TEXT;
                process_token(t);
                return;
            }
            table_anything_else(t);
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_EOF:
            run_mode(M_IN_BODY, t);
            return;
        case T_START: {
            const char *n = t->name;
            if (!strcmp(n, "caption")) {
                clear_to_context(L_TABLE_CTX);
                afe_marker();
                insert_html(t);
                mode = M_IN_CAPTION;
                return;
            }
            if (!strcmp(n, "colgroup")) {
                clear_to_context(L_TABLE_CTX);
                insert_html(t);
                mode = M_IN_COLUMN_GROUP;
                return;
            }
            if (!strcmp(n, "col")) {
                clear_to_context(L_TABLE_CTX);
                insert_html_named("colgroup");
                mode = M_IN_COLUMN_GROUP;
                process_token(t);
                return;
            }
            if (name_in(n, L_TABLE_SECTION)) {
                clear_to_context(L_TABLE_CTX);
                insert_html(t);
                mode = M_IN_TABLE_BODY;
                return;
            }
            if (!strcmp(n, "td") || !strcmp(n, "th") || !strcmp(n, "tr")) {
                clear_to_context(L_TABLE_CTX);
                insert_html_named("tbody");
                mode = M_IN_TABLE_BODY;
                process_token(t);
                return;
            }
            if (!strcmp(n, "table")) {
                if (!has_in_scope("table", SC_TABLE)) return;
                pop_until_html("table");
                reset_mode();
                process_token(t);
                return;
            }
            if (!strcmp(n, "style") || !strcmp(n, "script") || !strcmp(n, "template")) {
                run_mode(M_IN_HEAD, t);
                return;
            }
            if (!strcmp(n, "input")) {
                const char *type = attr_get(t->attrs, t->attr_n, "type");
                if (!type || strcasecmp(type, "hidden")) { table_anything_else(t); return; }
                insert_html(t);
                pop();
                return;
            }
            if (!strcmp(n, "form")) {
                if (has_template() || form_ptr) return;
                form_ptr = insert_html(t);
                pop();
                return;
            }
            table_anything_else(t);
            return;
        }
        case T_END: {
            const char *n = t->name;
            if (!strcmp(n, "table")) {
                if (!has_in_scope("table", SC_TABLE)) return;
                pop_until_html("table");
                reset_mode();
                return;
            }
            if (!strcmp(n, "body") || !strcmp(n, "caption") || !strcmp(n, "col") ||
                !strcmp(n, "colgroup") || !strcmp(n, "html") || name_in(n, L_TABLE_SECTION) ||
                !strcmp(n, "td") || !strcmp(n, "th") || !strcmp(n, "tr"))
                return;
            if (!strcmp(n, "template")) { run_mode(M_IN_HEAD, t); return; }
            table_anything_else(t);
            return;
        }
    }
}

static void mode_in_table_text(Token *t) {
    if (t->type == T_CHAR) {
        if (t->ck == CK_NUL) return;
        if (ptc_len + t->len > ptc_cap) {
            ptc_cap = (ptc_len + t->len) * 2 + 16;
            ptc = xrealloc(ptc, ptc_cap);
        }
        memcpy(ptc + ptc_len, t->data, t->len);
        ptc_len += t->len;
        if (t->ck == CK_OTHER) ptc_nonws = 1;
        return;
    }
    if (ptc_len) {
        if (ptc_nonws) {
            foster = 1;
            reconstruct_afe();
            insert_chars(ptc, ptc_len);
            frameset_ok = 0;
            foster = 0;
        } else {
            insert_chars(ptc, ptc_len);
        }
    }
    ptc_len = 0;
    ptc_nonws = 0;
    mode = orig_mode;
    process_token(t);
}

static void mode_in_caption(Token *t) {
    if (t->type == T_END) {
        const char *n = t->name;
        if (!strcmp(n, "caption")) {
            if (!has_in_scope("caption", SC_TABLE)) return;
            gen_implied(NULL);
            pop_until_html("caption");
            afe_clear_to_marker();
            mode = M_IN_TABLE;
            return;
        }
        if (!strcmp(n, "table")) {
            if (!has_in_scope("caption", SC_TABLE)) return;
            gen_implied(NULL);
            pop_until_html("caption");
            afe_clear_to_marker();
            mode = M_IN_TABLE;
            process_token(t);
            return;
        }
        if (!strcmp(n, "body") || !strcmp(n, "col") || !strcmp(n, "colgroup") || !strcmp(n, "html") ||
            name_in(n, L_TABLE_SECTION) || !strcmp(n, "td") || !strcmp(n, "th") || !strcmp(n, "tr"))
            return;
    }
    if (t->type == T_START) {
        const char *n = t->name;
        if (!strcmp(n, "caption") || !strcmp(n, "col") || !strcmp(n, "colgroup") ||
            name_in(n, L_TABLE_SECTION) || !strcmp(n, "td") || !strcmp(n, "th") || !strcmp(n, "tr")) {
            if (!has_in_scope("caption", SC_TABLE)) return;
            gen_implied(NULL);
            pop_until_html("caption");
            afe_clear_to_marker();
            mode = M_IN_TABLE;
            process_token(t);
            return;
        }
    }
    run_mode(M_IN_BODY, t);
}

static void mode_in_column_group(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) { insert_chars(t->data, t->len); return; }
            break;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_EOF:
            run_mode(M_IN_BODY, t);
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(t->name, "col")) {
                insert_html(t);
                pop();
                return;
            }
            if (!strcmp(t->name, "template")) { run_mode(M_IN_HEAD, t); return; }
            break;
        case T_END:
            if (!strcmp(t->name, "colgroup")) {
                if (!is_html(cur(), "colgroup")) return;
                pop();
                mode = M_IN_TABLE;
                return;
            }
            if (!strcmp(t->name, "col")) return;
            if (!strcmp(t->name, "template")) { run_mode(M_IN_HEAD, t); return; }
            break;
    }
    if (!is_html(cur(), "colgroup")) return;
    pop();
    mode = M_IN_TABLE;
    process_token(t);
}

static void mode_in_table_body(Token *t) {
    if (t->type == T_START) {
        const char *n = t->name;
        if (!strcmp(n, "tr")) {
            clear_to_context(L_TBODY_CTX);
            insert_html(t);
            mode = M_IN_ROW;
            return;
        }
        if (!strcmp(n, "th") || !strcmp(n, "td")) {
            clear_to_context(L_TBODY_CTX);
            insert_html_named("tr");
            mode = M_IN_ROW;
            process_token(t);
            return;
        }
        if (!strcmp(n, "caption") || !strcmp(n, "col") || !strcmp(n, "colgroup") ||
            name_in(n, L_TABLE_SECTION)) {
            if (!has_in_scope_list(L_TABLE_SECTION, SC_TABLE)) return;
            clear_to_context(L_TBODY_CTX);
            pop();
            mode = M_IN_TABLE;
            process_token(t);
            return;
        }
    } else if (t->type == T_END) {
        const char *n = t->name;
        if (name_in(n, L_TABLE_SECTION)) {
            if (!has_in_scope(n, SC_TABLE)) return;
            clear_to_context(L_TBODY_CTX);
            pop();
            mode = M_IN_TABLE;
            return;
        }
        if (!strcmp(n, "table")) {
            if (!has_in_scope_list(L_TABLE_SECTION, SC_TABLE)) return;
            clear_to_context(L_TBODY_CTX);
            pop();
            mode = M_IN_TABLE;
            process_token(t);
            return;
        }
        if (!strcmp(n, "body") || !strcmp(n, "caption") || !strcmp(n, "col") ||
            !strcmp(n, "colgroup") || !strcmp(n, "html") || !strcmp(n, "td") ||
            !strcmp(n, "th") || !strcmp(n, "tr"))
            return;
    }
    run_mode(M_IN_TABLE, t);
}

static void mode_in_row(Token *t) {
    if (t->type == T_START) {
        const char *n = t->name;
        if (!strcmp(n, "th") || !strcmp(n, "td")) {
            clear_to_context(L_ROW_CTX);
            insert_html(t);
            mode = M_IN_CELL;
            afe_marker();
            return;
        }
        if (!strcmp(n, "caption") || !strcmp(n, "col") || !strcmp(n, "colgroup") ||
            name_in(n, L_TABLE_SECTION) || !strcmp(n, "tr")) {
            if (!has_in_scope("tr", SC_TABLE)) return;
            clear_to_context(L_ROW_CTX);
            pop();
            mode = M_IN_TABLE_BODY;
            process_token(t);
            return;
        }
    } else if (t->type == T_END) {
        const char *n = t->name;
        if (!strcmp(n, "tr")) {
            if (!has_in_scope("tr", SC_TABLE)) return;
            clear_to_context(L_ROW_CTX);
            pop();
            mode = M_IN_TABLE_BODY;
            return;
        }
        if (!strcmp(n, "table")) {
            if (!has_in_scope("tr", SC_TABLE)) return;
            clear_to_context(L_ROW_CTX);
            pop();
            mode = M_IN_TABLE_BODY;
            process_token(t);
            return;
        }
        if (name_in(n, L_TABLE_SECTION)) {
            if (!has_in_scope(n, SC_TABLE)) return;
            if (!has_in_scope("tr", SC_TABLE)) return;
            clear_to_context(L_ROW_CTX);
            pop();
            mode = M_IN_TABLE_BODY;
            process_token(t);
            return;
        }
        if (!strcmp(n, "body") || !strcmp(n, "caption") || !strcmp(n, "col") ||
            !strcmp(n, "colgroup") || !strcmp(n, "html") || !strcmp(n, "td") || !strcmp(n, "th"))
            return;
    }
    run_mode(M_IN_TABLE, t);
}

static void close_cell(void) {
    gen_implied(NULL);
    pop_until_html_in(L_CELLS);
    afe_clear_to_marker();
    mode = M_IN_ROW;
}

static void mode_in_cell(Token *t) {
    if (t->type == T_END) {
        const char *n = t->name;
        if (!strcmp(n, "td") || !strcmp(n, "th")) {
            if (!has_in_scope(n, SC_TABLE)) return;
            gen_implied(NULL);
            pop_until_html(n);
            afe_clear_to_marker();
            mode = M_IN_ROW;
            return;
        }
        if (!strcmp(n, "body") || !strcmp(n, "caption") || !strcmp(n, "col") ||
            !strcmp(n, "colgroup") || !strcmp(n, "html"))
            return;
        if (!strcmp(n, "table") || name_in(n, L_TABLE_SECTION) || !strcmp(n, "tr")) {
            if (!has_in_scope(n, SC_TABLE)) return;
            close_cell();
            process_token(t);
            return;
        }
    } else if (t->type == T_START) {
        const char *n = t->name;
        if (!strcmp(n, "caption") || !strcmp(n, "col") || !strcmp(n, "colgroup") ||
            name_in(n, L_TABLE_SECTION) || !strcmp(n, "td") || !strcmp(n, "th") || !strcmp(n, "tr")) {
            if (!has_in_scope_list(L_CELLS, SC_TABLE)) return;
            close_cell();
            process_token(t);
            return;
        }
    }
    run_mode(M_IN_BODY, t);
}

static void mode_in_select(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (t->ck == CK_NUL) return;
            insert_chars(t->data, t->len);
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_EOF:
            run_mode(M_IN_BODY, t);
            return;
        case T_START: {
            const char *n = t->name;
            if (!strcmp(n, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(n, "option")) {
                if (is_html(cur(), "option")) pop();
                insert_html(t);
                return;
            }
            if (!strcmp(n, "optgroup")) {
                if (is_html(cur(), "option")) pop();
                if (is_html(cur(), "optgroup")) pop();
                insert_html(t);
                return;
            }
            if (!strcmp(n, "hr")) {
                if (is_html(cur(), "option")) pop();
                if (is_html(cur(), "optgroup")) pop();
                insert_html(t);
                pop();
                return;
            }
            if (!strcmp(n, "select")) {
                if (!has_in_scope("select", SC_SELECT)) return;
                pop_until_html("select");
                reset_mode();
                return;
            }
            if (!strcmp(n, "input") || !strcmp(n, "keygen") || !strcmp(n, "textarea")) {
                if (!has_in_scope("select", SC_SELECT)) return;
                pop_until_html("select");
                reset_mode();
                process_token(t);
                return;
            }
            if (!strcmp(n, "script") || !strcmp(n, "template")) { run_mode(M_IN_HEAD, t); return; }
            return;
        }
        case T_END: {
            const char *n = t->name;
            if (!strcmp(n, "optgroup")) {
                if (is_html(cur(), "option") && open_n >= 2 && is_html(open_els[open_n - 2], "optgroup")) pop();
                if (is_html(cur(), "optgroup")) pop();
                return;
            }
            if (!strcmp(n, "option")) {
                if (is_html(cur(), "option")) pop();
                return;
            }
            if (!strcmp(n, "select")) {
                if (!has_in_scope("select", SC_SELECT)) return;
                pop_until_html("select");
                reset_mode();
                return;
            }
            if (!strcmp(n, "template")) { run_mode(M_IN_HEAD, t); return; }
            return;
        }
    }
}

static void mode_in_select_in_table(Token *t) {
    static const char *const L_TBL[] = {"caption", "table", "tbody", "tfoot", "thead", "tr", "td", "th", NULL};
    if (tok_start_in(t, L_TBL)) {
        pop_until_html("select");
        reset_mode();
        process_token(t);
        return;
    }
    if (tok_end_in(t, L_TBL)) {
        if (!has_in_scope(t->name, SC_TABLE)) return;
        pop_until_html("select");
        reset_mode();
        process_token(t);
        return;
    }
    run_mode(M_IN_SELECT, t);
}

static void mode_in_template(Token *t) {
    switch (t->type) {
        case T_CHAR:
        case T_COMMENT:
        case T_DOCTYPE:
            run_mode(M_IN_BODY, t);
            return;
        case T_START: {
            const char *n = t->name;
            if (name_in(n, L_HEAD_START)) { run_mode(M_IN_HEAD, t); return; }
            Mode m = M_IN_BODY;
            if (!strcmp(n, "caption") || !strcmp(n, "colgroup") || name_in(n, L_TABLE_SECTION)) m = M_IN_TABLE;
            else if (!strcmp(n, "col")) m = M_IN_COLUMN_GROUP;
            else if (!strcmp(n, "tr")) m = M_IN_TABLE_BODY;
            else if (!strcmp(n, "td") || !strcmp(n, "th")) m = M_IN_ROW;
            tmpl_pop();
            tmpl_push(m);
            mode = m;
            process_token(t);
            return;
        }
        case T_END:
            if (!strcmp(t->name, "template")) { run_mode(M_IN_HEAD, t); return; }
            return;
        case T_EOF:
            if (!has_template()) return;
            pop_until_html("template");
            afe_clear_to_marker();
            tmpl_pop();
            reset_mode();
            process_token(t);
            return;
    }
}

static void mode_after_body(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) { run_mode(M_IN_BODY, t); return; }
            break;
        case T_COMMENT:
            add_comment(open_els[0], NULL, t->data, t->len);
            return;
        case T_DOCTYPE:
            return;
        case T_EOF:
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            break;
        case T_END:
            if (!strcmp(t->name, "html")) {
                mode = M_AFTER_AFTER_BODY;
                return;
            }
            break;
    }
    mode = M_IN_BODY;
    process_token(t);
}

static void mode_in_frameset(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) insert_chars(t->data, t->len);
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(t->name, "frameset")) { insert_html(t); return; }
            if (!strcmp(t->name, "frame")) {
                insert_html(t);
                pop();
                return;
            }
            if (!strcmp(t->name, "noframes")) { run_mode(M_IN_HEAD, t); return; }
            return;
        case T_END:
            if (!strcmp(t->name, "frameset")) {
                if (open_n == 1) return;
                pop();
                if (!is_html(cur(), "frameset")) mode = M_AFTER_FRAMESET;
            }
            return;
        default:
            return;
    }
}

static void mode_after_frameset(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (tok_ws(t)) insert_chars(t->data, t->len);
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(t->name, "noframes")) { run_mode(M_IN_HEAD, t); return; }
            return;
        case T_END:
            if (!strcmp(t->name, "html")) mode = M_AFTER_AFTER_FRAMESET;
            return;
        default:
            return;
    }
}

static void mode_after_after_body(Token *t) {
    switch (t->type) {
        case T_COMMENT:
            add_comment(document, NULL, t->data, t->len);
            return;
        case T_DOCTYPE:
            run_mode(M_IN_BODY, t);
            return;
        case T_CHAR:
            if (tok_ws(t)) { run_mode(M_IN_BODY, t); return; }
            break;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            break;
        case T_EOF:
            return;
        default:
            break;
    }
    mode = M_IN_BODY;
    process_token(t);
}

static void mode_after_after_frameset(Token *t) {
    switch (t->type) {
        case T_COMMENT:
            add_comment(document, NULL, t->data, t->len);
            return;
        case T_DOCTYPE:
            run_mode(M_IN_BODY, t);
            return;
        case T_CHAR:
            if (tok_ws(t)) run_mode(M_IN_BODY, t);
            return;
        case T_START:
            if (!strcmp(t->name, "html")) { run_mode(M_IN_BODY, t); return; }
            if (!strcmp(t->name, "noframes")) { run_mode(M_IN_HEAD, t); return; }
            return;
        default:
            return;
    }
}

static void foreign_breakout(Token *t) {
    while (open_n > 1) {
        Node *n = cur();
        if (n->ns == NS_HTML || is_mathml_text_ip(n) || is_html_ip(n)) break;
        pop();
    }
    process_token(t);
}

static void foreign_content(Token *t) {
    switch (t->type) {
        case T_CHAR:
            if (t->ck == CK_NUL) {
                insert_chars("\xEF\xBF\xBD", 3);
                return;
            }
            insert_chars(t->data, t->len);
            if (t->ck == CK_OTHER) frameset_ok = 0;
            return;
        case T_COMMENT:
            insert_comment_tok(t);
            return;
        case T_DOCTYPE:
            return;
        case T_START: {
            const char *n = t->name;
            if (name_in(n, L_BREAKOUT) ||
                (!strcmp(n, "font") && (attr_get(t->attrs, t->attr_n, "color") ||
                                        attr_get(t->attrs, t->attr_n, "face") ||
                                        attr_get(t->attrs, t->attr_n, "size")))) {
                foreign_breakout(t);
                return;
            }
            Ns ns = cur()->ns;
            insert_foreign(t, ns);
            if (t->self_closing) pop();
            return;
        }
        case T_END: {
            const char *n = t->name;
            if (!strcmp(n, "br") || !strcmp(n, "p")) {
                foreign_breakout(t);
                return;
            }
            if (!strcmp(n, "script") && is_el(cur(), NS_SVG, "script")) {
                pop();
                return;
            }
            int i = open_n - 1;
            for (;;) {
                if (i == 0) return;
                if (!strcasecmp(open_els[i]->name, n)) {
                    open_n = i;
                    return;
                }
                i--;
                if (open_els[i]->ns != NS_HTML) continue;
                run_mode(mode, t);
                return;
            }
        }
        default:
            return;
    }
}

static void run_mode(Mode m, Token *t) {
    switch (m) {
        case M_INITIAL:             mode_initial(t); break;
        case M_BEFORE_HTML:         mode_before_html(t); break;
        case M_BEFORE_HEAD:         mode_before_head(t); break;
        case M_IN_HEAD:             mode_in_head(t); break;
        case M_AFTER_HEAD:          mode_after_head(t); break;
        case M_IN_BODY:             mode_in_body(t); break;
        case M_TEXT:                mode_text(t); break;
        case M_IN_TABLE:            mode_in_table(t); break;
        case M_IN_TABLE_TEXT:       mode_in_table_text(t); break;
        case M_IN_CAPTION:          mode_in_caption(t); break;
        case M_IN_COLUMN_GROUP:     mode_in_column_group(t); break;
        case M_IN_TABLE_BODY:       mode_in_table_body(t); break;
        case M_IN_ROW:              mode_in_row(t); break;
        case M_IN_CELL:             mode_in_cell(t); break;
        case M_IN_SELECT:           mode_in_select(t); break;
        case M_IN_SELECT_IN_TABLE:  mode_in_select_in_table(t); break;
        case M_IN_TEMPLATE:         mode_in_template(t); break;
        case M_AFTER_BODY:          mode_after_body(t); break;
        case M_IN_FRAMESET:         mode_in_frameset(t); break;
        case M_AFTER_FRAMESET:      mode_after_frameset(t); break;
        case M_AFTER_AFTER_BODY:    mode_after_after_body(t); break;
        case M_AFTER_AFTER_FRAMESET: mode_after_after_frameset(t); break;
    }
}

static int use_html_rules(const Token *t) {
    const Node *n = cur();
    if (!n || n->ns == NS_HTML || t->type == T_EOF) return 1;
    if (is_mathml_text_ip(n)) {
        if (t->type == T_START && strcmp(t->name, "mglyph") && strcmp(t->name, "malignmark")) return 1;
        if (t->type == T_CHAR) return 1;
    }
    if (n->ns == NS_MATHML && !strcmp(n->name, "annotation-xml") && tok_is_start(t, "svg")) return 1;
    if (is_html_ip(n) && (t->type == T_START || t->type == T_CHAR)) return 1;
    return 0;
}

void process_token(Token *t) {
    if (use_html_rules(t)) run_mode(mode, t);
    else foreign_content(t);
}
