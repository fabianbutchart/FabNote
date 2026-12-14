# Building FabNote

Build, dependency, testing, and linting instructions for [FabNote](README.md).
Currently, at [Milestone 0](MILESTONES.md#m0--prove-the-native-build-and-rendering-path),
the executable is a resizable graphics and dependency probe.

## Prerequisites and dependencies

For the desktop app, use CMake 3.28+, Ninja, Git, a C++20 compiler and external Qt **6.12.1**
(Widgets, Gui private headers, PrintSupport, ShaderTools and platform plugins).
Install the matching ShaderTools build tools, including `qsb`, for the host.
CMake uses [qt_add_shaders](https://doc.qt.io/qt-6/qt-add-shaders.html) to
compile [the renderer shaders](src/renderer/shaders/) into the build tree
and embed both `.qsb` packages. No loose shaders are needed at runtime.
[cmake/Dependencies.cmake](cmake/Dependencies.cmake) fetches pinned
`tinyxml2` 11.0.0 and `cmark-gfm` 0.29.0.gfm.13 with SHA-256 verification.
Keep local SDK paths in the environment.

[The MicroTeX build module](cmake/MicroTeX.cmake) fetches MicroTeX at
`0e3707f6dafebb121d98b53c64364d16fefe481d` with SHA-256 verification and
`QT=ON`. The [local patch](cmake/patches/microtex.patch) links the fetched
`tinyxml2::tinyxml2` target, fixes a mismatched deallocation and draws glyph
outlines to avoid missing FreeType glyphs. Keep the staged `res/` next to the
executable. Start with a fresh build directory after changing the patch.

## Qt-free unit tests

Use CMake 3.28+, Ninja and a C++20 toolchain. The first configure with
`BUILD_TESTING=ON` fetches [Catch2 v3.8.1](cmake/TestDependencies.cmake)
with SHA-256 verification. The unit presets set `FABNOTE_BUILD_APP=OFF`
and skip Qt, MicroTeX and the desktop probes.

```sh
cmake --preset linux-unit
cmake --build --preset linux-unit
ctest --preset linux-unit --output-on-failure
```

On Windows use `windows-arm64-unit` in an ARM64 MSVC developer prompt.
Discovery happens at test time. Run CTest on a host that can run the target
executables. Both unit presets default to Debug. Configure with
`-DCMAKE_BUILD_TYPE=Release` to check Release instead.

At M0 only the architecture check runs in this configuration. Add each
Qt-free library above the target collection in [src/CMakeLists.txt](src/CMakeLists.txt)
and declare its allowed links with `fabnote_check_links`. Register one suite
per module above the application guard in [tests/CMakeLists.txt](tests/CMakeLists.txt).
For example, once the canvas module exists, use

```cmake
fabnote_add_unit_tests(canvas
    SOURCES unit/canvas/camera_tests.cpp unit/canvas/extent_tests.cpp
    LIBRARIES fabnote_canvas
)
```

Use `TEST_CASE` from `<catch2/catch_test_macros.hpp>` in each source.
The [helper](cmake/FabNoteTests.cmake) supplies the test main and registers
each case with a module prefix, a 30-second timeout and two CTest labels.
Build `--target fabnote_canvas_tests` and run CTest with `-L canvas` for
that suite, or build `--target unit_tests` and use `-L unit` for all suites.
These targets and labels also work in desktop builds. Configure a desktop
preset with `-DBUILD_TESTING=OFF` to omit Catch2 and all tests.

## Linux Wayland

Install Vulkan headers, OpenGL development files and the Qt Wayland plugin.
System Qt in `/usr` is detected automatically; set `FABNOTE_QT` only if using a
custom Qt prefix.

```sh
cmake --preset linux-wayland
cmake --build --preset linux-wayland
ctest --preset linux-wayland --output-on-failure
QT_QPA_PLATFORM=wayland ./build/linux-wayland/FabNote
```

## Windows ARM64

Use an MSVC developer prompt targeting ARM64 with the ARM64 toolset and Windows
SDK. On Windows on Arm, use `VsDevCmd.bat -arch=arm64 -host_arch=arm64`. Set
`FABNOTE_QT` to the ARM64 Qt prefix. For a native build, use the same prefix for
`FABNOTE_QT_HOST` (`QT_HOST_PATH`). When cross-compiling from an x64 host, use an
x64-to-ARM64 prompt and set `FABNOTE_QT_HOST` to the matching x64 Qt prefix.
Check that `%FABNOTE_QT_HOST%\bin\qsb.exe -v` reports 6.12.1.
Put the target Qt `bin` directory on `PATH` to run the tests and launch the
probe on Windows on Arm.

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

## Checks and testing

Default CTest checks [module boundaries](ARCHITECTURE.md#internal-targets)
and runs the GFM table, equation and shader checks offscreen from the source
directory. The `shaders` test runs `FabNote --check-shaders` to validate both
embedded stages and their SPIR-V, GLSL and HLSL variants.
Use `-L architecture`, `-L integration` or `-L graphics` to select a group.
Add `-DFABNOTE_GPU_TESTS=ON` to configure on a desktop
with both backends. The graphics tests read back the triangle centre before and
after resizing on each API. Linux runs both opaque and translucent modes.
The fallback test forces a failure after the first frame and checks the
replacement window on the second API.

For manual checks, use `--backend vulkan` or `--backend opengl` on Linux
and `--backend d3d11` or `--backend d3d12` on Windows. The first in each
pair is the default. Try `--force-failure` and compare with `--opaque`.
Windows always uses opaque windows. Look for a translucent RGB triangle
in the upper left. On Hyprland inspect the triangle, equation and panel edges
with blur enabled and disabled. Use `QT_FORCE_STDERR_LOGGING=1`
if Qt routes diagnostics to the journal.

## Linting

[.clang-tidy](.clang-tidy) and [.editorconfig](.editorconfig) keep CLI
`clang-tidy` and CLion inspections in sync. After configuring a build preset,
run the standalone linter or CMake `lint` target:

```sh
python3 scripts/lint.py
python3 scripts/lint.py --fix
cmake --build --preset linux-wayland --target lint
```

See [Verification records](docs/verification.md) for tested platform and
hardware results.
