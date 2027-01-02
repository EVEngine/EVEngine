"""Connect the two Doxygen builds before publishing to GitHub Pages."""

import re
from pathlib import Path

ROOT = Path(__file__).parent / "api" / "html"
ZH = ROOT / "zh"


def check_navigation(folder, locale, guide, other):
    home = (folder / "index.html").read_text(encoding="utf-8")
    nav = home.split('<nav id="ev-nav">')[1].split("</nav>")[0]
    if f'lang="{locale}"' not in home or guide not in nav or other in nav:
        raise ValueError(f"Incorrect language in {folder}")
    for target in re.findall(r'href="([^"]+)"', nav):
        if not (folder / target).is_file():
            raise FileNotFoundError(folder / target)
    search = "".join(
        path.read_text(encoding="utf-8") for path in (folder / "search").glob("pages_*.js")
    )
    if guide not in search or other in search:
        raise ValueError(f"Incorrect search index in {folder}")
    if other in (folder / "pages.html").read_text(encoding="utf-8"):
        raise ValueError(f"Mixed page index in {folder}")


def switch(page, prefix, target):
    html = page.read_text(encoding="utf-8")
    html, count = re.subn(
        rf'(<a id="ev-language"[^>]* href="){re.escape(prefix)}[^"]+"',
        rf'\g<1>{prefix}{target.name}"',
        html,
    )
    if count != 1:
        raise ValueError(f"Missing or duplicate language switch in {page}")
    page.write_text(html, encoding="utf-8")


def redirect(path, url, lang):
    path.write_text(
        f'<!doctype html><html lang="{lang}"><meta charset="utf-8">'
        f'<meta http-equiv="refresh" content="0;url={url}">'
        f'<title>EVEngine</title><a href="{url}">EVEngine</a></html>\n',
        encoding="utf-8",
    )


def main():
    check_navigation(ROOT, "en", "usr_guide_en.html", "usr_guide.html")
    check_navigation(ZH, "zh-CN", "usr_guide.html", "usr_guide_en.html")
    legacy = ROOT / "en"
    legacy.mkdir(exist_ok=True)
    for page in ROOT.glob("*.html"):
        if not (ZH / page.name).exists() or page.stem in {
            "index", "namespaces", "concepts", "annotated", "files", "pages"
        }:
            redirect(legacy / page.name, f"../{page.name}", "en")
    for name in ("namespaces", "concepts", "annotated", "files", "pages"):
        page = f"{name}.html"
        switch(ROOT / page, "zh/", ZH / page)
        switch(ZH / page, "../", ROOT / page)
    for chinese in ZH.glob("*.html"):
        if not chinese.name.startswith(("usr_", "dev_", "mod_")):
            continue
        old = ROOT / chinese.name
        if not old.exists():
            redirect(old, f"zh/{chinese.name}", "zh-CN")
        english = ROOT / f"{chinese.stem}_en.html"
        if english.exists():
            switch(chinese, "../", english)
            switch(english, "zh/", chinese)


if __name__ == "__main__":
    main()
