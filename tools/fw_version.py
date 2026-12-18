"""The firmware version in version.txt (ARCHITECTURE.md section 16).

version.txt holds MAJOR.MINOR.PATCH, each 0 to 99 with no leading zero. The number the Stick
compares is major * 10000 + minor * 100 + patch, so 1.3.0 is 10300.
"""
import pathlib
import re

VERSION_TXT = pathlib.Path(__file__).resolve().parent.parent / "version.txt"
PART = r"(0|[1-9][0-9]?)"


def parse(text):
    """Returns (name, number) for one line of version.txt, or raises ValueError."""
    m = re.fullmatch(rf"{PART}\.{PART}\.{PART}\n?", text)
    if not m:
        raise ValueError(f"version.txt must be MAJOR.MINOR.PATCH, each 0-99, got {text!r}")
    major, minor, patch = (int(g) for g in m.groups())
    return f"{major}.{minor}.{patch}", major * 10000 + minor * 100 + patch


def read(path=VERSION_TXT):
    return parse(pathlib.Path(path).read_text())
