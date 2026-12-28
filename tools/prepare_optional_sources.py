"""Build the optional Win64 Pascal callbacks from a pinned, user-supplied tree.

No files are fetched. The application requires an exact name and SHA-256
of the full LF-normalized input at load time. Use only the bundled manifests.
"""
import argparse
import hashlib
from pathlib import Path
import re

from prepare_stock_sources import ROOT, TOOL, callback


# Prefix, manifest size, maximum raw file size, notice for generated code.
COLLECTIONS = {
    # gannjondal/mb3d-formulas at 293999807d62912597484118ad0e50e6b91c2f4a
    "gnj": ("Gnj", 59, 16384, "Adapted from gannjondal/mb3d-formulas, LGPL-2.1."),
    # M3Formulas-community at thr32423/mb3d-rs revision d88ec0f8e75afb411d5f1a9cfbdc170a1bfb0744
    "community": ("Community", 24, 16384, "Local build only. The 1.99.37 files have separate authors and licenses."),
}


def generate(source, collection):
    prefix, count, limit, credit = COLLECTIONS[collection]
    manifest = TOOL / f"{collection}_sources.sha256"
    lines = [
        f"// {credit}",
        "// See tools/prepare_optional_sources.py for the fixed source revision.",
        "",
        "// FPC 3.2.2 Win64 can leave the result unset for ArcTan2(NaN, 0).",
        f"function {prefix}Angle(Y, X: Double): Double; inline;",
        "begin",
        "  if IsNan(Y) then Result := Y else Result := Math.ArcTan2(Y, X);",
        "end;",
        "",
    ]
    entries = []
    seen = set()
    for index, row in enumerate(manifest.read_text(encoding="ascii").splitlines()):
        digest, relative = row.split("  ")
        if not re.fullmatch(r"[-a-zA-Z0-9_/]+\.m3f", relative) or relative.startswith("/"):
            raise ValueError(f"invalid input path {relative}")
        path = source / relative
        name = path.stem
        if not re.fullmatch(r"[-a-zA-Z0-9_]{1,31}", name) or digest in seen:
            raise ValueError(f"invalid name or duplicate file {name}")
        seen.add(digest)
        with path.open("rb") as stream:
            raw = stream.read(limit + 1)
        data = raw.replace(b"\r\n", b"\n")
        if len(raw) > limit or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"unexpected contents in {relative}")

        text = data.decode("latin1")
        header, body = text.split("[SOURCE]", 1)
        de = re.search(r"(?im)^\.DEOption\s*=\s*(-?\d+)\s*$", header)
        mode = int(de[1]) if de else 0
        # The option parser reads default and constant values from the
        # verified file. The adapter needs only names, types and order.
        slots = []
        for line in header.splitlines():
            if line == "[CONSTANTS]":
                slots.append(line)
            elif line.startswith(".Double "):
                slots.append(line.split("=")[0].rstrip() + " = 0")
        identifier = f"{prefix}_{index}"
        code = callback(identifier, "\n".join(slots) + "\n[SOURCE]" + body)
        lines += [re.sub(r"(?i)\barctan2(?=\s*\()", f"{prefix}Angle", code), ""]
        entries.append(f"    (Name: '{name}'; DE: {mode}; Apply: Stock_{identifier};\n"
                       f"     Digest: '{digest.upper()}')")
    if len(entries) != count:
        raise ValueError(f"incomplete {collection} manifest")
    lines += ["const", f"  {prefix}Stock: array[0..{count-1}] of TNativeFormula = (",
              ",\n".join(entries), "  );", ""]
    return "\n".join(lines).encode("latin1")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("collection", choices=COLLECTIONS)
    parser.add_argument("source", type=Path, help="directory with the pinned checkout")
    parser.add_argument("--write", action="store_true", help="replace the optional include")
    args = parser.parse_args()
    result = generate(args.source, args.collection)
    prefix = COLLECTIONS[args.collection][0]
    output = ROOT / "lib" / args.collection / f"Native{prefix}.inc"
    if args.write:
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(result)
    elif output.read_bytes().replace(b"\r\n", b"\n") != result:
        raise SystemExit(f"{output.name} differs from the verified sources")
    print("Verified", output.name)
