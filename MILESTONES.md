# FabNote milestones

Review draft · [Product specification](SPEC.md) · [Architecture](ARCHITECTURE.md)

Each milestone ends with a demonstrable workflow and checks that can fail.
The sequence below is proposed. Milestone 1 is split into M1a (platform input
and canvas gate) and M1b (single-note text and persistence). Conflict recovery
and retry UI land in M3, and geometric stroke splitting (partial erasing and
origin-boundary cuts) lands in M4.

## M0 — Prove the native build and rendering path

Establish the C++20 CMake presets (with `QT_HOST_PATH` for cross-builds),
pinned `FetchContent` dependencies (`tinyxml2`, `cmark-gfm` and `MicroTeX`
with `-DQT=ON`) and external Qt 6 SDK setup.
Exercise the graphics and dependency choices before building the editor.

**Exit checks**

- Configure and build from a clean checkout on Linux and Windows ARM64 without
  `qt.toolchain.cmake` collisions. Record the tested Qt version, compilers,
  `QT_HOST_PATH` and dependency pins. Verify the Windows executable
  and runtime libraries are native ARM64 linked to the dynamic MSVC CRT
  (`/MD`/`/MDd`).
- Compile vertex and fragment shaders with host `qsb` through `qt_add_shaders`.
  Verify the embedded packages offscreen and read back the premultiplied
  triangle before and after resize on each graphics backend, including the
  replacement window after forced fallback.
- Open a dark Qt window and resize a GPU viewport. Verify Linux uses Wayland
  with `Qt::WA_TranslucentBackground`, `alphaBufferSize(8)` and premultiplied
  `QRhiWidget` alpha. Verify native Vulkan swapchain alpha and compare the
  composited Vulkan and OpenGL output over a controlled backdrop. Inspect the
  viewport and overlay edges for fringes with Hyprland blur on and off, and
  check opaque mode. Verify Windows uses opaque native Direct3D windows
  without `WA_TranslucentBackground`. Exercise Vulkan and OpenGL on Linux and
  Direct3D 11 and 12 on capable Windows hardware. Force a preferred-backend
  failure and demonstrate queued fallback window recreation.
- Parse a GFM sample and render an equation with the packaged MicroTeX resources
  on both targets, including a launch outside the build directory.

## M1a — Platform input and canvas gate

Prove the risky platform input and rendering constraints before building text
editing or persistence: translucent Wayland window and opaque Windows ARM64
window, `QRhiWidget` live ink, touch pan/pinch, palm suppression, whole-stroke
erasing, visual `(0, 0)` clipping and pen latency benchmarks.

**Exit checks**

- Start at the origin. Add strokes at the right and bottom edges independently.
  Verify automatic `E_content` growth with a margin, zoom clamping (`0.25`–`8.0`),
  and that zooming out does not ratchet empty space into session extent. Pan and
  zoom at multiple display scales. Visually clip ink at `(0, 0)` without dragging
  a line along the boundary on exit/re-entry.
- On real pen hardware, check dots, slow diagonals, quick curves, light and
  heavy pressure, final endpoints, tilt capture where available and `light-v1`
  replay. Check steady `1.0×` width with the `0.5` no-pressure default. Verify
  that synthesised mouse events never duplicate a stroke.
- Cancel a pinch on pen approach. Rest a palm during writing and leave it down
  after pen-up. Verify navigation resumes only on fresh contact after suppression.
  Repeat with hover disabled, after window/application deactivate and after focus
  loss so missed Wayland proximity-leave events never deadlock touch.
- Sweep across several strokes and a dot to erase whole strokes. Undo once to
  restore their geometry and order. Test toolbar persistence, pen inversion and
  configured barrel-button override where supported (isolated from mouse
  right-click). Hover alone must leave the canvas intact.
- Record pen-event-to-frame-submission median and p95 on each target, with
  device, refresh rate and backend. Use these measurements to set a regression
  budget for subsequent milestones.

## M1b — Single-note text and persistence

Deliver a small end-to-end single-note workflow on top of M1a: create or open a
local `.fabnote/` note, type plain Markdown in floating boxes, undo, save via
worker-thread `QSaveFile` and reopen.

**Exit checks**

- Draw over unfocused text boxes, then focus a box (transparent-background
  `QPlainTextEdit` above ink while editing; returns below ink on focus loss),
  type enough to wrap, resize, overlap and move boxes. Verify focusing an
  overlapped box does not reorder `content.md`, tall boxes tile without hitting
  GPU `maxTextureSize`, and stroke coordinates stay identical before and after
  reopen. A text-only save leaves `ink.json` byte-identical and vice versa.
