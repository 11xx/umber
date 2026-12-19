#!/usr/bin/env python3
"""Standalone test runner for umber (invoked by `make check`)."""
from __future__ import annotations

import hashlib
import json
import os
import platform
import re
import shlex
import shutil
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
    fast, sanitized, oom = scratch / "overlay", scratch / "overlay_sanitized", scratch / "overlay_oom"
    run([*common, "-O2", str(OUT / "libumber.a"), *wayland, *libs, "-o", str(fast)])
    run([*common, "-O0", "-DUMBER_TEST_WRAP_REALLOC", "-Wl,--wrap=realloc", str(OUT / "libumber.a"), *wayland, *libs,
         "-o", str(oom)])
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
    vulkan_phase("Wayland overlay realloc-OOM teardown guards", [str(oom), *args, "oom"], env, 60,
                  capture_validation=True)
    env["ASAN_OPTIONS"] = f"{env.get('ASAN_OPTIONS', '')}:detect_leaks=1"
    vulkan_phase("Wayland overlay sanitized churn and teardown", [str(sanitized), *args, "reopen", driver], env, 180,
                  capture_validation=True)
    vulkan_phase("Wayland overlay Note 10+ Vulkan 1.1 sanitized churn, recovery and teardown",
                  [str(sanitized), *args, "note10", driver], env, 180, capture_validation=True)


AUTOPSY_CLI_WRAP_C = r"""
#include "autopsy.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

umber_backend *__real_umber_vulkan_open(const umber_vulkan_options *options, char *why, size_t why_size);
umber *__real_umber_open(umber_backend *backend, const umber_face *faces, int face_count, char *why, size_t why_size);
umber_target *__real_umber_offscreen_target(umber_backend *backend, int w, int h, char *why, size_t why_size);
void __real_umber_target_close(umber_target *target);
void __real_umber_close(umber *g);
void __real_umber_backend_close(umber_backend *backend);
void __real_umber_vulkan_validation(umber_backend *b, uint32_t *errors, uint32_t *warnings);
int __real_umber_autopsy_run_interleaved(const umber_autopsy_slot *slots, uint32_t slot_count,
                                         const umber_capture *capture, umber_autopsy_report *out_reports, char *why,
                                         size_t why_size);
int __real_umber_draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *record);

enum { MAX_LIVE = 64 };
typedef struct handle_slot {
    const void *ptr;
    unsigned id;
} handle_slot;

static FILE *g_log = NULL;
static const char *g_fail_op = NULL;
static unsigned g_fail_at = 0;
static unsigned g_backend_calls = 0;
static unsigned g_core_calls = 0;
static unsigned g_target_calls = 0;
static unsigned g_interleaved_calls = 0;
static unsigned g_validation_calls = 0;
static unsigned g_next_id = 0;
static handle_slot g_backends[MAX_LIVE];
static handle_slot g_cores[MAX_LIVE];
static handle_slot g_targets[MAX_LIVE];

static void init_wrap(void) {
    if (g_log != NULL) {
        return;
    }
    const char *path = getenv("WRAP_LOG");
    if (path != NULL && path[0] != '\0') {
        g_log = fopen(path, "w");
    }
    g_fail_op = getenv("WRAP_FAIL_OP");
    const char *at = getenv("WRAP_FAIL_AT");
    if (at != NULL && at[0] != '\0') {
        g_fail_at = (unsigned)strtoul(at, NULL, 10);
    }
}

static unsigned add_handle(handle_slot *tab, const void *ptr) {
    for (unsigned i = 0; i < MAX_LIVE; i++) {
        if (tab[i].ptr == NULL) {
            tab[i].ptr = ptr;
            tab[i].id = ++g_next_id;
            return tab[i].id;
        }
    }
    abort();
}

static unsigned find_handle(const handle_slot *tab, const void *ptr) {
    for (unsigned i = 0; i < MAX_LIVE; i++) {
        if (tab[i].ptr == ptr) {
            return tab[i].id;
        }
    }
    return 0;
}

static int take_handle(handle_slot *tab, const void *ptr) {
    if (ptr == NULL) {
        return 0;
    }
    for (unsigned i = 0; i < MAX_LIVE; i++) {
        if (tab[i].ptr == ptr) {
            unsigned id = tab[i].id;
            tab[i].ptr = NULL;
            tab[i].id = 0;
            return (int)id;
        }
    }
    return -1;
}

static int should_fail(const char *op, unsigned count) {
    return g_fail_op != NULL && strcmp(g_fail_op, op) == 0 && g_fail_at > 0 && count == g_fail_at;
}

static void set_reason(char *why, size_t why_size, const char *msg) {
    if (why != NULL && why_size > 0) {
        snprintf(why, why_size, "%s", msg);
    }
}

umber_backend *__wrap_umber_vulkan_open(const umber_vulkan_options *options, char *why, size_t why_size) {
    init_wrap();
    unsigned n = ++g_backend_calls;
    if (should_fail("backend", n)) {
        if (g_log != NULL) {
            fprintf(g_log, "FAIL backend %u\n", n);
            fflush(g_log);
        }
        set_reason(why, why_size, "injected backend open failure");
        return NULL;
    }
    umber_backend *b = __real_umber_vulkan_open(options, why, why_size);
    if (b != NULL) {
        unsigned id = add_handle(g_backends, b);
        if (g_log != NULL) {
            fprintf(g_log, "OPEN backend %u\n", id);
            fflush(g_log);
        }
    }
    return b;
}

umber *__wrap_umber_open(umber_backend *backend, const umber_face *faces, int face_count, char *why, size_t why_size) {
    init_wrap();
    unsigned n = ++g_core_calls;
    if (should_fail("core", n)) {
        if (g_log != NULL) {
            fprintf(g_log, "FAIL core %u\n", n);
            fflush(g_log);
        }
        set_reason(why, why_size, "injected core open failure");
        return NULL;
    }
    umber *g = __real_umber_open(backend, faces, face_count, why, why_size);
    if (g != NULL) {
        unsigned id = add_handle(g_cores, g);
        unsigned bid = find_handle(g_backends, backend);
        if (g_log != NULL) {
            fprintf(g_log, "OPEN core %u %u\n", id, bid);
            fflush(g_log);
        }
    }
    return g;
}

umber_target *__wrap_umber_offscreen_target(umber_backend *backend, int w, int h, char *why, size_t why_size) {
    init_wrap();
    unsigned n = ++g_target_calls;
    if (should_fail("target", n)) {
        if (g_log != NULL) {
            fprintf(g_log, "FAIL target %u\n", n);
            fflush(g_log);
        }
        set_reason(why, why_size, "injected target open failure");
        return NULL;
    }
    umber_target *t = __real_umber_offscreen_target(backend, w, h, why, why_size);
    if (t != NULL) {
        unsigned id = add_handle(g_targets, t);
        unsigned bid = find_handle(g_backends, backend);
        if (g_log != NULL) {
            fprintf(g_log, "OPEN target %u %u\n", id, bid);
            fflush(g_log);
        }
    }
    return t;
}

void __wrap_umber_target_close(umber_target *target) {
    init_wrap();
    int id = take_handle(g_targets, target);
    if (g_log != NULL) {
        fprintf(g_log, "CLOSE target %d\n", id);
        fflush(g_log);
    }
    __real_umber_target_close(target);
}

void __wrap_umber_close(umber *g) {
    init_wrap();
    int id = take_handle(g_cores, g);
    if (g_log != NULL) {
        fprintf(g_log, "CLOSE core %d\n", id);
        fflush(g_log);
    }
    __real_umber_close(g);
}

void __wrap_umber_backend_close(umber_backend *backend) {
    init_wrap();
    int id = take_handle(g_backends, backend);
    if (g_log != NULL) {
        fprintf(g_log, "CLOSE backend %d\n", id);
        fflush(g_log);
    }
    __real_umber_backend_close(backend);
}

void __wrap_umber_vulkan_validation(umber_backend *b, uint32_t *errors, uint32_t *warnings) {
    init_wrap();
    unsigned n = ++g_validation_calls;
    __real_umber_vulkan_validation(b, errors, warnings);
    if (should_fail("validation", n)) {
        if (g_log != NULL) {
            fprintf(g_log, "FAIL validation %u\n", n);
            fflush(g_log);
        }
        if (errors != NULL) {
            *errors += 1;
        }
    }
}

int __wrap_umber_autopsy_run_interleaved(const umber_autopsy_slot *slots, uint32_t slot_count,
                                         const umber_capture *capture, umber_autopsy_report *out_reports, char *why,
                                         size_t why_size) {
    init_wrap();
    unsigned n = ++g_interleaved_calls;
    if (g_log != NULL) {
        fprintf(g_log, "INTERLEAVED %u\n", slot_count);
        fflush(g_log);
    }
    if (should_fail("interleaved", n)) {
        if (g_log != NULL) {
            fprintf(g_log, "FAIL interleaved %u\n", n);
            fflush(g_log);
        }
        set_reason(why, why_size, "injected interleaved run failure");
        return 0;
    }
    return __real_umber_autopsy_run_interleaved(slots, slot_count, capture, out_reports, why, why_size);
}

int __wrap_umber_draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *record) {
    init_wrap();
    unsigned cid = find_handle(g_cores, g);
    if (g_log != NULL) {
        fprintf(g_log, "DRAW %u %u\n", cid, frame != NULL ? frame->count : 0u);
        fflush(g_log);
    }
    return __real_umber_draw(g, target, frame, record);
}
"""


