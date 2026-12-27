#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "common/tree.h"

//doctype

static const char *const QUIRKS_PUBLIC_PREFIXES[] = {
    "+//Silmaril//dtd html Pro v0r11 19970101//",
    "-//AS//DTD HTML 3.0 asWedit + extensions//",
    "-//AdvaSoft Ltd//DTD HTML 3.0 asWedit + extensions//",
    "-//IETF//DTD HTML 2.0 Level 1//",
    "-//IETF//DTD HTML 2.0 Level 2//",
    "-//IETF//DTD HTML 2.0 Strict Level 1//",
    "-//IETF//DTD HTML 2.0 Strict Level 2//",
    "-//IETF//DTD HTML 2.0 Strict//",
    "-//IETF//DTD HTML 2.0//",
    "-//IETF//DTD HTML 2.1E//",
    "-//IETF//DTD HTML 3.0//",
    "-//IETF//DTD HTML 3.2 Final//",
    "-//IETF//DTD HTML 3.2//",
    "-//IETF//DTD HTML 3//",
    "-//IETF//DTD HTML Level 0//",
    "-//IETF//DTD HTML Level 1//",
    "-//IETF//DTD HTML Level 2//",
    "-//IETF//DTD HTML Level 3//",
    "-//IETF//DTD HTML Strict Level 0//",
    "-//IETF//DTD HTML Strict Level 1//",
    "-//IETF//DTD HTML Strict Level 2//",
    "-//IETF//DTD HTML Strict Level 3//",
    "-//IETF//DTD HTML Strict//",
    "-//IETF//DTD HTML//",
    "-//Metrius//DTD Metrius Presentational//",
    "-//Microsoft//DTD Internet Explorer 2.0 HTML Strict//",
    "-//Microsoft//DTD Internet Explorer 2.0 HTML//",
    "-//Microsoft//DTD Internet Explorer 2.0 Tables//",
    "-//Microsoft//DTD Internet Explorer 3.0 HTML Strict//",
    "-//Microsoft//DTD Internet Explorer 3.0 HTML//",
    "-//Microsoft//DTD Internet Explorer 3.0 Tables//",
    "-//Netscape Comm. Corp.//DTD HTML//",
    "-//Netscape Comm. Corp.//DTD Strict HTML//",
    "-//O'Reilly and Associates//DTD HTML 2.0//",
    "-//O'Reilly and Associates//DTD HTML Extended 1.0//",
    "-//O'Reilly and Associates//DTD HTML Extended Relaxed 1.0//",
    "-//SQ//DTD HTML 2.0 HoTMetaL + extensions//",
    "-//SoftQuad Software//DTD HoTMetaL PRO 6.0::19990601::extensions to HTML 4.0//",
    "-//SoftQuad//DTD HoTMetaL PRO 4.0::19971010::extensions to HTML 4.0//",
    "-//Spyglass//DTD HTML 2.0 Extended//",
    "-//Sun Microsystems Corp.//DTD HotJava HTML//",
    "-//Sun Microsystems Corp.//DTD HotJava Strict HTML//",
    "-//W3C//DTD HTML 3 1995-03-24//",
    "-//W3C//DTD HTML 3.2 Draft//",
    "-//W3C//DTD HTML 3.2 Final//",
    "-//W3C//DTD HTML 3.2//",
    "-//W3C//DTD HTML 3.2S Draft//",
    "-//W3C//DTD HTML 4.0 Frameset//",
    "-//W3C//DTD HTML 4.0 Transitional//",
    "-//W3C//DTD HTML Experimental 19960712//",
    "-//W3C//DTD HTML Experimental 970421//",
    "-//W3C//DTD W3 HTML//",
    "-//W3O//DTD W3 HTML 3.0//",
    "-//WebTechs//DTD Mozilla HTML 2.0//",
    "-//WebTechs//DTD Mozilla HTML//",
    NULL};

int doctype_is_quirks(const Token *t) {
    if (t->dt_force_quirks) return 1;
    if (!t->dt_name || strcmp(t->dt_name, "html")) return 1;
    const char *p = t->dt_pub, *s = t->dt_sys;
    if (p) {
        if (!strcasecmp(p, "-//W3O//DTD W3 HTML Strict 3.0//EN//") ||
            !strcasecmp(p, "-/W3C/DTD HTML 4.0 Transitional/EN") || !strcasecmp(p, "HTML"))
            return 1;
        for (int i = 0; QUIRKS_PUBLIC_PREFIXES[i]; i++)
            if (starts_ci(p, QUIRKS_PUBLIC_PREFIXES[i])) return 1;
        if (!s && (starts_ci(p, "-//W3C//DTD HTML 4.01 Frameset//") ||
                   starts_ci(p, "-//W3C//DTD HTML 4.01 Transitional//")))
            return 1;
    }
    if (s && !strcasecmp(s, "http://www.ibm.com/data/dtd/v11/ibmxhtml1-transitional.dtd")) return 1;
    return 0;
}

static char *doctype_quoted(const char *s, size_t n, size_t *i, int *bad) {
    if (*i >= n || (s[*i] != '"' && s[*i] != '\'')) { *bad = 1; return NULL; }
    char q = s[(*i)++];
    size_t st = *i;
    while (*i < n && s[*i] != q) (*i)++;
    char *id = xstrndup(s + st, *i - st);
    if (*i < n) (*i)++;
    else *bad = 1;
    return id;
}

void parse_doctype(Token *t, const char *s, size_t n) {
    size_t i = 0;
    while (i < n && is_ws(s[i])) i++;
    size_t st = i;
    while (i < n && !is_ws(s[i])) i++;
    if (i > st) {
        t->dt_name = xstrndup(s + st, i - st);
        for (char *c = t->dt_name; *c; c++) *c = (char)tolower((unsigned char)*c);
    } else {
        t->dt_force_quirks = 1;
    }
    while (i < n && is_ws(s[i])) i++;
    if (i + 6 <= n && !strncasecmp(s + i, "PUBLIC", 6)) {
        i += 6;
        while (i < n && is_ws(s[i])) i++;
        t->dt_pub = doctype_quoted(s, n, &i, &t->dt_force_quirks);
        while (i < n && is_ws(s[i])) i++;
        if (i < n) {
            int bad = 0;
            t->dt_sys = doctype_quoted(s, n, &i, &bad);
            if (bad) t->dt_force_quirks = 1;
        }
    } else if (i + 6 <= n && !strncasecmp(s + i, "SYSTEM", 6)) {
        i += 6;
        while (i < n && is_ws(s[i])) i++;
        t->dt_sys = doctype_quoted(s, n, &i, &t->dt_force_quirks);
    } else if (i < n) {
        t->dt_force_quirks = 1;
    }
}
