#!/usr/bin/env python3
"""Prove a rewrite of a Markdown doc kept every line of the old one.

    python3 tools/doc-lossless-check.py OLD.md NEW.md [--changed CHANGED.tsv] [--renumber 13=14 ...]
    git show origin/main:ARCHITECTURE.md > /tmp/old.md
    python3 tools/doc-lossless-check.py /tmp/old.md ARCHITECTURE.md

It passes when:

- every non-blank line of OLD that is not a heading is in NEW at least as many
  times as in OLD, after collapsing runs of whitespace, so a line repeated in
  OLD can't be merged away unnoticed;
- every fenced ```mermaid block of OLD is in NEW, byte for byte apart from
  whitespace at the ends of lines;
- each OLD line that is missing from NEW is listed in CHANGED.tsv, one
  `<old line>\\t<reason>` per row.

`--renumber OLD=NEW` rewrites `§ OLD` and `section OLD` in OLD's lines before
the comparison, for a rewrite that renumbers sections. Headings may change
freely; the report lists those that went and those that came. Exits 1 on any
missing line or block that CHANGED.tsv doesn't explain.
"""
import argparse
import re
import sys
from collections import Counter
from pathlib import Path

FENCE = re.compile(r"^\s*(```|~~~)")
HEADING = re.compile(r"^#{1,6}\s")


def norm(line):
    return " ".join(line.split())


def scan(text):
    """(content lines, heading lines, mermaid blocks) of a Markdown text."""
    content, heads, blocks = [], [], []
    block, in_fence = None, False
    for line in text.splitlines():
        if FENCE.match(line):
            if not in_fence and line.strip().startswith("```mermaid"):
                block = []
            elif in_fence and block is not None:
                blocks.append("\n".join(block))
                block = None
            in_fence = not in_fence
            content.append(norm(line))
            continue
        if in_fence:
            if block is not None:
                block.append(line.rstrip())
            if line.strip():
                content.append(norm(line))
        elif HEADING.match(line):
            heads.append(norm(line))
        elif line.strip():
            content.append(norm(line))
    return content, heads, blocks


def renumber(line, mapping):
    def sub(m):
        return m.group(1) + mapping.get(m.group(2), m.group(2))
    return re.sub(r"(§ ?|[Ss]ections? )(\d+)\b", sub, line)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("old")
    ap.add_argument("new")
    ap.add_argument("--changed", help="TSV of '<old line>\\t<reason>' for lines changed on purpose")
    ap.add_argument("--renumber", nargs="*", default=[], metavar="OLD=NEW")
    args = ap.parse_args()

    mapping = dict(pair.split("=", 1) for pair in args.renumber)
    old_c, old_h, old_b = scan(Path(args.old).read_text(encoding="utf-8"))
    new_c, new_h, new_b = scan(Path(args.new).read_text(encoding="utf-8"))
    if mapping:
        old_c = [renumber(l, mapping) for l in old_c]

    changed = {}
    if args.changed:
        for row in Path(args.changed).read_text(encoding="utf-8").splitlines():
            if row.strip():
                line, _, reason = row.partition("\t")
                changed[norm(line)] = reason.strip()

    have = Counter(new_c)
    missing = Counter(old_c) - have
    explained = {l: n for l, n in missing.items() if l in changed}
    unexplained = {l: n for l, n in missing.items() if l not in changed}
    stale = [l for l in changed if l not in missing]

    blocks_left = Counter(new_b)
    lost_blocks = []
    for b in old_b:
        if blocks_left[b]:
            blocks_left[b] -= 1
        else:
            lost_blocks.append(b)

    print(f"content lines: old {len(old_c)}, new {len(new_c)}, "
          f"old lines kept {len(old_c) - sum(missing.values())} of {len(old_c)}, "
          f"new lines added {sum((Counter(new_c) - Counter(old_c)).values())}")
    print(f"mermaid blocks: old {len(old_b)}, new {len(new_b)}, "
          f"old kept {len(old_b) - len(lost_blocks)} of {len(old_b)}")
    def text(h):
        return h.lstrip("#").strip()
    old_t, new_t = {text(h) for h in old_h}, {text(h) for h in new_h}
    relevel = sum(1 for h in set(old_h) - set(new_h) if text(h) in new_t)
    print(f"headings: old {len(old_h)}, new {len(new_h)}, {relevel} kept at another level")
    for h in sorted(old_t - new_t):
        print(f"  heading gone: {h}")
    for h in sorted(new_t - old_t):
        print(f"  heading new:  {h}")
    for line, n in explained.items():
        print(f"CHANGED ({changed[line]}): {line[:120]}" + (f" (x{n})" if n > 1 else ""))
    for line, n in unexplained.items():
        print(f"MISSING: {line[:160]}" + (f" (x{n})" if n > 1 else ""))
    for b in lost_blocks:
        print("MISSING mermaid block starting: " + b.splitlines()[0][:80])
    for line in stale:
        print(f"note: listed as changed but still present or never in OLD: {line[:100]}")
    ok = not unexplained and not lost_blocks
    print("PASS: no information lost" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
