#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//insterting nodes

Node *head_ptr, *form_ptr;

Loc approp_place(Node *override) {
    Node *target = override ? override : cur();
    Loc loc = {target, NULL};

    if (foster && is_html_in(target, L_TEXT_TABLE) && !is_html(target, "template")) {
        int ti = -1, tpi = -1;
        for (int i = open_n - 1; i >= 0; i--) {
            if (tpi < 0 && is_html(open_els[i], "template")) tpi = i;
            if (ti < 0 && is_html(open_els[i], "table")) ti = i;
        }
        if (tpi >= 0 && (ti < 0 || tpi > ti)) {
            loc.parent = open_els[tpi];
        } else if (ti < 0) {
            loc.parent = open_els[0];
        } else if (open_els[ti]->parent) {
            loc.parent = open_els[ti]->parent;
            loc.before = open_els[ti];
        } else {
            loc.parent = open_els[ti - 1];
        }
    }
    if (is_html(loc.parent, "template") && !loc.before) loc.parent = loc.parent->content;
    return loc;
}

static int has_element_kid(const Node *p) {
    for (int i = 0; i < p->kid_n; i++)
        if (p->kids[i]->type == N_ELEMENT) return 1;
    return 0;
}

Node *insert_el(Ns ns, const char *name, const Attr *attrs, int an) {
    Node *e = create_element(ns, name, attrs, an);
    Loc l = approp_place(NULL);
    if (!(l.parent->type == N_DOCUMENT && has_element_kid(l.parent)))
        node_insert(l.parent, e, l.before);
    push(e);
    return e;
}

Node *insert_html(const Token *t) {
    return insert_el(NS_HTML, t->name, t->attrs, t->attr_n);
}

Node *insert_html_named(const char *name) {
    return insert_el(NS_HTML, name, NULL, 0);
}

void insert_chars(const char *s, size_t n) {
    if (n == 0) return;
    Loc l = approp_place(NULL);
    if (l.parent->type == N_DOCUMENT) return;

    Node *prev = NULL;
    if (l.before) {
        for (int i = 0; i < l.parent->kid_n; i++)
            if (l.parent->kids[i] == l.before) { prev = i ? l.parent->kids[i - 1] : NULL; break; }
    } else if (l.parent->kid_n) {
        prev = l.parent->kids[l.parent->kid_n - 1];
    }

    if (prev && prev->type == N_TEXT) {
        prev->data = xrealloc(prev->data, prev->len + n + 1);
        memcpy(prev->data + prev->len, s, n);
        prev->len += n;
        prev->data[prev->len] = '\0';
    } else {
        Node *t = node_new(N_TEXT);
        t->data = xstrndup(s, n);
        t->len = n;
        node_insert(l.parent, t, l.before);
    }
}

void add_comment(Node *parent, Node *before, const char *s, size_t n) {
    Node *c = node_new(N_COMMENT);
    c->data = xstrndup(s, n);
    c->len = n;
    node_insert(parent, c, before);
}

void insert_comment_tok(const Token *t) {
    Loc l = approp_place(NULL);
    add_comment(l.parent, l.before, t->data, t->len);
}

void generic_raw(const Token *t) {
    insert_html(t);
    orig_mode = mode;
    mode = M_TEXT;
}

void tmpl_push(Mode m) {
    GROW(tmpl_modes, tmpl_n, tmpl_cap);
    tmpl_modes[tmpl_n++] = m;
}

void tmpl_pop(void) {
    if (tmpl_n) tmpl_n--;
}

//content helpers

static const char *const SVG_TAGS[] = {
    "altGlyph", "altGlyphDef", "altGlyphItem", "animateColor", "animateMotion", "animateTransform",
    "clipPath", "feBlend", "feColorMatrix", "feComponentTransfer", "feComposite", "feConvolveMatrix",
    "feDiffuseLighting", "feDisplacementMap", "feDistantLight", "feDropShadow", "feFlood",
    "feFuncA", "feFuncB", "feFuncG", "feFuncR", "feGaussianBlur", "feImage", "feMerge",
    "feMergeNode", "feMorphology", "feOffset", "fePointLight", "feSpecularLighting", "feSpotLight",
    "feTile", "feTurbulence", "foreignObject", "glyphRef", "linearGradient", "radialGradient",
    "textPath", NULL};

