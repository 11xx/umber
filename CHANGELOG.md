# Changelog

umber follows the [PVP](https://pvp.haskell.org/) (`MAJOR.MINOR.PATCH.TWEAK`).
It is currently a source-level C11 API and promises no stable ABI yet.

## 0.1.0.2

- The public-domain dedication is distributed as `UNLICENSE`.

## 0.1.0.1

- An installed static library reports its configured prefix, include directory and library directory through pkg-config.

## 0.1.0.0

- Initial standalone release of umber: C11 command-list renderer, FreeType/HarfBuzz text engine,
  Vulkan 1.3 backend, WebAssembly/WebGPU backend, Slang shaders with committed SPIR-V and WGSL
  outputs, and the inspector overlay extension.
- Applied settled header contract, comment, strict warning, and WebGPU C/JS layout checks.
