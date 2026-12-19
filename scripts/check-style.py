#!/usr/bin/env python3
"""Style, hygiene, version, and C/JS ABI layout checks for umber."""
from __future__ import annotations

import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

C_SOURCES = [
    "src/umber_base.c",
    "src/umber_uax29.c",
    "src/lens_plan.c",
    "src/core.c",
    "src/text.c",
    "src/vulkan.c",
    "src/webgpu.c",
    "extensions/inspector/inspector.c",
    "extensions/autopsy/autopsy.c",
    "extensions/material_ref/material_ref.c",
    "extensions/gate/gate.c",
    "extensions/cpu/cpu.c",
    "extensions/cpu/cpu_text.c",
    "extensions/cpu/cpu_glass.c",
    "extensions/cpu/cpu_glass_take.c",
    "extensions/cpu/cpu_glass_shade.c",
    "extensions/studio/studio_core.c",
    "extensions/studio/studio_panel.c",
    "extensions/studio/studio_input.c",
    "extensions/studio/studio_pins.c",
    "extensions/studio/studio_isolate.c",
    "extensions/studio/studio_thumb.c",
    "tools/umber-autopsy.c",
]
C_HEADERS = [
    "include/umber.h",
    "include/umber_vulkan.h",
    "include/umber_webgpu.h",
    "src/umber_base.h",
    "src/lens_plan.h",
    "src/backend.h",
    "src/text.h",
    "extensions/inspector/inspector.h",
    "extensions/autopsy/autopsy.h",
    "extensions/material_ref/material_ref.h",
    "extensions/gate/gate.h",
    "extensions/cpu/cpu.h",
    "extensions/cpu/cpu_internal.h",
    "extensions/cpu/cpu_glass.h",
    "extensions/studio/studio.h",
    "extensions/studio/studio_pins.h",
    "extensions/studio/studio_isolate.h",
    "extensions/studio/studio_thumb.h",
    "extensions/studio/studio_sdl.h",
    "extensions/studio/studio_internal.h",
]
SLANG_FILES = [
    "shaders/common.slang",
    "shaders/shapes.slang",
    "shaders/lens.slang",
]
MJS_FILES = [
    "web/umber-webgpu.mjs",
    "web/wasi.mjs",
]

MAX_COMMENT_LINES = 3
MAX_FUNCTION_LINES = 100
BANNER_RE = re.compile(r"(?:-{4,}|={4,}|\*{4,})")
EXEMPT_MARKER_RE = re.compile(r"^\s*(?:platform|driver):")
FORBIDDEN_FS_RE = re.compile(r"\b(?:unlink|unlinkat|rename|renameat|renameat2|remove|truncate|ftruncate|O_TRUNC)\b")


def strip_and_collect(text: str, is_js: bool = False):
    """Return (code_lines, comments) where comments are (start_line, end_line, body)."""
    n = len(text)
    i = 0
    line = 1
    out = []
    comments = []
    line_comments: list[tuple[int, str, bool]] = []  # (line, text, standalone)
    line_has_code = False

    def flush_line_comments():
        if not line_comments:
            return
        start = line_comments[0][0]
        end = line_comments[-1][0]
        body = "\n".join(c[1] for c in line_comments)
        comments.append((start, end, body))
        line_comments.clear()

    while i < n:
        ch = text[i]
        if ch == "\n":
            out.append("\n")
            line += 1
            i += 1
            line_has_code = False
            continue
        if ch in " \t\r":
            out.append(ch)
            i += 1
            continue
        # Strings
        if ch in ('"', "'") or (is_js and ch == "`"):
            flush_line_comments()
            quote = ch
            out.append(" ")
            i += 1
            line_has_code = True
            while i < n:
                c = text[i]
                if c == "\\" and i + 1 < n:
                    if text[i + 1] == "\n":
                        out.append("\n")
                        line += 1
                    i += 2
                    continue
                if c == "\n":
                    out.append("\n")
                    line += 1
                    i += 1
                    continue
                if c == quote:
                    i += 1
                    break
                i += 1
            continue
        # Block comment
        if ch == "/" and i + 1 < n and text[i + 1] == "*":
            flush_line_comments()
            start = line
            i += 2
            buf = []
            while i < n:
                if text[i] == "*" and i + 1 < n and text[i + 1] == "/":
                    i += 2
                    break
                if text[i] == "\n":
                    out.append("\n")
                    line += 1
                buf.append(text[i])
                i += 1
            body = "".join(buf)
            if body.startswith("*"):
                body = body[1:]
            comments.append((start, line, body))
            continue
        # Line comment
        if ch == "/" and i + 1 < n and text[i + 1] == "/":
            start = line
            i += 2
            buf = []
            while i < n and text[i] != "\n":
                buf.append(text[i])
                i += 1
            body = "".join(buf)
            if line_has_code:
                flush_line_comments()
                comments.append((start, start, body))
            else:
                if line_comments and line_comments[-1][0] != start - 1:
                    flush_line_comments()
                line_comments.append((start, body, True))
            continue
        # Regex literal in JS (heuristic after operator/punctuation)
        if is_js and ch == "/":
            prev = "".join(out).rstrip()
            if not prev or prev[-1] in "(=[,:!&|?{};\n":
                flush_line_comments()
                out.append(" ")
                i += 1
                line_has_code = True
                in_class = False
                while i < n and text[i] != "\n":
                    c = text[i]
                    if c == "\\" and i + 1 < n:
                        i += 2
                        continue
                    if c == "[":
                        in_class = True
                    elif c == "]":
                        in_class = False
                    elif c == "/" and not in_class:
                        i += 1
                        break
                    i += 1
                continue
        flush_line_comments()
        out.append(ch)
        line_has_code = True
        i += 1

    flush_line_comments()
    return "".join(out).splitlines(), comments


