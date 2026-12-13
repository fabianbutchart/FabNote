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
| `linux-wayland` | Native Linux compiler, `x64-linux` vcpkg triplet, Qt Wayland platform plugin | Try Vulkan first, support OpenGL fallback |
| `windows-arm64` | MSVC ARM64 (`/MD`/`/MDd`), ARM64 Qt SDK, pinned `VCPKG_TARGET_TRIPLET=arm64-windows`, `VCPKG_HOST_TRIPLET` and `QT_HOST_PATH` | Start with Direct3D 11, validate Direct3D 12 as a selectable backend |

Probe backend availability before showing the top-level window (e.g. via
`QRhi::probe()`) to select one backend for the entire window. If
the widget emits `QRhiWidget::renderFailed()` after `show()`,
schedule top-level window recreation with the fallback backend asynchronously
via `Qt::QueuedConnection` (never synchronously inside `initialize()` or
`render()`) while retaining the note session. Report the selected backend and
any failure.

For Wayland translucency and Hyprland blur:
- Never use `QWindow::setWindowOpacity()`.
- Gate `Qt::WA_TranslucentBackground` strictly to Linux/Wayland; never enable it
  on Windows `Direct3D11`/`Direct3D12` top-level windows.
- Configure `QSurfaceFormat::setAlphaBufferSize(8)` before native `QWindow`
  creation on Wayland, clear translucent widget backingstore regions with
  `Qt::transparent` using `QPainter::CompositionMode_Source`, and style
  translucent panels with explicit `rgba(...)` backgrounds.
