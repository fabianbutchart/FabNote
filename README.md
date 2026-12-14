# FabNote

A local-first desktop notebook combining an infinite canvas and native stylus
ink with GitHub Flavored Markdown, LaTeX equations, and linked notes. Built in
C++20 with Qt 6 for Linux (Wayland / Hyprland) and Windows on ARM.

## Highlights

- **Infinite canvas with anchored ink** — Top-left `(0, 0)` origin that expands
  right and down as content grows. Sketch diagrams beside derivations and edit,
  reflow, or move floating Markdown boxes without shifting existing strokes.
- **Native stylus and touch input** — Pressure-sensitive ink, tilt capture,
  palm suppression, touch pan/pinch navigation, and inverted/barrel-button
  eraser overrides.
- **Markdown, math, and linked notes** — GitHub Flavored Markdown (`cmark-gfm`),
  inline and block LaTeX equations (`MicroTeX`), `[[wikilinks]]` with
  backlinks, and embedded attachments.
- **Open, sync-safe storage** — Every note lives in a portable `.fabnote/`
  folder (`content.md`, `ink.json`, `assets/`) that stays readable in ordinary
  editors and handles external changes and cloud sync folders safely.
- **Native platform rendering** — Dark-first Qt 6 interface using translucent
  Wayland surfaces for Hyprland blur on Linux (Vulkan with OpenGL fallback) and
  opaque native Direct3D (D3D11 / D3D12) windows on Windows ARM64.

## Status & roadmap

FabNote is in early development and currently at **Milestone 0** — the
executable is a graphics and dependency probe verified on Linux Wayland and
Windows ARM64 (see [Verification records](docs/verification.md)).

| Milestone | Scope | Status |
| --- | --- | --- |
| [M0](MILESTONES.md#m0--prove-the-native-build-and-rendering-path) | Native CMake presets, Qt 6 / MicroTeX / `cmark-gfm` integration, Vulkan/OpenGL & D3D11/D3D12 probes | Complete |
| [M1a](MILESTONES.md#m1a--platform-input-and-canvas-gate) | Live `QRhiWidget` ink, touch pan/pinch, palm suppression, whole-stroke eraser | Planned |
| [M1b](MILESTONES.md#m1b--single-note-text-and-persistence) | Floating Markdown boxes, `.fabnote/` persistence, worker-thread atomic saves | Planned |
| [M2](MILESTONES.md#m2--edit-markdown-equations-and-attachments) | Live Markdown preview, budgeted MicroTeX equations, pasted attachments | Planned |
| [M3](MILESTONES.md#m3--navigate-linked-notebooks-under-external-change) | Notebook tree, wikilinks, backlinks, directory watching, conflict recovery | Planned |
| [M4](MILESTONES.md#m4--erase-part-of-a-stroke-and-geometric-origin-clipping) | Partial-stroke erasing and geometric `(0, 0)` origin clipping | Planned |

## Quick start

On Linux Wayland (with CMake 3.28+, Ninja, a C++20 compiler, and Qt 6.12.1):

```sh
cmake --preset linux-wayland
cmake --build --preset linux-wayland
ctest --preset linux-wayland --output-on-failure
QT_QPA_PLATFORM=wayland ./build/linux-wayland/FabNote
```

See [BUILDING.md](BUILDING.md) for prerequisites, dependency pins, Windows ARM64
build steps, GPU tests, and linting.

## Documentation

- [Product specification](SPEC.md) — UX, canvas rules, pen/touch contract, and on-disk format
- [Architecture](ARCHITECTURE.md) — module boundaries, ownership, rendering, and persistence design
- [Milestones](MILESTONES.md) — staged deliverables and exit checks
- [Building & testing](BUILDING.md) — setup, platform presets, test flags, and linting
- [Verification records](docs/verification.md) — tested hardware and backend results

## License

FabNote is licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).
