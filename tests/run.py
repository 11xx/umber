#!/usr/bin/env python3
"""Standalone test runner for umber (invoked by `make check`)."""
from __future__ import annotations

import hashlib
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = Path(os.environ.get("OUT", str(ROOT / "build"))).resolve()
CC = os.environ.get("CC", "cc")
FONTS = ROOT / "tests/fonts"
REGULAR = FONTS / "LiberationMono-Regular.ttf"
BOLD = FONTS / "LiberationMono-Bold.ttf"
FALLBACK = FONTS / "NotoSansMono-Regular.ttf"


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


def find_lavapipe_icd() -> str | None:
    candidates = [
        "/usr/share/vulkan/icd.d/lvp_icd.x86_64.json",
        "/usr/share/vulkan/icd.d/lvp_icd.json",
        "/etc/vulkan/icd.d/lvp_icd.x86_64.json",
    ]
    for path in candidates:
        if os.path.exists(path):
            return path
    return None


def check_wayland_overlay(scratch: Path, icd: str | None, vk_cflags: list[str], libs: list[str],
                          san_libs: list[str]) -> None:
    if icd is None:
        raise SystemExit("Wayland overlay check requires a lavapipe ICD")
    manifest = Path(icd)
    driver = json.loads(manifest.read_text())["ICD"]["library_path"]
    if "/" in driver:
        driver = str(manifest.parent / driver)
    wayland = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "wayland-client", "wayland-server"], text=True
    ))
    common = [
        CC, "-std=c11", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes", "-Wmissing-prototypes",
        "-Wvla", "-Wno-unused-parameter", "-Werror", *vk_cflags, f"-I{ROOT / 'include'}",
        str(ROOT / "tests/test_vulkan_overlay.c"),
    ]
    fast, sanitized = scratch / "overlay", scratch / "overlay_sanitized"
    run([*common, "-O2", str(OUT / "libumber.a"), *wayland, *libs, "-o", str(fast)])
    run([*common, "-O0", str(OUT / "sanitized/libumber.a"), *wayland, *san_libs, "-o", str(sanitized)])

    cache, runtime, shaders = [scratch / name for name in ("overlay-cache", "wayland-runtime", "mesa-cache")]
    for directory in (cache, runtime, shaders):
        directory.mkdir(mode=0o700)
    env = dict(os.environ)
    env.pop("VK_ADD_DRIVER_FILES", None)
    env.update(VK_DRIVER_FILES=icd, VK_ICD_FILENAMES=icd, XDG_RUNTIME_DIR=str(runtime),
               MESA_SHADER_CACHE_DIR=str(shaders), MESA_SHADER_CACHE_DISABLE="false")
    args = [str(REGULAR), str(cache)]
    subprocess.run([str(fast), *args, "seed"], check=True, env=env, timeout=30)
    for _ in range(5):
        subprocess.run([str(fast), *args, "latency"], check=True, env=env, timeout=30)
    env["ASAN_OPTIONS"] = f"{env.get('ASAN_OPTIONS', '')}:detect_leaks=1"
    result = subprocess.run([str(sanitized), *args, "reopen", driver], env=env, timeout=30,
                            stderr=subprocess.PIPE, text=True)
    sys.stderr.write(result.stderr)
    result.check_returncode()
    if re.search(r"umber: validation (?:error|warning):", result.stderr):
        raise SystemExit("Wayland overlay check reported Vulkan validation diagnostics at teardown")


def main() -> int:
    check_font_digests()
    run([sys.executable, str(ROOT / "tests/test_pinned.py")])

    libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "libs"], text=True))
    san_libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "sanitized-libs"], text=True))
    vk_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "vulkan"], text=True))
    hb_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "harfbuzz"], text=True))

    with tempfile.TemporaryDirectory(prefix="umber-tests-") as tmp:
        scratch = Path(tmp)

        # 1. Sanitized core + text tests.
        text_bin = scratch / "test_text"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", *hb_cflags,
            str(ROOT / "tests/test_text.c"),
            str(OUT / "sanitized/libumber.a"),
            "-Wl,--wrap=hb_buffer_allocation_successful",
            *san_libs,
            "-o", str(text_bin),
        ])
        run([str(text_bin), str(REGULAR), str(BOLD), str(FALLBACK)])

        # 2. Vulkan rendering, lifecycle, pipeline cache, interposer, and example.
        icd = find_lavapipe_icd()
        vk_env = dict(os.environ)
        if icd and "VK_ICD_FILENAMES" not in vk_env and "VK_DRIVER_FILES" not in vk_env:
            vk_env["VK_ICD_FILENAMES"] = icd

        vk_bin = scratch / "test_vulkan"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/inspector'}",
            str(ROOT / "tests/test_vulkan.c"),
            str(OUT / "libumber_inspector.a"),
            str(OUT / "libumber.a"),
            *libs,
            "-o", str(vk_bin),
        ])
        cache_dir = scratch / "pipeline-cache"
        cache_dir.mkdir()
        run([str(vk_bin), str(REGULAR), str(cache_dir)], env=vk_env)
        check_wayland_overlay(scratch, icd, vk_cflags, libs, san_libs)

        interpose_bin = scratch / "test_interpose"
        run([
            CC, "-std=c11", "-O2", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests'}",
            str(ROOT / "tests/test_interpose.c"),
            str(OUT / "libumber.a"),
            *libs,
            "-o", str(interpose_bin),
        ])
        run([str(interpose_bin), str(REGULAR)], env=vk_env)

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
