# FabNote architecture

Review draft · [Product and file contract](SPEC.md) · [Milestone gates](MILESTONES.md)

The filesystem owns persisted notes. An open note holds editable Markdown boxes
and ink in independent collections. Both use one world coordinate system.
Rendering, layout and the link graph are derived views that can be rebuilt.

## Build and platform boundary

Use C++20, CMake and checked-in `CMakePresets.json` configure, build and test
presets. Keep machine paths in local settings. The proposed first renderer is a
custom 2D `QRhiWidget` in a Qt Widgets shell. It requires Qt 6.7 or newer.
Pin the tested Qt 6 SDK version on both targets because the underlying QRhi
interfaces have limited compatibility guarantees. Confine `Qt6::GuiPrivate`
and QRhi headers to the renderer. [Qt QRhiWidget](https://doc.qt.io/qt-6/qrhiwidget.html)

| Proposed preset | Toolchain and runtime | Graphics policy |
| --- | --- | --- |
| `linux-wayland` | Native Linux compiler, Qt Wayland platform plugin | Try Vulkan first, support OpenGL fallback |
| `windows-arm64` | MSVC ARM64, ARM64 Qt SDK and `arm64-windows` target libraries | Start with Direct3D 11, validate Direct3D 12 as a selectable backend |

Select one backend for the entire top-level window before showing it. If
initialisation fails, recreate the window with the fallback while retaining
the note session. Report the selected backend and any failure. On Wayland
request an alpha-capable translucent window, preserve alpha through composition
and test with blur enabled and disabled. Hyprland owns the blur effect.

Use one vcpkg manifest with a pinned registry baseline for `cmark-gfm` and
MicroTeX. Supply a project overlay port where the registry lacks a suitable
build. Pin overlay sources by revision and checksum. Install the matching Qt 6
SDK separately and pass its location explicitly to both the application and
the MicroTeX port. Build MicroTeX with `-DQT=ON` and stage its resource files
and fonts. Check that both link against the same Qt installation and target
architecture. Keep build-host tools distinct from target binaries.
[vcpkg manifests](https://learn.microsoft.com/en-us/vcpkg/concepts/manifest-mode) ·
[MicroTeX build options](https://github.com/NanoMichael/MicroTeX) ·
[Qt for Windows](https://doc.qt.io/qt-6/windows.html)

## Ownership and data flow

| Boundary | Owns | Exchanges |
| --- | --- | --- |
| UI and platform | Qt window, notebook tree, toolbar, accessible input, focus and IME | User intents and device capabilities |
| Note session | Open note, command history, dirty revisions, active tool and save coordination | Edits, immutable snapshots and revision-tagged results |
| Document model | Box IDs, geometry, Markdown source, parsed spans and link extraction | Source ranges, layout inputs and changed box IDs |
| Ink | Raw samples, brush evaluation, hit testing, stroke edits and spatial index | Stroke changes and renderable paths |
| Canvas | Camera, extent, culling, GPU resources and final composition | World-space draw data, inverse transforms and hit locations |
| Storage and indexing | Package codecs, atomic file operations, watch reconciliation and in-memory graph | File snapshots, conflicts, note paths and link deltas |

The GUI thread applies edit commands and owns Qt widgets and the widget's render
callbacks. A command records its inverse and which file it changes. Pass immutable
snapshots to workers for parsing, file I/O and indexing. Tag results with note
identity and revision, plus box ID where relevant. Discard stale derived results.
An older successful save advances only its own persisted revision. A newer edit
stays dirty. Rebase or clear affected undo history when accepting an external
replacement so undo cannot silently resurrect an obsolete version.

## Viewport and layout

Use double precision for world positions and camera origin. Convert a world
point to a logical view point with `(world − origin) × zoom`. Invert that mapping
once for input. Apply device pixel ratio when allocating or addressing physical
render targets. Subtract the camera origin before converting vertices to GPU
floats to preserve local precision far from the origin.

Compute each axis independently. Let `V` be the visible span in world units,
`E` the previous extent and `B` the furthest painted edge, including stroke
radius, laid-out boxes and live input. Use `max(V, E, B + margin)` for occupied
axes and `max(V, E)` for empty ones. Clamp the camera to the range from zero
to extent minus visible span. Initialise `E` to zero on open. Text reflow can
increase the extent without translating any content.

Query a world-space spatial index for visible boxes and stroke segments. Draw
the page, box contents in source order, committed ink, live ink and transient
selection affordances. Position the active text caret and IME candidate anchor
with the same transform. Route keyboard input through the focused editor and
composite its text in the box layer so opaque editor surfaces cannot hide ink.
Invalidate only changed layouts and geometry. Recreate GPU resources from CPU
snapshots after device loss. Canvas size never determines texture dimensions.

## Ink data and editing

Proposed `ink.json` version 1 stores strokes in paint order. A single sample
represents a dot. Here is a two-sample stroke.

```json
{
  "version": 1,
  "strokes": [
    {
      "id": "s1",
      "brush": {"type": "pen", "color": "#3366CCFF", "width": 3, "profile": "light-v1"},
      "samples": [
        {"x": 18.5, "y": 24, "pressure": 0.4, "t": 0, "tiltX": 12, "tiltY": -5},
        {"x": 20, "y": 27.5, "pressure": 0.7, "t": 8, "tiltX": 14, "tiltY": -5}
      ]
    }
  ]
}
```

- Require unique nonempty stroke IDs, positive nominal world width, RGBA hex
  colour and at least one sample. Positions follow the box coordinate rules.
  Store normalised pressure in `[0, 1]`, nondecreasing elapsed milliseconds
  from stroke start and optional signed tilt angles in degrees. Omit unavailable
  tilt and use a constant pressure for unsupported devices. Validate finite values.
- Keep the input samples before smoothing. Interpolate boundary crossings and
  split disjoint visible runs when clipping at the origin. Group the runs into
  one undoable gesture. Keep mesh data and device-specific coordinates transient.
- Version the pressure curve and smoothing together as a brush profile. M1 uses
  a short causal filter, a positive minimum width and endpoint preservation.
  Feed incremental and replay rendering through the same profile. New profiles
  can add prediction or tilt behaviour while old strokes retain their appearance.
- For erasing, query the swept eraser bounds, then intersect its swept path
  with the visible stroke including local radius. M1 removes hit IDs once per
  gesture. Store original strokes and order for undo. Later, split at the cut
  intervals, interpolate attributes and replace each hit with ordered fragments
  carrying fresh IDs. Preserve the evaluated curve near cuts, versioning the
  representation if replaying trimmed samples would reshape it.

Handle proximity at the application level and tablet contact at the canvas.
Track the selected tool, temporary eraser override, pen contact and suppressed
touch IDs independently. Accept handled tablet events and filter duplicate
synthesised mouse input. On a mid-contact tool change, finish the current
operation and start the next at the transition point. On cancellation or focus
loss, retain accepted ink, clear capture and ignore stale contacts. The pen
path schedules a frame immediately without waiting for parsing, saves or indexing.
[Qt tablet events](https://doc.qt.io/qt-6/qtabletevent.html)

## Markdown and equations

1. Separate box metadata from UTF-8 bodies using the [marker grammar](SPEC.md#text-boxes-in-contentmd).
   Respect backtick and tilde fences. Before replacing a file, verify that the
   serialised text decodes to the same ordered boxes and bodies. An unclosed
   fence in one box can otherwise swallow the following marker.
2. Expose source edits, stable box IDs, source ranges and semantic spans through
   the internal C++ `DocumentModel` interface. Keep cmark nodes and ownership
   private to the adapter. Parse changed boxes independently with `cmark-gfm`.
   Map UTF-8 byte offsets to Qt text positions at the editor boundary.
3. Run a shared extension pass over eligible source ranges. Protect code and
   escapes, recognise `$$` before `$`, and protect math before parsing
   `[[wikilinks]]`. Preserve original TeX across Markdown punctuation. Preview
   and graph extraction use the same spans. Save the edited source directly.
4. Give only equation spans to MicroTeX. Cache the resulting pixmap or texture
   with baseline and dimensions, keyed by TeX, inline/display mode, font, size,
   colour and raster scale. Bound memory and evict least recently used entries.
   Serialise library access until thread safety is verified. Keep Qt pixmap and
   GPU operations on their owning thread. A failed render falls back to editable
   source. Invalidate the owning box layout if metrics change.

An eventual WYSIWYG editor can issue range edits through the same interface.
Preserve source for untouched regions, including syntax the editor cannot render.
[cmark-gfm](https://github.com/github/cmark-gfm)

## Persistence, conflict handling and indexing

The package is the unit of navigation. **Atomicity is per file.** Independent
text and ink files allow either to arrive first through a sync client. There is
no cross-file commit guarantee or distributed lock.

1. On open, record the last observed content fingerprint for each file, including
   whether it exists. Distinguish new packages from incomplete synced packages.
   Surface malformed data, unknown ink versions or unavailable files without
   overwriting them. Keep independently readable layers available.
2. Serialise saves per note. Snapshot dirty revisions, then stage each changed
   file in its destination directory. Commit new assets under collision-resistant
   names before publishing references. Confine resolved asset paths to the
   package, including through symlinks. Keep unreferenced assets after failures.
3. Recheck the destination against its baseline before replacement. If it has
   diverged, stop that write and retain the local snapshot for conflict handling.
   Use `QSaveFile` with direct-write fallback disabled. Check open, write and
   commit results. Advance the baseline only for successful replacements.
   On partial failure, retry only pending work against fresh checks.
   [Qt QSaveFile](https://doc.qt.io/qt-6/qsavefile.html)
4. Reconcile after commit. Compare observed content against expected fingerprints
   to recognise self-writes. A concurrent external writer can still race the
   final check. Surface observed divergence and preserve provider conflict copies.
   Local success means the file was committed locally. Cloud upload is independent.
5. Scan on notebook open. Watch directories and relevant files, coalesce bursts,
   reattach watches after replacement and rescan affected paths. Ignore temporary
   files. Retry transient failures and reconcile on focus return or missed watches.
   Use periodic rescans where watch limits prevent coverage.
   [Qt QFileSystemWatcher](https://doc.qt.io/qt-6/qfilesystemwatcher.html)
6. Key notes by notebook-relative path. Maintain title candidates, outgoing
   references, unresolved targets and reverse edges in memory. Diff only changed
   sources and re-resolve references affected by title or path changes. Ink-only
   saves skip Markdown parsing. Removing the index and rescanning must reproduce
   the same tree and backlinks from disk.
