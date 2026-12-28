"""Build a Win64 release ZIP from HEAD and test its extracted contents."""
import argparse
from hashlib import sha256
from html import escape
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile

KIT = "MB3D-Win64"
EXE = "Mandelbulb3D64.exe"
HERE = Path(__file__).resolve().parent
RUNTIME = {"M3Maps", "M3Formulas", "M3Parameter", "shaders", "icons",
           "LICENSE", "License.txt", "CHANGELOG.txt", "CHANGELOG-x64.md", "Mandelbulb3DMSeq.ini"}


def catalog(source):
    text = "\n".join(source.read(name).decode("latin1") for name in
                     ("NativeFormulas.pas", "NativeSources.inc", "NativeExpressions.inc"))
    records = re.findall(r"\(Name: '([^']+)'; DE: .*?\n\s+Digest: '([A-F0-9]{64})'\)", text)
    expected = {name.casefold(): digest.lower() for name, digest in records}
    files = [p for p in source.namelist() if p.endswith(".m3f") and
             p.split("/")[0] in ("M3Formulas", "EM_JIT_M3Formulas")]
    if len(records) != 497 or len(expected) != 497 or len(files) != 497:
        raise ValueError("Check the stock formula inventory before releasing")
    for path in files:
        data = source.read(path).replace(b"\r\n", b"\n")
        if sha256(data).hexdigest() != expected[Path(path).stem.casefold()]:
            raise ValueError(f"Formula differs from compiled digest: {path}")
    names = sorted((Path(p).stem for p in files), key=str.casefold)
    return ('<!doctype html><meta charset="utf-8"><title>Win64 formulas</title>'
            '<h1>497 installed formulas</h1><p>Use Ctrl+F to find a formula.</p><ol>'
            + "".join(f"<li>{escape(name)}</li>" for name in names) + "</ol>")


def package(source, target, revision):
    with ZipFile(target, "w", ZIP_DEFLATED) as out:
        def add(name, data):
            out.writestr(f"{KIT}/{name}", data)

        add(EXE, Path(EXE).read_bytes())
        add("FORMULAS.html", catalog(source))
        add("START-HERE.txt", f"""Mandelbulb 3D for Windows x64
Source revision {revision}

Extract the entire ZIP into a new writable folder, separate from Win32.
Back up your scenes. Keep the formula files and maps beside the program.
Run Mandelbulb3D64.exe, load M3Parameter\\ABoxScale2Start.m3p and click
Calculate 3D. See NATIVE-WINDOWS.txt for desktop and command-line checks.
FORMULAS.html lists the installed formulas. Credits includes the EM notes.
See BUILD-FROM-SOURCE.txt to rebuild. Keep the license files with the kit.
""")
        for name in ("smoke.py", "NATIVE-WINDOWS.txt", "BUILD-FROM-SOURCE.txt"):
            add(name, (HERE / name).read_bytes())
        for member in source.infolist():
            if member.is_dir():
                continue
            name = member.filename
            folder = name.split("/")[0]
            data = source.read(member)
            if folder != "M3Maps":
                add("Source/" + name, data)
            if folder in RUNTIME:
                add(name, data)
            elif folder == "EM_JIT_M3Formulas":
                dest = "Credits" if name.endswith(".txt") else "M3Formulas"
                add(dest + "/" + Path(name).name, data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wine", help="Path to Wine for a Linux cross-build")
    args = parser.parse_args()
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    target = Path("dist") / (KIT + ".zip")
    target.parent.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        snapshot = Path(work) / "sources.zip"
        subprocess.run(["git", "archive", "--format=zip", "-o", str(snapshot),
                        revision, "--", ".", ":!.claude", ":!CLAUDE.md"], check=True)
        with ZipFile(snapshot) as source:
            package(source, target, revision)
        with ZipFile(target) as archive:
            names = archive.namelist()
            if len({n.casefold() for n in names}) != len(names) or archive.testzip():
                raise ValueError("Duplicate Windows path or corrupt archive")
            archive.extractall(work)
        kit = Path(work) / KIT
        if len(list((kit / "M3Parameter").glob("*.m3p"))) != 80:
            raise ValueError("Unexpected example inventory")
        if not (kit / "M3Formulas/koch-inspace.m3p").is_file():
            raise ValueError("Missing koch-inspace example")
        cmd = [sys.executable, "smoke.py"]
        if args.wine:
            cmd.extend(["--wine", args.wine])
        subprocess.run(cmd, cwd=kit, check=True, timeout=540)
    checksum = sha256(target.read_bytes()).hexdigest()
    target.with_suffix(".zip.sha256").write_bytes(f"{checksum}  {target.name}\n".encode())
    print(f"Verified {target} from {revision}, SHA-256 {checksum}")


if __name__ == "__main__":
    main()
