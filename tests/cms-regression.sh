#!/bin/bash
# CMS regression matrix for qiv.
# Runs qiv on a matrix of test images and colour-management options and asserts
# that qiv starts, maps a window, and does not crash (SIGSEGV etc.).
#
# Requires a live X display (default $DISPLAY or :0) and xdotool for the
# window check (falls back to a liveness-only check when xdotool is missing).
#
# usage: tests/cms-regression.sh [--bin /path/to/qiv] [--display :0]
set -uo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/../qiv"
DISP="${DISPLAY:-:0}"

while [ $# -gt 0 ]; do
    case "$1" in
        --bin)     BIN="$2"; shift ;;
        --display) DISP="$2"; shift ;;
        -h|--help) echo "usage: $0 [--bin /path/to/qiv] [--display :0]"; exit 0 ;;
        *)         echo "unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done

if [ ! -x "$BIN" ]; then
    echo "error: qiv binary not found or not executable: $BIN" >&2
    exit 2
fi

FIX="$HERE/fixtures"
ADOBE=/usr/share/color/icc/colord/AdobeRGB1998.icc
SRGB=/usr/share/color/icc/colord/sRGB.icc

export DISPLAY="$DISP"
# asan: keep leak reports out of the way (qiv leaks by design at exit)
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1}"

HAVE_XDOTOOL=0
command -v xdotool >/dev/null 2>&1 && HAVE_XDOTOOL=1

if xprop -root _ICC_PROFILE >/dev/null 2>&1; then
    echo "info: X root _ICC_PROFILE is set"
else
    echo "info: X root _ICC_PROFILE is NOT set"
fi

PASS=0
FAIL=0
declare -a FAILED_CASES

run_case() {
    local name="$1"; shift
    local img="$1"; shift
    local logf; logf="$(mktemp)"

    "$BIN" "$@" "$img" >"$logf" 2>&1 &
    local pid=$!
    local mapped=0
    sleep 1.2

    if kill -0 "$pid" 2>/dev/null; then
        if [ "$HAVE_XDOTOOL" = 1 ]; then
            for _ in 1 2 3; do
                if xdotool search --pid "$pid" >/dev/null 2>&1; then mapped=1; break; fi
                sleep 0.3
            done
            if [ "$mapped" = 0 ]; then
                echo "FAIL  $name  (process alive but no window mapped)"
                FAIL=$((FAIL+1)); FAILED_CASES+=("$name")
                kill "$pid" 2>/dev/null; wait "$pid" 2>/dev/null; rm -f "$logf"; return
            fi
        fi
        # check for sanitizer output during run
        if grep -qE 'ERROR: AddressSanitizer|runtime error:' "$logf"; then
            echo "FAIL  $name  (sanitizer error)"
            FAIL=$((FAIL+1)); FAILED_CASES+=("$name")
            kill "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
            sed -n '1,5p' "$logf" | sed 's/^/        /'
            rm -f "$logf"; return
        fi
        kill "$pid" 2>/dev/null
        wait "$pid" 2>/dev/null
        echo "PASS  $name"
        PASS=$((PASS+1))
    else
        wait "$pid"; local rc=$?
        echo "FAIL  $name  (early exit rc=$rc)"
        FAIL=$((FAIL+1)); FAILED_CASES+=("$name")
        sed -n '1,5p' "$logf" | sed 's/^/        /'
    fi
    rm -f "$logf"
}

