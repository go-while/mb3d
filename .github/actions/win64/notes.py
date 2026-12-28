"""Generate the candidate notes from the first Win64 changelog entry."""
import os
from pathlib import Path
import re

tag = os.environ["GITHUB_REF_NAME"]
if not re.fullmatch(r"mb3d-x64-v0\.1\.1-rc\.[1-9][0-9]*", tag):
    raise SystemExit(f"Expected mb3d-x64-v0.1.1-rc.N with N >= 1, got {tag}")

history = Path("CHANGELOG-x64.md").read_text(encoding="utf-8")
_, marker, releases = history.partition("\n## mb3d-x64-")
entry, separator, _ = releases.partition("\n---\n")
heading, _, body = entry.partition("\n")
if not marker or not separator or not body.strip() or "\n## " in body or not re.fullmatch(
    re.escape(tag.removeprefix("mb3d-x64-")) + r" \(\d{4}-\d{2}-\d{2}\)", heading
):
    raise SystemExit(f"Add ## {tag} (YYYY-MM-DD) as the newest release in CHANGELOG-x64.md")

out = Path("dist")
out.mkdir(exist_ok=True)
(out / "RELEASE-NOTES.md").write_text(
    f"{body.strip()}\n\nBuilt from {os.environ['GITHUB_SHA']}.\n", encoding="utf-8"
)
