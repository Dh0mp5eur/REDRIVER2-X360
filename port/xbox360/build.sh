#!/usr/bin/env bash
# Usage: port/xbox360/build.sh. Makes build-xbox360/default.xex; full log in
# build-xbox360/build.log. XSDK and XSDK_TOOLCHAIN: see deps.sh.
set -u
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="${DEPS:-$B/../../../deps}"
XSDK="${XSDK:-$DEPS/xsdk}"
TC="${XSDK_TOOLCHAIN:-$DEPS/toolchain}"
OUT="${XBOX360_BUILD:-$B/../../build-xbox360}"
mkdir -p "$OUT"
log="$OUT/build.log"
if make -C "$XSDK" -j4 TOOLCHAIN="$TC/bin/powerpc-xsdk-elf-" build/libxsdk.a >"$log" 2>&1 &&
   cmake -S "$B" -B "$OUT" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" \
     -DXSDK_TOOLCHAIN="$TC" -DCMAKE_BUILD_TYPE=RelWithDebInfo >>"$log" 2>&1 &&
   cmake --build "$OUT" -- -j4 >>"$log" 2>&1; then
  grep -E 'warning:' "$log" | head -20
  ls -l "$OUT/default.xex"
else
  echo "FAIL, full log in $log"
  grep -E 'error|undefined reference' "$log" | head -20
  exit 1
fi
