import re

CSS_URL_RE = re.compile(r"""url\(\s*(["']?)(.*?)\1\s*\)""", re.I | re.S)
ATTR_RE = re.compile(r"""([\w:-]+)\s*=\s*("[^"]*"|'[^']*'|[^\s>]+)""")
LINK_RE = re.compile(r"<link\b[^>]*>", re.I)
IMG_RE = re.compile(r"<img\b[^>]*>", re.I)
STYLE_RE = re.compile(r"(<style\b[^>]*>)(.*?)(</style>)", re.I | re.S)
BASE_RE = re.compile(r"<base\b[^>]*>", re.I)
META_CHARSET_RE = re.compile(rb"""<meta[^>]+charset\s*=\s*["']?([\w-]+)""", re.I)

# @import groups: 1=url("...") 2=url(...) bare, 3="..." string form, 4=media
IMPORT_RE = re.compile(
    r"""@import\s+(?:url\(\s*(?:["']([^"']+)["']|([^)\s"']+))\s*\)|["']([^"']+)["'])\s*([^;]*);""",
    re.I)
