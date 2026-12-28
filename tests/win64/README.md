# Portable Pascal checks

Run these commands from the repository root in a Windows command prompt with
FPC and its Win64 units on the search path. The file checks read the bundled
`M3Parameter` directory and the published text example in `CHANGELOG.txt`.

```bat
if not exist x64\checks mkdir x64\checks
for %t in (startup math header file abox iteration) do fpc -B -Mdelphi -Px86_64 -Twin64 -O2 -dPARAMS_PER_THREAD -dJIT_FORMULA_PREPROCESSING -Fu. -FUx64\checks -FEx64\checks tests\win64\%t_checks.pas
for %t in (startup math header file abox iteration) do x64\checks\%t_checks.exe
```

Check for six successful compilations and six `PASS` lines. Use `%%t` in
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
- **Iteration** checks the shared state initializer, callback slots, maps,
  depth packing and offsets across the signed 32-bit byte boundary.
- **Amazing Box** loads `ABoxScale2Start.m3p`, checks distance estimates,
  counts 11,714 hits at 128 × 128 and compares four rays with Win32 samples.
  At those points it allows one packed depth unit and two signed normal
  units per component for rounding differences.
  The preview accepts one iteration per formula pass, standard folds and
  deterministic stepping. Hybrids, Julia mode, cuts, stereo, tiling and
  smoothed normals are outside this first renderer.

Further checks use the application's Lazarus units and Windows
widget set. Build the application first. Use the same compiler, build
defines, unit paths and target as the application, including its
`lib/<cpu>-<os>` directory. Compile `orbit_checks.pas`, `ambient_checks.pas`,
`legacy_checks.pas` and `render_checks.pas` as console programs without the GUI linker option.
Run each executable from the repository root and check for `PASS` and a
zero exit status. On Win64 also compile `stock_checks.pas` and `difs_checks.pas`.
If you have installed all 43 additional originals listed in
`diagnostic_checks.pas`, also compile and run that check from the root.
It verifies their identity, distance estimator type and height map lookup.

- **Legacy options** converts pre-ID 16 built-in selectors and named or hybrid
  external formulas with both immediate and deferred loading. It checks the
  stored values and the defaults for later options. Keep the original Fuzzy,
  Riemann and Quadrat3D files in `M3Formulas` for this check.
- **Orbit** selects the application's actual built-in callbacks. It checks
  all eight built-ins, including integer powers 2 through 8, Julia mode,
  the Folding Int Pow callback and analytical Amazing Box distances.
  It also checks hard and soft shadows on reflected surfaces. A signed
  distance inside the surface must stop the ray while a small positive
  step must keep its original length.
- **Ambient** checks all four randomized high-quality ambient shadow workers.
  It fixes the per-thread random seed and checks the Win32 SSE direction
  masks at two radii in flat and panoramic views.
- **Render** checks BMP export, one-bit voxel PNG depth and orientation,
  ASCII and binary PGM samples and wrap pixels, the light table and map
  samples at every alignment. Raw PGM covers 8-bit and 16-bit heights,
  the header boundary and rejection of incomplete rasters.
  On Win64 it allocates above 4 GiB and checks rejected formula slots
  and unsupported modes.
- **dIFS** checks both iteration entry points, repeated transforms,
  inside flags, hybrid selection and the winning distance and color.
  For 60 shapes and 12 transforms it compares a complete orbit with Win32 reference values
  for the transformed point, scale, color, distance and winning iteration.
  Six height-map checks isolate sampler choice, distance and trap color.
- **Stock** compares 348 native callbacks with Win32 reference vectors and
  all 40 supplied source examples with independent Pascal vectors. It
  checks `JITTrigExample` against the exponential identity for 17 inputs.
  Other cases cover packed options, shape and power ranges, iteration
  results, missing, changed, renamed and oversized files, CRLF normalization
  and invalid hybrids.
  Leave the original `M3Formulas` and `EM_JIT_M3Formulas` directories in
  place for this check.

The normal build uses the checked-in `NativeSources.inc`. To verify it, run
`python tools/prepare_stock_sources.py` from the checkout with Python 3.8
or later. The optional `--write` flag regenerates the include after checking
the pinned source files in `tools/stock_sources.sha256`. Review any change to
the original code, parameter types or order before changing a digest.

The build also uses the checked-in `NativeExpressions.inc`. Run
`python tools/prepare_stock_expressions.py` to check the straight-line
arithmetic against the 109 exact binary formulas in
`tools/stock_expressions.tsv`. This maintenance check uses NASM's
`ndisasm` on PATH. The tool reads the original instructions as data and
rejects unknown operations, registers, offsets and stack layouts. Pass
`--write` to regenerate the include. A normal build needs neither tool.
The x86-64 arithmetic uses x87 control word 027F during a callback and
restores the caller's setting on return. The stock check also exercises
`_asdamTrans` and `Benesi2Pow6` after eight `_sqr_3D` steps. Those orbits
need the extra exponent range even at 53-bit precision.

For `AmazingBox2`, `ABoxPlatinum` and `ABoxPlatinumB`, the stock check
compares all four coordinates bit for bit across x87 control settings.
It checks stack depth, restoration of the control word and clearing an
injected invalid operation. With control word 027F the fold may leave
the masked inexact flag set. It clears exceptions before restoring any
other control word, including one with precision exceptions enabled.

## Application checks

From the root of a disposable build, use Python 3.8 or later with just its
standard library. Keep the executable, data directories and tests together.
The application writes its own preferences and startup log.

```bat
python tests\win64\application_checks.py
```

