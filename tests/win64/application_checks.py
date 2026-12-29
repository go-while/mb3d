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


def run(folder, scene, tag, threads=1, width=105, height=77, reject=False, scale=1, source=None):
    output = Path(folder).name + "\\" + tag + ".bmp"
    path = Path(folder, tag + ".bmp")
    check(not path.exists(), "output already exists")
    source = source or Path("M3Parameter", scene + ".m3p")
    check(source.is_file(), f"missing scene {scene}")
    cmd = sys.argv[1:] or [r".\Mandelbulb3D64.exe"]
    result = subprocess.run(cmd + ["--render", str(source).replace("/", "\\"),
                                   "--output", output, "--width", str(width * scale),
                                   "--height", str(height * scale), "--threads", str(threads)],
                            timeout=90)
    if reject:
        check(result.returncode == 1 and not path.exists(), f"expected rejection of {tag}")
        return
    check(result.returncode == 0 and path.is_file(), f"render failed for {tag}")
    return bitmap(path, width, height)


def check_effects(folder):
    # Disable the random ray start and all other automatic passes in each
    # copy. Compare a completed effect with the same direct image.
    for scene, tag, option in [
        ("ABoxScale2Start", "ambient", 149),
        ("Dainbramage - Hydra", "normals", 331),
        ("Mandelwerk - Makin seashell", "dof", 181),
        ("toricaleggs", "reflection", 336),
    ]:
        data = bytearray(Path("M3Parameter", scene + ".m3p").read_bytes())
        check(data[0] <= 44 and data[option] & 1, f"unexpected {tag} fixture")
        data[16] &= 254
        data[149] &= 127
        data[189] = 1
        for offset in (133, 149, 181, 331, 336):
            data[offset] &= 254
        path = Path(folder, tag + ".m3p")
        path.write_bytes(data)
        direct = run(folder, scene, tag + "-off", width=96, height=80, source=path)
        data[option] |= 1
        path.write_bytes(data)
        effect = run(folder, scene, tag + "-on", width=96, height=80, source=path)
        check(effect != direct, f"missing {tag} in saved image")
        if tag == "dof":
            # Sorted and forward method, each split between several workers.
            for method in (0, 8):
                data[option] = data[option] & 247 | method
                path.write_bytes(data)
                images = [run(folder, scene, f"dof-{method}-{n}", threads=n,
                              width=96, height=80, source=path) for n in (1, 4, 7)]
                check(images[0] == images[1] == images[2] != direct, "DoF worker count")


def check_volume(folder):
    # ID 44 stores the one-based volume light in the low three bits.
    scene = "KochSurf Sample 6"
    data = bytearray(Path("M3Parameter", scene + ".m3p").read_bytes())
    check(data[0] == 44 and data[343] == 0x32, "unexpected volume fixture")
    for offset in (16, 133, 149, 181, 331, 336):
        data[offset] &= 254
    data[149] &= 127
    path = Path(folder, "volume.m3p")

    def render(light, tag, threads=1, reject=False):
        data[343] = 0x30 | light
        path.write_bytes(data)
        return run(folder, scene, tag, threads=threads, width=200, height=150,
                   source=path, reject=reject)

    direct = render(0, "no-volume")
    position = render(2, "positional")
    check(position == render(2, "positional-four", 4), "volume worker count")
    check(position != direct, "missing positional light")
    directional = render(1, "directional")
    check(directional == render(1, "directional-four", 4), "directional volume worker count")
    check(directional != direct, "missing directional light")
    render(3, "off-light", reject=True)
    data[660:692] = data[500:532]  # light 6 enabled, distinct from a missing light 7
    render(6, "sixth-light")
    render(7, "invalid-light", reject=True)


def rejected_slots(folder):
    # The ID 44 addon starts at 840. Change one field at a time in a copy
    # of the active 188-byte height map slot.
    data = bytearray(Path("M3Parameter/dIFS heart shrub otrap.m3p").read_bytes())
    check(len(data) == 1976 and data[840] == 16, "unexpected dIFS layout")
    for slot in range(848, len(data), 188):
        count, nr, opts, name = struct.unpack_from("<iii32s", data, slot)
        if count and nr >= 20 and name.split(b"\0", 1)[0].lower() == b"heightmapifs":
            check(opts > 0, "missing height map options")
            break
    else:
        raise RuntimeError("no active height map")
    unknown = data.copy()
    struct.pack_into("<32s", unknown, slot + 12, b"UnknownFormula")
    test = Path(folder, "unknown.m3p")
    test.write_bytes(unknown)
    run(folder, "unknown", "unknown-formula", reject=True, source=test)

    struct.pack_into("<d", data, slot + 60, 31999.0)
    test = Path(folder, "missing.m3p")
    test.write_bytes(data)
    run(folder, "missing", "no-map", reject=True, source=test)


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
        run(tmp, "ApolloBalloons dIFS", "difs")
        run(tmp, "Wada basin - Reflect test", "difs-fold", scale=2)
        run(tmp, "dIFS heart shrub otrap", "difs-map", threads=4)
        rejected_slots(tmp)
        check_effects(tmp)
        check_volume(tmp)
        run(tmp, "genQuat helix mix", "mixed")
        run(tmp, "Dainbramage - Hydra", "hydra")
        run(tmp, "MutaGenD4B12E71C70D4FD00357_canary~", "sinh", scale=2)
        run(tmp, "AboxShapes-Misty", "box-modes", width=64, height=48, scale=5)
        run(tmp, "ABoxScale2Start", "too-wide", width=30001, reject=True)
    print("PASS Win64 application renders, BMP colors, worker counts and rejections")
