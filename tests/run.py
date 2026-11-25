#!/usr/bin/env python3
"""Standalone test runner for umber (invoked by `make check`)."""
from __future__ import annotations

import hashlib
import json
import os
import platform
import re
import shlex
import subprocess
import sys
import tempfile
import time
from collections.abc import Mapping
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = Path(os.environ.get("OUT", str(ROOT / "build"))).resolve()
CC = os.environ.get("CC", "cc")
FONTS = ROOT / "tests/fonts"
REGULAR = FONTS / "LiberationMono-Regular.ttf"
BOLD = FONTS / "LiberationMono-Bold.ttf"
FALLBACK = FONTS / "NotoSansMono-Regular.ttf"
SYSTEM_ICD_DIRS = (Path("/usr/share/vulkan/icd.d"), Path("/etc/vulkan/icd.d"))


def run(cmd: list[str], env: dict[str, str] | None = None) -> None:
    subprocess.run(cmd, check=True, env=env)


def check_font_digests() -> None:
    source = (FONTS / "SOURCE").read_text()
    checked = 0
    for m in re.finditer(r"^([0-9a-f]{64})  (\S+)$", source, re.M):
        digest, name = m.groups()
        got = hashlib.sha256((FONTS / name).read_bytes()).hexdigest()
        if got != digest:
            raise SystemExit(f"tests/fonts/{name}: digest {got} != expected {digest}")
        checked += 1
    if checked < 5:
        raise SystemExit("tests/fonts/SOURCE: expected at least 5 digests")
    print("test_fonts OK")


def lavapipe_library(manifest: Path, bits: str | None = None) -> str | None:
    try:
        icd = json.loads(manifest.read_text())["ICD"]
        driver = icd["library_path"]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    if not isinstance(driver, str) or not re.fullmatch(r"libvulkan_lvp\.so(?:\.\d+)*", Path(driver).name):
        return None
    if bits is not None:
        foreign_arch = r"i[3-6]86|armhf|armv[5-8]l" if bits == "64" else r"x86_64|aarch64"
        foreign_lib = "lib32" if bits == "64" else "lib64"
        suffix = manifest.stem.rpartition(".")[2]
        if (icd.get("library_arch", bits) != bits or re.fullmatch(foreign_arch, suffix)
                or foreign_lib in Path(driver).parts):
            return None
    if "/" in driver:
        library = manifest.parent / driver
        return str(library) if library.is_file() else None
    return driver


def find_lavapipe_icd(env: Mapping[str, str]) -> tuple[Path, str] | None:
    configured = env.get("VK_DRIVER_FILES", env.get("VK_ICD_FILENAMES", ""))
    candidates = [Path(item).absolute() for item in configured.split(os.pathsep) if item]
    for path in candidates:
        for manifest in sorted(path.glob("*.json")) if path.is_dir() else (path,):
            driver = lavapipe_library(manifest)
            if driver is not None:
                return manifest, driver

    native_suffix = f".{platform.machine().lower()}"
    bits = "64" if sys.maxsize > 2**32 else "32"
    manifests = (manifest for directory in SYSTEM_ICD_DIRS for manifest in sorted(directory.glob("*.json")))
    for manifest in sorted(manifests, key=lambda path: not path.stem.endswith(native_suffix)):
        driver = lavapipe_library(manifest, bits)
        if driver is not None:
            return manifest, driver
    return None


def vulkan_phase(name: str, cmd: list[str], env: dict[str, str], timeout: int,
                  capture_validation: bool = False) -> None:
    print(f"{name} starting (timeout {timeout}s)", flush=True)
    start = time.monotonic()
    try:
        result = subprocess.run(cmd, env=env, timeout=timeout, text=True,
                                stderr=subprocess.PIPE if capture_validation else None)
    except subprocess.TimeoutExpired as error:
        if error.stderr:
            sys.stderr.write(error.stderr.decode(errors="replace"))
        raise SystemExit(f"{name} timed out after {timeout}s") from None
    if result.stderr:
        sys.stderr.write(result.stderr)
    if result.returncode:
        raise SystemExit(f"{name} failed (exit status {result.returncode})")
    if capture_validation and re.search(r"umber: validation (?:error|warning):", result.stderr):
        raise SystemExit(f"{name} reported Vulkan validation diagnostics")
    print(f"{name} OK ({time.monotonic() - start:.2f}s)", flush=True)


