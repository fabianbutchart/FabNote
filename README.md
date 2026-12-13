# FabNote
A cross-platform note-taking app combining OneNote's infinite canvas and stylus support with Obsidian's Markdown, LaTeX, and linked notes. Built for Linux (Wayland/Hyprland) and Windows on ARM.

## Milestone 0

The executable is a resizable graphics and dependency probe. See the
[M0 checks](MILESTONES.md#m0--prove-the-native-build-and-rendering-path).

Use CMake 3.28+, Ninja, Git, a C++20 compiler and external Qt **6.12.1**
(Widgets, Gui private headers, PrintSupport and platform plugins). Bootstrap
vcpkg at `d07e37a8b507a250a09696253b41e1a82df0240e` and set `VCPKG_ROOT`
to its checkout. The [manifest](vcpkg.json) pins cmark-gfm 0.29.0.13 and
tinyxml2 11.0.0 through that baseline. Keep SDK paths in the environment.
Use the vcpkg toolchain alone.

[The MicroTeX build module](cmake/MicroTeX.cmake) fetches MicroTeX at
`0e3707f6dafebb121d98b53c64364d16fefe481d` with SHA-256 verification and
`QT=ON`. The [local patch](cmake/patches/microtex.patch) uses the manifest's tinyxml2
target, fixes a mismatched deallocation and draws glyph outlines to avoid
missing FreeType glyphs. Keep the staged `res/` next to the executable.
Start with a fresh build directory after changing the patch.

### Linux Wayland

Install Vulkan headers, OpenGL development files and the Qt Wayland plugin.
Set `FABNOTE_QT` to the Qt prefix. The Linux preset uses it for both
`CMAKE_PREFIX_PATH` and `QT_HOST_PATH`. Both triplets are `x64-linux`.

```sh
cmake --preset linux-wayland
cmake --build --preset linux-wayland
ctest --preset linux-wayland --output-on-failure
QT_QPA_PLATFORM=wayland ./build/linux-wayland/FabNote
```

### Windows ARM64

Use an x64-to-ARM64 MSVC developer prompt with the ARM64 toolset and Windows SDK.
Set `FABNOTE_QT` to the ARM64 Qt prefix and `FABNOTE_QT_HOST` to matching
x64 host Qt (`QT_HOST_PATH`). The target is `arm64-windows` and host is
`x64-windows`. Run tests on ARM64 Windows with target Qt DLLs and plugins
available. Use the target Qt bin directory on PATH when launching.

```bat
cmake --preset windows-arm64
cmake --build --preset windows-arm64
ctest --preset windows-arm64 --output-on-failure
build\windows-arm64\FabNote.exe
```

Check the executable and deployed DLLs with `dumpbin /headers` for ARM64
and `dumpbin /dependents` for the dynamic CRT. Check verbose build output
for `/MD` or `/MDd` with `-DCMAKE_BUILD_TYPE=Debug`.

### Checks

Default CTest checks [module boundaries](ARCHITECTURE.md#internal-targets)
and runs the GFM table and equation samples offscreen from the source directory.
Use `-L architecture`, `-L integration` or `-L graphics` to select a group.
Add `-DFABNOTE_GPU_TESTS=ON` to configure on a desktop
with both backends. The extra tests submit resized frames on both APIs and
force a failure after the first frame to exercise queued window replacement.

For manual checks, use `--backend vulkan` or `--backend opengl` on Linux
and `--backend d3d11` or `--backend d3d12` on Windows. The first in each
pair is the default. Try `--force-failure` and compare with `--opaque`.
Windows always uses opaque windows. On Hyprland inspect the equation and
panel edges with blur enabled and disabled. Use `QT_FORCE_STDERR_LOGGING=1`
if Qt routes diagnostics to the journal.

### Verification record

Linux x86-64, GCC 16.2.1, CMake 4.5.1, Qt 6.12.1 (system prefix for
both target and host), Hyprland 0.57.2 on Wayland at 160% display scale,
NVIDIA GeForce RTX 3060 Laptop GPU with driver 620.85.02. The M0 probes passed,
including Vulkan to OpenGL fallback.

- **Linux presentation alpha passed.** Both backends reported 8 alpha bits.
  GDB observed Qt Widgets set `SurfaceHasNonPreMulAlpha` (2) on both APIs.
  Vulkan passed `VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR` (0x2) to
  `vkCreateSwapchainKHR` on creation and resize with blur enabled and disabled.
  With blur off and compositor opacity multipliers at 100%, both backends
  produced the expected premultiplied blend to within one 8-bit RGB level per
  channel at sampled points over solid dark and light backgrounds.
- **Hyprland blur passed.** A high-contrast striped backdrop remained sharp
  through the viewport with blur disabled and visibly softened with blur
  enabled. The viewport boundary, equation glyphs and rounded status panel
  showed no visible rendering fringes on either backend in either state.

Windows ARM64 checks remain outstanding.
