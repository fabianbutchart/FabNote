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
