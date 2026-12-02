"""Check the project's Markdown docs: every relative link points to a file that exists,
every #anchor to a heading that exists, and no docs page has grown past the size limit.

Checks docs/*.md, CLAUDE.md, AGENTS.md and every .md under .claude/. Run from anywhere:

    python tools/check_docs.py

Prints one line per problem and a summary line; exits with 1 when a link is broken.
Pages over the limit are reported as a warning (split them by topic, see CLAUDE.md).
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGE_LIMIT_CHARS = 20_000
LINK = re.compile(r"\]\(([^)\s]+)\)")
HEADING = re.compile(r"^#+ (.*)$", re.MULTILINE)


def slug(heading: str) -> str:
    """GitHub's anchor for a heading: lower case, punctuation dropped, spaces to hyphens."""
    return re.sub(r"[^a-z0-9 -]", "", heading.lower()).strip().replace(" ", "-")


def markdown_files() -> list[Path]:
    files = sorted((ROOT / "docs").glob("*.md")) + sorted((ROOT / ".claude").rglob("*.md"))
    files += [ROOT / name for name in ("CLAUDE.md", "AGENTS.md") if (ROOT / name).exists()]
    return files


def anchors_of(page: Path, cache: dict[Path, set[str]]) -> set[str]:
    if page not in cache:
        cache[page] = {slug(h) for h in HEADING.findall(page.read_text(encoding="utf-8"))}
    return cache[page]


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    anchor_cache: dict[Path, set[str]] = {}
    checked = broken = 0
    for page in markdown_files():
        text = page.read_text(encoding="utf-8")
        name = page.relative_to(ROOT).as_posix()
        for target in LINK.findall(text):
            if target.startswith(("http://", "https://", "mailto:")):
                continue
            checked += 1
            path, _, anchor = target.partition("#")
            resolved = (page.parent / path).resolve() if path else page
            if not resolved.exists():
                print(f"BROKEN  {name}: {target} (no such file)")
                broken += 1
                continue
            if anchor and resolved.suffix == ".md" and anchor not in anchors_of(resolved, anchor_cache):
                print(f"BROKEN  {name}: {target} (no such heading)")
                broken += 1
        if page.parent == ROOT / "docs" and len(text) > PAGE_LIMIT_CHARS:
            print(f"LARGE   {name}: {len(text):,} chars (limit {PAGE_LIMIT_CHARS:,}); split it by topic")
    print(f"{checked} links checked, {broken} broken")
    return 1 if broken else 0


if __name__ == "__main__":
    sys.exit(main())
