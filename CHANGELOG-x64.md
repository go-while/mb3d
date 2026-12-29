# Mandelbulb 3D x64 changelog

## Unreleased · RC.3 renderer

- Reuse intermediate coordinates at normal smoothing level 8 while keeping all 124 neighboring samples in the same order.
- In the Win64 analytical DE loop, call Amazing Surf directly when it occupies the only slot and runs once per cycle. The existing `MB3D_GENERIC_BOX_DRIVER` switch also selects the full hybrid loop for this case.
- Reuse sine and cosine results for repeated polygon angles in the Win64 polygon operators, KnotsIFS and PolyPyraIFS. Define `MB3D_PORTABLE_DIFS` to use the original calculations.
- Keep the lighting and formula windows hidden during Win64 command-line renders. This skips building the formula menus at startup.
- Skip a discarded noise calculation when loading, resuming or stopping a Monte Carlo render.
- Release the network batch reservation if a Monte Carlo render fails to start, and ignore batch starts during a manual render.
- When a Monte Carlo batch stops before a frame is saved, remove its network reservation and enable the batch button again.
- When you stop depth of field on the main image, keep render controls disabled until the workers finish.
- Build volume light maps in command-line renders using the worker count set by `--threads`, up to the number of rows in a map face.
- Split depth of field by destination row on Win64. Each worker processes source pixels in the original order. Define `MB3D_SINGLE_DOF` for one worker. The main thread handles window messages while it waits for workers.
- On Win64, check for window messages at 30 ms intervals during row smoothing for 15-bit ambient shadows.
- Filter the three color channels of formula maps together with SSE2 on Win64. Both 32-bit and 48-bit pixels keep the existing spline weights and rounding order. Define `MB3D_PORTABLE_MAPS` to use the Pascal filter.
- Inline the axis folds in `ABoxMod1` and `ASurfMod1`.
- Sort the three Menger3 coordinates with SSE2 when they are contiguous. The portable rotation switch also selects the original comparisons.
- Inline both axis folds in Amazing Surf 2 so the compiler can use a constant mask for each axis.
- Shorten the wait after 15-bit and 24-bit screen-space ambient occlusion passes on Win64. The completion timer checks again after 5 ms when all workers have finished.
- Copy and clear short vectors directly instead of through the generic memory routines. Define `MB3D_PORTABLE_COPY` for the Pascal versions.
- Combine scale, translation and rotation for stock `transformIFS` with SSE2. Define `MB3D_PORTABLE_ROTATE` for the scalar transform.
- Reuse sine and cosine results per worker for repeated polygon angles with matching x87 settings. Define `MB3D_PORTABLE_DIFS` to disable reuse.
- Give the next image row to the worker that is ready instead of a fixed share per worker. This applies to the main render, hard shadows, DEAO and reflections on Win64. Reflections keep fixed rows when transparency is restricted to dIFS so cut surfaces retain their shading. Random sampling noise can fall differently, as it already does between runs. Define `MB3D_STATIC_ROWS` for the previous split.
- Call the built-in Amazing Box distance formula directly when it is the only slot and runs once per cycle. Define `MB3D_GENERIC_BOX_DRIVER` to use the full hybrid loop.
- Skip four identity rotations in ABoxPlatinumB for finite inputs, including the Hydra example. The final rotation still runs. Define `MB3D_GENERIC_PLATINUM` to use the original projections.
- Reduce work in the dIFS loop when selecting a formula and comparing distances. Equal distances keep the previous winner. Define `MB3D_PORTABLE_DIFS` for the Pascal comparison.
- Skip sine and cosine for the central sector of positive-order stock polygon folds, including Apollo2D-IFS. Symmetric folds still reflect the result.

---

## mb3d-x64-v0.1.1-rc.2 (2026-12-28)

This second Win64 release candidate fixes a blank Monte Carlo preview, expands the Lazarus themes and uses SSE2 in two rendering paths.

### Changes

- Refresh the Monte Carlo preview after painting the color or depth buffer. Keep the final batch image in sync with completed samples.
- Wrap Viewing and Image on narrow main windows and use plain LCL tooltips under Wine.
- Restore mouse-wheel scrolling over Navigator formula names, values and sliders. Clamp the list to the last three available options when switching formulas.
- Draw slider tracks directly on Wine, including with system colors. Restore the dots marking active formulas and lights.
- Paint themed buttons and checkboxes when Wine sends a paint request without a drawing context.
- Expand Prefs → Themes to style buttons, checkboxes, radio buttons, tabs, text fields and slider tracks as well as window backgrounds. Add Glossy, Carbon, Graphite and a live palette preview. Choose Default (System) to restore system colors.
- Move the dIFS iteration loop out of the callback cleanup code. The renderer still restores the active formula slot if a callback fails.
- Use SSE2 on Win64 to calculate two coordinates together in Amazing Box DE and two rows together in forward stock rotations. No AVX support is required. The build defines `MB3D_PORTABLE_FOLD` and `MB3D_PORTABLE_ROTATE` select the original Pascal paths independently.
- Keep the original upstream history in `CHANGELOG.txt` and the Win64 changes in `CHANGELOG-x64.md`. Both files ship in the ZIP. GitHub release notes come from the newest x64 release entry.

### Trying RC.2

Extract the complete ZIP into a new writable directory. Keep Win32, RC.1 and your original scenes separate. Start with `Mandelbulb3D64.exe` and follow `NATIVE-WINDOWS.txt`.

Please check the Monte Carlo preview against a saved image, scroll over Navigator formula values and try Glossy under Prefs → Themes. The new themes use Lazarus controls and do not load Delphi skins.

The desktop checks ran under Wine at 100% scaling. Native Windows and higher scaling still need visual testing. We could not reproduce every report of empty tooltips. If you see one, include the control name, theme, display scaling and Windows or Wine version in your report.

---

## mb3d-x64-v0.1.1-rc.1 (2026-12-28)

First Windows x64 release candidate for the desktop editor and command-line renderer. The x64 version numbers are independent of upstream Win32 versions.

### Changes

- Ported the rendering engine to 64-bit Windows with Free Pascal and Lazarus. Larger scenes can use more memory than the 32-bit process permits.
- Bundled 497 formula files with matching native implementations, including 37 EM formulas. The renderer does not execute arbitrary Win32 formula code.
- Added the optional `--compact8` command-line import for compatible eight-slot scenes such as Test8. The desktop editor still uses six slots.
- Fixed reflected shadow rays that could stall a render and corrected Navigator updates at the image edges.
- Kept formula labels clear of numeric fields, raised open lists above edits and fixed option 16 overwriting option 15.
- Restored the five Lighting previews and requested classic slider tracks under Wine.
- Added Ocean, Meadow, Sandstone and Lavender window colors alongside the system default. These palettes retain native controls.

### Trying the candidate

Extract the complete ZIP into a new writable directory separate from Win32. Back up existing scenes. Start with `M3Parameter\ABoxScale2Start.m3p` and follow `NATIVE-WINDOWS.txt`. Source and rebuild instructions are included.

Please report the Windows or Wine version, display scaling and scene name with any problems. Desktop layout at high DPI and slider visibility on different Wine desktops still need verification. Random sampling and floating-point differences can change rendered pixels.

---
