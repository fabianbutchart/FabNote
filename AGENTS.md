# Working on FabNote

FabNote is a local-first C++20 desktop notebook for native Linux Wayland and
Windows ARM64. Read [SPEC.md](SPEC.md) for behaviour and file formats,
[ARCHITECTURE.md](ARCHITECTURE.md) for ownership and platform decisions, and
[MILESTONES.md](MILESTONES.md) for scope and acceptance checks.

## Scope and style

- Follow the requested milestone and task. For documentation-only work, edit
  the requested documents and leave implementation and build scaffolding for
  an implementation task.
- Use `.hpp` for C++ headers and `.cpp` for implementation files. Use K&R / 1TBS
  braces with opening braces on the same line, including functions and classes.
- Give each file one clear responsibility. Aim for fewer than 400–500 lines
  per file. Split at a responsibility boundary as a file grows.
- Prefer value semantics, RAII and explicit ownership. Respect Qt parent
  ownership and thread affinity. Keep public headers small and third-party
  types inside their adapters.
- Keep UI, canvas rendering, ink processing, document modelling and storage
  separate. Route edits through the note session so undo, dirty revisions
  and saves agree. Keep filesystem access out of widgets and rendering.

## Module boundaries

- Organise `src/` by responsibility. Put headers beside implementations and
  create modules only when a milestone needs them. See the
  [target layout](ARCHITECTURE.md#internal-targets).
- Use internal static libraries for independent compile and test boundaries.
  Declare sources, include directories and dependencies per target in
  [src/CMakeLists.txt](src/CMakeLists.txt). Keep dependencies private unless
  exposed by the interface. Update the allowed dependencies with each new
  target. Avoid cycles, global include paths and parent-relative includes.
- Keep geometry, camera math, input state, ink, session logic and in-memory
  codecs Qt-free. Translate Qt input at the platform boundary. Keep the
  session alive across window recreation and pass snapshots to the renderer.
- Restrict QRhi and QRhiWidget includes to `fabnote_renderer` implementation
  files. Expose public Qt types to the shell. Put shader sources under
  `src/renderer/shaders/` and generated shader packages in the build tree.
- Register tests in [tests/CMakeLists.txt](tests/CMakeLists.txt). Link unit
  tests to the modules under test. Keep integration, graphics and benchmark
  checks separate and use disposable copies of fixtures.

## Build and dependencies

- Use CMake and the checked-in `CMakePresets.json` presets,
  setting `QT_HOST_PATH` for cross-builds and avoiding `qt.toolchain.cmake`
  collisions. Keep local SDK paths and generated build output out of version
  control. Verify the actual preset names before running configure, build and
  CTest.
- Fetch pinned C/C++ dependencies (`tinyxml2`, `cmark-gfm` and `MicroTeX`) as
  CMake subprojects (`FetchContent` with pinned version/commit and SHA-256)
  with `-DQT=ON` for `MicroTeX`, so they inherit FabNote's separately installed
  Qt 6 SDK, MSVC dynamic CRT (`/MD`/`/MDd`) and ARM64 flags. Check MicroTeX's
  runtime fonts and resources.
- Preserve native Wayland and MSVC ARM64 builds. Keep `Qt6::GuiPrivate` and QRhi
  headers local to the renderer (never pull in `Qt6::WidgetsPrivate`). Never use
  `QWindow::setWindowOpacity()`, gate `Qt::WA_TranslucentBackground` to
  Linux/Wayland only, and output premultiplied alpha in `QRhiWidget`. Test SDK
  upgrades against both targets.

## Invariants to protect

- Use one top-left world origin, clamp zoom to `[0.25, 8.0]`, and keep
  `E_content` separate from viewport span so zoom-out never ratchets empty
  space. Keep fractional world coordinates independent of zoom and device pixel
  ratio. Text reflow, box moves and equation layout must never move existing
  ink, and focusing a box must never reorder `content.md`.
- Keep the live pen path independent of parsing, indexing, MicroTeX layout and
  file I/O. Preserve full raw samples (in `std::shared_ptr<const Stroke>`),
  `visibleSpans`, explicit `#RRGGBBAA` colour parsing (never raw `QColor(hex)`),
  and old brush profiles. Keep temporary eraser overrides separate from toolbar
  selection. Require fresh touch after palm suppression and clear Wayland
  proximity on deactivation.
- Keep Markdown source authoritative behind `DocumentModel`. Isolate
  `cmark-gfm` there, enforce Pandoc/GFM inline `$` rules, and run MicroTeX Qt
  rendering on the GUI thread under a strict per-frame budget paused during live
  pen strokes. Share link and math parsing between preview and indexing.
  Preserve literal code and escapes.
- Treat each `.fabnote/` folder as portable user data. Preserve `content.md`,
  `ink.json`, `assets/` and unfamiliar files. Normalise `content.md` writes to
  LF while reading LF/CRLF. Write each changed file to a temporary sibling and
  atomically rename it with `QSaveFile` direct-write fallback disabled (using
  bounded worker-thread retries for Windows sharing violations). Publish
  lowercase collision-resistant assets before their references and retain dirty
  state after failure.
- Protect external edits and incomplete sync arrivals (`awaiting sync` read-only
  state for missing layers). Use SHA-256 content fingerprints and watch
  directories rather than individual files. Keep the tree and case-folded link
  graph rebuildable from disk. Include compatibility and recovery checks with
  any file-format change.

## Verification

[.clang-tidy](.clang-tidy) is the shared project linter, paired with
[.editorconfig](.editorconfig) to align CLion Nova inspections with CLI runs.
After C++ edits, run `python3 scripts/lint.py` (or
`cmake --build --preset <preset> --target lint`; use `--fix` or `--target
lint-fix` for auto-fixes) and resolve all warnings before finishing.

Run the checks relevant to the changed behaviour in [MILESTONES.md](MILESTONES.md).
Use disposable notebook fixtures for failure and sync tests. Exercise normal
entry points as well as round trips, interruption and retry where applicable.
For pen or graphics changes, identify the hardware, platform and backend tested.
Report outstanding platform or device checks explicitly. For documentation
changes, verify links, examples and agreement across the four foundation files.
