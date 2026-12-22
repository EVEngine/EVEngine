"""Connect the two Doxygen builds before publishing to GitHub Pages."""

import re
from pathlib import Path

ROOT = Path(__file__).parent / "api" / "html"
EN = ROOT / "en"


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


def main():
    check_navigation(ROOT, "zh-CN", "usr_guide.html", "usr_guide_en.html")
    check_navigation(EN, "en", "usr_guide_en.html", "usr_guide.html")
    for name in ("namespaces", "concepts", "annotated", "files", "pages"):
        page = f"{name}.html"
        switch(ROOT / page, "en/", EN / page)
        switch(EN / page, "../", ROOT / page)
    for page in EN.glob("*_en.html"):
        if not page.name.startswith(("usr_", "dev_", "mod_")):
            continue
        # Preserve bookmarks from the original bilingual site.
        url = f"en/{page.name}"
        (ROOT / page.name).write_text(
            f'<!doctype html><html lang="en"><meta charset="utf-8">'
            f'<meta http-equiv="refresh" content="0;url={url}">'
            f'<title>EVEngine</title><a href="{url}">English documentation</a></html>\n',
            encoding="utf-8",
        )
        chinese = ROOT / (page.stem.removesuffix("_en") + ".html")
        if chinese.exists():
            switch(chinese, "en/", page)
            switch(page, "../", chinese)


if __name__ == "__main__":
    main()