- Round-trip the [two-box example](SPEC.md#text-boxes-in-contentmd), a plain
  marker-free file, Unicode, LF and CRLF inputs (normalised to LF on write),
  literal markers in CommonMark fences and fractional positions. Save twice and
  check that empty boxes and intentional blank lines survive. Verify duplicate
  IDs and invalid dimensions surface recoverable errors, and that an unclosed
  fence in the actively focused box defers the autosave error banner while
  warning on explicit Save or Close.
- Round-trip `ink.json` v1 with compact sample arrays, explicit `#RRGGBBAA`
  colours, floating-point `t` and optional `visibleSpans`. Verify worker-thread
  `QSaveFile` commits (`setDirectWriteFallback(false)`, with bounded Windows
  sharing-violation retry) keep the live pen stroke advancing while I/O is
  stalled, comparing latency against the M1a baseline.

## M2 — Edit Markdown, equations and attachments

Add live preview through `DocumentModel`, GFM formatting, GUI-thread-budgeted
equation rendering and pasting images or files into a box.

**Exit checks**

- Edit a table, a task list, non-ASCII text, currency prose (`$5` and `$10`) and
  both inline and multiline math. Validate caret mapping, equation baseline,
  wrapping and the saved Markdown in an external editor. Escapes, currency and
  code spans stay literal.
- Break one formula, then repair it. Verify other boxes and ink stay usable,
  repeated formulas reuse cached renders, zoom or theme changes refresh them,
  and MicroTeX layout pauses during live pen strokes without stalling ink.
  Check that an obsolete preview cannot replace newer text.
- Paste two different files with the same name and move the entire notebook.
  Verify lowercase ASCII collision-resistant filenames in `assets/` resolve on
  both Linux and Windows. Fail an asset write and verify the saved text contains
  no new dangling reference. Remove an asset externally and check its
  placeholder. Reject paths escaping the package.

## M3 — Navigate linked notebooks under external change

Add the notebook and section tree, wikilink navigation, backlinks,
directory-level watching, external-edit conflict recovery and partial-commit
retry across an entire synced folder.

**Exit checks**

- Resolve a unique title, a case-folded title, a qualified path, two identical
  or case-colliding titles and a missing target. Add, move, rename and remove
  notes externally. Verify backlinks and unresolved links match a fresh scan
  after each settled change.
- Interrupt a save before replacement, fail the second of two file commits and
  exercise an external edit before commit. Check that every destination is a
  complete old or new file, unsaved edits remain visible, conflict recovery
  preserves both versions and partial-commit retry completes only pending work.
- Replace a Markdown file twice by rename (verifying directory-level watches on
  Linux and Windows survive replacement), simulate lost notifications and
  deliver `ink.json` before `content.md`. Verify the missing `content.md` layer
  opens read-only (`awaiting sync`), recovers cleanly when it arrives, never
  saves as empty, causes no self-save reload loop and skips Markdown reparse on
  ink-only changes.
- Exercise offline edits and later synchronisation in OneDrive and Google Drive
  folders where available (including transient Windows sharing violations on
  `QSaveFile::commit()`). Record client and platform coverage and verify
  conflict copies survive.

## M4 — Erase part of a stroke and geometric origin clipping

Ship a partial eraser alongside the whole-stroke tool and geometric `(0, 0)`
origin-boundary clipping using `visibleSpans` and `startCap`/`endCap` metadata.
Keep M1b notes readable and preserve the appearance of untouched ink.

**Exit checks**

- Cut the middle of a pressure-varying curve. Verify `light-v1` still evaluates
  over the full raw `samples` and both `visibleSpans` fragments retain their
  exact shape, width, `"flat"` cut caps, `"round"` outer caps, colour and order
  through zoom, save and reopen.
- Cross the top and left `(0, 0)` boundaries with a pen and verify geometric
  `visibleSpans` gaps on re-entry with no line dragged along the boundary.
- Cover endpoints, dots, repeated crossings, complete removal, overlapping
  strokes and an eraser sweep faster than the sampling interval. Check that no
  line reconnects a removed interval.
- Undo and redo a multi-stroke sweep as one action. Compare restored spans,
  samples and order with the original. Recheck M1a latency on a densely inked
  note.

## Later editor and brush work

WYSIWYG editing, prediction and tilt-sensitive brushes can build on source-range
edits and versioned brush profiles. Before adopting any of them, demonstrate
round trips of older notes and compare responsiveness against the M1a baseline.