run_corrupt_case() {
    # For malformed-iCCP PNGs: either the image is decoded and shown, or it is
    # rejected gracefully. PASS = process did not die from a signal and no
    # sanitizer/crash output was produced.
    local name="$1"; shift
    local img="$1"; shift
    local logf; logf="$(mktemp)"

    "$BIN" "$@" "$img" >"$logf" 2>&1 &
    local pid=$!
    sleep 1.2

    if kill -0 "$pid" 2>/dev/null; then
        kill "$pid" 2>/dev/null
        wait "$pid" 2>/dev/null || true
    else
        wait "$pid"; local rc=$?
        if [ "$rc" -ge 128 ]; then
            echo "FAIL  $name  (killed by signal rc=$rc)"
            FAIL=$((FAIL+1)); FAILED_CASES+=("$name")
            sed -n '1,5p' "$logf" | sed 's/^/        /'
            rm -f "$logf"; return
        fi
    fi

    if grep -qE 'ERROR: AddressSanitizer|runtime error:|Segmentation fault' "$logf"; then
        echo "FAIL  $name  (sanitizer/crash output)"
        FAIL=$((FAIL+1)); FAILED_CASES+=("$name")
        sed -n '1,8p' "$logf" | sed 's/^/        /'
        rm -f "$logf"; return
    fi

    echo "PASS  $name  (decoded or rejected gracefully)"
    PASS=$((PASS+1))
    rm -f "$logf"
}

# --- 13 cases --------------------------------------------------------------
run_case "01 rgb_noicc.png   (no flags)"                 "$FIX/rgb_noicc.png"
run_case "02 rgb_noicc.png   -Z AdobeRGB"                "$FIX/rgb_noicc.png" -Z "$ADOBE"
run_case "03 rgb_noicc.png   -Z sRGB"                    "$FIX/rgb_noicc.png" -Z "$SRGB"
run_case "04 rgb_noicc.png   -Y sRGB"                    "$FIX/rgb_noicc.png" -Y "$SRGB"
run_case "05 rgb_noicc.png   -Y sRGB -Z AdobeRGB"        "$FIX/rgb_noicc.png" -Y "$SRGB" -Z "$ADOBE"
run_case "06 rgba_icc.png    -Z AdobeRGB"                "$FIX/rgba_icc.png"  -Z "$ADOBE"
run_case "07 rgb_icc.png     -Z AdobeRGB"                "$FIX/rgb_icc.png"   -Z "$ADOBE"
run_case "08 gray_icc.png    -Z AdobeRGB"                "$FIX/gray_icc.png"  -Z "$ADOBE"
run_case "09 photo_icc.jpg   -Z AdobeRGB"                "$FIX/photo_icc.jpg" -Z "$ADOBE"
run_case "10 photo_noicc.jpg -Z AdobeRGB"                "$FIX/photo_noicc.jpg" -Z "$ADOBE"
run_case "11 rgba_icc.tif    -Z AdobeRGB"                "$FIX/rgba_icc.tif"  -Z "$ADOBE"
run_case "12 rgb.ppm         -Z AdobeRGB"                "$FIX/rgb.ppm"       -Z "$ADOBE"
run_case "13 rgb_noicc.png   -Z auto"                    "$FIX/rgb_noicc.png" -Z auto

# --- malformed iCCP chunk cases --------------------------------------------
run_corrupt_case "14 nonul_iccp.png     (name without NUL)"     "$FIX/nonul_iccp.png"    -Z auto
run_corrupt_case "15 badmethod_iccp.png (compression method 1)" "$FIX/badmethod_iccp.png" -Z auto
run_corrupt_case "16 badzlib_iccp.png   (corrupt zlib stream)"  "$FIX/badzlib_iccp.png"   -Z auto
run_corrupt_case "17 bomb_iccp.png      (20MiB inflate bomb)"   "$FIX/bomb_iccp.png"      -Z auto
run_corrupt_case "18 trunc_iccp.png     (truncated iCCP chunk)" "$FIX/trunc_iccp.png"     -Z auto
run_corrupt_case "19 oversize_iccp.png  (chunk_len > 16MiB)"    "$FIX/oversize_iccp.png"  -Z auto

echo
echo "===== summary: PASS=$PASS FAIL=$FAIL ====="
if [ "$FAIL" -gt 0 ]; then
    printf 'failed: %s\n' "${FAILED_CASES[@]}"
    exit 1
fi
echo "all cases passed"
exit 0
