"""MkDocs hooks, registered in mkdocs.yml.

- Add the postmortems, the decisions and the API reference (api.py) to the navigation.
- Replace <!-- diagram: name --> with the SVG from diagrams.py, and draw the one that a page's front matter names.
- Point links to files outside of docs/ at GitHub, and link the paths in the text to their files there.
- Mark the tables with the shape they take on a phone (tables.py).
- Copy the fonts from client/assets/fonts and docs/theme/fonts."""

import logging
import posixpath
import re
import subprocess
import sys
from collections import defaultdict
from html import unescape
from pathlib import Path, PurePosixPath
from urllib.parse import quote

from mkdocs.structure.files import File

sys.path.insert(0, str(Path(__file__).parent))
import api as reference  # noqa: E402
import diagrams as drawings  # noqa: E402
import tables  # noqa: E402

log = logging.getLogger("mkdocs.hooks.api")
API = None
FILES = None

REPOSITORY = "https://github.com/nanoMMO/nanoMMO/"
GITHUB = REPOSITORY + "blob/main/"
# Files of the repository for a build without git, one per line, written by git ls-files.
LISTED = Path(__file__).parent / "files.txt"

# Target of a Markdown link or image, up to the bracket or title.
LINK = re.compile(r"(\]\()([^)\s]+)")
# Row of the index of decisions, which starts with a link to the record.
RECORD = re.compile(r"^\|\s*\[\d+\]\(([^)]+\.md)\)")
DIAGRAM = re.compile(r"<!--\s*diagram:\s*([a-z]+)\s*-->")
# Parts of a page whose code stays as it is, or code alone.
CODE = re.compile(r"<(a|pre|h[1-6])\b.*?</\1>|<code>([^<\s]+)</code>", re.S)
TO_GITHUB = re.compile(rf'<a (?![^>]*\btarget=)(?=[^>]*\bhref="{re.escape(REPOSITORY)}(?:blob|tree)/)')
# (page of the diagram, linked page, heading), checked in on_post_build.
HEADINGS = []


def decisions(docs):
    """Navigation of the decisions, grouped by the headings of their index."""
    index = docs / "decisions" / "README.md"
    groups = []
    for line in index.read_text(encoding="utf-8").splitlines():
        if line.startswith("### "):
            groups.append({line[4:].strip(): []})
        elif groups and (row := RECORD.match(line)):
            next(iter(groups[-1].values())).append("decisions/" + row.group(1))
    return [{"Index": "decisions/README.md"}, *groups]


def postmortems(docs):
    """Navigation of the postmortems, newest first."""
    folder = docs / "postmortems"
    written = sorted(
        (p.name for p in folder.glob("*.md") if p.name not in ("README.md", "template.md")),
        reverse=True,
    )
    return [{"Index": "postmortems/README.md"}, *("postmortems/" + name for name in written)]


class Repository:
    """The files and folders of the repository, by path and by name."""

    def __init__(self, root):
        listed = self.listed(root)
        # A build in Docker without the list has no files that .dockerignore names.
        self.complete = listed is not None
        self.files = set(listed or self.present(root))
        self.folders = {str(folder) for file in self.files for folder in PurePosixPath(file).parents} - {"."}
        self.named = defaultdict(list)
        for file in self.files:
            self.named[posixpath.basename(file)].append(file)

    @staticmethod
    def listed(root):
        try:
            found = subprocess.run(["git", "-C", str(root), "ls-files"], check=True, capture_output=True, text=True).stdout
        except (OSError, subprocess.CalledProcessError):
            if LISTED.exists():
                found = LISTED.read_text(encoding="utf-8")
            else:
                return None
        return found.splitlines()

    @staticmethod
    def present(root):
        return [p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()]

    def has(self, path):
        return path in self.files or path in self.folders

    def find(self, text, beside):
        """The path that a page means by text, or None. A name that several files have is the one in the
        folder beside, where the page's last file was."""
        path = text.removeprefix("./").rstrip("/")
        if path in self.files or ("/" in text and path in self.folders):
            return path
        files = self.named.get(text, []) if "." in text else []
        if len(files) > 1:
            files = [file for file in files if posixpath.dirname(file) == beside]
        return files[0] if len(files) == 1 else None


def link_code(html):
    """Links the paths in <code> to GitHub, and has the links to files there open in a new tab."""
    beside = None

    def link(match):
        nonlocal beside
        path = FILES.find(unescape(match.group(2)), beside) if match.group(2) else None
        if path is None:
            return match.group(0)
        folder = path in FILES.folders
        beside = path if folder else posixpath.dirname(path)
        return f'<a href="{REPOSITORY}{"tree" if folder else "blob"}/main/{quote(path)}">{match.group(0)}</a>'

    return TO_GITHUB.sub('<a target="_blank" rel="noopener" ', CODE.sub(link, html))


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
    global API, FILES
    root = Path(config["config_file_path"]).parent
    FILES = Repository(root)
    try:
        API, pages = reference.make(root, docs / "theme" / "api.yml", config["nav"])
    except Exception as error:  # Without Doxygen, the rest of the docs still builds.
        log.warning("The API reference wasn't made: %s", error)
        API = None
        return config
    for problem in API.problems:
        log.warning("API reference: %s", problem)
    API.pages = pages
    config["nav"].append({"API": reference.nav(API)})
    return config


def on_files(files, config):
    root = Path(config["config_file_path"]).parent
    folders = (root / "client" / "assets" / "fonts", root / "docs" / "theme" / "fonts")
    for font in sorted(font for folder in folders for font in folder.iterdir()):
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
        # MkDocs warns about a link that stays as it is.
        if not FILES.has(repository) and (FILES.complete or not inside.startswith("../")):
            return match.group(0)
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

    if "diagram" in page.meta:
        page.meta["drawing"] = drawings.html(page.meta["diagram"], link)

    def draw(match):
        name = match.group(1)
        if name not in drawings.DIAGRAMS and name not in drawings.FLOWS:
            log.warning("%s asks for the diagram %s, which diagrams.py doesn't have", page.file.src_uri, name)
            return match.group(0)
        return drawings.html(name, link)

    return DIAGRAM.sub(draw, tables.mark(link_code(html)))


def on_post_page(html, page, config):
    """Names two parts of the theme for screen readers."""
    return html.replace('role="progressbar"', 'role="progressbar" aria-label="Loading"').replace(
        'data-md-component="search" role="dialog"', 'data-md-component="search" role="dialog" aria-label="Search"')


def on_post_build(config):
    for source, file, heading in HEADINGS:
        written = (Path(config["site_dir"]) / file.dest_uri).read_text(encoding="utf-8")
        if f'id="{heading}"' not in written:
            log.warning("%s: a diagram links to %s#%s, a heading the page doesn't have", source, file.src_uri, heading)
