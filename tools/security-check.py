#!/usr/bin/env python3
"""Security gate for the Custom Tamagotchi repo.

Static checks run everywhere, CI included. With --secrets it also looks for
the real broker host and passwords from .claude/online.env in every tracked
file and in the whole git history, printing only counts, never the values.

Exit 0 when every check passes, 1 when any fails.
"""
import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent

# strcpy calls that were here before this gate, each copying between buffers
# of the same declared size. A new one fails: use snprintf(dst, sizeof dst, ...).
KNOWN_STRCPY = {
    ("src/net.cpp", 'strcpy(ip, "none");'),
    ("src/net.cpp", "strcpy(home, saved.ssid);"),
    ("src/net.cpp", "strcpy(tz, saved.tz);"),
}

# The ESP32 platform every release sent over the air is built with (ARCHITECTURE.md section 16). A
# newer one can bring a newer NVS format, and a rollback from it then finds NEW_VERSION_FOUND, so the
# Arduino core erases all of NVS before setup(). The save mirror brings the pet and fwfloor back, but
# the Wi-Fi and broker logins are lost. Change this only for a release flashed by USB.
OTA_PLATFORM = "espressif32@9.0.0"

UNBOUNDED = re.compile(r"\b(strcpy|strcat|sprintf|vsprintf|gets)\s*\(")
PRIVATE_KEY = re.compile(r"-----BEGIN (?:[A-Z]+ )?PRIVATE KEY-----")
USES = re.compile(r"^\s*-?\s*uses:\s*(\S+)", re.M)


def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True, check=True).stdout


def tracked():
    return [p for p in git("ls-files", "-z").split("\0") if p]


def read(rel):
    try:
        return (ROOT / rel).read_text(errors="replace")
    except (IsADirectoryError, FileNotFoundError):
        return ""


def check_pinned_actions():
    bad = []
    for wf in sorted((ROOT / ".github/workflows").glob("*.y*ml")):
        for ref in USES.findall(wf.read_text()):
            if ref.startswith("./"):
                continue
            if not re.fullmatch(r"[\w.-]+/[\w./-]+@[0-9a-f]{40}", ref):
                bad.append(f"{wf.name}: {ref}")
    return bad


def check_workflow_permissions():
    bad = []
    for wf in sorted((ROOT / ".github/workflows").glob("*.y*ml")):
        text = wf.read_text()
        if not re.search(r"^permissions:", text, re.M):
            bad.append(f"{wf.name}: no top-level permissions")
        if re.search(r"permissions:\s*write-all", text):
            bad.append(f"{wf.name}: write-all")
    return bad


def check_workflow_injection():
    # Fields an outsider controls must not be pasted into a workflow, and no workflow may run a fork's
    # code with this repo's token.
    bad = []
    for wf in sorted((ROOT / ".github/workflows").glob("*.y*ml")):
        for n, line in enumerate(wf.read_text().splitlines(), 1):
            if re.search(r"\$\{\{\s*github\.(event\.|head_ref)", line) or "pull_request_target" in line:
                bad.append(f"{wf.name}:{n}")
    return bad


def check_no_cors():
    return [p for p in tracked() if p.startswith(("src/", "include/", "data/"))
            and "access-control-allow" in read(p).lower()]


def check_tls_verified():
    return [p for p in tracked() if p.startswith(("src/", "include/", "lib/"))
            and "setInsecure(" in read(p)]


def check_page_csp():
    page = read("data/index.html")
    bad = []
    if 'http-equiv="Content-Security-Policy"' not in page:
        bad.append("data/index.html has no CSP meta")
    csp = re.search(r'http-equiv="Content-Security-Policy"\s+content="([^"]*)"', page)
    if csp and re.search(r"'unsafe-inline'|'unsafe-eval'|script-src[^;]*(\*|https?:(?=[\s;]))", csp.group(1)):
        bad.append("data/index.html's CSP allows inline, eval or any script source")
    if re.search(r"<script(?![^>]*\bsrc=)[^>]*>\s*\S", page):
        bad.append("data/index.html has an inline script")
    if re.search(r"<[^>]+\son[a-z]+\s*=", page):
        bad.append("data/index.html has an inline on* handler")
    return bad


def check_platform_pinned():
    bad = []
    for n, line in enumerate(read("platformio.ini").splitlines(), 1):
        m = re.match(r"\s*platform\s*=\s*(\S+)", line)
        if m and m.group(1) not in ("native", OTA_PLATFORM):
            bad.append(f"platformio.ini:{n}: {m.group(1)}, over-the-air releases use {OTA_PLATFORM}")
    return bad


def check_unbounded_strings():
    bad = []
    for p in tracked():
        if not p.startswith(("src/", "include/")):
            continue
        for n, line in enumerate(read(p).splitlines(), 1):
            if UNBOUNDED.search(line) and (p, line.strip()) not in KNOWN_STRCPY:
                bad.append(f"{p}:{n}")
    return bad


def check_no_key_material():
    bad = []
    for p in tracked():
        name = p.lower()
        if name.endswith((".pem", ".key", ".p12")) or ("nvs" in name and name.endswith(".bin")) or name.endswith("online.env"):
            bad.append(p)
        elif PRIVATE_KEY.search(read(p)):
            bad.append(p)
    return bad


def secret_values():
    common = pathlib.Path(git("rev-parse", "--path-format=absolute", "--git-common-dir").strip())
    env = common.parent / ".claude/online.env"
    if not env.exists():
        return None
    values = []
    for line in env.read_text().splitlines():
        if "=" not in line or line.lstrip().startswith("#"):
            continue
        key, value = (s.strip() for s in line.split("=", 1))
        value = value.strip("'\"")
        if key.endswith(("HOST", "PASS", "ID")) and len(value) >= 6:
            values.append(value)
            if key.endswith("HOST"):
                values.append(value.split(".")[0])
    return values


def check_secrets():
    values = secret_values()
    if values is None:
        return None
    hits_tree = hits_history = 0
    files = tracked()
    for v in values:
        hits_tree += sum(1 for p in files if v in read(p))
        log = subprocess.run(["git", "-C", str(ROOT), "log", "--all", "-p", "-S", v, "--format=%H"],
                             capture_output=True, text=True, check=True).stdout
        hits_history += sum(1 for line in log.splitlines() if re.fullmatch(r"[0-9a-f]{40}", line))
    print(f"  checked {len(values)} secret values: {hits_tree} hits in tracked files, {hits_history} commits in history")
    return ["secret value found"] * (hits_tree + hits_history)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--secrets", action="store_true", help="also scan for values from .claude/online.env (local only)")
    args = ap.parse_args()

    checks = [
        ("actions-pinned", check_pinned_actions),
        ("workflow-permissions", check_workflow_permissions),
        ("workflow-injection", check_workflow_injection),
        ("no-cors-headers", check_no_cors),
        ("tls-verified", check_tls_verified),
        ("page-csp", check_page_csp),
        ("bounded-strings", check_unbounded_strings),
        ("platform-pinned", check_platform_pinned),
        ("no-key-material", check_no_key_material),
    ]
    if args.secrets:
        checks.append(("no-secrets", check_secrets))

    failed = 0
    for name, fn in checks:
        bad = fn()
        if bad is None:
            print(f"SKIP {name}: .claude/online.env not found")
        elif bad:
            failed += 1
            shown = bad if name != "no-secrets" else [f"{len(bad)} hits (values not printed)"]
            print(f"FAIL {name}: " + "; ".join(shown))
        else:
            print(f"PASS {name}")
    print(f"security-check: {len(checks) - failed}/{len(checks)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
