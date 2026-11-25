# Changelog

umber follows the [PVP](https://pvp.haskell.org/) (`MAJOR.MINOR.PATCH.TWEAK`).
It is currently a source-level C11 API and promises no stable ABI yet.

## 0.1.1.0

- Single-line UTF-8 ellipsization (`umber_ellipsize`) and Wayland window-present observation (`umber_vulkan_window_presented`), plus hardened transparent Wayland swapchain lifecycle and HarfBuzz failure propagation.
- Compact R8 glyph atlas with four-plane premultiplied colour emoji (cutting fixed texel storage from 32 MiB to 8 MiB), independent tile-level and sized-face LRU eviction, smooth fractional text scaling with subpixel positioning, dynamic glyph placement growth, and byte-verified run cache keys.
- Lazy punch and lens pipeline creation on first use, batched extension discovery, and size-class device-memory pooling for uploaded RGBA images with full retirement and reclamation.
- Explicit host-selected glass tiers (`umber_glass_mode`: `UMBER_GLASS_FULL`, `UMBER_GLASS_REDUCED`, `UMBER_GLASS_FALLBACK` with `UMBER_LENS_DISABLED`), compatibility-only software Vulkan on CPU devices by default (opt-in via `umber_vulkan_options.cpu_lenses`), atlas-generation capture-after-loss protection, single-core backend enforcement, dynamic Vulkan instance extension forwarding, and image dimension bounds.

## 0.1.0.2

- The public-domain dedication is distributed as `UNLICENSE`.

## 0.1.0.1

- An installed static library reports its configured prefix, include directory and library directory through pkg-config.

## 0.1.0.0

- Initial standalone release of umber: C11 command-list renderer, FreeType/HarfBuzz text engine,
  Vulkan 1.3 backend, WebAssembly/WebGPU backend, Slang shaders with committed SPIR-V and WGSL
  outputs, and the inspector overlay extension.
- Applied settled header contract, comment, strict warning, and WebGPU C/JS layout checks.
