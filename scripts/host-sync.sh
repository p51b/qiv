#!/bin/bash
# HOST-side helper (run on Horse): pull the freshly built qiv binary and the
# regression tests from the qiv-build Incus container, check its shared
# libraries on the host, run the CMS regression matrix on the real X display,
# and (only with --deploy) install into ~/.local/bin/qiv.
#
# usage: scripts/host-sync.sh [--deploy]
set -euo pipefail

CONTAINER="${QIV_BUILD_CONTAINER:-qiv-build}"
REPO_IN_CONTAINER="${QIV_REPO_IN_CONTAINER:-/root/src/qiv}"
STAGING="${QIV_STAGING:-$HOME/tmp/qiv-staging}"
DEPLOY=0
[ "${1:-}" = "--deploy" ] && DEPLOY=1

mkdir -p "$STAGING"

echo "== pulling qiv from $CONTAINER:$REPO_IN_CONTAINER =="
incus file pull "$CONTAINER$REPO_IN_CONTAINER/qiv" "$STAGING/qiv"
incus file pull "$CONTAINER$REPO_IN_CONTAINER/qiv-asan" "$STAGING/qiv-asan" 2>/dev/null || true

echo "== pulling tests/ =="
incus exec "$CONTAINER" -- tar -cf - -C "$REPO_IN_CONTAINER" tests | tar -xf - -C "$STAGING"

echo "== ldd check on host =="
if ldd "$STAGING/qiv" | grep -q 'not found'; then
    ldd "$STAGING/qiv" | grep 'not found'
    echo "error: missing shared libraries on host" >&2
    exit 1
fi
echo "ldd ok"

echo "== CMS regression matrix on DISPLAY=${DISPLAY:-:0} =="
bash "$STAGING/tests/cms-regression.sh" --bin "$STAGING/qiv" --display "${DISPLAY:-:0}"
RC=$?

if [ "$RC" -ne 0 ]; then
    echo "regression matrix failed; not deploying" >&2
    exit "$RC"
fi

if [ "$DEPLOY" = 1 ]; then
    DEST="$HOME/.local/bin/qiv"
    mkdir -p "$HOME/.local/bin"
    if [ -e "$DEST" ]; then
        BK="$DEST.bak-$(date +%Y%m%d)"
        cp -a "$DEST" "$BK"
        echo "backup: $BK"
    fi
    install -m 0755 "$STAGING/qiv" "$DEST"
    echo "deployed: $DEST"
else
    echo "staged only: $STAGING/qiv (pass --deploy to install to ~/.local/bin/qiv)"
fi
