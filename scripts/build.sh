#!/bin/bash
# Reproducible build helper for the qiv fork.
# Intended to be run inside the qiv-build Incus container (or any Debian with
# the build-dependencies installed).
#
# usage: scripts/build.sh [-c|--clean] [--asan] [-j N]
#   -c, --clean   run `make clean` before building
#   --asan        additionally build qiv-asan (-O1 -g -fsanitize=address,undefined)
#   -j N          parallel jobs (default: nproc)
set -euo pipefail
cd "$(dirname "$0")/.."

JOBS="$(nproc)"
CLEAN=0
ASAN=0
while [ $# -gt 0 ]; do
    case "$1" in
        -c|--clean) CLEAN=1 ;;
        --asan)     ASAN=1 ;;
        -j)         JOBS="$2"; shift ;;
        -j*)        JOBS="${1#-j}" ;;
        -h|--help)  echo "usage: $0 [-c|--clean] [--asan] [-j N]"; exit 0 ;;
        *)          echo "unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done

LOG="${QIV_BUILD_LOG:-$PWD/build.log}"

if [ "$CLEAN" = 1 ]; then
    make clean
fi

build() {
    local out="$1"; shift
    make -j "$JOBS" "$@" 2>&1 | tee "$LOG"
    echo "-- warnings: $(grep -c 'warning:' "$LOG" || true)  errors: $(grep -c 'error:' "$LOG" || true)"
}

if [ "$ASAN" = 1 ]; then
    make clean
    build asan CFLAGS="-O1 -g -Wall -fsanitize=address,undefined -fno-omit-frame-pointer" \
          LDFLAGS="-fsanitize=address,undefined"
    mv -f qiv qiv-asan
    make clean
fi

build normal

ls -l qiv $([ -f qiv-asan ] && echo qiv-asan)
