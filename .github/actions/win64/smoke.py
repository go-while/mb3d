"""Smoke-test the extracted Mandelbulb 3D Win64 bundle using Python 3."""
import argparse
import hashlib
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXE = "Mandelbulb3D64.exe"


def identify(path):
    data = path.read_bytes()
    pe = struct.unpack_from("<I", data, 60)[0] if len(data) >= 64 else 0
    if (data[:2] != b"MZ" or pe < 64 or pe + 26 > len(data)
            or data[pe:pe + 4] != b"PE\0\0"
            or struct.unpack_from("<H", data, pe + 4)[0] != 0x8664
            or struct.unpack_from("<H", data, pe + 24)[0] != 0x20B):
        raise ValueError(f"{EXE} is not an AMD64 PE32+ image")
    print(f"{EXE} AMD64 PE32+ sha256={hashlib.sha256(data).hexdigest()}")


def bitmap(path, width, height):
    data = path.read_bytes()
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError(f"{path.name} has no valid BMP header")
    offset, dib, w, h, planes, depth, compression = struct.unpack_from("<IIiiHHI", data, 10)
    if (w, abs(h), planes, depth, compression) != (width, height, 1, 24, 0):
        raise ValueError(f"{path.name} expected uncompressed {width}x{height} 24-bit BMP")
    stride = (3 * width + 3) & ~3
    if dib < 40 or offset < 14 + dib or offset + stride * height > len(data):
        raise ValueError(f"{path.name} invalid or truncated BMP data")
    rows = range(height) if h < 0 else reversed(range(height))
    pixels = b"".join(data[start:start + 3 * width]
                      for start in (offset + row * stride for row in rows))
    colors = len({pixels[i:i + 3] for i in range(0, len(pixels), 3)})
    print(f"{path.name} colors={colors} BGR sha256={hashlib.sha256(pixels).hexdigest()}")
    if colors <= 100:
        raise ValueError(f"{path.name} blank or too few colors")
    return pixels


def smoke(folder, wine):
    # The application writes a startup log and looks for settings beside the EXE.
    exe = folder / EXE
    shutil.copyfile(ROOT / EXE, exe)
    identify(exe)
    for name in ("M3Parameter", "M3Formulas", "M3Maps"):
        shutil.copytree(ROOT / name, folder / name, copy_function=shutil.copyfile)
    # Use local directories and suppress the old AppData settings import prompt.
    (folder / "Mandelbulb3D.ini").write_bytes(b".\r\nM3Parameter\r\n.\r\nM3Formulas\r\n.\r\n.\r\n.\r\n")
    command = [wine, ".\\" + EXE] if wine else [str(exe)]

    def render(scene, threads, width=105, height=77, compact=False):
        out = f"{scene}-{threads}.bmp"
        args = command + ["--render", f"M3Parameter\\{scene}.m3p"]
        if compact:
            args.append("--compact8")
        args += ["--output", out, "--width", str(width), "--height", str(height),
                 "--threads", str(threads)]
        print(f"Rendering {scene} {width}x{height} threads={threads}", flush=True)
        if (folder / out).exists():
            raise FileExistsError(out)
        subprocess.run(args, cwd=folder, check=True, timeout=90)
        return bitmap(folder / out, width, height)

    if render("ABoxScale2Start", 1) != render("ABoxScale2Start", 4):
        raise ValueError("ABox pixels differ between 1 and 4 threads")
    render("dIFS heart shrub otrap", 4)
    render("cutted sphere over carpet", 2, 120, 90)
    render("Test8", 1, 160, 120, compact=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wine", metavar="PATH", help="Wine executable on Linux")
    wine = parser.parse_args().wine
    if not wine and sys.platform != "win32":
        parser.error("use --wine /path/to/wine outside Windows")
    print(f"MB3D Win64 | {platform.system()} {platform.version()} "
          f"{platform.machine()} | Python {platform.python_version()}", flush=True)
    if wine:
        wine = str(Path(wine).resolve())
        subprocess.run([wine, "--version"], check=True, timeout=15)
    with tempfile.TemporaryDirectory(dir=ROOT, prefix="mb3d-smoke-") as tmp:
        smoke(Path(tmp), wine)
    print("PASS Win64 renders, BMP colors and ABox 1/4-thread pixel match")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"FAIL {error}")