def parse_compare_wrap_log(log_path: Path) -> tuple[list[tuple[str, ...]], dict[str, dict[str, str]]]:
    events = [tuple(line.split()) for line in log_path.read_text().splitlines() if line.strip()]
    owners: dict[str, dict[str, str]] = {}
    for ev in events:
        if ev[0] == "OPEN" and ev[1] == "backend":
            assert ev[2] not in owners, f"duplicate backend open {ev[2]}"
            owners[ev[2]] = {"backend": ev[2]}
        elif ev[0] == "OPEN" and ev[1] in ("core", "target"):
            assert ev[3] in owners and ev[1] not in owners[ev[3]], f"unexpected {ev}"
            owners[ev[3]][ev[1]] = ev[2]
    return events, owners


def assert_owner_cleanup(events: list[tuple[str, ...]], owners: dict[str, dict[str, str]],
                         expected_counts: tuple[int, int, int]) -> None:
    open_b = [ev[2] for ev in events if ev[:2] == ("OPEN", "backend")]
    open_c = [ev[2] for ev in events if ev[:2] == ("OPEN", "core")]
    open_t = [ev[2] for ev in events if ev[:2] == ("OPEN", "target")]
    assert (len(open_b), len(open_c), len(open_t)) == expected_counts, (
        f"open counts {(len(open_b), len(open_c), len(open_t))} != {expected_counts}"
    )

    close_pos: dict[tuple[str, str], int] = {}
    for idx, ev in enumerate(events):
        if ev[0] == "CLOSE":
            kind, handle = ev[1], ev[2]
            assert int(handle) > 0, f"spurious/invalid close: {ev}"
            assert (kind, handle) not in close_pos, f"double close: {ev}"
            close_pos[(kind, handle)] = idx

    expected_closes = (
        {("backend", h) for h in open_b}
        | {("core", h) for h in open_c}
        | {("target", h) for h in open_t}
    )
    assert set(close_pos) == expected_closes, f"close mismatch: {set(close_pos)} != {expected_closes}"
    for b, handles in owners.items():
        b_idx = close_pos[("backend", b)]
        if "core" in handles:
            c_idx = close_pos[("core", handles["core"])]
            assert c_idx < b_idx, f"core closed after backend for {b}"
            if "target" in handles:
                t_idx = close_pos[("target", handles["target"])]
                assert t_idx < c_idx, f"target closed after core for {b}"
        elif "target" in handles:
            t_idx = close_pos[("target", handles["target"])]
            assert t_idx < b_idx, f"target closed after backend for {b}"


