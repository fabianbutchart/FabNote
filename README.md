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

Use an MSVC developer prompt targeting ARM64 with the ARM64 toolset and Windows
SDK. On Windows on Arm, use `VsDevCmd.bat -arch=arm64 -host_arch=arm64`. Set
`VCPKG_ROOT` to the pinned checkout after opening the developer prompt. Set
`FABNOTE_QT` to the ARM64 Qt prefix. For a native build, use the same prefix for
`FABNOTE_QT_HOST` (`QT_HOST_PATH`). When cross-compiling from an x64 host, use an
x64-to-ARM64 prompt and set `FABNOTE_QT_HOST` to the matching x64 Qt prefix.
The preset uses `arm64-windows` for vcpkg target libraries and `x64-windows`
for vcpkg host dependencies. Put the target Qt `bin` directory on `PATH` to
run the tests and launch the probe on Windows on Arm.

```bat
cmake --preset windows-arm64
cmake --build --preset windows-arm64
ctest --preset windows-arm64 --output-on-failure
build\windows-arm64\FabNote.exe
```

Check the executable and deployed DLLs with `dumpbin /headers` for ARM64
and `dumpbin /dependents` for the dynamic CRT. Check verbose build output
for `/MD` in Release and `/MDd` in Debug. Use a separate build directory for
`-DCMAKE_BUILD_TYPE=Debug`.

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

Windows 11 ARM64 (build 26300.10253) on a Microsoft Surface Pro, 11th Edition,
with a Snapdragon X Elite and Qualcomm Adreno X1-85 GPU at 200% display scale.
The clean build used MSVC 19.44.35230, CMake 4.3.1, Ninja, Qt 6.12.1 ARM64
as both target and `QT_HOST_PATH`, and the dependency pins above. vcpkg restored
the pinned dependencies from the local binary cache.

- **Native build and runtime passed.** Release and Debug each passed all five
  CTest checks with GPU tests enabled. `dumpbin` confirmed ARM64 binaries and
  dynamic MSVC CRT imports. The compiler used `/MD` in Release and `/MDd` in
  Debug.
- **Windows graphics passed.** Direct3D 11 and 12 each presented and resized a
  native window on the Adreno GPU, from 1520 × 920 to 1820 × 1100 physical
  pixels. Both windows had `WA_TranslucentBackground` disabled and omitted the
  Win32 `WS_EX_LAYERED` style. An injected D3D11 render failure recreated the
  window on D3D12 and successfully submitted a resized frame.
- **Deployed samples passed.** A Release copy with app-local Qt and vcpkg DLLs
  passed the GFM table and MicroTeX equation checks from a temporary working
  directory with the Qt SDK off `PATH`. Both graphics backends and the fallback
  also passed from that directory.
