import os
import pycurl

FIREFOX_UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:128.0) Gecko/20100101 Firefox/128.0"

CACHE_DIR = os.path.join(os.path.expanduser("~"), ".cache", "peeky")
COOKIE_JAR = os.path.join(CACHE_DIR, "cookies.txt")
MAX_RESOURCE = 8 * 1024 * 1024
MAX_IMAGES = 60
MAX_CSS_DEPTH = 5

IMG_EXTS = {"png", "jpg", "jpeg", "gif", "bmp", "webp", "tga", "psd", "hdr", "pnm", "ppm", "pgm"}


#Wowie do I love tab completion!11

#low level stuff

def _read_local(url):
    path = url[7:]
    if os.path.exists(path):
        with open(path, "rb") as f:
            return f.read()
    return b""


def _request(url, accept, ua=FIREFOX_UA, referer=None, timeout=30, limit=None):
    """GET with redirects, cookies, and gzip/deflate/br decoding.
    Returns (body, final_url, content_type, status)."""
    c = pycurl.Curl()
    out, headers = [], {}
    size = [0]

    def write(chunk):
        size[0] += len(chunk)
        if limit and size[0] > limit:
            return 0 #If too big, screw you
        out.append(chunk)
        return len(chunk)

    def header(line):
        line = line.decode("iso-8859-1")
        if ":" in line:
            k, v = line.split(":", 1)
            headers[k.strip().lower()] = v.strip()
        elif line.startswith("HTTP/"):
            headers.clear()
            
    hdrs = ["Accept: " + accept,
            "Accept-Language: en-US,en;q=0.9",
            "Upgrade-Insecure-Requests: 1"]
    if referer:
        hdrs.append("Referer: " + referer)
    try:
        c.setopt(pycurl.URL, url)
        c.setopt(pycurl.USERAGENT, ua)
        c.setopt(pycurl.HTTPHEADER, hdrs)
        c.setopt(pycurl.ACCEPT_ENCODING, "")      # all supported, auto-decompressed
        c.setopt(pycurl.FOLLOWLOCATION, 1)
        c.setopt(pycurl.MAXREDIRS, 10)
        c.setopt(pycurl.AUTOREFERER, 1)
        os.makedirs(CACHE_DIR, exist_ok=True)
        c.setopt(pycurl.COOKIEFILE, COOKIE_JAR) # load persistent cookies
        c.setopt(pycurl.COOKIEJAR, COOKIE_JAR) # save persistent cookies
        c.setopt(pycurl.TIMEOUT, timeout)
        c.setopt(pycurl.CONNECTTIMEOUT, 10)
        c.setopt(pycurl.WRITEFUNCTION, write)
        c.setopt(pycurl.HEADERFUNCTION, header)
        c.setopt(pycurl.HTTP_VERSION, pycurl.CURL_HTTP_VERSION_2TLS)
        c.setopt(pycurl.TCP_KEEPALIVE, 1)
        c.setopt(pycurl.FORBID_REUSE, 0)
        c.perform()
        status = c.getinfo(pycurl.RESPONSE_CODE)
        final = c.getinfo(pycurl.EFFECTIVE_URL)
    finally:
        c.close()
    return b"".join(out), final, headers.get("content-type", ""), status


def fetch_html(url):
    if url.startswith("file://"):
        return _read_local(url)
    return _fetch_page_raw(url)[0]


def _fetch_page_raw(url):
    accept = "text/html, text/plain;q=0.9, */*;q=0.5"
    body, final, ctype, status = b"", url, "", 0
    for ua in (FIREFOX_UA):
        try:
            body, final, ctype, status = _request(url, accept, ua)
        except pycurl.error:
            if ua is FIREFOX_UA:
                raise
            continue
        if status < 400 and body.strip():
            break
    return body, final, ctype


def fetch_text(url):
    if url.startswith("file://"):
        return _read_local(url)
    return _request(url, "text/plain, */*;q=0.5")[0]


def fetch_image(url):
    if url.startswith("file://"):
        return _read_local(url)
    return _request(url, "image/webp,image/apng,image/*,*/*;q=0.8")[0]