static const char *const SVG_ATTRS[] = {
    "attributeName", "attributeType", "baseFrequency", "baseProfile", "calcMode", "clipPathUnits",
    "diffuseConstant", "edgeMode", "filterUnits", "glyphRef", "gradientTransform", "gradientUnits",
    "kernelMatrix", "kernelUnitLength", "keyPoints", "keySplines", "keyTimes", "lengthAdjust",
    "limitingConeAngle", "markerHeight", "markerUnits", "markerWidth", "maskContentUnits",
    "maskUnits", "numOctaves", "pathLength", "patternContentUnits", "patternTransform",
    "patternUnits", "pointsAtX", "pointsAtY", "pointsAtZ", "preserveAlpha", "preserveAspectRatio",
    "primitiveUnits", "refX", "refY", "repeatCount", "repeatDur", "requiredExtensions",
    "requiredFeatures", "specularConstant", "specularExponent", "spreadMethod", "startOffset",
    "stdDeviation", "stitchTiles", "surfaceScale", "systemLanguage", "tableValues", "targetX",
    "targetY", "textLength", "viewBox", "viewTarget", "xChannelSelector", "yChannelSelector",
    "zoomAndPan", NULL};

static const char *fix_case(const char *name, const char *const *table) {
    for (int i = 0; table[i]; i++)
        if (!strcasecmp(table[i], name)) return table[i];
    return name;
}

static const char *const FOREIGN_ATTRS[][3] = {
    {"xlink:actuate", "xlink", "actuate"}, {"xlink:arcrole", "xlink", "arcrole"},
    {"xlink:href", "xlink", "href"},       {"xlink:role", "xlink", "role"},
    {"xlink:show", "xlink", "show"},       {"xlink:title", "xlink", "title"},
    {"xlink:type", "xlink", "type"},       {"xml:lang", "xml", "lang"},
    {"xml:space", "xml", "space"},         {"xmlns", "xmlns", "xmlns"},
    {"xmlns:xlink", "xmlns", "xlink"},
};

Node *insert_foreign(const Token *t, Ns ns) {
    const char *name = ns == NS_SVG ? fix_case(t->name, SVG_TAGS) : t->name;
    Attr *a = NULL;
    int an = 0, ac = 0;
    for (int i = 0; i < t->attr_n; i++) {
        const char *aname = t->attrs[i].name;
        const char *prefix = NULL;
        if (ns == NS_MATHML && !strcmp(aname, "definitionurl")) aname = "definitionURL";
        if (ns == NS_SVG) aname = fix_case(aname, SVG_ATTRS);
        for (size_t k = 0; k < sizeof FOREIGN_ATTRS / sizeof FOREIGN_ATTRS[0]; k++) {
            if (!strcmp(aname, FOREIGN_ATTRS[k][0])) {
                prefix = FOREIGN_ATTRS[k][1];
                aname = FOREIGN_ATTRS[k][2];
                break;
            }
        }
        attrs_add(&a, &an, &ac, prefix, aname, t->attrs[i].value);
    }
    Node *e = insert_el(ns, name, a, an);
    attrs_free(a, an);
    return e;
}

int is_mathml_text_ip(const Node *n) {
    return n->type == N_ELEMENT && n->ns == NS_MATHML && name_in(n->name, L_MATHML_TEXT_IP);
}

int is_html_ip(const Node *n) {
    if (n->type != N_ELEMENT) return 0;
    if (n->ns == NS_MATHML && !strcmp(n->name, "annotation-xml")) {
        const char *enc = attr_get(n->attrs, n->attr_n, "encoding");
        return enc && (!strcasecmp(enc, "text/html") || !strcasecmp(enc, "application/xhtml+xml"));
    }
    if (n->ns == NS_SVG) return name_in(n->name, L_SPECIAL_SVG);
    return 0;
}

void add_missing_attrs(Node *e, const Token *t) {
    for (int i = 0; i < t->attr_n; i++) {
        if (!attr_get(e->attrs, e->attr_n, t->attrs[i].name))
            attrs_add(&e->attrs, &e->attr_n, &e->attr_cap, NULL, t->attrs[i].name, t->attrs[i].value);
    }
}
