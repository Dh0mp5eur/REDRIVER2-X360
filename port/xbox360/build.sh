#!/usr/bin/env bash
# Usage: port/xbox360/build.sh. Makes build-xbox360/default.xex; full log in
# build-xbox360/build.log. XSDK and XSDK_TOOLCHAIN: see deps.sh.
set -u
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="$(cd "${DEPS:-$B/../../../deps}" && pwd)"
XSDK="${XSDK:-$DEPS/xsdk}"
TC="${XSDK_TOOLCHAIN:-$DEPS/toolchain}"
OUT="${XBOX360_BUILD:-$B/../../build-xbox360}"
mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"
log="$OUT/build.log"
if make -C "$XSDK" -j4 TOOLCHAIN="$TC/bin/powerpc-xsdk-elf-" build/libxsdk.a >"$log" 2>&1 &&
   make -C "$DEPS/vulkan4xenon" -j4 XSDK="$(cd "$XSDK" && pwd)" \
     TOOLCHAIN="$(cd "$TC" && pwd)/bin/powerpc-xsdk-elf-" build/libvulkan4xenon.a >>"$log" 2>&1 &&
   "$B/../render/shaders/build.sh" "$OUT/shaders" >>"$log" 2>&1 &&
   cmake -S "$B" -B "$OUT" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" \
     -DXSDK_TOOLCHAIN="$TC" -DVULKAN="$DEPS/vulkan4xenon" -DSHADER_DIR="$OUT/shaders" -DCMAKE_BUILD_TYPE=RelWithDebInfo >>"$log" 2>&1 &&
   cmake --build "$OUT" -- -j4 >>"$log" 2>&1; then
  grep -E 'warning:' "$log" | head -20
  ls -l "$OUT/default.xex"
else
  echo "FAIL, full log in $log"
  grep -E 'error:|Error [0-9]|undefined reference|refused|fatal' "$log" | head -20
  exit 1
fi