def check_autopsy_compare_owners(scratch: Path, autopsy_dir: Path, cap: Path, vk_env: dict[str, str],
                                 vk_cflags: list[str], libs: list[str]) -> None:
    start = time.monotonic()
    wrap_src = scratch / "autopsy_cli_wrap.c"
    wrap_bin = scratch / "umber-autopsy-wrap"
    wrap_src.write_text(AUTOPSY_CLI_WRAP_C)
    wraps = [
        "-Wl,--wrap=umber_vulkan_open",
        "-Wl,--wrap=umber_open",
        "-Wl,--wrap=umber_offscreen_target",
        "-Wl,--wrap=umber_target_close",
        "-Wl,--wrap=umber_close",
        "-Wl,--wrap=umber_backend_close",
        "-Wl,--wrap=umber_vulkan_validation",
        "-Wl,--wrap=umber_autopsy_run_interleaved",
        "-Wl,--wrap=umber_draw",
    ]
    run([
        CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
        *vk_cflags, f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/autopsy'}",
        str(wrap_src), str(OUT / "umber-autopsy.o"),
        str(OUT / "libumber_autopsy.a"), str(OUT / "libumber.a"),
        *wraps, *libs, "-o", str(wrap_bin),
    ])

    expected_profiles = [
        "vk13/full", "vk13/reduced", "vk13/fallback",
        "vk11/full", "vk11/reduced", "vk11/fallback",
    ]
    expected_glasses = ["full", "reduced", "fallback", "full", "reduced", "fallback"]
    base_args = [
        "compare", "--cpu", "--cpu-lenses", "--validation",
        "--profiles", "vk13,vk11", "--glasses", "full,reduced,fallback",
        "--seed", "7", "--no-elements", "--no-primitives", "--gpu-clock-path", "/dev/null",
    ]

    # 1. Partial matrix open, measurement, and validation failure cleanup.
    fail_cases = [
        ("backend", 4, (3, 3, 3), 0),
        ("core", 3, (3, 2, 2), 0),
        ("target", 3, (3, 3, 2), 0),
        ("interleaved", 1, (6, 6, 6), 1),
        ("validation", 2, (6, 6, 6), 1),
    ]
    for op, at, counts, exp_interleaved in fail_cases:
        log = autopsy_dir / f"wrap-fail-{op}.log"
        out_json = autopsy_dir / f"wrap-fail-{op}.json"
        env = dict(vk_env, WRAP_LOG=str(log), WRAP_FAIL_OP=op, WRAP_FAIL_AT=str(at))
        rounds = "1" if op in ("interleaved", "validation") else "2"
        res = subprocess.run(
            [str(wrap_bin), *base_args, "--rounds", rounds, "--warmup", "0", "--json", str(out_json), str(cap)],
            env=env, capture_output=True, text=True, timeout=30,
        )
        assert res.returncode == 1, f"fail {op}@{at}: expected rc=1, got {res.returncode}"
        assert not out_json.exists(), f"fail {op}@{at}: unexpected JSON output {out_json}"
        events, owners = parse_compare_wrap_log(log)
        assert_owner_cleanup(events, owners, counts)
        interleaved_calls = [ev for ev in events if ev[0] == "INTERLEAVED"]
        assert len(interleaved_calls) == exp_interleaved, f"fail {op}@{at}: interleaved={interleaved_calls}"
        assert any(ev[:2] == ("FAIL", op) for ev in events), f"fail {op}@{at}: injection did not trigger"

    # 2. Two-profile, three-tier interleaved matrix: 6 isolated owners, profile-major output, shuffled visits.
    mat_log = autopsy_dir / "wrap-matrix.log"
    mat_json = autopsy_dir / "wrap-matrix.json"
    res = subprocess.run(
        [str(wrap_bin), *base_args, "--rounds", "3", "--warmup", "1", "--json", str(mat_json), str(cap)],
        env=dict(vk_env, WRAP_LOG=str(mat_log)), capture_output=True, text=True, timeout=30,
    )
    assert res.returncode == 0, f"matrix interleaved failed: {res.stderr}"
    events, owners = parse_compare_wrap_log(mat_log)
    assert_owner_cleanup(events, owners, (6, 6, 6))
    interleaved_idx = [i for i, ev in enumerate(events) if ev == ("INTERLEAVED", "6")]
    assert len(interleaved_idx) == 1, f"expected one INTERLEAVED 6 call, got {interleaved_idx}"
    first_close = min(i for i, ev in enumerate(events) if ev[0] == "CLOSE")
    last_open = max(i for i, ev in enumerate(events) if ev[0] == "OPEN")
    last_draw = max(i for i, ev in enumerate(events) if ev[0] == "DRAW")
    assert last_open < interleaved_idx[0] < last_draw < first_close, "lifecycle ordering violated"

    core_to_slot = {ev[2]: slot for slot, ev in enumerate(ev for ev in events if ev[:2] == ("OPEN", "core"))}
    draws = [(core_to_slot[ev[1]], int(ev[2])) for ev in events if ev[0] == "DRAW"]
    assert len(draws) == 6 + 3 * 6 * 2, f"unexpected draw count {len(draws)}"
    assert [slot for slot, cmds in draws[:6]] == list(range(6)) and all(cmds > 0 for _, cmds in draws[:6])
    measured = draws[6:]
    round_orders: list[list[int]] = []
    for r in range(3):
        block = measured[r * 12:(r + 1) * 12]
        order = []
        for pair_i in range(0, 12, 2):
            s0, c0 = block[pair_i]
            s1, c1 = block[pair_i + 1]
            assert s0 == s1 and (c0 > 0) != (c1 > 0), f"round {r} pair {pair_i} broken: {block[pair_i:pair_i + 2]}"
            order.append(s0)
        assert sorted(order) == list(range(6)), f"round {r} missing slots: {order}"
        round_orders.append(order)
    assert any(order != list(range(6)) for order in round_orders), f"expected shuffled visits, got {round_orders}"

    dmat = json.loads(mat_json.read_text())
    assert dmat["format"] == "umber-autopsy-compare/2"
    assert [r["profile"] for r in dmat["runs"]] == expected_profiles
    assert [r["glass"] for r in dmat["runs"]] == expected_glasses
    assert len(dmat["diffs"]) == 5
    assert all(d["base_profile"] == "vk13/full" for d in dmat["diffs"])
    assert [d["candidate_profile"] for d in dmat["diffs"]] == expected_profiles[1:]
    for r in dmat["runs"][:3]:
        assert "rendering=dynamic" in r["backend"] and "textures=bindless" in r["backend"]
    for r in dmat["runs"][3:]:
        assert "rendering=renderpass" in r["backend"] and "textures=paged" in r["backend"]

    # 3. Explicit --sequential mode keeps isolated per-row resources and profile-major reporting.
    seq_log = autopsy_dir / "wrap-seq.log"
    seq_json = autopsy_dir / "wrap-seq.json"
    res = subprocess.run(
        [str(wrap_bin), *base_args, "--sequential", "--rounds", "2", "--warmup", "1", "--json", str(seq_json), str(cap)],
        env=dict(vk_env, WRAP_LOG=str(seq_log)), capture_output=True, text=True, timeout=30,
    )
    assert res.returncode == 0, f"matrix sequential failed: {res.stderr}"
    sevents, sowners = parse_compare_wrap_log(seq_log)
    assert_owner_cleanup(sevents, sowners, (6, 6, 6))
    assert not any(ev[0] == "INTERLEAVED" for ev in sevents), "sequential mode invoked interleaved runner"
    live_backends = 0
    max_live_backends = 0
    for ev in sevents:
        if ev[:2] == ("OPEN", "backend"):
            live_backends += 1
            max_live_backends = max(max_live_backends, live_backends)
        elif ev[:2] == ("CLOSE", "backend"):
            live_backends -= 1
    assert max_live_backends == 1 and live_backends == 0, f"sequential max_live_backends={max_live_backends}"
    dseq = json.loads(seq_json.read_text())
    assert dseq["format"] == "umber-autopsy-compare/2"
    assert [r["profile"] for r in dseq["runs"]] == expected_profiles
    assert [r["glass"] for r in dseq["runs"]] == expected_glasses
    assert [d["candidate_profile"] for d in dseq["diffs"]] == expected_profiles[1:]

    # 4. Prebuilt production CLI binary direct control.
    prod_json = autopsy_dir / "prod-matrix.json"
    res = subprocess.run(
        [str(OUT / "umber-autopsy"), *base_args, "--rounds", "2", "--warmup", "1", "--json", str(prod_json), str(cap)],
        env=vk_env, capture_output=True, text=True, timeout=30,
    )
    assert res.returncode == 0, f"prebuilt CLI matrix failed: {res.stderr}"
    assert not re.search(r"umber: validation (?:error|warning):", res.stderr), f"validation diagnostic: {res.stderr}"
    dprod = json.loads(prod_json.read_text())
    assert [r["profile"] for r in dprod["runs"]] == expected_profiles
    assert len(dprod["diffs"]) == 5

    elapsed = time.monotonic() - start
    assert elapsed < 30.0, f"autopsy compare owner regression exceeded 30s budget ({elapsed:.2f}s)"
    print(f"autopsy_compare_owners OK ({elapsed:.2f}s)")


