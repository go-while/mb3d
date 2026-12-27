# Portable Pascal checks

Run these commands from the repository root in a Windows command prompt with
FPC and its Win64 units on the search path. The file checks read the bundled
`M3Parameter` directory and the published text example in `CHANGELOG.txt`.

```bat
if not exist x64\checks mkdir x64\checks
for %t in (startup math header file abox) do fpc -B -Mdelphi -Px86_64 -Twin64 -O2 -dPARAMS_PER_THREAD -dJIT_FORMULA_PREPROCESSING -Fu. -FUx64\checks -FEx64\checks tests\win64\%t_checks.pas
for %t in (startup math header file abox) do x64\checks\%t_checks.exe
```

Check for five successful compilations and five `PASS` lines. Use `%%t` in
a batch file. For the portable code on i386, use a Win32 compiler, replace
`-Px86_64 -Twin64` with `-Pi386 -Twin32 -dMB3D_PORTABLE_MATH` and use a
separate output directory. Without that define the i386 application keeps
its assembly routines and Lazarus dependencies.

- **Startup** allocates a page above 4 GiB on Win64 and checks alignment,
  masks and guard bytes at all 16 possible offsets.
- **Math** checks the shared vector, matrix, scalar and rotation operations.
- **Header** checks the 840-byte disk layout, packed authors, scalar fields
  on either side of the authors and preservation of the seven live pointers.
- **File** checks byte-preserving round trips of 79 bundled scenes, truncation,
  old layouts, clipboard text, image and Monte Carlo offsets. The ID 45
  eight-slot `Test8.m3p` is rejected. A normal GUI save upgrades the version
  and packs the current authors, so its bytes can differ from the input.
- **Amazing Box** loads `ABoxScale2Start.m3p`, checks distance estimates,
  counts 11,714 hits at 128 × 128 and compares four rays with Win32 samples.
  At those points it allows one packed depth unit and two signed normal
  units per component for rounding differences.
  The preview accepts one iteration per formula pass, standard folds and
  deterministic stepping. Hybrids, Julia mode, cuts, stereo, tiling and
  smoothed normals are outside this first renderer.

The image and Monte Carlo checks cover storage. They do not measure the
largest image the Win32 GUI can render. Animation, large-tile project and
voxel files still have independent serialization paths.
