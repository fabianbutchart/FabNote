# FabNote milestones

Review draft · [Product specification](SPEC.md) · [Architecture](ARCHITECTURE.md)

Each milestone ends with a demonstrable workflow and checks that can fail.
The sequence below is proposed. M1 includes usable pen input and whole-stroke
erasing. Partial-stroke erasing is required in M4.

## M0 — Prove the native build and rendering path

Establish the C++20 CMake presets, shared pinned vcpkg manifest and external Qt 6
SDK setup. Exercise the graphics and dependency choices before building the editor.

**Exit checks**

- Configure and build from a clean checkout on Linux and Windows ARM64. Record
  the tested Qt version, compilers, triplets and dependency pins. Verify the
  Windows executable and runtime libraries are native ARM64.
- Open a dark Qt window and resize a GPU viewport. Verify Linux uses Wayland,
  inspect alpha with Hyprland blur on and off, and check opaque mode. Exercise
  Vulkan and OpenGL on Linux and Direct3D 11 and 12 on capable Windows hardware.
  Force a preferred-backend failure and demonstrate a usable fallback.
- Parse a GFM sample and render an equation with the packaged MicroTeX resources
  on both targets, including a launch outside the build directory.

## M1 — Write, draw, erase and reopen one note

Deliver a small end-to-end notebook workflow. Create or open a local note,
type plain Markdown in floating boxes, navigate the canvas, draw with a pen,
erase whole strokes, undo, save and reopen. Include atomic saves and detection
of conflicting external changes from the first persistent build.

**Exit checks**

- Start at the origin. Add content at the right and bottom edges independently.
  Verify automatic growth with a margin. Pan and zoom at multiple display scales.
  Cross the top and left boundaries with a pen and verify clipped, disconnected
  runs on re-entry. Check that saved positions stay nonnegative.
- Draw over text, then type enough to wrap, resize, overlap and move boxes.
  Compare stroke coordinates before and after, including after reopen. A
  text-only save leaves `ink.json` byte-identical and vice versa.
- Round-trip the [two-box example](SPEC.md#text-boxes-in-contentmd), a plain
  marker-free file, Unicode, literal markers in fences and fractional positions.
  Save twice and check that empty boxes and intentional blank lines survive.
  Recover safely from duplicate IDs, invalid dimensions and an unclosed fence
  that would consume the next box.
- On real pen hardware, check dots, slow diagonals, quick curves, light and
  heavy pressure, final endpoints, tilt capture where available and replay.
  Check steady width without pressure. Verify that synthesised mouse events
  never duplicate a stroke.
- Cancel a pinch on pen approach. Rest a palm during writing and leave it down
  after pen-up. Verify navigation resumes only on fresh contact after suppression.
  Repeat with hover disabled and after focus loss.
- Sweep across several strokes and a dot. Undo once to restore their geometry
  and order. Test toolbar persistence, inversion and barrel-button release
  where supported. Hover alone must leave the note intact.
- Interrupt a save before replacement and fail the second of two file commits.
  Check that every destination is a complete old or new file, unsaved edits
  remain visible and retry completes. Exercise an external edit before commit.
- Record pen-event-to-frame-submission median and p95 on each target, with
  device, refresh rate and backend. Compare idle drawing with drawing during
  a delayed save. Verify the live stroke advances while I/O is stalled. Use
  these measurements to set a regression budget for subsequent milestones.

## M2 — Edit Markdown, equations and attachments

Add live preview through `DocumentModel`, GFM formatting, equation rendering
and pasting images or files into a box.

**Exit checks**

- Edit a table, a task list, non-ASCII text and both inline and multiline math.
  Validate caret mapping, equation baseline, wrapping and the saved Markdown
  in an external editor. Escapes and code spans stay literal.
- Break one formula, then repair it. Verify other boxes and ink stay usable,
  repeated formulas reuse cached renders and zoom or theme changes refresh them.
  Check that an obsolete preview cannot replace newer text.
- Paste two different files with the same name and move the entire notebook.
  Both references must resolve. Fail an asset write and verify the saved text
  contains no new dangling reference. Remove an asset externally and check its
  placeholder. Reject paths escaping the package.

## M3 — Navigate linked notebooks under external change

Add the notebook and section tree, wikilink navigation, backlinks, incremental
watching and conflict recovery across an entire synced folder.

**Exit checks**

- Resolve a unique title, a qualified path, two identical titles and a missing
  target. Add, move, rename and remove notes externally. Verify backlinks and
  unresolved links match a fresh scan after each settled change.
- Replace a Markdown file twice by rename, simulate lost notifications and
  deliver ink before text. Verify recovery, watch reattachment and an intact
  local edit when the same file changes remotely. Confirm a self-save causes
  no reload loop and ink-only changes cause no Markdown reparse.
- Exercise offline edits and later synchronisation in OneDrive and Google Drive
  folders where available. Record client and platform coverage. Verify conflict
  copies survive and a temporarily missing file is never saved as empty.

## M4 — Erase part of a stroke

Ship a partial eraser alongside the whole-stroke tool. Keep M1 notes readable
and preserve the appearance of untouched ink.

**Exit checks**

- Cut the middle of a pressure-varying curve. Verify both fragments retain
  their shape, width, colour and order through zoom, save and reopen.
- Cover endpoints, dots, repeated crossings, complete removal, overlapping
  strokes and an eraser sweep faster than the sampling interval. Check that
  fragments have unique IDs and no line reconnects a removed interval.
- Undo and redo a multi-stroke sweep as one action. Compare restored samples
  and order with the original. Recheck M1 latency on a densely inked note.

## Later editor and brush work

WYSIWYG editing, prediction and tilt-sensitive brushes can build on source-range
edits and versioned brush profiles. Before adopting any of them, demonstrate
round trips of older notes and compare responsiveness against the M1 baseline.
