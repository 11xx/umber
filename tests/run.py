#!/usr/bin/env python3
"""Standalone test runner for umber (invoked by `make check`)."""
from __future__ import annotations

import hashlib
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


def main() -> int:
    check_font_digests()
    run([sys.executable, str(ROOT / "tests/test_pinned.py")])

    libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "libs"], text=True))
    san_libs = shlex.split(subprocess.check_output(["make", "-s", "-C", str(ROOT), "sanitized-libs"], text=True))
    vk_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "vulkan"], text=True))

    with tempfile.TemporaryDirectory(prefix="umber-tests-") as tmp:
        scratch = Path(tmp)

        # 1. Sanitized core + text tests.
        text_bin = scratch / "test_text"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}",
            str(ROOT / "tests/test_text.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(text_bin),
        ])
        run([str(text_bin), str(REGULAR), str(BOLD), str(FALLBACK)])

        # 2. Vulkan rendering, inspector, background target, pipeline cache, interposer, and example.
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
