# Verification records

Recorded platform and hardware verification results for FabNote milestones.
See [Milestones](../MILESTONES.md) for exit criteria and [Building FabNote](../BUILDING.md)
for test and build instructions.

## Milestone 0

### Linux Wayland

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

### Windows ARM64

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

### M0 shader pipeline follow-up

The earlier platform records cover the original viewport and samples.
The shader probe adds a draw call and a framebuffer check.

**Linux Wayland passed the automated checks.** On x86-64 with GCC 16.2.1,
CMake 4.5.1, system Qt and host `qsb` 6.12.1, NVIDIA GeForce RTX 3060 Laptop
GPU and driver 620.85.02, both `linux-wayland` and `linux-wayland-debug`
passed all eight tests with `FABNOTE_GPU_TESTS=ON`.

- The offscreen test loaded both embedded stages from outside the build
  directory and found SPIR-V, GLSL and HLSL in each. Disposable executable
  copies with a missing resource path or a vertex shader in place of the
  fragment shader returned failure.
- Invalid fragment GLSL stopped the build. Restoring the source regenerated
  just the fragment package, rebuilt the resource and relinked FabNote.
- Vulkan and OpenGL passed the triangle colour and alpha readback in opaque
  and translucent modes before and after resize. Forced Vulkan failure
  recreated the window on OpenGL and passed both readbacks.
- Visual inspection of the new triangle edges with Hyprland blur on and off
  remains pending. Readback samples the widget before desktop composition.

**Windows ARM64 pending before M1a.** On the Arm device, follow the
[Windows build instructions](../BUILDING.md#windows-arm64) for both
`windows-arm64` and `windows-arm64-debug` with `-DFABNOTE_GPU_TESTS=ON`.

- [ ] Record the host `qsb` version and confirm both shaders compile.
- [ ] Run all six tests in each preset, including the embedded shader check,
      D3D11 and D3D12 readbacks and forced D3D11 to D3D12 fallback.
- [ ] Launch from outside the build directory without loose shader files.
      Inspect the triangle on each backend after resize and verify that the
      native window stays opaque. Record the GPU, driver and results.
