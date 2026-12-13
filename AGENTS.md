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

## Build and dependencies

- Use CMake and the checked-in `CMakePresets.json` presets once available.
  Keep local SDK paths and generated build output out of version control.
  Verify the actual preset names before running configure, build and CTest.
- Use one pinned vcpkg manifest for `cmark-gfm` and MicroTeX, with pinned overlay
  ports as needed. Build MicroTeX with `-DQT=ON` against the same separately
  installed Qt 6 SDK as FabNote. Check its runtime fonts and resources.
- Preserve native Wayland and MSVC ARM64 builds. Keep QRhi and private Qt
  dependencies local to the renderer. Test SDK upgrades against both targets.

## Invariants to protect

- Use one top-left world origin. Grow right and down with a margin. Keep
  fractional world coordinates independent of zoom and device pixel ratio.
  Text reflow, box moves and equation layout must never move existing ink.
- Keep the live pen path independent of parsing, indexing and file I/O. Preserve
  raw samples and old brush profiles. Keep temporary eraser overrides separate
  from toolbar selection. Require fresh touch after palm suppression.
- Keep Markdown source authoritative behind `DocumentModel`. Isolate
  `cmark-gfm` there and use MicroTeX only for equations. Share link and math
  parsing between preview and indexing. Preserve literal code and escapes.
- Treat each `.fabnote/` folder as portable user data. Preserve `content.md`,
  `ink.json`, `assets/` and unfamiliar files. Write each changed file to a
  temporary sibling and atomically rename it. Disable direct-write fallback.
  Publish assets before their references and retain dirty state after failure.
- Protect external edits and incomplete sync arrivals. Reconcile watchers after
  file replacement. Keep the tree and link graph rebuildable from disk. Include
  compatibility and recovery checks with any file-format change.

## Verification

Run the checks relevant to the changed behaviour in [MILESTONES.md](MILESTONES.md).
Use disposable notebook fixtures for failure and sync tests. Exercise normal
entry points as well as round trips, interruption and retry where applicable.
For pen or graphics changes, identify the hardware, platform and backend tested.
Report outstanding platform or device checks explicitly. For documentation
changes, verify links, examples and agreement across the four foundation files.
