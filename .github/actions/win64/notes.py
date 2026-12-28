"""Generate the candidate notes from the first Win64 changelog entry."""
import os
from pathlib import Path
import re

tag = os.environ["GITHUB_REF_NAME"]
if not re.fullmatch(r"mb3d-x64-v0\.1\.1-rc\.[1-9][0-9]*", tag):
    raise SystemExit(f"Expected mb3d-x64-v0.1.1-rc.N with N >= 1, got {tag}")

entry, separator, _ = Path("CHANGELOG.txt").read_text(encoding="utf-8").partition("\n---\n")
heading, _, body = entry.partition("\n")
if not separator or not body.strip() or not re.fullmatch(
    re.escape(tag) + r" \(\d{4}-\d{2}-\d{2}\)", heading
):
    raise SystemExit(f"Add {tag} (YYYY-MM-DD) and its notes above the first --- in CHANGELOG.txt")

out = Path("dist")
out.mkdir(exist_ok=True)
(out / "RELEASE-NOTES.md").write_text(
    f"{body.strip()}\n\nBuilt from {os.environ['GITHUB_SHA']}.\n", encoding="utf-8"
)
