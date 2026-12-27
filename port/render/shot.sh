#!/usr/bin/env bash
# Usage: HOST_SHOTS="60 300-302" port/render/shot.sh NAME [game arguments].
# Plays the game on this PC with the console's renderer on a software Vulkan and
# saves those frames, 1280x720, as build-host/shots/NAME_*.png. Inputs: HOST_PAD
# and the rest in port/host/stubs/trace.cpp. HOST_TIMEOUT: seconds, 600.
# HOST_LOSE_STENCIL=1: a pass begun again loses its stencil, as on the console.
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="$(cd "${DEPS:-$B/../../../deps}" && pwd)"
OUT="$(cd "$B/../.." && pwd)/build-host"
[ -d "$DEPS/lavapipe/root" ] || { echo "run port/render/lavapipe.sh first"; exit 1; }
name="$1"; shift
mkdir -p "$OUT/vk" "$OUT/shots"
log="$OUT/vk.log"
# One build at a time: several shots may be started together.
exec 9>"$OUT/vk.lock"; flock 9
if ! { "$B/shaders/build.sh" "$OUT/shaders" &&
  cmake -S "$B/../host" -B "$OUT/vk" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$B/../host/toolchain-i686.cmake" \
    -DHOST_VK=ON -DDEPS="$DEPS" -DSHADER_DIR="$OUT/shaders" &&
  cmake --build "$OUT/vk" --target redriver2-host -- -j4 -k 0; } >"$log" 2>&1; then
  echo "FAIL, see $log"; grep -E 'error|undefined reference|refused' "$log" | head -20; exit 1
fi
exec 9>&-
rm -f "$OUT/shots/${name}"_*
# libLLVM has a RUNPATH of its own, which hides the program's.
export LD_LIBRARY_PATH="$DEPS/lavapipe/root/usr/lib/i386-linux-gnu"
export HOST_SHOT_DIR="$OUT/shots" HOST_SHOT_NAME="$name" VK_LOADER_LAYERS_DISABLE='*'
export VK_ICD_FILENAMES="$DEPS/lavapipe/root/usr/share/vulkan/icd.d/lvp_icd.json"
[ -f "$VK_ICD_FILENAMES" ] || VK_ICD_FILENAMES="$(ls "$DEPS"/lavapipe/root/usr/share/vulkan/icd.d/lvp_icd*)"
HOST_BUILD="$OUT/vkrun" HOST_LOG="$OUT/shots/$name.log" HOST_TIMEOUT="${HOST_TIMEOUT:-600}"
export HOST_BUILD HOST_LOG HOST_TIMEOUT
mkdir -p "$HOST_BUILD"; ln -sfn ../vk "$HOST_BUILD/le"
"$B/../host/run.sh" le "$@"
for f in "$OUT/shots/${name}"_*.ppm; do
  [ -f "$f" ] && python3 -I "$B/ppm2png.py" "$f" && rm "$f"
done
ls "$OUT/shots/${name}"_*.png 2>/dev/null
