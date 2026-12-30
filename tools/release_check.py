#!/usr/bin/env python3
"""Is this project ready to go public?      python3 tools/release_check.py [--tag v1.0]
Looks at the files Git would share (or all files, when this is not a Git folder): private things, unfilled <<places>>, version numbers,
licence files, gallery.json, and the words in notes/private_words.txt (names of other plugins, people, employers: one per line).
Exit code 1 when something must be fixed. It does not replace reading the file list yourself."""

import json, re, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
bad, look = [], []


def git(*a):
    return subprocess.run(["git", "-C", str(ROOT), *a], capture_output=True, text=True)


if git("rev-parse", "--is-inside-work-tree").returncode == 0:
    names = [
        n
        for n in git(
            "-c", "core.quotepath=off", "ls-files", "--cached", "--others", "--exclude-standard"
        ).stdout.splitlines()
        if (ROOT / n).is_file()
    ]
    ever = {
        n for n in git("-c", "core.quotepath=off", "log", "--all", "--format=", "--name-only").stdout.splitlines() if n
    }
    for n in sorted(ever):
        if re.search(r"(^|/)(notes/|\.env|\.claude/|CLAUDE\.md|AGENTS\.md|HANDOFF|DECISIONS)|\.(pem|p12|pfx)$", n):
            bad.append(f"in the Git history: {n}")
    people = set(git("log", "--all", "--format=%an <%ae>%n%cn <%ce>").stdout.split("\n")) - {""}
    for p in sorted(people):
        if "noreply" not in p:
            bad.append("a commit shows a private address: " + re.sub(r"<(.).*@", r"<\1...@", p))
        else:
            look.append("commits by " + p.split(" <")[0])
else:
    names = [
        str(p.relative_to(ROOT)).replace("\\", "/")
        for p in ROOT.rglob("*")
        if p.is_file() and not re.match(r"(notes|build[^/]*|\.git)/", str(p.relative_to(ROOT)).replace("\\", "/"))
    ]

words = ROOT / "notes/private_words.txt"
words = (
    [w.strip() for w in words.read_text(encoding="utf-8").splitlines() if w.strip() and not w.startswith("#")]
    if words.exists()
    else []
)
KEYS = r"-----BEGIN [A-Z ]*PRIVATE KEY|\bgh[pousr]_[A-Za-z0-9]{30,}|\bgithub_pat_\w{30,}|\bAKIA[0-9A-Z]{16}\b|\bsk-[A-Za-z0-9_-]{24,}"
PATHS = r"[A-Za-z]:\\+Users\\+\w+|/Users/\w+|/home/\w+"
for n in names:
    raw = (ROOT / n).read_bytes()
    own = n != "tools/release_check.py"
    if len(raw) > 50e6:
        bad.append(f"over 50 MB: {n}")
    text = raw.decode("utf-8", "replace")
    binary = b"\0" in raw[:4096]
    hits = [("a key or password", KEYS), ("a personal folder", PATHS)]
    if not binary and "THIRD_PARTY" not in n and "licen" not in n.lower():
        hits += [("an e-mail address", r"[\w.+-]+@(?!users\.noreply)[\w-]+\.[a-z]{2,}\b")]
    for what, pattern in hits:
        if own and (m := re.search(pattern, text)):
            bad.append(f"{what}: {n}" + ("" if binary else f", line {text[:m.start()].count(chr(10)) + 1}"))
    if binary:
        continue
    for w in words:
        if m := re.search(r"(?<![A-Za-z0-9])" + re.escape(w) + r"(?![A-Za-z0-9])", text, re.I):
            bad.append(f'the word "{w}": {n}, line {text[:m.start()].count(chr(10)) + 1}')
    if own and n.endswith((".md", ".html", ".json", ".txt")) and (m := re.search(r"<<|&lt;&lt;|\{\{(?!VERSION)", text)):
        bad.append(f"not filled in: {n}, line {text[:m.start()].count(chr(10)) + 1}")

read = lambda n: (ROOT / n).read_text(encoding="utf-8") if (ROOT / n).exists() else ""
for n in ("LICENSE", "README.md", "THIRD_PARTY_NOTICES.md", "docs/INSTALL.txt", "docs/RELEASE_NOTES.md", ".gitignore"):
    if n not in names:
        bad.append(f"missing: {n}")
if not any(n.endswith("_Manual.pdf") for n in names):
    bad.append("missing: the manual, docs/..._Manual.pdf (tools/make_docs.py)")
cmake = read("CMakeLists.txt")
full = re.search(r"project\(\w+ VERSION ([\d.]+)", cmake).group(1)
short = re.sub(r"^(\d+\.\d+)\.0$", r"\1", full)
if "--tag" in sys.argv and (tag := sys.argv[sys.argv.index("--tag") + 1]) != "v" + short:
    bad.append(f"the tag is {tag}, but CMakeLists.txt says {full} (tag v{short})")
install = read("docs/INSTALL.txt")
if not re.search(rf" {re.escape(short)}\s*$", install.split("\n")[0]):
    bad.append(f"docs/INSTALL.txt: the first line should end with {short}")
if not install.rstrip().endswith(f"/tree/v{short}"):
    bad.append(f"docs/INSTALL.txt: the source link should end with /tree/v{short}")
product = re.search(r'PRODUCT_NAME "([^"]+)"', cmake).group(1)
try:
    g = json.loads(read("docs/gallery.json") or '{"plugins": []}')
    if not g["plugins"]:
        look.append("no docs/gallery.json: fine without a site that reads it")
    if g.get("manual") and not (ROOT / g["manual"]).exists():
        bad.append("gallery.json: the manual does not exist: " + g["manual"])
    for p in g["plugins"]:
        if p["file"] != product:
            look.append(f'gallery.json: "file" is {p["file"]}, the plugin is called {product}')
        for k in ("picture", "thumbnail"):
            if p.get(k) and p[k] not in names:
                bad.append(f"gallery.json: no {k} at {p[k]} (capitals count)")
except (ValueError, KeyError) as e:
    bad.append(f"docs/gallery.json: {e!r}")
if not words:
    look.append("notes/private_words.txt is empty or not here, so names of other projects were not checked")
print(f"{product} {short}: {len(names)} files")
[print("  look at:  " + x) for x in look]
[print("  FIX:      " + x) for x in bad]
print("not ready" if bad else "ready")
sys.exit(bool(bad))
