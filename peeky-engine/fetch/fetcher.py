import os
import re
import time
import html as htmllib
from concurrent.futures import ThreadPoolExecutor, as_completed
from urllib.parse import urljoin

from .http import MAX_RESOURCE, MAX_IMAGES, _read_local, _fetch_page_raw
from .cache import _Page, _decode_data_uri
from .patterns import CSS_URL_RE, ATTR_RE, LINK_RE, IMG_RE, STYLE_RE, BASE_RE, META_CHARSET_RE

def _attrs(tag):
    return {k.lower(): v.strip("\"'") for k, v in ATTR_RE.findall(tag)}


def _set_attr(tag, name, value):
    pat = re.compile(r"""(\b%s\s*=\s*)("[^"]*"|'[^']*'|[^\s>]+)""" % re.escape(name), re.I)
    new = '%s="%s"' % (name, value.replace('"', "%22"))
    if pat.search(tag):
        return pat.sub(lambda m: new, tag, count=1)
    return tag[:4] + " " + new + tag[4:]


def _decode_html(body, ctype):
    m = re.search(r"charset\s*=\s*([\w-]+)", ctype, re.I) or META_CHARSET_RE.search(body[:4096])
    if m:
        enc = m.group(1)
        if not isinstance(enc, str):
            enc = enc.decode("ascii", "ignore")
    else:
        enc = None
    for e in (enc, "utf-8"):
        if not e:
            continue
        try:
            return body.decode(e)
        except (LookupError, UnicodeDecodeError):
            continue
    return body.decode("utf-8", "replace")


# ---------------------------------------------------------------- public

def _rewrite_css_urls(text, page, base):
    #cache that shi
    def do_url(m):
        ref = m.group(2).strip()
        if ref.startswith("#"):
            return m.group(0)
        ext = os.path.splitext(ref.split("?")[0].split("#")[0])[1].lower()
        if ext in (".woff", ".woff2", ".ttf", ".otf", ".eot", ".svg", ".cur", ".ico"):
            return m.group(0)
        if ref.startswith("data:font") or ref.startswith("data:application/font") \
                or ref.startswith("data:image/svg"):
            return m.group(0)
        local = page.src_for(ref, base)
        return 'url("%s")' % local if local else m.group(0)
    return CSS_URL_RE.sub(do_url, text)


class PageLoad:
    def __init__(self, html, page=None, img_futs=(), executor=None, on_status=None, started=None):
        self.html = html
        self.page = page
        self.img_futs = img_futs
        self.executor = executor
        self.on_status = on_status
        self.started = started
        self._waited = False

    def wait_images(self):
        if self._waited:
            return
        self._waited = True
        if self.img_futs:
            for f in as_completed(self.img_futs):
                f.result()
        if self.executor:
            self.executor.shutdown(wait=True)
        if self.on_status and self.started is not None:
            self.on_status("imgs", time.monotonic() - self.started)

    def finish(self):
        self.wait_images()
        return self.html


def fetch_page(url, on_status=None):
    return fetch_page_async(url, on_status).finish()


