"""Run from the root of a disposable Win64 build, with its normal data files."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def bitmap(path, width, height):
    data = path.read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    w, h, planes, depth, compression = struct.unpack_from("<iiHHI", data, 18)
    check(data[:2] == b"BM" and (w, abs(h)) == (width, height), "BMP size")
    check((planes, depth, compression) == (1, 24, 0), "expected 24-bit RGB")
    stride = (3 * width + 3) & ~3
    check(offset >= 54 and offset + stride * height <= len(data), "truncated BMP")
    rows = [data[i:i + 3 * width]
            for i in range(offset, offset + stride * height, stride)]
    pixels = b"".join(rows if h < 0 else reversed(rows))
    colors = {pixels[i:i + 3] for i in range(0, len(pixels), 3)}
    check(len(colors) > 100, f"unexpectedly few colors in {path}")
    return pixels


def run(folder, scene, tag, threads=1, width=105, height=77, reject=False, scale=1):
    output = Path(folder).name + "\\" + tag + ".bmp"
    path = Path(folder, tag + ".bmp")
    check(not path.exists(), "output already exists")
    check(Path("M3Parameter", scene + ".m3p").is_file(), f"missing scene {scene}")
    cmd = sys.argv[1:] or [r".\Mandelbulb3D64.exe"]
    result = subprocess.run(cmd + ["--render", "M3Parameter\\" + scene + ".m3p",
                                   "--output", output, "--width", str(width * scale),
                                   "--height", str(height * scale), "--threads", str(threads)],
                            timeout=90)
    if reject:
        check(result.returncode == 1 and not path.exists(), f"expected rejection of {tag}")
        return
    check(result.returncode == 0 and path.is_file(), f"render failed for {tag}")
    return bitmap(path, width, height)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=".", prefix="mb3d-check-") as tmp:
        # ABox has no first-step jitter. The odd width also exercises row padding.
        one = run(tmp, "ABoxScale2Start", "one")
        four = run(tmp, "ABoxScale2Start", "four", threads=4)
        check(one == four, "worker count changed ABox colors")
        run(tmp, "QuatP4hybridJulia", "hybrid")
        # Width and height are the output dimensions. Both files store 2x AA.
        run(tmp, "DEcomb1", "de-combination", scale=2)
        run(tmp, "MengerTrees", "menger", scale=2)
        run(tmp, "Lenord - The Beanstalk", "rotate-then-surf")
        run(tmp, "Test8", "eight-slots", reject=True)
        run(tmp, "ApolloBalloons dIFS", "external", reject=True)
        run(tmp, "ABoxScale2Start", "too-wide", width=30001, reject=True)
    print("PASS Win64 application renders, BMP colors, worker counts and rejections")
