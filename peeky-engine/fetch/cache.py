import os
import html as htmllib
import base64
import hashlib
import pycurl
from urllib.parse import urljoin, unquote_to_bytes

from .http import FIREFOX_UA, CACHE_DIR, MAX_RESOURCE, MAX_IMAGES, MAX_CSS_DEPTH, IMG_EXTS, _request
from .patterns import CSS_URL_RE, IMPORT_RE

# ---------------------------------------------------------------- cache

def _cache_path(key, ext):
    os.makedirs(CACHE_DIR, exist_ok=True)
    return os.path.join(CACHE_DIR, hashlib.sha1(key.encode("utf-8", "replace")).hexdigest() + "." + ext)


def _is_svg(data, ctype="", url=""):
    head = data[:512].lstrip().lower()
    return ("svg" in ctype.lower() or url.lower().split("?")[0].endswith((".svg", ".svgz"))
            or head.startswith(b"<svg") or (head.startswith(b"<?xml") and b"<svg" in data[:2048].lower()))


def _ext_for(url):
    ext = os.path.splitext(url.split("?")[0].split("#")[0])[1].lstrip(".").lower()
    return ext if ext in IMG_EXTS else "img"


def _decode_data_uri(uri):
    """data:[<mime>][;base64],<payload> -> (bytes, mime) or None."""
    try:
        meta, payload = uri[5:].split(",", 1)
    except ValueError:
        return None
    mime = meta.split(";")[0].strip().lower()
    try:
        if ";base64" in meta.lower():
            payload = unquote_to_bytes(payload)
            payload += b"=" * (-len(payload) % 4)
            return base64.b64decode(payload), mime
        return unquote_to_bytes(payload), mime
    except Exception:
        return None


class _Page:
    """Per-navigation state: base URL, cache bookkeeping, resource counters."""

    def __init__(self, base_url, referer, cache_size=MAX_RESOURCE):
        self.base = base_url
        self.referer = referer
        self.cache_size = cache_size
        self.images = {}          # absolute url / data-uri key -> local path or None
        self.predicted = {} # key -> local cache path
        self.css_seen = set()

    def image(self, ref, base):
        """Resolve ref against base, download into cache, return local path or None."""
        ref = htmllib.unescape(ref.strip())
        if not ref:
            return None
        if ref.startswith("data:"):
            key = ref
        else:
            key = urljoin(base, ref)
        if key in self.images:
            return self.images[key]
        path = None
        if len(self.images) < MAX_IMAGES:
            try:
                path = self._load_image(key)
            except Exception:
                path = None
        self.images[key] = path
        return path

    def _predict(self, key):
        return _cache_path(key, _ext_for(key))

    def src_for(self, ref, base):
        ref = htmllib.unescape(ref.strip())
        if not ref:
            return None
        key = ref if ref.startswith("data:") else urljoin(base, ref)
        return self.predicted.get(key)

    def _load_image(self, key):
        path = self._predict(key)
        if key.startswith("data:"):
            got = _decode_data_uri(key)
            if not got:
                return None
            data, mime = got
            ctype, url = mime, ""
        elif key.startswith(("http://", "https://")):
            data, _final, ctype, status = _request(
                key, "image/webp,image/apng,image/*,*/*;q=0.8",
                FIREFOX_UA, self.referer, timeout=15, limit=self.cache_size)
            if status >= 400:
                return None
            url = key
        else:
            return None
        if not data or _is_svg(data, ctype, url):
            return None               # stb_image can't decode SVG
        if not os.path.exists(path):
            with open(path, "wb") as f:
                f.write(data)
        return path

    # ---- CSS

    def _fetch_css(self, url, depth=0):
        #Fetch stylesheet and inline @imports
        if depth > MAX_CSS_DEPTH or url in self.css_seen:
            return ""
        self.css_seen.add(url)
        try:
            data, final, _ct, status = _request(
                url, "text/css,*/*;q=0.1", FIREFOX_UA, self.referer,
                timeout=15, limit=self.cache_size)
        except pycurl.error:
            return ""
        if status >= 400 or not data:
            return ""
        text = data.decode("utf-8", "replace").lstrip("\ufeff")

        def do_import(m):
            ref = m.group(1) or m.group(2) or m.group(3)
            media = (m.group(4) or "").strip().lower()
            if media and "print" in media and "screen" not in media and "all" not in media:
                return ""
            if ref.startswith("data:"):
                got = _decode_data_uri(ref)
                return got[0].decode("utf-8", "replace") if got else ""
            return self._fetch_css(urljoin(final, htmllib.unescape(ref)), depth + 1)

        return IMPORT_RE.sub(do_import, text)

    def css(self, url, depth=0):
        """Fetch a stylesheet, inline @imports, rewrite url() to cached files."""
        if depth > MAX_CSS_DEPTH or url in self.css_seen:
            return ""
        self.css_seen.add(url)
        try:
            data, final, _ct, status = _request(
                url, "text/css,*/*;q=0.1", FIREFOX_UA, self.referer,
                timeout=15, limit=self.cache_size)
        except pycurl.error:
            return ""
        if status >= 400 or not data:
            return ""
        text = data.decode("utf-8", "replace").lstrip("\ufeff")
        return self.process_css(text, final, depth)

    def process_css(self, text, base, depth=0):
        def do_import(m):
            ref = m.group(1) or m.group(2) or m.group(3)
            media = (m.group(4) or "").strip().lower()
            if media and "print" in media and "screen" not in media and "all" not in media:
                return ""
            if ref.startswith("data:"):
                got = _decode_data_uri(ref)
                return got[0].decode("utf-8", "replace") if got else ""
            return self.css(urljoin(base, htmllib.unescape(ref)), depth + 1)

        text = IMPORT_RE.sub(do_import, text)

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
            local = self.src_for(ref, base)
            return 'url("%s")' % local if local else m.group(0)

        return CSS_URL_RE.sub(do_url, text)
