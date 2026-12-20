#!/bin/bash
# HOST-side helper (run on Horse): pull the freshly built qiv binaries and the
# regression tests from the qiv-build Incus container, verify md5 and shared
# libraries on the host, run the CMS regression matrix on the real X display
# with both the normal and the ASan/UBSan binaries, and (only with --deploy)
# install into ~/.local/bin/qiv.
#
# Self-contained: works from any working directory and does not depend on a
# source checkout (tests are pulled into the staging dir). Can be installed
# as ~/.local/bin/qiv-sync.
#
# usage: host-sync.sh [--deploy] [--help]
set -euo pipefail

CONTAINER="${QIV_BUILD_CONTAINER:-qiv-build}"
REPO_IN_CONTAINER="${QIV_REPO_IN_CONTAINER:-/root/src/qiv}"
STAGE_DIR="${QIV_STAGING:-$HOME/tmp/qiv-staging}"
DISP="${DISPLAY:-:0}"
DEPLOY=0

for arg in "$@"; do
    case "$arg" in
        --deploy) DEPLOY=1 ;;
        -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
        *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

BIN="$STAGE_DIR/qiv"
BIN_ASAN="$STAGE_DIR/qiv-asan"

check_ldd() {
    local bin="$1"
    if [ ! -f "$bin" ] || [ ! -x "$bin" ]; then
        echo "FAIL: binary missing or not executable: $bin" >&2
        return 1
    fi

    local ldd_out
    if ! ldd_out="$(ldd "$bin" 2>&1)"; then
        echo "FAIL: ldd failed on $bin:" >&2
        printf '%s\n' "$ldd_out" >&2
        return 1
    fi

    if printf '%s\n' "$ldd_out" | grep -q 'not found'; then
        echo "FAIL: missing shared libraries for $bin:" >&2
        printf '%s\n' "$ldd_out" | grep 'not found' >&2
        return 1
    fi

    echo "PASS: ldd ok ($bin)"
}

verify_md5() {
    local container_path="$1"
    local host_path="$2"
    local c_md5 h_md5
    c_md5="$(incus exec "$CONTAINER" -- md5sum "$container_path" | awk '{print $1}')"
    h_md5="$(md5sum "$host_path" | awk '{print $1}')"
    if [ -z "$c_md5" ] || [ "$c_md5" != "$h_md5" ]; then
        echo "FAIL: md5 mismatch ($host_path: $h_md5 != container: $c_md5)" >&2
        return 1
    fi
    echo "PASS: md5 match ($h_md5)"
}

# --- fresh staging dir (prevents a stale directory named like the binary) ---
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"

echo "== pulling qiv from $CONTAINER:$REPO_IN_CONTAINER =="
incus file pull "$CONTAINER$REPO_IN_CONTAINER/qiv" "$BIN"
if [ ! -f "$BIN" ] || [ ! -x "$BIN" ]; then
    echo "FAIL: pulled binary missing or not executable: $BIN" >&2
    exit 1
fi
if ! incus file pull "$CONTAINER$REPO_IN_CONTAINER/qiv-asan" "$BIN_ASAN" 2>/dev/null; then
    echo "FAIL: could not pull qiv-asan from $CONTAINER" >&2
    exit 1
fi
if [ ! -f "$BIN_ASAN" ] || [ ! -x "$BIN_ASAN" ]; then
    echo "FAIL: pulled binary missing or not executable: $BIN_ASAN" >&2
    exit 1
fi

echo "== md5 check (container vs host) =="
verify_md5 "$REPO_IN_CONTAINER/qiv" "$BIN"
verify_md5 "$REPO_IN_CONTAINER/qiv-asan" "$BIN_ASAN"

echo "== pulling tests/ =="
incus exec "$CONTAINER" -- tar -cf - -C "$REPO_IN_CONTAINER" tests | tar -xf - -C "$STAGE_DIR"

echo "== ldd check on host =="
check_ldd "$BIN"
check_ldd "$BIN_ASAN"

echo "== CMS regression matrix on DISPLAY=$DISP (qiv) =="
bash "$STAGE_DIR/tests/cms-regression.sh" --bin "$BIN" --display "$DISP"

echo "== CMS regression matrix on DISPLAY=$DISP (qiv-asan) =="
bash "$STAGE_DIR/tests/cms-regression.sh" --bin "$BIN_ASAN" --display "$DISP"

if [ "$DEPLOY" = 1 ]; then
    DEST="$HOME/.local/bin/qiv"
    mkdir -p "$HOME/.local/bin"
    if [ -e "$DEST" ]; then
        BK="$DEST.bak-$(date +%Y%m%d)"
        cp -a "$DEST" "$BK"
        echo "backup: $BK"
    fi
    install -m 0755 "$BIN" "$DEST"
    verify_md5 "$REPO_IN_CONTAINER/qiv" "$DEST"
    echo "deployed: $DEST"
else
    echo "staged only: $BIN (pass --deploy to install to ~/.local/bin/qiv)"
fi
