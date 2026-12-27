#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "tree.h"

//name lists

//name lists

const char *const L_IMPLIED[] = {"dd", "dt", "li", "optgroup", "option", "p", "rb", "rp", "rt", "rtc", NULL};
const char *const L_IMPLIED_THOROUGH[] = {"caption", "colgroup", "tbody", "td", "tfoot", "th", "thead", "tr", NULL};


//I really love typing!1!
const char *const L_SPECIAL_HTML[] = {
    "address", "applet", "area", "article", "aside", "base", "basefont", "bgsound", "blockquote",
    "body", "br", "button", "caption", "center", "col", "colgroup", "dd", "details", "dir", "div",
    "dl", "dt", "embed", "fieldset", "figcaption", "figure", "footer", "form", "frame", "frameset",
    "h1", "h2", "h3", "h4", "h5", "h6", "head", "header", "hgroup", "hr", "html", "iframe", "img",
    "input", "keygen", "li", "link", "listing", "main", "marquee", "menu", "meta", "nav", "noembed",
    "noframes", "noscript", "object", "ol", "p", "param", "plaintext", "pre", "script", "search",
    "section", "select", "source", "style", "summary", "table", "tbody", "td", "template",
    "textarea", "tfoot", "th", "thead", "title", "tr", "track", "ul", "wbr", "xmp", NULL};
const char *const L_SPECIAL_MATHML[] = {"mi", "mo", "mn", "ms", "mtext", "annotation-xml", NULL};
const char *const L_SPECIAL_SVG[] = {"foreignObject", "desc", "title", NULL};

const char *const L_SCOPE_HTML[] = {"applet", "caption", "html", "table", "td", "th", "marquee", "object", "template", NULL};
const char *const L_TABLE_SCOPE[] = {"html", "table", "template", NULL};

const char *const L_HEAD_START[] = {"base", "basefont", "bgsound", "link", "meta", "noframes", "script", "style", "template", "title", NULL};
const char *const L_BLOCK_P[] = {
    "address", "article", "aside", "blockquote", "center", "details", "dialog", "dir", "div", "dl",
    "fieldset", "figcaption", "figure", "footer", "header", "hgroup", "main", "menu", "nav", "ol",
    "p", "search", "section", "summary", "ul", NULL};
const char *const L_HEADINGS[] = {"h1", "h2", "h3", "h4", "h5", "h6", NULL};
const char *const L_END_BLOCK[] = {
    "address", "article", "aside", "blockquote", "button", "center", "details", "dialog", "dir",
    "div", "dl", "fieldset", "figcaption", "figure", "footer", "header", "hgroup", "listing",
    "main", "menu", "nav", "ol", "pre", "search", "section", "summary", "ul", NULL};
const char *const L_FORMATTING[] = {"a", "b", "big", "code", "em", "font", "i", "nobr", "s", "small", "strike", "strong", "tt", "u", NULL};
const char *const L_FMT_SIMPLE[] = {"b", "big", "code", "em", "font", "i", "s", "small", "strike", "strong", "tt", "u", NULL};
const char *const L_VOID_BODY[] = {"area", "br", "embed", "img", "keygen", "wbr", NULL};
const char *const L_PARAM[] = {"param", "source", "track", NULL};
const char *const L_BODY_IGNORE[] = {"caption", "col", "colgroup", "frame", "head", "tbody", "td", "tfoot", "th", "thead", "tr", NULL};
const char *const L_TABLE_CTX[] = {"table", "template", "html", NULL};
const char *const L_TBODY_CTX[] = {"tbody", "tfoot", "thead", "template", "html", NULL};
const char *const L_ROW_CTX[] = {"tr", "template", "html", NULL};
const char *const L_TEXT_TABLE[] = {"table", "tbody", "template", "tfoot", "thead", "tr", NULL};
const char *const L_TABLE_SECTION[] = {"tbody", "tfoot", "thead", NULL};
const char *const L_CELLS[] = {"td", "th", NULL};
const char *const L_BREAKOUT[] = {
    "b", "big", "blockquote", "body", "br", "center", "code", "dd", "div", "dl", "dt", "em", "embed",
    "h1", "h2", "h3", "h4", "h5", "h6", "head", "hr", "i", "img", "li", "listing", "menu", "meta",
    "nobr", "ol", "p", "pre", "ruby", "s", "small", "span", "strong", "strike", "sub", "sup",
    "table", "tt", "u", "ul", "var", NULL};
const char *const L_MATHML_TEXT_IP[] = {"mi", "mo", "mn", "ms", "mtext", NULL};

int is_special(const Node *n) {
    if (n->type != N_ELEMENT) return 0;
    switch (n->ns) {
        case NS_HTML:   return name_in(n->name, L_SPECIAL_HTML);
        case NS_MATHML: return name_in(n->name, L_SPECIAL_MATHML);
        case NS_SVG:    return name_in(n->name, L_SPECIAL_SVG);
    }
    return 0;
}
