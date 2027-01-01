# Mandelbulb 3D x64 changelog

## mb3d-x64-v0.1.1-rc.4 (2027-01-01)

RC.4 fixes problems with stopping renders, saving unfinished images and changing scenes while a calculation is running.

### Rendering and saving

- If you press Stop during a tile’s final repaint, the series stops without saving that tile. Closing the window during the repaint also cancels the pending save if the program has to wait for painting to stop.
- The program waits for the last hard-shadow rows to be painted before saving batch output. Opening another image waits for the previous image’s painters to finish.
- Changing the image size in the main window during a calculation leaves the current picture’s dimensions unchanged. Rotation reset is disabled during rendering.
- Mutation previews keep their formula state separate from the main calculation. A stalled preview worker can still use CPU and memory until the program exits.

### Batch rendering and animation

- Stopping during automatic depth of field no longer saves the unfinished picture, in a batch or with “Start rendering and save M3I”. Stopping a batch there returns control to the batch list. The Monte Carlo batch list blocks Clear and Del Entry while the batch runs.
- Animation frame names keep embedded dots. Existing frames stay in place until the program starts writing their replacements.

### Command-line rendering

- Give `--output` a filename ending in `.png`, `.jpg`, `.jpeg` or `.bmp`. If you specify `--format`, it must match the extension.
- Save the scene as a whole picture before rendering. The command rejects scenes set to a single tile of a larger image.
- A missing background picture, light map or diffuse color map from the Lighting window produces a warning. Missing frames in map sequences can still leave a blank map without a warning.

---

## mb3d-x64-v0.1.1-rc.3 (2026-12-30)

This Win64 release candidate spreads rendering work across available threads, reduces command-line startup work and fixes several ways a Monte Carlo batch could get stuck after Stop.

### Rendering and post-processing

- Workers take the next available row during the main render, hard shadows, DE ambient occlusion and reflections. Reflections keep fixed rows for dIFS-only transparency to preserve cut-surface shading. Random sampling noise can vary between renders.
- Depth of field splits output rows across workers while keeping source pixels in order. After you press Stop on the main image, render controls stay disabled until those workers finish.
- Command-line renders skip building the formula menus at startup. Volume light maps can use up to the worker count selected with `--threads`, capped at 64 workers and the number of rows in a map face.
- The interface checks for messages during 15-bit ambient shadow smoothing. The completion timer responds sooner after 15-bit and 24-bit screen-space ambient occlusion passes.
- Level 8 normal smoothing reuses intermediate coordinates while keeping the same 124 samples in order. Formula maps filter three color channels together with SSE2.

### Formulas

- The analytical distance estimator can call Amazing Box or Amazing Surf directly when the formula occupies the only slot and runs once per cycle.
- Reuse trigonometric results for repeated polygon angles. Reduce work in dIFS distance comparisons, stock polygon folds and identity rotations in ABoxPlatinumB.
- Use SSE2 for stock `transformIFS` and contiguous Menger3 coordinate sorting. Inline axis folds in Amazing Surf 2, ABoxMod1 and ASurfMod1. Copy and clear short vectors directly.

### Monte Carlo

- Ignore batch starts during a manual render. Restore batch controls after a stopped render and release the network reservation for an unsaved frame. If cleanup fails, check the frame’s output file for an empty reservation before retrying.
- Skip a discarded noise calculation when loading, resuming or stopping a render.

### Trying RC.3

Extract the complete `MB3D-Win64.zip` into a new writable folder. Keep previous versions separate and back up your scenes. Run `Mandelbulb3D64.exe` and follow `NATIVE-WINDOWS.txt`. Try the same scene with one and four workers, then try stopping depth of field on the main image.

**Known limitations** — Wait for a Monte Carlo batch to stop before using Clear or Del Entry. The running batch can still reference those entries. Wait for volume map preparation to finish before importing another scene. Stopping automatic depth of field in a batch can leave the main batch list in the stopping state. Use separate working directories for simultaneous launches under Wine.

### Build options

For comparisons, define `MB3D_STATIC_ROWS` for fixed row assignment, `MB3D_SINGLE_DOF` for single-worker depth of field, `MB3D_GENERIC_BOX_DRIVER` for the full hybrid loop or `MB3D_GENERIC_PLATINUM` for the original projections. The portable paths use `MB3D_PORTABLE_DIFS`, `MB3D_PORTABLE_ROTATE`, `MB3D_PORTABLE_MAPS` and `MB3D_PORTABLE_COPY`.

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
