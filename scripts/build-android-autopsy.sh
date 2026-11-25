#!/usr/bin/env bash
# Cross-compiles the standalone umber-autopsy binary for Android arm64-v8a.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

usage() {
    cat <<'EOF'
Usage:
  ANDROID_NDK_HOME=/path/to/ndk \
  FREETYPE_INCLUDE=/path/to/freetype/include \
  FREETYPE_LIB=/path/to/libfreetype.a \
  HARFBUZZ_INCLUDE=/path/to/harfbuzz/src \
  HARFBUZZ_LIB=/path/to/libharfbuzz.a \
  [EXTRA_LIBS="/path/to/libpng16.a -lz"] \
  [ANDROID_API=29] \
  [OUT=build/android-arm64-v8a] \
  scripts/build-android-autopsy.sh

Environment variables:
  ANDROID_NDK_HOME   Path to Android NDK root (falls back to ANDROID_NDK_ROOT).
  ANDROID_API        Android API level (default: 29).
  FREETYPE_INCLUDE   Directory containing ft2build.h (space-separated dirs allowed via FREETYPE_CFLAGS).
  FREETYPE_CFLAGS    Optional extra compiler flags for FreeType (default: -I$FREETYPE_INCLUDE).
  FREETYPE_LIB       Path to arm64-v8a static libfreetype.a.
  HARFBUZZ_INCLUDE   Directory containing hb.h.
  HARFBUZZ_CFLAGS    Optional extra compiler flags for HarfBuzz (default: -I$HARFBUZZ_INCLUDE).
  HARFBUZZ_LIB       Path to arm64-v8a static libharfbuzz.a.
  EXTRA_LIBS         Optional extra libraries required by FreeType/HarfBuzz (e.g. libpng16.a -lz).
  OUT                Output directory for object files and umber-autopsy binary
                     (default: build/android-arm64-v8a).
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
API="${ANDROID_API:-29}"
OUT="${OUT:-$ROOT/build/android-arm64-v8a}"

if [[ -z "$NDK" ]]; then
    echo "error: ANDROID_NDK_HOME (or ANDROID_NDK_ROOT) must be set" >&2
    usage >&2
    exit 2
fi

HOST_TAG=""
for candidate in linux-x86_64 darwin-arm64 darwin-x86_64; do
    if [[ -d "$NDK/toolchains/llvm/prebuilt/$candidate/bin" ]]; then
        HOST_TAG="$candidate"
        break
    fi
done
if [[ -z "$HOST_TAG" ]]; then
    echo "error: could not locate LLVM prebuilt toolchain under $NDK" >&2
    exit 1
fi

BIN_DIR="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin"
CC="$BIN_DIR/aarch64-linux-android${API}-clang"
CXX="$BIN_DIR/aarch64-linux-android${API}-clang++"
AR="$BIN_DIR/llvm-ar"

for tool in "$CC" "$CXX" "$AR"; do
    if [[ ! -x "$tool" ]]; then
        echo "error: missing NDK tool: $tool" >&2
        exit 1
    fi
done

if [[ -z "${FREETYPE_CFLAGS:-}" ]]; then
    if [[ -z "${FREETYPE_INCLUDE:-}" ]]; then
        echo "error: FREETYPE_INCLUDE (or FREETYPE_CFLAGS) must be set" >&2
        usage >&2
        exit 2
    fi
    FREETYPE_CFLAGS="-I$FREETYPE_INCLUDE"
fi

if [[ -z "${HARFBUZZ_CFLAGS:-}" ]]; then
    if [[ -z "${HARFBUZZ_INCLUDE:-}" ]]; then
        echo "error: HARFBUZZ_INCLUDE (or HARFBUZZ_CFLAGS) must be set" >&2
        usage >&2
        exit 2
    fi
    HARFBUZZ_CFLAGS="-I$HARFBUZZ_INCLUDE"
fi

for libvar in FREETYPE_LIB HARFBUZZ_LIB; do
    libpath="${!libvar:-}"
    if [[ -z "$libpath" || ! -f "$libpath" ]]; then
        echo "error: $libvar must point to an existing arm64-v8a static library (got '${libpath}')" >&2
        usage >&2
        exit 2
    fi
done

mkdir -p "$OUT"

STRICT_FLAGS=(
    -std=c11 -O2 -g
    -Wall -Wextra -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wvla
    -Wcomma -Wenum-float-conversion
    -Wno-unused-parameter -Wno-missing-field-initializers -Werror
)
# shellcheck disable=SC2206
FT_ARR=($FREETYPE_CFLAGS)
# shellcheck disable=SC2206
HB_ARR=($HARFBUZZ_CFLAGS)
# shellcheck disable=SC2206
EXTRA_ARR=(${EXTRA_LIBS:-})

INC_FLAGS=(
    "-I$ROOT/include"
    "-I$ROOT/src"
    "-I$ROOT/extensions/autopsy"
    "${FT_ARR[@]}"
    "${HB_ARR[@]}"
)

compile_obj() {
    local src="$1"
    local obj="$2"
    "$CC" "${STRICT_FLAGS[@]}" "${INC_FLAGS[@]}" -c "$src" -o "$obj"
}

compile_obj "$ROOT/src/core.c" "$OUT/core.o"
compile_obj "$ROOT/src/text.c" "$OUT/text.o"
compile_obj "$ROOT/src/vulkan.c" "$OUT/vulkan.o"
compile_obj "$ROOT/extensions/autopsy/autopsy.c" "$OUT/autopsy.o"
compile_obj "$ROOT/tools/umber-autopsy.c" "$OUT/umber-autopsy.o"

"$AR" rcs "$OUT/libumber.a" "$OUT/core.o" "$OUT/text.o" "$OUT/vulkan.o"
"$AR" rcs "$OUT/libumber_autopsy.a" "$OUT/autopsy.o"

"$CXX" -O2 -g -static-libstdc++ \
    "$OUT/umber-autopsy.o" \
    "$OUT/libumber_autopsy.a" \
    "$OUT/libumber.a" \
    "$HARFBUZZ_LIB" \
    "$FREETYPE_LIB" \
    "${EXTRA_ARR[@]}" \
    -lm -ldl -lz \
    -o "$OUT/umber-autopsy"

echo "$OUT/umber-autopsy"