def check_symbol_hygiene() -> None:
    archive = OUT / "libumber.a"
    out = subprocess.check_output(["nm", "-g", "--defined-only", str(archive)], text=True)
    exported: dict[str, str] = {}
    bad: list[str] = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and len(parts[1]) == 1 and parts[1].isalpha():
            kind, name = parts[1], parts[2]
            exported[name] = kind
            if not name.startswith("umber_"):
                bad.append(f"{kind} {name}")
    if bad:
        raise SystemExit(f"{archive}: unprefixed exported symbols: {', '.join(bad)}")
    for required in (
        "umber_base_utf8_decode",
        "umber_base_utf8_valid",
        "umber_grapheme_next",
        "umber_grapheme_prev",
        "umber_grapheme_snap",
        "umber_word_next",
        "umber_word_prev",
        "umber_word_bounds",
    ):
        if exported.get(required) != "T":
            raise SystemExit(f"{archive}: expected defined text symbol {required}, got {exported.get(required)!r}")
    for header in sorted((ROOT / "include").glob("*.h")):
        text = header.read_text()
        for forbidden in ("umber_base", "suhush", "cbase0"):
            if forbidden in text:
                raise SystemExit(f"{header}: public header leaks '{forbidden}'")
    studio_archive = OUT / "libumber_studio.a"
    if studio_archive.is_file():
        sout = subprocess.check_output(["nm", "-g", "--defined-only", str(studio_archive)], text=True)
        sbad: list[str] = []
        for line in sout.splitlines():
            parts = line.split()
            if len(parts) == 3 and len(parts[1]) == 1 and parts[1].isalpha():
                kind, name = parts[1], parts[2]
                if not name.startswith("umber_studio_"):
                    sbad.append(f"{kind} {name}")
        if sbad:
            raise SystemExit(f"{studio_archive}: unprefixed exported symbols: {', '.join(sbad)}")
        sundef = subprocess.check_output(["nm", "-u", str(studio_archive)], text=True)
        if re.search(r"\bSDL_", sundef):
            raise SystemExit(f"{studio_archive}: forbidden SDL dependency found in core studio archive")
    for ext_name, prefix in (("libumber_gate.a", "umber_gate_"), ("libumber_cpu.a", "umber_cpu_")):
        ext_archive = OUT / ext_name
        if ext_archive.is_file():
            eout = subprocess.check_output(["nm", "-g", "--defined-only", str(ext_archive)], text=True)
            ebad: list[str] = []
            for line in eout.splitlines():
                parts = line.split()
                if len(parts) == 3 and len(parts[1]) == 1 and parts[1].isalpha():
                    kind, name = parts[1], parts[2]
                    if not name.startswith(prefix):
                        ebad.append(f"{kind} {name}")
            if ebad:
                raise SystemExit(f"{ext_archive}: unprefixed exported symbols: {', '.join(ebad)}")
    print(f"symbol_hygiene OK ({len(exported)} exported umber_* symbols)")