def check_wayland_overlay(scratch: Path, icd: tuple[Path, str] | None, vk_cflags: list[str], libs: list[str],
                          san_libs: list[str]) -> None:
    if icd is None:
        raise SystemExit("Wayland overlay check requires a lavapipe ICD (set VK_DRIVER_FILES to its manifest)")
    manifest, driver = icd
    wayland = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "wayland-client", "wayland-server"], text=True
    ))
    common = [
        CC, "-std=c11", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes", "-Wmissing-prototypes",
        "-Wvla", "-Wno-unused-parameter", "-Werror", *vk_cflags, f"-I{ROOT / 'include'}",
        str(ROOT / "tests/test_vulkan_overlay.c"), str(ROOT / "tests/vk_profile.c"),
    ]
    fast, sanitized = scratch / "overlay", scratch / "overlay_sanitized"
    run([*common, "-O2", str(OUT / "libumber.a"), *wayland, *libs, "-o", str(fast)])
    run([*common, "-O0", str(OUT / "sanitized/libumber.a"), *wayland, *san_libs, "-o", str(sanitized)])

    cache, runtime, shaders = [scratch / name for name in ("overlay-cache", "wayland-runtime", "mesa-cache")]
    for directory in (cache, runtime, shaders):
        directory.mkdir(mode=0o700)
    env = dict(os.environ)
    env.pop("VK_ADD_DRIVER_FILES", None)
    env.update(VK_DRIVER_FILES=str(manifest), VK_ICD_FILENAMES=str(manifest), XDG_RUNTIME_DIR=str(runtime),
               MESA_SHADER_CACHE_DIR=str(shaders), MESA_SHADER_CACHE_DISABLE="false")
    args = [str(REGULAR), str(cache)]
    vulkan_phase("Wayland overlay cache seed", [str(fast), *args, "seed"], env, 30)
    for i in range(5):
        vulkan_phase(f"Wayland overlay warm-cache sample {i + 1}/5", [str(fast), *args, "latency"], env, 30)
    env["ASAN_OPTIONS"] = f"{env.get('ASAN_OPTIONS', '')}:detect_leaks=1"
    vulkan_phase("Wayland overlay sanitized churn and teardown", [str(sanitized), *args, "reopen", driver], env, 180,
                  capture_validation=True)
    vulkan_phase("Wayland overlay Note 10+ Vulkan 1.1 sanitized churn, recovery and teardown",
                  [str(sanitized), *args, "note10", driver], env, 180, capture_validation=True)


def main() -> int:
    check_font_digests()
    run([sys.executable, str(ROOT / "tests/test_pinned.py")])
    run([sys.executable, "-B", str(ROOT / "tests/test_runner.py")])

    libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "libs"], text=True))
    san_libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "sanitized-libs"], text=True))
    vk_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "vulkan"], text=True))
    text_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "harfbuzz", "freetype2"], text=True))

    with tempfile.TemporaryDirectory(prefix="umber-tests-") as tmp:
        scratch = Path(tmp)

        # 1. Sanitized core + text tests.
        text_bin = scratch / "test_text"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", *text_cflags,
            "-DUMBER_TEST_RUN_HASH", str(ROOT / "src/text.c"), str(ROOT / "tests/test_text.c"),
            str(OUT / "sanitized/libumber.a"),
            "-Wl,--wrap=hb_buffer_allocation_successful",
            "-Wl,--wrap=hb_shape_full",
            "-Wl,--wrap=hb_unicode_script",
            *san_libs,
            "-o", str(text_bin),
        ])
        run([str(text_bin), str(REGULAR), str(BOLD), str(FALLBACK)])

        # 2. Vulkan rendering, lifecycle, pipeline cache, interposer, and example.
        vk_env = dict(os.environ)
        icd = find_lavapipe_icd(vk_env)
        if icd is None:
            raise SystemExit("Vulkan compatibility tests require lavapipe")
        manifest, driver = icd
        vk_env.pop("VK_ADD_DRIVER_FILES", None)
        vk_env.update(VK_DRIVER_FILES=str(manifest), VK_ICD_FILENAMES=str(manifest))
        vk_env["ASAN_OPTIONS"] = f"{vk_env.get('ASAN_OPTIONS', '')}:detect_leaks=1"

        vk_bin = scratch / "test_vulkan"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", f"-I{ROOT / 'extensions/inspector'}",
            "-rdynamic", str(ROOT / "tests/test_vulkan.c"), str(ROOT / "tests/vk_profile.c"),
            str(OUT / "sanitized/libumber_inspector.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(vk_bin),
        ])
        cache_dir = scratch / "pipeline-cache"
        cache_dir.mkdir()
        vulkan_phase("Vulkan offscreen pixel parity", [str(vk_bin), str(REGULAR), str(cache_dir), driver],
                     vk_env, 180, capture_validation=True)
        check_wayland_overlay(scratch, icd, vk_cflags, libs, san_libs)

        interpose_bin = scratch / "test_interpose"
        run([
            CC, "-std=c11", "-O0", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests'}",
            str(ROOT / "tests/test_interpose.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(interpose_bin),
        ])
        run([str(interpose_bin), str(REGULAR), driver], env=vk_env)
        run([str(interpose_bin), "--validation-registration", driver], env=vk_env)

        example_bin = scratch / "offscreen_ppm"
        ppm_out = scratch / "example.ppm"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}",
            str(ROOT / "examples/offscreen_ppm.c"),
            str(OUT / "libumber.a"),
            *libs,
            "-o", str(example_bin),
        ])
        run([str(example_bin), str(REGULAR), str(ppm_out)], env=vk_env)
        ppm = ppm_out.read_bytes()
        header = b"P6\n320 180\n255\n"
        if not ppm.startswith(header) or len(ppm) != len(header) + 320 * 180 * 3:
            raise SystemExit(f"example PPM size mismatch: {len(ppm)} bytes")
        print("example_offscreen_ppm OK")

    print("ALL TESTS OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
