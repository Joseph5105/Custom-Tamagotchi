#!/usr/bin/env python3
"""Check that every in-page link in a Markdown file lands on a heading or an anchor.

    python3 tools/doc-anchors.py ARCHITECTURE.md [README.md ...]

A link `[text](#frag)` or `[text](FILE.md#frag)` resolves when FILE (the same
file for a bare `#frag`) has a heading whose GitHub id is `frag`, or an
`<a id="frag">`. Ids follow GitHub's rules (github-slugger): the heading's text
in lower case, every character that is not a letter, a mark, a number, `_`, a
space, or `-` dropped (so an emoji goes but its variation selector U+FE0F
stays), then each space turned into `-`. A repeated id gets `-1`, `-2`, and so
on. Prints each broken link and exits 1 if there is one.
"""
import re
import sys
import unicodedata
from pathlib import Path

FENCE = re.compile(r"^\s*(```|~~~)")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
HTML_ID = re.compile(r"""<a\s+(?:id|name)=["']([^"']+)["']""")
LINK = re.compile(r"\]\(([^)\s]*)\)")


def heading_text(raw):
    """The heading as GitHub renders its text: links become their text, code loses its backticks."""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", raw)
    return text.replace("`", "").replace("**", "")


def slug(text):
    kept = []
    for ch in text.lower():
        cat = unicodedata.category(ch)
        if ch in " -" or cat[0] in "LMN" or cat == "Pc":
            kept.append(ch)
    return "".join(kept).replace(" ", "-")


def headings(lines):
    """(level, text, line number) for each heading outside a code fence."""
    out, in_fence = [], False
    for n, line in enumerate(lines, 1):
        if FENCE.match(line):
            in_fence = not in_fence
            continue
        m = None if in_fence else HEADING.match(line)
        if m:
            out.append((len(m.group(1)), heading_text(m.group(2)), n))
    return out


def anchors(path):
    lines = Path(path).read_text(encoding="utf-8").splitlines()
    ids, seen = set(), {}
    for _, text, _ in headings(lines):
        base = slug(text)
        count = seen.get(base, 0)
        seen[base] = count + 1
        ids.add(base if count == 0 else f"{base}-{count}")
    in_fence = False
    for line in lines:
        if FENCE.match(line):
            in_fence = not in_fence
        elif not in_fence:
            ids.update(HTML_ID.findall(line))
    return ids


def links(path):
    """(line number, target) for each link outside a code fence."""
    out, in_fence = [], False
    for n, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        if FENCE.match(line):
            in_fence = not in_fence
        elif not in_fence:
            out.extend((n, t) for t in LINK.findall(line))
    return out


def main(paths):
    broken, checked = 0, 0
    cache = {}
    for path in paths:
        for n, target in links(path):
            file_part, _, frag = target.partition("#")
            if not frag or file_part.startswith(("http:", "https:", "mailto:")):
                continue
            dest = Path(path).parent / file_part if file_part else Path(path)
            if dest.suffix != ".md" or not dest.exists():
                continue
            ids = cache.setdefault(dest, anchors(dest))
            checked += 1
            if frag not in ids:
                broken += 1
                print(f"BROKEN {path}:{n}: #{frag} (in {dest})")
    print(f"{checked} in-page links checked, {broken} broken")
    return 1 if broken else 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
