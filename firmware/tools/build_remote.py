"""build_remote.py - makes the remote dashboard (docs/remote/) from the box's own pages.

The box's pages live in the firmware as C++ raw strings (include/web_page.h,
web_hood.h, web_css.h). This copies them out, so the remote pages are ALWAYS the
same pages as at home, and changes only what has to change:
  - links: /droog.css -> droog.css, /hood -> hood.html, / -> ./ (files on GitHub Pages)
  - the header says "remote" where the home page says "biltong.local"
  - adds remote.css (the status bar, the log-in and PIN boxes)
  - adds the MQTT library and remote.js, which carry the pages' requests over
    the cloud. They load BEFORE the page's own script, so they're ready first.

remote.js and remote.css are written by hand; index.html, hood.html and
droog.css are made here. Run it after changing a page:

    python tools/build_remote.py
"""

import hashlib
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
INCLUDE = HERE.parent / "include"
OUT = HERE.parent.parent / "docs" / "remote"

# The MQTT library for browsers, pinned to one version. The "integrity" hash
# makes the browser refuse the file if the CDN ever served anything else.
MQTT_JS = ('<script src="https://cdn.jsdelivr.net/npm/mqtt@5.10.1/dist/mqtt.min.js" '
           'integrity="sha384-u4uqeACkFcoKl57rBQJHVGDd1pqhW4w8X3WjTu1ZksPdxoLqdt34jpoNkJisE25W" '
           'crossorigin="anonymous"></script>')

NOTE = "<!-- Made by firmware/tools/build_remote.py from firmware/include/{src}. Don't edit: change that file and run the script. -->"


def raw_string(header, tag):
    """The text between R"TAG( and )TAG" in a header."""
    text = (INCLUDE / header).read_text(encoding="utf-8")
    return re.search(r'R"%s\((.*)\)%s"' % (tag, tag), text, re.S).group(1)


def must_replace(text, old, new, count=1):
    """str.replace, but stop if the page has changed and `old` isn't there any more."""
    found = text.count(old)
    if found < count:
        raise SystemExit(f"build_remote.py: expected {old!r} {count}x, found {found}x - has the page changed?")
    return text.replace(old, new)


def remote_page(header, src):
    html = raw_string(header, "HTML")
    html = must_replace(html, "<!doctype html>", "<!doctype html>\n" + NOTE.format(src=src))
    html = must_replace(html, 'href="/droog.css">', 'href="droog.css"><link rel="stylesheet" href="remote.css">')
    html = must_replace(html, 'href="/hood"', 'href="hood.html"', 0)   # the dashboard links here; the hood page doesn't
    html = must_replace(html, 'href="/"', 'href="./"', 0)
    html = must_replace(html, "'biltong.local'", "'remote'", 0)      # the header tag: where the page is talking from
    # The page's own script is the last <script> without a src.
    at = html.rindex("<script>")
    html = html[:at] + MQTT_JS + '\n<script src="remote.js"></script>\n' + html[at:]
    return html


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    files = {
        "index.html": remote_page("web_page.h", "web_page.h"),
        "hood.html": remote_page("web_hood.h", "web_hood.h"),
        "droog.css": "/* Made by firmware/tools/build_remote.py from firmware/include/web_css.h. Don't edit. */\n"
                     + raw_string("web_css.h", "CSS").lstrip("\n"),
    }
    for name, text in files.items():
        path = OUT / name
        path.write_text(text, encoding="utf-8", newline="\n")
        print(f"{path.relative_to(HERE.parent.parent)}  {len(text.encode()) // 1024} KB  "
              f"sha256 {hashlib.sha256(text.encode()).hexdigest()[:12]}")
    for name in ("remote.js", "remote.css"):
        if not (OUT / name).exists():
            print(f"warning: docs/remote/{name} is missing (it's written by hand)")


if __name__ == "__main__":
    main()