- Output **premultiplied alpha** (`rgb * a, a`) in all `QRhiWidget` clear
  values and fragment shaders. Verify the native Vulkan swapchain uses
  `VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR` and check the composited output
  of Vulkan and OpenGL over a controlled backdrop with Hyprland blur enabled
  and disabled. Qt Widgets requests `SurfaceHasNonPreMulAlpha` internally.
  Qt's Vulkan backend can select native premultiplied alpha based on surface
  capabilities. Hyprland owns the blur effect.
  [Qt backing store](https://codebrowser.dev/qt6/qtbase/src/gui/painting/qbackingstorerhisupport.cpp.html#153) ·
  [Qt Vulkan alpha selection](https://codebrowser.dev/qt6/qtbase/src/gui/rhi/qrhivulkan.cpp.html#2262)

Keep only pure C/C++ libraries (such as `cmark-gfm` and `tinyxml2`) in a single
pinned `vcpkg.json` manifest with a pinned registry baseline. Pin
`VCPKG_TARGET_TRIPLET`, `VCPKG_HOST_TRIPLET` and `QT_HOST_PATH` in
`CMakePresets.json`. Use vcpkg's toolchain file (`vcpkg.cmake`) as
`CMAKE_TOOLCHAIN_FILE` and pass the separately installed Qt 6 SDK via
`CMAKE_PREFIX_PATH` and `QT_HOST_PATH` to avoid `qt.toolchain.cmake` collisions
(if a Qt toolchain file is ever required, chain it via
`VCPKG_CHAINLOAD_TOOLCHAIN_FILE`). Build `MicroTeX` outside vcpkg as a pinned
CMake subproject (`FetchContent` with pinned commit and checksum, or vendored
under `third_party/`) using a verified Qt 6-compatible revision and `-DQT=ON` so
it automatically inherits FabNote's Qt 6 SDK, MSVC dynamic CRT (`/MD`/`/MDd`)
and ARM64 flags. Stage MicroTeX's runtime fonts and XML resources alongside the
executable and keep build-host tools distinct from target binaries.
[vcpkg manifests](https://learn.microsoft.com/en-us/vcpkg/concepts/manifest-mode) ·
[MicroTeX build options](https://github.com/NanoMichael/MicroTeX) ·
[Qt for Windows](https://doc.qt.io/qt-6/windows.html)

## Internal targets

[src/CMakeLists.txt](src/CMakeLists.txt) defines a single desktop executable
and internal static libraries. The executable owns startup, Qt event adapters,
window lifetime and UI. The renderer exposes a QWidget interface and keeps
QRhi private. During M0, `fabnote_samples` isolates the GFM and equation
probes until the document and math adapters take over.

Introduce the following boundaries as their first implementation lands.
Directory names are relative to `src/`. Library targets use the `fabnote_`
prefix. A header-only geometry module can use an interface target.

| Milestone | Directories | Dependency direction |
| --- | --- | --- |
| M0 | `app/`, `ui/` | `FabNote` coordinates the renderer and temporary samples |
| M0 | `renderer/`, `samples/` | Only the renderer links GuiPrivate. Only samples link MicroTeX and cmark-gfm during M0 |
| M1a | `geometry/`, `canvas/`, `input/`, `ink/` | Camera math, input state and ink depend on shared geometry. The renderer consumes canvas and ink data |
| M1a | `platform/`, `session/` | Platform adapters in the executable translate Qt events. The session owns commands and undo over ink, then documents in M1b |
| M1b | `document/`, `codecs/`, `storage/` | Codecs translate bytes and model values. Storage uses codecs and Qt Core for filesystem operations. Keep cmark private to the document adapter |
| M2 | `math/` | The GUI-thread equation adapter uses MicroTeX and Qt Gui. The renderer consumes its output |
| M3 | `indexing/` | Reuse document parsing and storage snapshots to rebuild the graph |
| M4 | `ink/` | Extend stroke geometry and its unit tests within the existing target |

Keep unit tests under `tests/unit/` independent of the application. Use
`tests/integration/`, `tests/graphics/`, `tests/benchmarks/` and
`tests/fixtures/` as needed. Keep icons and styles in `resources/` and
compile renderer shaders from `src/renderer/shaders/` with Qt Shader Tools
on the build host. Fetch external subprojects into the build tree and reserve
`third_party/` for vendored sources.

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

Use double precision for world positions and camera origin, clamping zoom to
`[0.25, 8.0]`. Convert a world point to a logical view point with
`(world − origin) × zoom`. Invert that mapping once for input. Apply device
pixel ratio when allocating or addressing physical render targets. Subtract the
camera origin before converting vertices to GPU floats to preserve local
precision far from the origin.

Compute each axis independently. Let `V` be the visible span in world units,
`E_content` the session content extent (initialised to `0` on open) and `B` the
furthest painted edge, including stroke radius, laid-out boxes and live input.
On occupied axes, update `E_content = max(E_content, B + margin)`; on empty axes,
leave `E_content` unchanged. Compute effective scrollable extent dynamically as
`E_effective = max(V, E_content)` so zooming out never ratchets empty space into
the session extent. Clamp the camera origin to `[0, E_effective − V]`. Text
reflow can increase `E_content` without translating any content.

Query a world-space spatial index for visible boxes and stroke segments. Draw
the page, unfocused box contents in source order, committed ink, live ink and
transient selection affordances inside `QRhiWidget`. Focusing a box never
reorders `content.md`. For the single actively focused box, overlay a
transparent-background `QPlainTextEdit` positioned with the viewport transform
so native keyboard, selection, accessibility and Wayland/Windows IME work
without `Qt6::WidgetsPrivate` or a custom editor engine; accept that this active
editor sits above ink while focused, and return the box to the below-ink
`QRhiWidget` layer when focus ends. Invalidate only changed layouts and
geometry. Tile tall unfocused boxes vertically (or render only visible viewport
tiles) so high DPI or zoom never exceeds GPU `maxTextureSize`. Recreate GPU
resources from CPU snapshots after device loss. Canvas size never determines
texture dimensions.

## Ink data and editing

Proposed `ink.json` version 1 stores strokes in paint order using compact
per-sample arrays `[x, y, pressure, t]` (or `[x, y, pressure, t, tiltX, tiltY]`
when tilt is available) and optional `visibleSpans` for non-destructive cuts. A
single sample represents a dot. Here is a two-sample stroke with an example cut
span layout:

```json
{
  "version": 1,
  "strokes": [
    {
      "id": "s1",
      "brush": {"type": "pen", "color": "#3366CCFF", "width": 3, "profile": "light-v1"},
      "samples": [
        [18.5, 24, 0.4, 0.0, 12, -5],
        [20, 27.5, 0.7, 4.2, 14, -5]
      ],
      "visibleSpans": [
        {"start": 0.0, "end": 1.0, "startCap": "round", "endCap": "round"}
      ]
    }
  ]
}
```

- Require unique nonempty stroke IDs, positive nominal world width, explicit
  `#RRGGBBAA` hex colour and at least one sample. **Never pass `#RRGGBBAA`
  directly to `QColor(QString)`** (which parses 8-digit hex as `#AARRGGBB`);
  use a dedicated `#RRGGBBAA` parser and serialiser in the ink codec. Validate
  finite world coordinates (`x`, `y`), normalised pressure in `[0, 1]`,
  nondecreasing floating-point elapsed milliseconds `t` from stroke start and
  optional signed tilt angles in degrees. Omit unavailable tilt and pin the
  constant pressure default to `0.5` (mapping to `1.0×` nominal width in
  `light-v1`) on devices without pressure.
- Keep the full raw input `samples` array before smoothing. Store strokes in
  immutable shared blocks (`std::shared_ptr<const Stroke>`) so GUI-thread save
  snapshots copy pointers without deep-copying sample arrays. Keep mesh data and
  device-specific coordinates transient.
- Version the pressure curve and smoothing together as a brush profile. M1a uses
  a short causal filter (`light-v1`), a positive minimum width and endpoint
  preservation. Always evaluate `light-v1` over the full `samples` array first,
  then clip tessellation and hit-testing to `visibleSpans` (defaulting to the
  full stroke with `"round"` caps when omitted) and to `x >= 0`, `y >= 0`. New
  profiles can add prediction or tilt behaviour while old strokes retain their
  appearance.
- For erasing, query the swept eraser bounds, then intersect its swept path
  with the visible clipped stroke including local radius. M1a removes hit stroke
  IDs once per gesture, storing original strokes and order for undo. M4 partial
  erasing (and M4 geometric `(0, 0)` origin-boundary clipping) subtracts erased
  or out-of-bounds parameter intervals from `visibleSpans`, setting `"flat"`
  caps at newly created cut boundaries while preserving `"round"` caps at
  untouched endpoints. Because `light-v1` still evaluates over the intact raw
  `samples`, both sides of every cut retain their exact evaluated curve and
  width with no format rewrite.

Handle proximity at the application level and tablet/touch contact at the canvas
(with `Qt::WA_AcceptTouchEvents` enabled). Clear proximity suppression on
`TabletLeaveProximity`, `WindowDeactivate`, `ApplicationDeactivate` and `Leave`
so missed Wayland leave events cannot deadlock touch. Track the selected tool,
temporary eraser override, pen contact and suppressed touch IDs independently.
Disable `Qt::AA_SynthesizeMouseForUnhandledTabletEvents` (accepting all handled
tablet events including hover/move) and reject canvas mouse events where
`source() != Qt::MouseEventNotSynthesized`. Trigger temporary eraser overrides
from `QPointingDevice::PointerType::Eraser` (inverted stylus or Windows Ink
eraser flag) or a configured stylus barrel button (`Qt::RightButton` /
`Qt::MiddleButton` on `QTabletEvent`, isolated from mouse right-click). On a
mid-contact tool change, finish the current operation and start the next at the
transition point. On cancellation or focus loss, retain accepted ink, clear
capture and ignore stale contacts. The pen path schedules a frame immediately
without waiting for parsing, saves or indexing.
[Qt tablet events](https://doc.qt.io/qt-6/qtabletevent.html)

## Markdown and equations

1. Separate box metadata from UTF-8 bodies using the [marker grammar](SPEC.md#text-boxes-in-contentmd),
   accepting LF and CRLF on read and normalising to LF on write. Respect backtick
   and tilde fences using `cmark-gfm`'s CommonMark fence rules. Before replacing
   a file, verify that the serialised text decodes to the same ordered boxes and
   bodies. While the actively focused box has an unclosed fence, defer the
   autosave format-error banner and warn explicitly on manual Save or Close.
2. Expose source edits, stable box IDs, source ranges and semantic spans through
   the internal C++ `DocumentModel` interface. Keep cmark nodes and ownership
   private to the adapter. Parse changed boxes independently with `cmark-gfm`.
   Map UTF-8 byte offsets to Qt text positions at the editor boundary.
3. Run a shared extension pass over eligible source ranges. Protect code and
   escapes, recognise `$$` before `$`, enforce Pandoc/GFM inline `$` boundaries
   (opening `$` not followed by whitespace; closing `$` not preceded by
   whitespace or followed by an ASCII digit; no blank line inside inline `$`),
   and protect math before parsing `[[wikilinks]]`. Preserve original TeX across
   Markdown punctuation. Preview and graph extraction use the same spans. Save
   the edited source directly.
4. Give only equation spans to MicroTeX. Because MicroTeX's `-DQT=ON` backend
   invokes `QFont`/`QFontMetrics`, run its layout and rasterisation on the GUI
   thread under a strict per-frame time budget (deferred and coalesced across
   frames, paused while a live pen stroke is active). Cache the resulting image
   or texture with baseline and dimensions, keyed by TeX, inline/display mode,
   font, size, colour and raster scale. Bound memory and evict least recently
   used entries. A failed render falls back to editable source. Invalidate the
   owning box layout if metrics change.

An eventual WYSIWYG editor can issue range edits through the same interface.
Preserve source for untouched regions, including syntax the editor cannot render.
[cmark-gfm](https://github.com/github/cmark-gfm)

## Persistence, conflict handling and indexing

The package is the unit of navigation. **Atomicity is per file.** Independent
text and ink files allow either to arrive first through a sync client. There is
no cross-file commit guarantee or distributed lock.

1. On open, record each file's last observed SHA-256 content fingerprint
   (computed on the worker thread, optionally fast-pathed when size and mtime
   match the last verified hash) and whether the file exists. Notes created in
   FabNote immediately initialise `content.md`, `ink.json` and `assets/`. When an
   existing `.fabnote/` directory opened from disk is missing `content.md` or
   `ink.json`, mark that layer read-only (`awaiting sync`) and never overwrite it
   unless the file arrives or the user explicitly chooses to create an empty
   layer. Surface malformed data or unknown ink versions without overwriting
   them, keeping independently readable layers available.
2. Serialise saves per note. Snapshot dirty revisions (copying immutable
   `std::shared_ptr<const Stroke>` pointers for ink), then stage each changed
   file in its destination directory. Commit new assets under lowercase ASCII
   collision-resistant names (e.g. `<slug>-<short-hash>.<ext>`) before publishing
   references. Confine resolved asset paths to the package, including through
   symlinks. Keep unreferenced assets after failures.
3. Recheck the destination against its baseline SHA-256 fingerprint before
   replacement. If it has diverged, stop that write and retain the local snapshot
   for conflict handling. Use `QSaveFile` with direct-write fallback disabled. On
   Windows, retry transient `QSaveFile::commit()` sharing/access violations
   (`ERROR_SHARING_VIOLATION` / `ERROR_ACCESS_DENIED`) on the worker thread with
   bounded exponential backoff before reporting failure. Check open, write and
   commit results. Advance the baseline only for successful replacements. On
   partial failure, retry only pending work against fresh checks.
   [Qt QSaveFile](https://doc.qt.io/qt-6/qsavefile.html)
4. Reconcile after commit. Compare observed content against expected SHA-256
   fingerprints to recognise self-writes. A concurrent external writer can still
   race the final check. Surface observed divergence and preserve provider
   conflict copies. Local success means the file was committed locally. Cloud
   upload is independent.
5. Scan on notebook open. Watch directories (`.fabnote/` and parent section
   folders) rather than individual files on Linux and Windows to avoid Linux
   `inotify` watch drops on atomic `rename()` and reduce watch-limit pressure.
   Coalesce bursts, reconcile changed filenames inside the directory callback,
   ignore temporary files, retry transient failures and reconcile on focus return
   or missed watches. Use periodic rescans where watch limits prevent coverage.
   [Qt QFileSystemWatcher](https://doc.qt.io/qt-6/qfilesystemwatcher.html)
6. Key notes by canonical notebook-relative path alongside case-folded lookup
   keys for cross-platform Linux/Windows wikilink matching. Flag case-only path
   or title collisions during scanning. Maintain title candidates, outgoing
   references, unresolved targets and reverse edges in memory. Diff only changed
   sources and re-resolve references affected by title or path changes. Ink-only
   saves skip Markdown parsing. Removing the index and rescanning must reproduce
   the same tree and backlinks from disk.
