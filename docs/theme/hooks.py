"""Hooks for the docs site, named in mkdocs.yml. They fill the postmortems (newest first) and the
decisions (in their index's groups) into the menu, add the C++ API reference that api.py makes from
the code, draw the diagrams of diagrams.py where a page has <!-- diagram: name -->, point links that
leave docs/ at GitHub, and copy the game's fonts from client/assets/fonts."""

import logging
import posixpath
import re
import sys
from pathlib import Path

from mkdocs.structure.files import File

sys.path.insert(0, str(Path(__file__).parent))
import api as reference  # noqa: E402
import diagrams as drawings  # noqa: E402

log = logging.getLogger("mkdocs.hooks.api")
# The API reference, as api.py made it as the build started.
API = None

GITHUB = "https://github.com/nenuadrian/nanoMMO/blob/main/"

# A Markdown link or image's target, up to its closing bracket or its title.
LINK = re.compile(r"(\]\()([^)\s]+)")
# A row of the decisions' index, which starts with the record's number as a link to it.
RECORD = re.compile(r"^\|\s*\[\d+\]\(([^)]+\.md)\)")
# Where a page shows a diagram, which Markdown leaves in the HTML as it is.
DIAGRAM = re.compile(r"<!--\s*diagram:\s*([a-z]+)\s*-->")
# The headings the diagrams' boxes link to, as (the page with the diagram, the page linked, the heading),
# which on_post_build checks once the pages are written.
HEADINGS = []


def decisions(docs):
    """The index, then each group of records under its heading."""
    index = docs / "decisions" / "README.md"
    groups = []
    for line in index.read_text(encoding="utf-8").splitlines():
        if line.startswith("### "):
            groups.append({line[4:].strip(): []})
        elif groups and (row := RECORD.match(line)):
            next(iter(groups[-1].values())).append("decisions/" + row.group(1))
    return [{"Index": "decisions/README.md"}, *groups]


def postmortems(docs):
    """The index, then the postmortems, the newest first."""
    folder = docs / "postmortems"
    written = sorted(
        (p.name for p in folder.glob("*.md") if p.name not in ("README.md", "template.md")),
        reverse=True,
    )
    return [{"Index": "postmortems/README.md"}, *("postmortems/" + name for name in written)]


def on_config(config):
    docs = Path(config["docs_dir"])
    for section in config["nav"]:
        if not isinstance(section, dict):
            continue
        for title, pages in section.items():
            if pages == "decisions/README.md":
                section[title] = decisions(docs)
            elif isinstance(pages, list):
                for i, page in enumerate(pages):
                    if isinstance(page, dict) and "postmortems/README.md" in page.values():
                        pages[i] = {next(iter(page)): postmortems(docs)}
    global API
    root = Path(config["config_file_path"]).parent
    try:
        API, pages = reference.make(root, docs / "theme" / "api.yml", config["nav"])
    except Exception as error:  # Doxygen missing or failing: the rest of the docs still build.
        log.warning("The API reference wasn't made: %s", error)
        API = None
        return config
    for problem in API.problems:
        log.warning("API reference: %s", problem)
    API.pages = pages
    config["nav"].append({"API": reference.nav(API)})
    return config


def on_files(files, config):
    fonts = Path(config["config_file_path"]).parent / "client" / "assets" / "fonts"
    for font in sorted(fonts.iterdir()):
        if font.suffix in (".ttf", ".txt"):
            files.append(File.generated(config, "assets/fonts/" + font.name, abs_src_path=str(font)))
    if API is not None:
        for path, content in API.pages.items():
            files.append(File.generated(config, path, content=content))
    return files


def on_page_markdown(markdown, page, config, files):
    folder = posixpath.dirname(page.file.src_uri)
    if API is not None:
        markdown, missing = reference.link(API, markdown, page.file.src_uri)
        for name in missing:
            log.warning("%s links to api:%s, which the API reference doesn't have", page.file.src_uri, name)
        if not page.file.src_uri.startswith("api/"):
            markdown = reference.autolink(API, markdown, page.file.src_uri)
            markdown += reference.in_the_code(API, page.file.src_uri)

    def outside(match):
        target = match.group(2)
        if re.match(r"[a-z]+:|#|/", target):
            return match.group(0)
        path, hash_, anchor = target.partition("#")
        inside = posixpath.normpath(posixpath.join(folder, path))
        file = None if inside.startswith("../") else files.get_file_from_path(inside)
        if file is not None and not file.inclusion.is_excluded():
            return match.group(0)
        repository = posixpath.normpath(posixpath.join("docs", inside))
        return match.group(1) + GITHUB + repository + hash_ + anchor

    return LINK.sub(outside, markdown)


def on_pre_build(config):
    HEADINGS.clear()


def on_page_content(html, page, config, files):
    def link(target):
        path, _, heading = target.partition("#")
        file = files.get_file_from_path(path)
        if file is None:
            log.warning("%s: a diagram links to %s, which isn't a page of the docs", page.file.src_uri, path)
            return target
        if heading:
            HEADINGS.append((page.file.src_uri, file, heading))
        return file.url_relative_to(page.file) + ("#" + heading if heading else "")

    def draw(match):
        name = match.group(1)
        if name not in drawings.DIAGRAMS:
            log.warning("%s asks for the diagram %s, which diagrams.py doesn't have", page.file.src_uri, name)
            return match.group(0)
        return drawings.html(name, link)

    return DIAGRAM.sub(draw, html)


def on_post_build(config):
    for source, file, heading in HEADINGS:
        written = (Path(config["site_dir"]) / file.dest_uri).read_text(encoding="utf-8")
        if f'id="{heading}"' not in written:
            log.warning("%s: a diagram links to %s#%s, a heading the page doesn't have", source, file.src_uri, heading)
