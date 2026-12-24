#!/usr/bin/env bash
# Usage: port/xbox360/deps.sh. Fetches the pinned xSDK and vulkan4xenon into
# $DEPS (default: ../deps beside the repository) and builds the cross compiler.
# Needs the packages of xSDK's docs/GETTING_STARTED.md. Run once.
set -euo pipefail
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="${DEPS:-$B/../../../deps}"
mkdir -p "$DEPS"
DEPS="$(cd "$DEPS" && pwd)"
fetch() {
  [ -d "$DEPS/$1/.git" ] || git clone -q "https://github.com/xenosworks/$1.git" "$DEPS/$1"
  git -C "$DEPS/$1" checkout -q --detach "$2"
}
fetch xsdk 9e6de98f6b5d737bce0fecd2864edae94bdd2637
fetch vulkan4xenon 077b5e2a6e1d2944922e1402c712b5e50bcc3740
log="$DEPS/toolchain-build.log"
if ! PREFIX="$DEPS/toolchain" WORK="$DEPS/toolchain-work" JOBS="${JOBS:-4}" \
     bash "$DEPS/xsdk/tools/toolchain/build.sh" >"$log" 2>&1; then
  echo "FAIL, see $log and $DEPS/toolchain-work/logs"
  tail -n 5 "$log"
  exit 1
fi
tail -n 1 "$log"