To use Wine on a test host, pass the Wine launcher and the executable name
as two additional arguments. The script runs the Win64 program with one and
four workers, compares the visible bytes of the resulting 24-bit BMPs and
checks the quaternion hybrid, DEcomb1, MengerTrees and a rotated Amazing
Surf hybrid. It renders dIFS with and without a map and a mixed scene.
Four pairs of small renders check that ambient shadow, normals from depth,
depth of field and reflections change the saved bitmap. The volume light
checks compare directional and positional illumination against the same
scene with the effect off. They also check worker counts and refusal when
the selected light is disabled.
Additional cases cover Hydra, the supplied source example, and a scene
using the selectable box shapes at 5x antialiasing. An unknown active formula, a missing map,
ID 45 without the explicit import option and an out-of-range dimension
must fail without producing an image. Run `compact_checks.py` in the same way
to compare Test8 with a hand-built two-slot scene, including the repeat point,
and to check that unsupported layouts are rejected without changing the input.

For a desktop check, open `M3Parameter/ABoxScale2Start.m3p`, press
**Calculate 3D** and wait for the final repaint. Compare with a Win64
command-line render at the same size. Save an image with and without its
color buffer and reopen both. The storage tests alone do not measure the
largest image the GUI can render.

## Community formulas

For an optional Win64 build, use a separate checkout of
[gannjondal/mb3d-formulas at 2939998](https://github.com/gannjondal/mb3d-formulas/tree/293999807d62912597484118ad0e50e6b91c2f4a).
From the MB3D source root run

```
python tools/prepare_optional_sources.py gnj PATH_TO_FORMULAS --write
python tools/prepare_optional_sources.py gnj PATH_TO_FORMULAS
```

The first command verifies the pinned files and writes `lib/gnj/NativeGnj.inc`.
The second compares it against a fresh translation. Build Win64 with
`-dMB3D_GNJ` and a separate unit directory. Copy the original `.m3f`
files you need to `M3Formulas` next to the executable. Three names have two
accepted revisions. Install only one version of a given name at a time.
The application checks the entire normalized file against the compiled
registry. It never interprets user-provided code.

The optional formulas come from the linked LGPL-2.1 project. Keep the
original authors' credits, license, corresponding sources and preparation
script with any custom build you distribute. The standard build needs no
community checkout or generated include.

### Additional 1.99.37 formulas

The [archived community folder](https://github.com/thr32423/mb3d-rs/tree/d88ec0f8e75afb411d5f1a9cfbdc170a1bfb0744/M3Formulas-community)
is another optional source of files. For a local build, check out that
revision separately. Keep the original credits and notices with it.
From the MB3D source root run

```
python tools/prepare_optional_sources.py community PATH_TO_MB3D_RS --write
python tools/prepare_optional_sources.py community PATH_TO_MB3D_RS
```

Build with `-dMB3D_COMMUNITY` and a fresh unit directory. The generated
include contains 24 Pascal source adaptations. Another 17 callbacks implement
the math in binary formulas. The application still needs the matching original
files in its `M3Formulas` directory. Choose individual files from the collection.
Installing the whole folder over an existing directory can replace a different
version of an installed formula.

Use the same flags and unit directory for `community_checks.pas`. Place its
executable next to the unmodified `M3Formulas-community` folder and run it
from there. It checks which files can be selected and loads their options.
The ordinary build matches 79 of the 129 files. The Gannjondal option alone
matches 87, the community option alone 120, and both together 128. To combine
them, run both preparation steps and define both symbols.

The remaining file is `murl2_fast`. Its original Win32 code triggered x87 stack
faults in all 96 reference calls. Win64 refuses it. A similarly named formula
can have different math, option positions or defaults.

With `MB3D_COMMUNITY` enabled the check also compares one non-default
sample for each of the 17 native callbacks against four coordinates
recorded from the Win32 renderer. It skips the faulty `murl2_fast` file.

## Desktop theme check

Use a disposable source copy and a clean, writable application directory.
The check saves an INI, takes screenshots of the application and changes
the light angle. It also sends mouse-wheel input to Navigator, so leave
the pointer alone during the check. Use a private, unobstructed desktop at 1600 × 1200 or
larger, with no existing MB3D preferences in the test profile.

In the copy of `Mandelbulb3D.lpr`, add `Windows, Types, Graphics, Controls,`
after `LResources,` in the uses list. Insert
`{$I tests/win64/theme_checks.inc}` before the first `var` and
`CheckThemeUI;` immediately before `Application.Run;`. Build the Win64
application as usual. Run from the application directory, inspect
`theme.log` and the eight BMPs, then create an empty `restart.flag` file
and run again. Both runs must exit zero with no FAIL lines. The second
run checks the theme loaded from disk. Keep these changes out of the
release executable.

For manual checks, move the Lighting sliders with the keyboard and mouse,
try the five preset thumbnails, and switch themes while a formula is
open. Check focus, selected and disabled states. Repeat with the system
theme at 100%, 125% and 150% scaling on Windows and Wine.

## Monte Carlo window and toolbar

Use the desktop setup above with a clean application directory. In place
of the theme check, include `tests/win64/mc_display.inc` and call
`CheckMCDisplay;`. Save a colorful, valid v18 text export in
`mc-scene.txt` alongside the EXE. Choose a scene that fits the private
desktop with room for the tool panels. Choose No if the optional
color adjustment dialog appears on import to keep the original lighting.
The probe uses a 1600 × 1200 desktop and a 640 × 480 scene.

Inspect `display.log`, the toolbar and hint BMPs, and the imported and
rendered windows. The check compares the sampled raw colors with both the
Windows bitmap and the unobstructed screen after one actual MC pass.