def fetch_page_async(url, on_status=None, cache_size=MAX_RESOURCE, workers=16):
    if url.startswith("file://"):
        return PageLoad(_read_local(url))

    def mark(name, started):
        if on_status:
            on_status(name, time.monotonic() - started)

    started = time.monotonic()
    if on_status:
        on_status("fetch", None)
    body, final, ctype = _fetch_page_raw(url)
    mark("fetch", started)
    if not body:
        return body
    text = _decode_html(body, ctype)

    base = final
    bm = BASE_RE.search(text)
    if bm:
        href = _attrs(bm.group(0)).get("href")
        if href:
            base = urljoin(final, htmllib.unescape(href))

    page = _Page(base, final, cache_size=cache_size)

    #discover resource stuff ----------------------------------------------------------
    css_links = [] # absolute url of external stylesheets
    inline_styles = [] # css_text, css_base
    img_entries = [] # tag, ref, base

    def do_link_collect(m):
        a = _attrs(m.group(0))
        if "stylesheet" not in a.get("rel", "").lower() or not a.get("href"):
            return m.group(0)
        media = a.get("media", "").lower()
        if media and "print" in media and "screen" not in media and "all" not in media:
            return m.group(0)
        href = htmllib.unescape(a["href"])
        if href.startswith("data:"):
            got = _decode_data_uri(href)
            if got:
                inline_styles.append((got[0].decode("utf-8", "replace"), base))
            return m.group(0)
        css_links.append(urljoin(base, href))
        return m.group(0)

    text = LINK_RE.sub(do_link_collect, text)

    def do_style_collect(m):
        inline_styles.append((m.group(2), base))
        return m.group(0)
    text = STYLE_RE.sub(do_style_collect, text)

    def do_img_collect(m):
        tag = m.group(0)
        a = _attrs(tag)
        cands = []
        for k in ("src", "data-src", "data-original", "data-lazy-src"):
            if a.get(k):
                cands.append(a[k])
        if a.get("srcset") or a.get("data-srcset"):
            first = (a.get("srcset") or a.get("data-srcset")).split(",")[0].strip().split()
            if first:
                cands.append(first[0])
        for ref in cands:
            img_entries.append((tag, ref, base))
        return tag

    text = IMG_RE.sub(do_img_collect, text)

    #fetch css and html images concurrently -----------------------------------------
    executor = ThreadPoolExecutor(max_workers=workers)
    img_futs = []

    def queue_images(entries):
        for tag, ref, ref_base in entries:
            key = ref if ref.startswith("data:") else urljoin(ref_base, ref)
            if key in page.predicted:          # already queued (html pass or dedup)
                continue
            if len(page.predicted) >= MAX_IMAGES:
                break
            page.predicted[key] = page._predict(key)
            img_futs.append(executor.submit(page.image, ref, ref_base))

    queue_images(img_entries)

    css_futs = {executor.submit(page._fetch_css, u): u for u in css_links}
    css_texts = {}
    for f in as_completed(css_futs):
        css_texts[css_futs[f]] = f.result()
    mark("css", started)

    #find all image refs inside all CSS ---------------------------------------------
    for u, ct in css_texts.items():
        for m in CSS_URL_RE.finditer(ct):
            ref = m.group(2).strip()
            if ref.startswith("#") or ref.startswith("data:font") \
                    or ref.startswith("data:application/font") or ref.startswith("data:image/svg"):
                continue
            ext = os.path.splitext(ref.split("?")[0].split("#")[0])[1].lower()
            if ext in (".woff", ".woff2", ".ttf", ".otf", ".eot", ".svg", ".cur", ".ico"):
                continue
            img_entries.append(("<css>", ref, u))

    #images discovered inside css join the same pool --------------------------------
    queue_images(img_entries)

    #rewrite HTML using cache ------------------------------------------------------
    def do_link(m):
        a = _attrs(m.group(0))
        if "stylesheet" not in a.get("rel", "").lower() or not a.get("href"):
            return m.group(0)
        media = a.get("media", "").lower()
        if media and "print" in media and "screen" not in media and "all" not in media:
            return ""
        href = htmllib.unescape(a["href"])
        if href.startswith("data:"):
            got = _decode_data_uri(href)
            css = page.process_css(got[0].decode("utf-8", "replace"), base) if got else ""
        else:
            u = urljoin(base, href)
            css = page.process_css(css_texts.get(u, ""), u)
        return "<style>%s</style>" % css if css else ""

    text = LINK_RE.sub(do_link, text)

    # inline <style> blocks: @import + url()
    text = STYLE_RE.sub(
        lambda m: m.group(1) + _rewrite_css_urls(page.process_css(m.group(2), base), page, base)
        + m.group(3), text)

    # style="...url(...)" attributes
    text = re.sub(r"""style\s*=\s*"([^"]*url\([^"]*)\"""",
                  lambda m: 'style="%s"' % _rewrite_css_urls(
                      page.process_css(m.group(1), base), page, base).replace('"', "'"),
                  text, flags=re.I)

    def do_img(m):
        tag = m.group(0)
        a = _attrs(tag)
        cands = []
        for k in ("src", "data-src", "data-original", "data-lazy-src"):
            if a.get(k):
                cands.append(a[k])
        if a.get("srcset") or a.get("data-srcset"):
            first = (a.get("srcset") or a.get("data-srcset")).split(",")[0].strip().split()
            if first:
                cands.append(first[0])
        for ref in cands:
            local = page.src_for(ref, base)
            if local:
                return _set_attr(tag, "src", local)
        return tag

    text = IMG_RE.sub(do_img, text)
    mark("html", started)
    return PageLoad(text.encode("utf-8", "replace"), page, img_futs, executor, on_status, started)
