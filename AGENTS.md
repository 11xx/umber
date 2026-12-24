# umber

Independently usable C11 2D renderer for painting, optics/materials, text shaping and measurement, clipping, and frame diagnostics. Part of the shared UI stack alongside `gishur` (freestanding layout and hit-testing), `umber-shell` (Wayland/SDL host surfaces, controls, fonts, portal, and DSL), and `ushpar` (modular editable UI SDK).

## Capability map

Public headers install at both `<includedir>/umber*.h` and the `<includedir>/umber/` extension subdirectory (discoverable via `pkg-config --cflags umber`). Check both before writing local rendering or text helpers:

| Capability | Header | Entry points |
| --- | --- | --- |
| Core frame, primitives, text measurement, wrapping, ellipsizing, snapping | `umber.h` | `umber_open`, `umber_faces`, `umber_measure` (`wrap` + `breaks`), `umber_ellipsize`, `umber_snap_rect`, `umber_snap_clip`, `umber_snap_text_scale` |
| Glass lenses and principled 2D materials | `umber.h` | `umber_lens`, `umber_material`, `umber_material_placement`, `umber_estimate_lens`, `UMBER_BORDER_SPECULAR` |
| Software CPU rasterizer and CPU glass | `umber/cpu.h`, `umber/cpu_glass.h` | `umber_cpu` backend, backdrop blur/refraction |
| Vulkan and WebGPU backends | `umber_vulkan.h`, `umber_webgpu.h` | GPU presentation backends |
| Offline diagnostics, gating, inspector, studio | `umber/autopsy.h`, `umber/gate.h`, `umber/inspector.h`, `umber/material_ref.h`, `umber/studio.h` | Frame inspection, reference materials, visual studio |

## Non-obvious invariants

- Software CPU rendering (`umber/cpu.h`) is a first-class path, not a fallback; measure private memory, cold open latency, and steady frame time before adding GPU dependencies to lightweight overlays.
- `umber_measure` already supports line wrapping with break arrays and `umber_ellipsize` handles UTF-8 truncation; consumers should not loop binary-search truncation or manual word wrappers on top of `wrap=0`.
- A clip index of `0` is unclipped; a non-zero clip slot with zero width or height (`{0, 0, 0, 0}`) culls all commands referencing it.
- Keep `umber` free of windowing, layout-engine, or mandatory 3D dependencies; platform hosting belongs in `umber-shell` and layout belongs in `gishur`.
- Source-level C11 API (no stable ABI promise while pre-release).

## Mockups and experiments

The sibling `umber-gallery` repository holds worked examples of materials, light and controls with every option that was tried. Before drawing something new, search it (`./gallery find WORDS`). Draw visual options there first, following its `AGENTS.md`; a probe that taught something reusable becomes an entry instead of staying in a cache.
