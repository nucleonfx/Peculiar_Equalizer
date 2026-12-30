#!/usr/bin/env python3
"""Pictures for the README and the site, and the PDF manual, from one render of the window.
   render_editor window.png 2 ; python3 tools/make_docs.py window.png        (needs Pillow, and Chrome or Chromium for the PDF)
Run it again after every change of the look, the manual or the version number."""

import re, shutil, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
DOCS = ROOT / "docs"
version = re.search(r"project\(\w+ VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text()).group(1)
version = re.sub(r"^(\d+\.\d+)\.0$", r"\1", version)
if len(sys.argv) != 2:
    sys.exit(__doc__)
win = Image.open(sys.argv[1]).convert("RGB")
(DOCS / "gallery").mkdir(exist_ok=True)
page = win.resize((1600, round(1600 * win.height / win.width)), Image.LANCZOS)
page.save(DOCS / "gallery/window.png", optimize=True)
page.save(DOCS / "_window.jpg", quality=90, subsampling=0)
card = Image.new("RGB", (1280, 720), win.resize((1, 1), Image.BOX).getpixel((0, 0)))  # 16:9 for the site
scale = min(1200 / win.width, 660 / win.height)
small = win.resize((round(win.width * scale), round(win.height * scale)), Image.LANCZOS)
card.paste(small, ((1280 - small.width) // 2, (720 - small.height) // 2))
card.save(DOCS / "gallery/card.png", optimize=True)
chrome = next((c for c in ("google-chrome", "chromium", "chromium-browser", "chrome") if shutil.which(c)), None)
if not chrome:
    sys.exit("Pictures made. No Chrome or Chromium: the PDF was not made")
target = next(DOCS.glob("*_Manual.pdf"), DOCS / "PeculiarEqualizer_Manual.pdf")
page = DOCS / "_manual.html"
page.write_text(
    (DOCS / "manual.html")
    .read_text(encoding="utf-8")
    .replace("{{VERSION}}", version)
    .replace("gallery/window.jpg", "_window.jpg"),
    encoding="utf-8",
)
try:
    with tempfile.TemporaryDirectory() as profile:
        subprocess.run(
            [
                chrome,
                "--headless",
                "--no-sandbox",
                "--disable-gpu",
                f"--user-data-dir={profile}",
                "--no-pdf-header-footer",
                f"--print-to-pdf={target}",
                page.as_uri(),
            ],
            check=True,
            capture_output=True,
            timeout=120,
        )
finally:
    page.unlink()
    (DOCS / "_window.jpg").unlink()
print(f"docs/gallery/window.png, card.png and {target.name} for version {version}")