def main() -> int:
    check_font_digests()
    check_symbol_hygiene()
    run([sys.executable, str(ROOT / "tests/test_pinned.py")])
    run([sys.executable, "-B", str(ROOT / "tests/test_runner.py")])
    node = shutil.which("node")
    if node is not None:
        run([node, str(ROOT / "tests/test_webgpu_lens.mjs")])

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

        # 1a. Sanitized standalone zero-dependency lens-charge estimator + full core.c parity tests.
        lens_standalone_bin = scratch / "test_lens_plan_standalone"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer",
            "-DUMBER_TEST_LENS_PLAN_STANDALONE",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}",
            str(ROOT / "tests/test_lens_plan.c"),
            str(ROOT / "src/lens_plan.c"),
            "-lm",
            "-o", str(lens_standalone_bin),
        ])
        run([str(lens_standalone_bin)])

        lens_parity_bin = scratch / "test_lens_plan_parity"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}",
            str(ROOT / "tests/test_lens_plan.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(lens_parity_bin),
        ])
        run([str(lens_parity_bin)])

        # 1b. Sanitized P0/P1-A span attribution, bitset batch_chunk parity, and lens cursor parity.
        batch_spans_bin = scratch / "test_batch_spans"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}",
            str(ROOT / "tests/test_batch_spans.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(batch_spans_bin),
        ])
        run([str(batch_spans_bin), str(REGULAR)])

        # 1b. Sanitized GPU-free normative material reference and frozen corpus parity tests.
        mat_ref_bin = scratch / "test_material_ref"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/material_ref'}", f"-I{ROOT / 'tests/corpus'}",
            str(ROOT / "tests/test_material_ref.c"),
            str(OUT / "sanitized/libumber_material_ref.a"),
            "-lm",
            "-o", str(mat_ref_bin),
        ])
        run([str(mat_ref_bin), str(ROOT / "tests/corpus")])

        # 1c. Sanitized CPU rasterizer extension tests (shapes, dynamic images, text optics, text geometry).
        cpu_bin = scratch / "test_cpu"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/cpu'}",
            str(ROOT / "tests/test_cpu.c"),
            str(OUT / "sanitized/libumber_cpu.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(cpu_bin),
        ])
        run([str(cpu_bin), str(REGULAR), str(BOLD), str(FALLBACK)])

        # 1d. Sanitized CPU glass tests (golden corpus, scalar material_ref, damage parity, caching).
        cpu_glass_bin = scratch / "test_cpu_glass"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/cpu'}",
            f"-I{ROOT / 'extensions/material_ref'}", f"-I{ROOT / 'tests/corpus'}",
            str(ROOT / "tests/test_cpu_glass.c"),
            str(OUT / "sanitized/libumber_cpu.a"),
            str(OUT / "sanitized/libumber_material_ref.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(cpu_glass_bin),
        ])
        run([str(cpu_glass_bin), str(ROOT / "tests/corpus"), str(REGULAR)])

        # 2. Vulkan rendering, lifecycle, pipeline cache, interposer, and example.
        vk_env = dict(os.environ)
        icd = find_lavapipe_icd(vk_env)
        if icd is None:
            raise SystemExit("Vulkan compatibility tests require lavapipe")
        manifest, driver = icd
        vk_env.pop("VK_ADD_DRIVER_FILES", None)
        vk_env.update(VK_DRIVER_FILES=str(manifest), VK_ICD_FILENAMES=str(manifest))
        vk_env["ASAN_OPTIONS"] = f"{vk_env.get('ASAN_OPTIONS', '')}:detect_leaks=1"

        # 2a. CPU glass vs Vulkan parity (on lavapipe).
        cpu_glass_vk_bin = scratch / "test_cpu_glass_vk"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/cpu'}",
            f"-I{ROOT / 'extensions/material_ref'}", f"-I{ROOT / 'tests/corpus'}",
            str(ROOT / "tests/test_cpu_glass.c"),
            str(OUT / "libumber_cpu.a"),
            str(OUT / "libumber_material_ref.a"),
            str(OUT / "libumber.a"),
            *libs,
            "-o", str(cpu_glass_vk_bin),
        ])
        vulkan_phase("CPU glass vs Vulkan parity",
                     [str(cpu_glass_vk_bin), str(ROOT / "tests/corpus"), str(REGULAR), "--vulkan"],
                     vk_env, 60)

        vk_bin = scratch / "test_vulkan"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", f"-I{ROOT / 'extensions/inspector'}",
            f"-I{ROOT / 'extensions/material_ref'}",
            "-rdynamic", str(ROOT / "tests/test_vulkan.c"), str(ROOT / "tests/vk_profile.c"),
            str(OUT / "sanitized/libumber_inspector.a"),
            str(OUT / "sanitized/libumber_material_ref.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(vk_bin),
        ])
        cache_dir = scratch / "pipeline-cache"
        cache_dir.mkdir()
        vulkan_phase("Vulkan offscreen pixel parity", [str(vk_bin), str(REGULAR), str(cache_dir), driver],
                     vk_env, 180, capture_validation=True)

        snap_bin = scratch / "test_snapping"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            *vk_cflags, f"-I{ROOT / 'include'}",
            str(ROOT / "tests/test_snapping.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(snap_bin),
        ])
        vulkan_phase("Snapping unit and Vulkan GPU conformance", [str(snap_bin), driver], vk_env, 60,
                     capture_validation=True)

        studio_scratch = scratch / "studio-scratch"
        studio_scratch.mkdir()
        studio_inc = [
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/inspector'}",
            f"-I{ROOT / 'extensions/autopsy'}", f"-I{ROOT / 'extensions/studio'}",
        ]
        studio_flags = [
            CC, "-std=c11", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            *vk_cflags, *studio_inc, str(ROOT / "tests/test_studio.c"),
        ]
        studio_opt = scratch / "test_studio_opt"
        run([
            *studio_flags, "-O2",
            str(OUT / "libumber_studio.a"), str(OUT / "libumber_inspector.a"),
            str(OUT / "libumber_autopsy.a"), str(OUT / "libumber.a"),
            *libs, "-o", str(studio_opt),
        ])
        vulkan_phase("Studio extension unit and Vulkan tests (opt)",
                     [str(studio_opt), str(REGULAR), str(studio_scratch), driver], vk_env, 60, capture_validation=True)

        studio_san = scratch / "test_studio_sanitized"
        run([
            *studio_flags, "-O0",
            str(OUT / "sanitized/libumber_studio.a"), str(OUT / "sanitized/libumber_inspector.a"),
            str(OUT / "sanitized/libumber_autopsy.a"), str(OUT / "sanitized/libumber.a"),
            *san_libs, "-o", str(studio_san),
        ])
        vulkan_phase("Studio extension unit and Vulkan tests (sanitized)",
                     [str(studio_san), str(REGULAR), str(studio_scratch), driver], vk_env, 60, capture_validation=True)

        gate_bin = scratch / "test_gate"
        run([
            CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
            "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'extensions/material_ref'}", f"-I{ROOT / 'extensions/gate'}",
            str(ROOT / "tests/test_gate.c"),
            str(OUT / "sanitized/libumber_gate.a"),
            str(OUT / "sanitized/libumber_material_ref.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(gate_bin),
        ])
        vulkan_phase("Gate extension quality, lens charge, governor, and Vulkan tests (sanitized)",
                     [str(gate_bin), driver], vk_env, 60, capture_validation=True)

        if subprocess.run(["pkg-config", "--exists", "sdl3"]).returncode == 0:
            sdl_cflags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "sdl3"], text=True))
            sdl_libs = shlex.split(subprocess.check_output(["pkg-config", "--libs", "sdl3"], text=True))
            sdl_src = scratch / "test_studio_sdl_header.c"
            sdl_obj = scratch / "test_studio_sdl_header.o"
            sdl_src.write_text(
                '#include "studio_sdl.h"\n'
                'int umber_studio_sdl_smoke(umber_studio_sdl_popout *p, umber_studio_ctx *s) {\n'
                '    return umber_studio_sdl_popout_hidden(p) + umber_studio_active(s);\n'
                '}\n'
            )
            run([
                CC, "-std=c11", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
                "-Wvla", "-Wno-unused-parameter", "-Werror",
                *studio_inc, *sdl_cflags, "-c", str(sdl_src), "-o", str(sdl_obj),
            ])
            sdl_bin = scratch / "test_studio_sdl"
            run([
                CC, "-std=c11", "-O0", "-g", "-Wall", "-Wextra", "-Wshadow", "-Wstrict-prototypes",
                "-Wmissing-prototypes", "-Wvla", "-Wno-unused-parameter", "-Werror",
                *studio_inc, *sdl_cflags, str(ROOT / "tests/test_studio_sdl.c"),
                str(OUT / "sanitized/libumber_studio.a"), str(OUT / "sanitized/libumber_inspector.a"),
                str(OUT / "sanitized/libumber_autopsy.a"), str(OUT / "sanitized/libumber.a"),
                *sdl_libs, *san_libs, "-o", str(sdl_bin),
            ])
            sdl_env = dict(os.environ, SDL_VIDEO_DRIVER="offscreen", SDL_VIDEODRIVER="offscreen")
            run([str(sdl_bin)], env=sdl_env)
            print("studio_sdl_header OK")

        cxx = shutil.which("clang++" if "clang" in CC else "g++") or shutil.which("c++")
        if cxx is not None:
            cxx_inc = scratch / "cxx_inc"
            (cxx_inc / "umber").mkdir(parents=True)
            for hdr_name, src_hdr in (
                ("material_ref.h", ROOT / "extensions/material_ref/material_ref.h"),
                ("gate.h", ROOT / "extensions/gate/gate.h"),
                ("cpu.h", ROOT / "extensions/cpu/cpu.h"),
            ):
                (cxx_inc / "umber" / hdr_name).symlink_to(src_hdr)
            cxx_src = scratch / "test_cpp26_snap.cc"
            cxx_bin = scratch / "test_cpp26_snap"
            cxx_src.write_text(
                '#include <umber.h>\n'
                '#include <umber/gate.h>\n'
                '#include <umber/cpu.h>\n'
                '#include <cassert>\n'
                '#include <cstdint>\n'
                'int main() {\n'
                '    assert(umber_snap_edge(85.5f, 1.0f) == 85.0f);\n'
                '    assert(umber_snap_text_scale(1001.0f / 801.0f, 801.0f, 0.0f) == 1.25f);\n'
                '    assert(umber_target_wait_presents(nullptr, 1, 0) == 1);\n'
                '    umber_target_set_stale_check(nullptr, nullptr, nullptr);\n'
                '    umber_backend_info binfo{};\n'
                '    assert(umber_backend_query_info(nullptr, &binfo) == 0);\n'
                '    assert(umber_query_backend_info(nullptr, &binfo) == 0);\n'
                '    umber_record poll_rec{};\n'
                '    assert(umber_poll_record(nullptr, &poll_rec) == UMBER_POLL_ERROR);\n'
                '    static_assert(UMBER_RECORD_OUT_OF_DATE == 128);\n'
                '    umber_rect r = umber_snap_rect(10.5f, 0.5f, 75.0f, 10.0f, 1.0f, 1.0f);\n'
                '    assert(r.x == 10.0f && r.y == 0.0f && r.w == 75.0f && r.h == 10.0f);\n'
                '    int32_t clip[4] = {};\n'
                '    umber_snap_clip(10.5f, 0.5f, 75.0f, 10.0f, 1.0f, 1.0f, clip);\n'
                '    assert(clip[0] == 10 && clip[1] == 0 && clip[2] == 75 && clip[3] == 10);\n'
                '    float px = 0.0f, py = 0.0f;\n'
                '    umber_logical_to_pixel(10.0f, 20.0f, 1.5f, 2.0f, &px, &py);\n'
                '    assert(px == 15.0f && py == 40.0f);\n'
                '    assert(umber_rect_contains_pixel(r, 10.0f, 0.0f) == 1);\n'
                '    assert(umber_rect_contains_pixel(r, 85.0f, 0.0f) == 0);\n'
                '    umber_text_optics def = umber_text_optics_default();\n'
                '    assert(def.gamma >= 1.0f && def.gamma <= 3.0f && def.contrast >= 0.0f && def.contrast <= 1.0f);\n'
                '    umber_text_optics cur = umber_text_optics_get(nullptr);\n'
                '    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);\n'
                '    umber_ref_material mat = umber_ref_default_material();\n'
                '    umber_gate_layout gl = umber_gate_layout_for(&mat, 8.0f, 0.0f, 0.0f);\n'
                '    assert(gl.w == 96 && gl.h == 48);\n'
                '    umber_gate_result gres = umber_gate_judge(0.1, 0.5, 0.5);\n'
                '    assert(gres.pass);\n'
                '    umber_gate_governor gov{};\n'
                '    umber_gate_governor_init(&gov, nullptr);\n'
                '    assert(umber_gate_governor_observe(&gov, 400000u, 1u) == UMBER_GLASS_FULL);\n'
                '    umber_frame empty{};\n'
                '    umber_lens_estimate_input li{};\n'
                '    li.w = 64.0f; li.h = 64.0f; li.lens.deviation = 4.0f; li.lens.opacity = 1.0f;\n'
                '    umber_lens_estimate le = umber_estimate_lens(&li);\n'
                '    assert(le.outcome == UMBER_LENS_GLASS && le.bytes > 0u);\n'
                '    umber_frame_lens_summary fsum = umber_estimate_frame_lenses(&empty, UMBER_GLASS_FULL, 0u, 0u, nullptr, 0u, nullptr);\n'
                '    assert(fsum.candidate_count == 0u && UMBER_LENS_BUDGET_BYTES == (UINT64_C(128) << 20));\n'
                '    assert(!umber_text_continuous(nullptr));\n'
                '    assert(umber_image_was_lost(nullptr, 1u) == 0);\n'
                '    assert(umber_image_ex(nullptr, 1u, 1, 1, nullptr, UMBER_IMAGE_OPAQUE | UMBER_IMAGE_VOLATILE) == 0);\n'
                '    assert(umber_image_subrect(nullptr, 1u, 0, 0, 1, 1, nullptr, UMBER_IMAGE_TRANSPARENT) == 0);\n'
                '    assert(umber_image_take(nullptr, 1u, 1, 1, nullptr, nullptr, nullptr, 0u) == 0);\n'
                '    umber_gate_lens_summary lsum{};\n'
                '    assert(umber_gate_lens_charge_frame(&empty, 320, 240, UMBER_GLASS_FULL, 0u, 0u, &lsum));\n'
                '    assert(lsum.candidate_count == 0u);\n'
                '    char why[64] = {};\n'
                '    umber_cpu *cpu = umber_cpu_open(nullptr, 0, why, sizeof why);\n'
                '    assert(cpu != nullptr);\n'
                '    umber_text_optics copt = umber_cpu_text_optics_get(cpu);\n'
                '    assert(copt.gamma == def.gamma && copt.contrast == def.contrast);\n'
                '    umber_cpu_set_text_optics(cpu, {1.8f, 0.4f});\n'
                '    assert(!umber_cpu_set_image_subrect(cpu, 1u, 0, 0, 1, 1, nullptr, 0u));\n'
                '    umber_cpu_close(cpu);\n'
                '    return 0;\n'
                '}\n'
            )
            run([
                cxx, "-std=c++26", "-O2", "-Wall", "-Wextra", "-Werror",
                f"-I{ROOT / 'include'}", f"-I{cxx_inc}", str(cxx_src),
                str(OUT / "libumber_gate.a"), str(OUT / "libumber_material_ref.a"),
                str(OUT / "libumber_cpu.a"), str(OUT / "libumber.a"),
                *libs, "-o", str(cxx_bin),
            ])
            run([str(cxx_bin)])
            print("test_cpp26_snap OK")

        check_wayland_overlay(scratch, icd, vk_cflags, libs, san_libs)

        fs_wraps = [
            "-DUMBER_TEST_WRAP_FS",
            "-Wl,--wrap=open",
            "-Wl,--wrap=openat",
            "-Wl,--wrap=write",
            "-Wl,--wrap=flock",
            "-Wl,--wrap=unlink",
            "-Wl,--wrap=unlinkat",
        ]

        interpose_bin = scratch / "test_interpose"
        run([
            CC, "-std=c11", "-O0", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *fs_wraps,
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests'}",
            str(ROOT / "tests/test_interpose.c"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(interpose_bin),
        ])
        run([str(interpose_bin), str(REGULAR), driver], env=vk_env)
        run([str(interpose_bin), "--validation-registration", driver], env=vk_env)

        interpose_oom_bin = scratch / "test_interpose_oom"
        run([
            CC, "-std=c11", "-O0", "-g", "-rdynamic", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            "-DUMBER_TEST_WRAP_MALLOC", "-Wl,--wrap=malloc", "-Wl,--wrap=calloc",
            *fs_wraps,
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'tests'}",
            str(ROOT / "tests/test_interpose.c"),
            str(OUT / "libumber.a"),
            *libs,
            "-o", str(interpose_oom_bin),
        ])
        run([str(interpose_oom_bin), "--cache-oom", driver], env=vk_env)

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

        # 3. Autopsy extension (sanitized) and standalone CLI tool checks.
        autopsy_bin = scratch / "test_autopsy"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", f"-I{ROOT / 'extensions/autopsy'}",
            str(ROOT / "tests/test_autopsy.c"),
            str(OUT / "sanitized/libumber_autopsy.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(autopsy_bin),
        ])
        autopsy_dir = scratch / "autopsy-scratch"
        autopsy_dir.mkdir()
        vulkan_phase("Autopsy capture, compat profiles and ablation",
                     [str(autopsy_bin), str(REGULAR), str(autopsy_dir), driver],
                     vk_env, 180, capture_validation=True)

        vp_bin = scratch / "test_viewport_overdraw"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", f"-I{ROOT / 'extensions/autopsy'}",
            str(ROOT / "tests/test_viewport_overdraw.c"),
            str(OUT / "sanitized/libumber_autopsy.a"),
            str(OUT / "sanitized/libumber.a"),
            *san_libs,
            "-o", str(vp_bin),
        ])
        run([str(vp_bin)], env=vk_env)

        autopsy_oom_bin = scratch / "test_autopsy_oom"
        run([
            CC, "-std=c11", "-O2", "-g", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror",
            *vk_cflags,
            "-DUMBER_TEST_WRAP_CALLOC",
            f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", f"-I{ROOT / 'extensions/autopsy'}",
            str(ROOT / "tests/test_autopsy.c"),
            str(OUT / "libumber_autopsy.a"),
            str(OUT / "libumber.a"),
            "-Wl,--wrap=calloc", "-Wl,--wrap=realloc",
            *libs,
            "-o", str(autopsy_oom_bin),
        ])
        run([str(autopsy_oom_bin), "--test-overflow-oom"])

        cli = OUT / "umber-autopsy"
        # Invalid --width must exit 2 without treating its value as a positional output path.
        bad_dir = autopsy_dir / "bad-cli"
        bad_dir.mkdir()
        bad_res = subprocess.run([str(cli), "synth", "--width", "12"], cwd=str(bad_dir),
                                 capture_output=True, text=True)
        if bad_res.returncode != 2 or (bad_dir / "12").exists():
            raise SystemExit(f"synth --width 12 returned {bad_res.returncode}, exists={(bad_dir / '12').exists()}")

        synth_cap = autopsy_dir / "synth.umbf"
        run([str(cli), "synth", str(synth_cap), "--width", "240", "--height", "160", "--font", str(REGULAR)])
        tiny_cap = autopsy_dir / "tiny64.umbf"
        run([str(cli), "synth", str(tiny_cap), "--width", "64", "--height", "64", "--font", str(REGULAR)])
        run([
            str(cli), "run", "--cpu", "--rounds", "1", "--warmup", "0",
            "--no-elements", "--no-primitives", str(tiny_cap),
        ], env=vk_env)

        # Strict per-subcommand flags and --compat-flags without 'custom' must exit 2.
        invalid_cli_cases = [
            [str(cli), "compare", "--profiles", "vk13,vk11", "--compat-flags", "0x5", str(synth_cap)],
            [str(cli), "run", "--profiles", "vk11", str(synth_cap)],
            [str(cli), "run", "--glasses", "full,fallback", str(synth_cap)],
            [str(cli), "run", "--optimizers", "all,no-batch", str(synth_cap)],
            [str(cli), "compare", "--profile", "vk11", str(synth_cap)],
            [str(cli), "compare", "--glass", "fallback", str(synth_cap)],
            [str(cli), "compare", "--optimizers", "all,no-batch", "--no-batch", str(synth_cap)],
            [str(cli), "compare", "--optimizers", "bogus", str(synth_cap)],
        ]
        for bad_cmd in invalid_cli_cases:
            bad_cmp = subprocess.run(bad_cmd, capture_output=True, text=True)
            if bad_cmp.returncode != 2:
                raise SystemExit(f"{bad_cmd} returned {bad_cmp.returncode}, expected 2")

        vk13_json = autopsy_dir / "vk13.json"
        vk11_json = autopsy_dir / "vk11.json"
        cmp_json = autopsy_dir / "compare.json"
        custom_cmp_json = autopsy_dir / "compare-custom.json"
        diff_json = autopsy_dir / "diff.json"
        run([
            str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
            "--profile", "vk13", "--rounds", "3", "--warmup", "1",
            "--top-elements", "4", "--json", str(vk13_json), str(synth_cap),
        ], env=vk_env)
        run([
            str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
            "--profile", "vk11", "--rounds", "3", "--warmup", "1",
            "--top-elements", "4", "--json", str(vk11_json), str(synth_cap),
        ], env=vk_env)
        run([
            str(cli), "compare", "--cpu", "--cpu-lenses", "--validation",
            "--profiles", "vk13,vk11", "--rounds", "3", "--warmup", "1",
            "--no-elements", "--json", str(cmp_json), str(synth_cap),
        ], env=vk_env)
        run([
            str(cli), "compare", "--cpu", "--cpu-lenses", "--validation",
            "--profiles", "vk13,custom", "--compat-flags", "0x5", "--rounds", "2", "--warmup", "1",
            "--no-elements", "--no-primitives", "--json", str(custom_cmp_json), str(synth_cap),
        ], env=vk_env)
        run([str(cli), "diff", str(vk13_json), str(vk11_json), "--json", str(diff_json)])

        # A failed JSON write must never unlink a caller-owned path or symlink.
        if Path("/dev/full").exists():
            full_link = autopsy_dir / "keep-symlink.json"
            full_link.symlink_to("/dev/full")
            fail_wr = subprocess.run([str(cli), "diff", str(vk13_json), str(vk11_json), "--json", str(full_link)],
                                     capture_output=True, text=True)
            if fail_wr.returncode == 0 or not full_link.is_symlink():
                raise SystemExit(
                    f"failed JSON write broke symlink invariant: rc={fail_wr.returncode}, symlink={full_link.is_symlink()}"
                )

        d13 = json.loads(vk13_json.read_text())
        d11 = json.loads(vk11_json.read_text())
        dcmp = json.loads(cmp_json.read_text())
        dcust = json.loads(custom_cmp_json.read_text())
        ddiff = json.loads(diff_json.read_text())
        assert d13["format"] == "umber-autopsy/2" and d13["gpu_available"] is True and d13["gpu_samples"] == 3
        assert "rendering=dynamic" in d13["backend"] and "textures=bindless" in d13["backend"]
        assert d13["full"]["passes"]["lens-down"]["p50_ns"] > 0 and len(d13["elements"]) == 4
        assert d11["format"] == "umber-autopsy/2" and d11["gpu_available"] is True
        assert "rendering=renderpass" in d11["backend"] and "textures=paged" in d11["backend"]
        assert "sync=legacy" in d11["backend"] and "lens_descriptors=sets" in d11["backend"]
        assert dcmp["format"] == "umber-autopsy-compare/2" and len(dcmp["runs"]) == 2 and len(dcmp["diffs"]) == 1
        assert dcust["format"] == "umber-autopsy-compare/2" and dcust["runs"][1]["profile"] == "custom/full"
        assert "rendering=renderpass" in dcust["runs"][1]["backend"]
        assert "textures=paged" in dcust["runs"][1]["backend"]
        assert "sync=sync2" in dcust["runs"][1]["backend"]
        assert ddiff["format"] == "umber-autopsy-diff/2" and ddiff["gpu_available"] is True
        assert ddiff["base_gpu_available"] is True and ddiff["candidate_gpu_available"] is True
        assert ddiff["full_gpu"]["comparable"] is True and isinstance(ddiff["counts_delta"]["draws"], int)
        assert all("in_base" in p and "in_candidate" in p and "comparable" in p for p in ddiff["primitives"])

        # Native CLI lens ablation attribution: fallback witness, active glass control, multi-frame scope, and diff.
        tiny_multi_cap = autopsy_dir / "tiny64-multi.umbf"
        run([str(cli), "synth", str(tiny_multi_cap), "--width", "64", "--height", "64", "--frames", "2",
             "--font", str(REGULAR)])
        lens_reports: dict[str, dict] = {}
        lens_cases = [
            ("fallback", tiny_cap, "fallback", 1, True),
            ("active", tiny_cap, "full", 1, False),
            ("multi-fallback", tiny_multi_cap, "fallback", 2, False),
        ]
        for label, cap_path, glass, exp_frames, exp_fallback_only in lens_cases:
            out_json = autopsy_dir / f"lens-{label}.json"
            res = subprocess.run([
                str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
                "--profile", "vk13", "--glass", glass, "--rounds", "2", "--warmup", "0",
                "--no-elements", "--gpu-clock-path", "/dev/null", "--json", str(out_json), str(cap_path),
            ], env=vk_env, capture_output=True, text=True, timeout=30)
            assert res.returncode == 0, f"lens CLI {label} failed: {res.stderr}"
            assert not re.search(r"umber: validation (?:error|warning):", res.stderr), f"{label}: {res.stderr}"
            rep = json.loads(out_json.read_text())
            lens_reports[label] = rep
            assert rep["format"] == "umber-autopsy/2" and rep["gpu_available"] is True
            assert rep["frame_count"] == exp_frames and rep["glass"] == glass
            counts = rep["full"]["counts"]
            lrows = [p for p in rep["primitives"] if p["kind"] == "lens"]
            assert len(lrows) == 1, f"{label}: expected 1 lens row, got {len(lrows)}"
            lp = lrows[0]
            if glass == "fallback":
                assert counts["lenses"] == 0 and counts["lens_fallbacks"] > 0 and lp["pass_breaks_delta"] == 0
                assert all(lp["pass_delta_gpu_ns"][k] == 0 for k in ("lens-down", "lens-blur-x", "lens-blur-y"))
            else:
                assert counts["lenses"] > 0 and counts["lens_fallbacks"] == 0 and lp["pass_breaks_delta"] > 0
                assert any(lp["pass_delta_gpu_ns"][k] > 0 for k in ("lens-down", "lens-blur-x", "lens-blur-y"))
            txt = res.stdout.lower()
            assert "break+comp" not in txt and "tile store/load" not in txt, f"{label}: stale breakdown prose"
            assert not re.search(r"total lens\s+-?[\d.]+ us", txt), f"{label}: stale total lens label"
            assert "lens leave-one-out ablation" in txt and "break/composite attribution unavailable" in txt
            assert "sum of 3 paired medians" in txt
            assert ("fallback-only" in txt) == exp_fallback_only, f"{label}: fallback-only mismatch"
            assert ("rounded per-frame:" in txt) == (exp_frames > 1), f"{label}: frame-scope mismatch"
            m_blur = re.search(r"lens pass deltas\s+(-?[\d.]+) us", txt)
            m_main = re.search(r"main pass delta\s+(-?[\d.]+) us", txt)
            m_tot = re.search(r"total ablation delta\s+(-?[\d.]+) us", txt)
            assert m_blur and m_main and m_tot, f"{label}: missing expected lens breakdown lines"
            blur_sum_ns = sum(lp["pass_delta_gpu_ns"][k] for k in ("lens-down", "lens-blur-x", "lens-blur-y"))
            assert abs(float(m_blur[1]) - blur_sum_ns / 1000.0) <= 0.051, f"{label}: blur sum mismatch"
            assert abs(float(m_main[1]) - lp["pass_delta_gpu_ns"]["main"] / 1000.0) <= 0.051, f"{label}: main mismatch"
            assert abs(float(m_tot[1]) - lp["delta_gpu_ns"] / 1000.0) <= 0.051, f"{label}: total mismatch"

        no_lens_json = autopsy_dir / "lens-filtered.json"
        res_nl = subprocess.run([
            str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
            "--profile", "vk13", "--glass", "full", "--rounds", "2", "--warmup", "0",
            "--without", "prim=lens", "--no-elements", "--gpu-clock-path", "/dev/null",
            "--json", str(no_lens_json), str(tiny_cap),
        ], env=vk_env, capture_output=True, text=True, timeout=30)
        assert res_nl.returncode == 0, f"lens-filtered failed: {res_nl.stderr}"
        assert not re.search(r"umber: validation (?:error|warning):", res_nl.stderr)
        assert not any(p["kind"] == "lens" for p in json.loads(no_lens_json.read_text())["primitives"])
        assert not re.search(r"(break\+comp|main pass delta|total ablation delta)", res_nl.stdout, re.I)

        lens_diff_json = autopsy_dir / "lens-active-vs-fallback-diff.json"
        run([str(cli), "diff", str(autopsy_dir / "lens-active.json"), str(autopsy_dir / "lens-fallback.json"),
             "--json", str(lens_diff_json)])
        dlens = json.loads(lens_diff_json.read_text())
        assert dlens["format"] == "umber-autopsy-diff/2" and dlens["gpu_available"] is True
        assert dlens["counts_delta"]["pass_breaks"] < 0
        dlrow = [p for p in dlens["primitives"] if p["kind"] == "lens"]
        assert len(dlrow) == 1 and dlrow[0]["in_base"] is True and dlrow[0]["in_candidate"] is True
        assert dlrow[0]["gpu"]["comparable"] is True
        base_l = [p for p in lens_reports["active"]["primitives"] if p["kind"] == "lens"][0]
        cand_l = [p for p in lens_reports["fallback"]["primitives"] if p["kind"] == "lens"][0]
        assert abs(dlrow[0]["gpu"]["delta_ns"] - (cand_l["delta_gpu_ns"] - base_l["delta_gpu_ns"])) <= 0.002

        check_autopsy_compare_owners(scratch, autopsy_dir, synth_cap, vk_env, vk_cflags, libs)

        # Optimizer ablation CLI flags: per-flag run + interleaved compare with pixel verification.
        mat_cap = autopsy_dir / "synth-mat.umbf"
        run([str(cli), "synth", str(mat_cap), "--width", "200", "--height", "140",
             "--font", str(REGULAR), "--with-materials"])
        for flag, expected_mask in (
            ("--no-batch", 1),
            ("--no-occlusion", 2),
            ("--no-coalesce", 4),
            ("--no-material-compact", 8),
        ):
            opt_json = autopsy_dir / f"opt-{expected_mask}.json"
            res_opt = subprocess.run([
                str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
                flag, "--rounds", "2", "--warmup", "0", "--no-elements", "--no-primitives",
                "--json", str(opt_json), str(mat_cap),
            ], env=vk_env, capture_output=True, text=True, timeout=30)
            assert res_opt.returncode == 0, f"optimizer CLI {flag} failed: {res_opt.stderr}"
            assert not re.search(r"umber: validation (?:error|warning):", res_opt.stderr), f"{flag}: {res_opt.stderr}"
            dopt = json.loads(opt_json.read_text())
            assert dopt["optimizer_disable"] == expected_mask and dopt["optimizer_pixels_verified"] is True
            assert dopt["full"]["cpu_spans"]["batch"]["p50_ns"] > 0

        opt_cmp_json = autopsy_dir / "opt-compare.json"
        res_ocmp = subprocess.run([
            str(cli), "compare", "--cpu", "--cpu-lenses", "--validation",
            "--optimizers", "all,no-batch,no-occlusion,no-coalesce,no-material-compact",
            "--rounds", "2", "--warmup", "0", "--no-elements", "--no-primitives",
            "--json", str(opt_cmp_json), str(mat_cap),
        ], env=vk_env, capture_output=True, text=True, timeout=60)
        assert res_ocmp.returncode == 0, f"optimizer compare CLI failed: {res_ocmp.stderr}"
        assert not re.search(r"umber: validation (?:error|warning):", res_ocmp.stderr), res_ocmp.stderr
        docmp = json.loads(opt_cmp_json.read_text())
        assert docmp["format"] == "umber-autopsy-compare/2"
        assert len(docmp["runs"]) == 5 and len(docmp["diffs"]) == 4
        assert docmp["runs"][0]["optimizer_disable"] == 0 and docmp["runs"][0]["optimizer_pixels_verified"] is False
        assert [r["optimizer_disable"] for r in docmp["runs"][1:]] == [1, 2, 4, 8]
        assert all(r["optimizer_pixels_verified"] is True for r in docmp["runs"][1:])

        # UMBF v4 screen-space reflection capture: standalone CLI run + vk13/vk11 compare.
        v4_cap = autopsy_dir / "v4_screen_space.umbf"
        assert v4_cap.is_file(), f"missing UMBF v4 fixture {v4_cap}"
        v4_run_json = autopsy_dir / "v4-run.json"
        res_v4 = subprocess.run([
            str(cli), "run", "--cpu", "--cpu-lenses", "--validation",
            "--rounds", "2", "--warmup", "0", "--no-elements",
            "--json", str(v4_run_json), str(v4_cap),
        ], env=vk_env, capture_output=True, text=True, timeout=30)
        assert res_v4.returncode == 0, f"v4 CLI run failed: {res_v4.stderr}"
        assert not re.search(r"umber: validation (?:error|warning):", res_v4.stderr), res_v4.stderr
        dv4 = json.loads(v4_run_json.read_text())
        assert dv4["format"] == "umber-autopsy/2" and dv4["gpu_available"] is True
        v4_counts = dv4["full"]["counts"]
        assert v4_counts["lenses"] == 3 and v4_counts["lens_fallbacks"] == 0 and v4_counts["pass_breaks"] == 0

        v4_cmp_json = autopsy_dir / "v4-compare.json"
        res_v4_cmp = subprocess.run([
            str(cli), "compare", "--cpu", "--cpu-lenses", "--validation",
            "--profiles", "vk13,vk11", "--rounds", "2", "--warmup", "0",
            "--no-elements", "--no-primitives",
            "--json", str(v4_cmp_json), str(v4_cap),
        ], env=vk_env, capture_output=True, text=True, timeout=60)
        assert res_v4_cmp.returncode == 0, f"v4 CLI compare failed: {res_v4_cmp.stderr}"
        assert not re.search(r"umber: validation (?:error|warning):", res_v4_cmp.stderr), res_v4_cmp.stderr
        dv4_cmp = json.loads(v4_cmp_json.read_text())
        assert dv4_cmp["format"] == "umber-autopsy-compare/2" and len(dv4_cmp["runs"]) == 2
        for r in dv4_cmp["runs"]:
            rc = r["full"]["counts"]
            assert rc["lenses"] == 3 and rc["lens_fallbacks"] == 0 and rc["pass_breaks"] == 0, r["profile"]
        print("umber-autopsy CLI OK")

    print("ALL TESTS OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
