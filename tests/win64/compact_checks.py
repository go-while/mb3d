"""Run beside application_checks.py from a disposable Win64 build root."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import struct
import subprocess
import sys
import tempfile

from application_checks import bitmap, check, run


WIDTH, HEIGHT = 160, 120
F1, F8, SLOT = 856, 2172, 188


def compact(folder, tag, data, reject=False):
    source = folder / (tag + ".m3p")
    output = folder / (tag + ".bmp")
    check(not output.exists(), f"existing output for {tag}")
    source.write_bytes(data)
    cmd = sys.argv[1:] or [r".\Mandelbulb3D64.exe"]
    result = subprocess.run(cmd + ["--render", str(source).replace("/", "\\"), "--compact8",
                                   "--output", str(output).replace("/", "\\"),
                                   "--width", str(WIDTH), "--height", str(HEIGHT),
                                   "--threads", "1"], timeout=90)
    check(source.read_bytes() == data, f"input changed for {tag}")
    if reject:
        check(result.returncode == 1 and not output.exists(), f"expected rejection of {tag}")
        return
    check(result.returncode == 0 and output.is_file(), f"render failed for {tag}")
    return bitmap(output, WIDTH, HEIGHT)


def control(folder, tag, data, repeat=0, power_only=False):
    # Construct a six-slot scene directly from the known F1 and F8 records.
    header = struct.pack("<i", 44) + data[4:382] + bytes(28) + data[418:848]
    empty = struct.pack("<ii180x", 0, -1)
    slots = data[F1:F1 + SLOT] + (empty if power_only else data[F8:F8 + SLOT])
    end = 0 if power_only else 1
    addon = struct.pack("<6BH", 16, 0, 0, 0, end + 1, repeat << 4 | end, 0x111)
    source = folder / (tag + ".m3p")
    source.write_bytes(header + addon + slots + empty * 4)
    return run(folder, tag, tag, width=WIDTH, height=HEIGHT, source=source)


def stock(name, *values):
    slot = bytearray(SLOT)
    struct.pack_into("<iii32s", slot, 0, 1, 20, len(values), name)
    struct.pack_into(f"<{len(values)}d", slot, 60, *values)
    return slot


def rejections(folder, data):
    for tag, offset, value in [
        ("bad-version", 848, 15), ("interpolation", 849, 1),
        ("de-combination", 849, 2), ("reserved", 849, 3),
        ("bad-repeat", 853, 0x87),
    ]:
        bad = data.copy()
        bad[offset] = value
        compact(folder, tag, bad, reject=True)
    compact(folder, "short", data[:-1], reject=True)
    compact(folder, "extra", data + b"\0", reject=True)
    bad = data.copy()
    struct.pack_into("<i", bad, F8, -1)
    compact(folder, "negative", bad, reject=True)
    bad = data.copy()
    bad[F1 + SLOT:F1 + 6 * SLOT] = data[F1:F1 + SLOT] * 5
    compact(folder, "seven", bad, reject=True)
    bad = data.copy()
    bad[F1 + 3 * SLOT:F1 + 4 * SLOT] = stock(b"_CondItcountSwitch", 1, 3, 5, 0, 1)
    compact(folder, "slot-switch", bad, reject=True)
    bad = data.copy()
    bad[853] = 0x77
    bad[F8:] = stock(b"_addC", 1, 1, 1)
    compact(folder, "uncounted-tail", bad, reject=True)

    # The renderer accumulates weights in a signed Integer. The upper
    # boundary is legal and finishes at the normal iteration limit.
    bad = data.copy()
    for off in (F1, F8):
        struct.pack_into("<ii", bad, off, 1 << 30, 6)
    compact(folder, "sum-overflow", bad, reject=True)
    struct.pack_into("<i", bad, F1, (1 << 30) - 1)
    compact(folder, "sum-limit", bad)

    # A transform before the repeat point also runs without advancing
    # the counter. Cover both ordinary transforms and dIFS operators.
    for name in (b"_addC", b"transLogSpIFS"):
        bad = data.copy()
        bad[853] = 0x77
        bad[F1:F1 + SLOT] = stock(name)
        bad[F8:] = data[F1:F1 + SLOT] if name == b"_addC" else stock(b"SphereIFS")
        struct.pack_into("<i", bad, F1, 101)
        compact(folder, "too-many-" + name.decode(), bad, reject=True)

    # A large counted slot keeps the 100 allowed transforms off the hot path.
    good = data.copy()
    struct.pack_into("<i", good, F1, 1000)
    good[F1 + SLOT:F1 + 2 * SLOT] = stock(b"_addC")
    struct.pack_into("<i", good, F1 + SLOT, 100)
    compact(folder, "transform-limit", good)


def exercise(folder):
    path = Path("M3Parameter/Test8.m3p")
    original = path.read_bytes()
    check(len(original) == 2360 and struct.unpack_from("<i", original)[0] == 45
          and original[848:854] == bytes([16, 0, 0, 0, 0, 7])
          and original[F8 + 12:F8 + 20] == b"_Atan4D\0", "unexpected Test8 fixture")
    run(folder, "Test8", "default", reject=True)
    compact(folder, "original", original)
    # A name that does not fit the format is refused, and the other file stays.
    cmd = sys.argv[1:] or [r".\Mandelbulb3D64.exe"]
    missing = subprocess.run(cmd + ["--compact8"], timeout=20)
    check(missing.returncode == 1, "compact import without a render")
    compact(folder, "six-slot", Path("M3Parameter/ABoxScale2Start.m3p").read_bytes(), reject=True)
    for fmt in ("png", "jpg", "bmp"):
        actual = folder / (fmt + "." + fmt)
        actual.write_bytes(b"keep")
        requested = folder / (fmt + (".png" if fmt == "bmp" else ".bmp"))
        result = subprocess.run(cmd + ["--render", str(path).replace("/", "\\"), "--compact8",
                                       "--output", str(requested).replace("/", "\\"),
                                       "--format", fmt, "--width", "96", "--height", "96"],
                                timeout=90)
        check(result.returncode == 1 and actual.read_bytes() == b"keep", f"overwrote {fmt}")
        actual = folder / ("new-" + fmt + "." + fmt)
        result = subprocess.run(cmd + ["--render", str(path).replace("/", "\\"), "--compact8",
                                       "--output", str(actual).replace("/", "\\"),
                                       "--width", "96", "--height", "96", "--threads", "1"],
                                timeout=90)
        signature = {"png": b"\x89PNG\r\n\x1a\n", "jpg": b"\xff\xd8", "bmp": b"BM"}[fmt]
        check(result.returncode == 0 and actual.read_bytes().startswith(signature),
              f"bad {fmt} output")

    data = bytearray(original)
    # Remove ray jitter and automatic effects from both sides of each comparison.
    for offset in (16, 133, 149, 181, 331, 336):
        data[offset] &= 254
    data[149] &= 127
    expected = control(folder, "pair", data)
    check(compact(folder, "alternate", data) == expected, "F1/F8 order or options changed")
    target = folder / "concurrent.bmp"
    args = cmd + ["--render", str(folder / "alternate.m3p").replace("/", "\\"), "--compact8",
                  "--output", str(target).replace("/", "\\"), "--width", str(WIDTH),
                  "--height", str(HEIGHT), "--threads", "1"]
    with ThreadPoolExecutor(max_workers=2) as pool:
        results = [pool.submit(subprocess.run, args, timeout=90) for _ in range(2)]
        codes = sorted(job.result().returncode for job in results)
    check(codes == [0, 1] and bitmap(target, WIDTH, HEIGHT) == expected, "concurrent output")
    check(control(folder, "power", data, power_only=True) != expected, "F8 had no effect")
    tail = control(folder, "repeat-second", data, repeat=1)
    check(tail != expected, "repeat point had no effect")
    for tag, index in [("hole", 4), ("last", 7)]:
        changed = data.copy()
        changed[853] = index << 4 | 7
        check(compact(folder, tag, changed) == tail, f"wrong repeat from {tag}")
    rejections(folder, data)
    check(path.read_bytes() == original, "Test8 changed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=".", prefix="mb3d-compact-") as tmp:
        exercise(Path(Path(tmp).name))
    print("PASS Win64 Test8 compaction, pixel controls, repeat mapping and rejections")