def check_comments(rel: str, text: str, errors: list[str], is_js: bool = False) -> list[str]:
    code_lines, comments = strip_and_collect(text, is_js=is_js)
    for start, end, body in comments:
        if BANNER_RE.search(body):
            errors.append(f"{rel}:{start}: separator/banner comment is forbidden")
        length = end - start + 1
        if length > MAX_COMMENT_LINES:
            first_content = body.lstrip(" \t*\n")
            if not EXEMPT_MARKER_RE.match(first_content):
                errors.append(
                    f"{rel}:{start}-{end}: comment block is {length} lines (max {MAX_COMMENT_LINES}, "
                    "unless prefixed with 'platform:' or 'driver:')"
                )
    return code_lines


def check_c_file(rel: str, code_lines: list[str], errors: list[str]) -> None:
    depth = 0
    fn_start = None
    fn_name = None
    header_buf: list[tuple[int, str]] = []

    for lineno, line in enumerate(code_lines, 1):
        stripped = line.strip()
        if depth > 0 and re.search(r"\bstatic\b", stripped):
            if not re.search(r"\bstatic\s+const\b", stripped) and not re.search(r"\bconst\s+static\b", stripped):
                errors.append(f"{rel}:{lineno}: writable function-local static variable is forbidden")
        if rel.startswith("src/") and FORBIDDEN_FS_RE.search(stripped):
            errors.append(f"{rel}:{lineno}: forbidden destructive/truncating filesystem call: {stripped}")

        if depth == 0:
            if stripped and not stripped.startswith("#"):
                header_buf.append((lineno, stripped))
            elif not stripped:
                header_buf.clear()

        for ch in line:
            if ch == "{":
                if depth == 0:
                    joined = " ".join(s for _, s in header_buf)
                    before_brace = joined.split("{", 1)[0].strip()
                    is_fn = (
                        "(" in before_brace
                        and before_brace.endswith(")")
                        and "=" not in before_brace
                        and not re.match(r"^(?:typedef\s+)?(?:struct|union|enum)\b", before_brace)
                    )
                    if is_fn:
                        fn_start = header_buf[0][0] if header_buf else lineno
                        m = re.findall(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(", before_brace)
                        fn_name = m[-1] if m else "<unknown>"
                    header_buf.clear()
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0 and fn_start is not None:
                    length = lineno - fn_start + 1
                    if length > MAX_FUNCTION_LINES:
                        errors.append(
                            f"{rel}:{fn_start}-{lineno}: function '{fn_name}' is {length} lines (max {MAX_FUNCTION_LINES})"
                        )
                    fn_start = None
                    fn_name = None


def check_mjs_file(rel: str, code_lines: list[str], errors: list[str]) -> None:
    depth = 0
    in_class = False
    class_depth = 0
    fn_start = None
    fn_name = None
    fn_depth = None

    for lineno, line in enumerate(code_lines, 1):
        stripped = line.strip()
        if not in_class and re.search(r"\bclass\s+[A-Za-z_][A-Za-z0-9_]*", stripped) and "{" in stripped:
            in_class = True
            class_depth = depth + 1
        elif fn_start is None:
            if depth == 0 and re.match(r"^(?:export\s+)?(?:async\s+)?function\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(", stripped):
                m = re.match(r"^(?:export\s+)?(?:async\s+)?function\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(", stripped)
                fn_start = lineno
                fn_name = m.group(1)
                fn_depth = 0
            elif in_class and depth == class_depth:
                m = re.match(r"^(?:static\s+)?(?:async\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*\([^)]*\)\s*\{", stripped)
                if m and m.group(1) not in ("if", "for", "while", "switch", "catch"):
                    fn_start = lineno
                    fn_name = m.group(1)
                    fn_depth = class_depth

        for ch in line:
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if fn_start is not None and depth == fn_depth:
                    length = lineno - fn_start + 1
                    if length > MAX_FUNCTION_LINES:
                        errors.append(
                            f"{rel}:{fn_start}-{lineno}: function/method '{fn_name}' is {length} lines (max {MAX_FUNCTION_LINES})"
                        )
                    fn_start = None
                    fn_name = None
                    fn_depth = None
                if in_class and depth < class_depth:
                    in_class = False


def parse_int(token: str) -> int:
    token = token.strip().rstrip("uUlL")
    return int(token, 0)


def check_webgpu_layout(errors: list[str]) -> None:
    umber_h = (ROOT / "include/umber.h").read_text()
    backend_h = (ROOT / "src/backend.h").read_text()
    webgpu_c = (ROOT / "src/webgpu.c").read_text()
    webgpu_mjs = (ROOT / "web/umber-webgpu.mjs").read_text()

    expected: dict[str, int] = {}

    def need_match(pattern: str, text: str, label: str) -> int:
        m = re.search(pattern, text)
        if not m:
            errors.append(f"webgpu ABI check: missing {label}")
            return -1
        return parse_int(m.group(1))

    max_images = need_match(r"\bUMBER_MAX_IMAGES\s*=\s*(\d+)", umber_h, "UMBER_MAX_IMAGES")
    expected["ATLAS_SIDE"] = need_match(r"\bUMBER_ATLAS_SIDE\s*=\s*(\d+)", backend_h, "UMBER_ATLAS_SIDE")
    expected["MAX_LENSES"] = need_match(r"\bUMBER_MAX_LENSES\s*=\s*(\d+)", backend_h, "UMBER_MAX_LENSES")
    expected["INSTANCE_BYTES"] = need_match(
        r"_Static_assert\s*\(\s*sizeof\s*\(\s*umber_instance\s*\)\s*==\s*(\d+)", backend_h, "sizeof(umber_instance)"
    )
    expected["MATERIAL_BYTES"] = need_match(
        r"_Static_assert\s*\(\s*sizeof\s*\(\s*umber_gpu_material\s*\)\s*==\s*(\d+)",
        backend_h,
        "sizeof(umber_gpu_material)",
    )
    expected["STUDIO_BYTES"] = need_match(
        r"_Static_assert\s*\(\s*sizeof\s*\(\s*umber_gpu_studio\s*\)\s*==\s*(\d+)",
        backend_h,
        "sizeof(umber_gpu_studio)",
    )
    expected["PIPE_MATERIAL_OPAQUE"] = need_match(
        r"_Static_assert\s*\(\s*UMBER_PIPE_MATERIAL_OPAQUE\s*==\s*(\d+)", webgpu_c, "UMBER_PIPE_MATERIAL_OPAQUE"
    )
    expected["PIPE_MATERIAL_GLASS"] = need_match(
        r"_Static_assert\s*\(\s*UMBER_PIPE_MATERIAL_GLASS\s*==\s*(\d+)", webgpu_c, "UMBER_PIPE_MATERIAL_GLASS"
    )
    expected["PIPE_MATERIAL_GLOW"] = need_match(
        r"_Static_assert\s*\(\s*UMBER_PIPE_MATERIAL_GLOW\s*==\s*(\d+)", webgpu_c, "UMBER_PIPE_MATERIAL_GLOW"
    )
    expected["LENS_BASE"] = max_images + 1
    expected["PAGE"] = need_match(r"\bPAGE\s*=\s*(\d+)", webgpu_c, "PAGE")
    expected["UNIFORM_STRIDE"] = need_match(r"\bUNIFORM_STRIDE\s*=\s*(\d+)", webgpu_c, "UNIFORM_STRIDE")
    expected["FRAME_UNIFORM_BYTES"] = need_match(
        r"\bFRAME_UNIFORM_BYTES\s*=\s*(\d+)", webgpu_c, "FRAME_UNIFORM_BYTES"
    )
    expected["NO_SLOT"] = need_match(r"\bNO_SLOT\s*=\s*(0x[0-9a-fA-F]+u?|\d+u?)", webgpu_c, "NO_SLOT")
    expected["TAKE_STEP"] = need_match(r"\bTAKE_STEP\s*=\s*(0x[0-9a-fA-F]+u?|\d+u?)", webgpu_c, "TAKE_STEP")
    expected["COMPOSE_STEP"] = need_match(r"\bCOMPOSE_STEP\s*=\s*(0x[0-9a-fA-F]+u?|\d+u?)", webgpu_c, "COMPOSE_STEP")
    expected["DRAW_BYTES"] = need_match(r"sizeof\s*\(\s*draw\s*\)\s*==\s*(\d+)", webgpu_c, "sizeof(draw)")
    expected["TAKE_BYTES"] = need_match(r"sizeof\s*\(\s*take\s*\)\s*==\s*(\d+)", webgpu_c, "sizeof(take)")
    expected["PASS_BYTES"] = need_match(r"sizeof\s*\(\s*lens_pass\s*\)\s*==\s*(\d+)", webgpu_c, "sizeof(lens_pass)")

    field_map = {
        ("uniform", "page_extents"): "UNIFORM_EXTENTS",
        ("draw", "count"): "DRAW_COUNT",
        ("draw", "pipe"): "DRAW_PIPE",
        ("draw", "pages"): "DRAW_PAGES",
        ("take", "lens"): "TAKE_LENS",
        ("take", "width"): "TAKE_WIDTH",
        ("take", "height"): "TAKE_HEIGHT",
        ("take", "uniform"): "TAKE_UNIFORM",
        ("take", "element"): "TAKE_ELEMENT",
        ("take", "flags"): "TAKE_FLAGS",
        ("take", "rim_width"): "TAKE_RIM_WIDTH",
        ("take", "rim_height"): "TAKE_RIM_HEIGHT",
        ("frame_args", "target"): "ARGS_TARGET",
        ("frame_args", "width"): "ARGS_WIDTH",
        ("frame_args", "height"): "ARGS_HEIGHT",
        ("frame_args", "instances"): "ARGS_INSTANCES",
        ("frame_args", "instance_count"): "ARGS_INSTANCE_COUNT",
        ("frame_args", "draws"): "ARGS_DRAWS",
        ("frame_args", "uniforms"): "ARGS_UNIFORMS",
        ("frame_args", "draw_count"): "ARGS_DRAW_COUNT",
        ("frame_args", "clear"): "ARGS_CLEAR",
        ("frame_args", "atlas"): "ARGS_ATLAS",
        ("frame_args", "dirty"): "ARGS_DIRTY",
        ("frame_args", "capture"): "ARGS_CAPTURE",
        ("frame_args", "frame"): "ARGS_FRAME",
        ("frame_args", "spans_ms"): "ARGS_SPANS_MS",
        ("frame_args", "steps"): "ARGS_STEPS",
        ("frame_args", "step_count"): "ARGS_STEP_COUNT",
        ("frame_args", "takes"): "ARGS_TAKES",
        ("frame_args", "take_count"): "ARGS_TAKE_COUNT",
        ("frame_args", "record_passes"): "ARGS_RECORD_PASSES",
        ("frame_args", "materials"): "ARGS_MATERIALS",
        ("frame_args", "material_count"): "ARGS_MATERIAL_COUNT",
        ("frame_args", "studio"): "ARGS_STUDIO",
        ("frame_args", "has_materials"): "ARGS_HAS_MATERIALS",
        ("frame_args", "dirty_rects"): "ARGS_DIRTY_RECTS",
        ("frame_args", "dirty_count"): "ARGS_DIRTY_COUNT",
        ("frame_args", "compose_steps"): "ARGS_COMPOSE_STEPS",
        ("frame_args", "compose_areas"): "ARGS_COMPOSE_AREAS",
        ("frame_args", "scratch_clear"): "ARGS_SCRATCH_CLEAR",
    }
    for (struct_name, field_name), key in field_map.items():
        expected[key] = need_match(
            rf"offsetof\s*\(\s*{struct_name}\s*,\s*{field_name}\s*\)\s*==\s*(\d+)",
            webgpu_c,
            f"offsetof({struct_name}, {field_name})",
        )

    m = re.search(r"const\s+LAYOUT\s*=\s*Object\.freeze\s*\(\s*\{(.*?)\}\s*\)", webgpu_mjs, re.S)
    if not m:
        errors.append("web/umber-webgpu.mjs: missing const LAYOUT = Object.freeze({...})")
        return
    js_layout: dict[str, int] = {}
    for entry in re.finditer(r"([A-Z0-9_]+)\s*:\s*(0x[0-9a-fA-F]+|\d+)", m.group(1)):
        js_layout[entry.group(1)] = parse_int(entry.group(2))

    for key, c_val in sorted(expected.items()):
        if key not in js_layout:
            errors.append(f"web/umber-webgpu.mjs: LAYOUT missing key {key} (C expects {c_val})")
        elif js_layout[key] != c_val:
            errors.append(f"web/umber-webgpu.mjs: LAYOUT.{key}={js_layout[key]} disagrees with C ({c_val})")
    for key in sorted(js_layout):
        if key not in expected:
            errors.append(f"web/umber-webgpu.mjs: LAYOUT has unverified key {key}")


def check_version(errors: list[str]) -> None:
    version_file = ROOT / "VERSION"
    changelog = ROOT / "CHANGELOG.md"
    if not version_file.exists():
        errors.append("VERSION file is missing")
        return
    ver = version_file.read_text().strip()
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)\.(\d+)", ver)
    if not m:
        errors.append(f"VERSION '{ver}' is not a 4-component PVP version (MAJOR.MINOR.PATCH.TWEAK)")
        return
    parts = [int(x) for x in m.groups()]

    umber_h = (ROOT / "include/umber.h").read_text()
    hm = re.search(r'#define\s+UMBER_VERSION\s+"([^"]+)"', umber_h)
    if not hm or hm.group(1) != ver:
        errors.append(f"include/umber.h UMBER_VERSION ({hm.group(1) if hm else 'missing'}) != VERSION ({ver})")
    for macro, val in zip(
        ("UMBER_VERSION_MAJOR", "UMBER_VERSION_MINOR", "UMBER_VERSION_PATCH", "UMBER_VERSION_TWEAK"),
        parts,
    ):
        mm = re.search(rf"#define\s+{macro}\s+(\d+)", umber_h)
        if not mm or int(mm.group(1)) != val:
            errors.append(f"include/umber.h {macro} != {val}")

    if not changelog.exists():
        errors.append("CHANGELOG.md is missing")
        return
    cm = re.search(r"^##\s+(\d+\.\d+\.\d+\.\d+)\b", changelog.read_text(), re.M)
    if not cm or cm.group(1) != ver:
        errors.append(f"CHANGELOG.md newest version ({cm.group(1) if cm else 'missing'}) != VERSION ({ver})")


def check_clang_format(errors: list[str]) -> None:
    files = [str(ROOT / p) for p in C_HEADERS + C_SOURCES]
    res = subprocess.run(
        ["clang-format", "--dry-run", "-Werror", *files],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        msg = (res.stderr or res.stdout).strip()
        errors.append(f"clang-format check failed:\n{msg}")


def main() -> int:
    errors: list[str] = []
    skip_version = "--skip-version" in sys.argv[1:]

    for rel in C_HEADERS:
        check_comments(rel, (ROOT / rel).read_text(), errors, is_js=False)
    for rel in C_SOURCES:
        code_lines = check_comments(rel, (ROOT / rel).read_text(), errors, is_js=False)
        check_c_file(rel, code_lines, errors)
    for rel in SLANG_FILES:
        check_comments(rel, (ROOT / rel).read_text(), errors, is_js=False)
    for rel in MJS_FILES:
        code_lines = check_comments(rel, (ROOT / rel).read_text(), errors, is_js=True)
        check_mjs_file(rel, code_lines, errors)

    check_webgpu_layout(errors)
    if not skip_version:
        check_version(errors)
    check_clang_format(errors)

    if errors:
        for e in errors:
            print(f"error: {e}", file=sys.stderr)
        return 1
    print("STYLE OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
