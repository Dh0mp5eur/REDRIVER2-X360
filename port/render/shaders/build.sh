#!/usr/bin/env bash
# Usage: port/render/shaders/build.sh OUT_DIR. Compiles the GLSL here into
# OUT_DIR/psx_shaders.c and .h: SPIR-V, which Vulkan on a PC takes too, and its
# Xenos programs. Needs deps/toolchain/bin/glslang (port/xbox360/deps.sh).
set -euo pipefail
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="$(cd "${DEPS:-$B/../../../../deps}" && pwd)"
mkdir -p "$1/shaders"; OUT="$(cd "$1" && pwd)"
[ "$OUT/psx_shaders.c" -nt "$B/psx.vert" ] && [ "$OUT/psx_shaders.c" -nt "$B/psx.frag" ] &&
  [ "$OUT/psx_shaders.c" -nt "$B/quad.vert" ] && [ "$OUT/psx_shaders.c" -nt "$B/quad.frag" ] &&
  [ "$OUT/psx_shaders.c" -nt "$B/build.sh" ] && exit 0
rm -f "$OUT"/shaders/*
cp "$B"/*.vert "$OUT/shaders/"
variant() { sed "1a $3" "$B/$1" >"$OUT/shaders/$2"; }
for f in 0 1 2; do for l in 0 1; do
  variant psx.frag "psx_$((f * 2 + l)).frag" "#define XV_FORMAT $f\n#define XV_FILTER $l\n#define XV_COVER 0"
done
  variant psx.frag "psx_cover_$f.frag" "#define XV_FORMAT $f\n#define XV_FILTER 1\n#define XV_COVER 1"
done
variant psx.frag psx_6.frag '#define XV_FORMAT 3\n#define XV_FILTER 0\n#define XV_COVER 0'
variant psx.frag psx_7.frag '#define XV_FORMAT 4\n#define XV_FILTER 0\n#define XV_COVER 0'
variant quad.frag quad_0.frag '#define XV_MODE 0'
variant quad.frag quad_1.frag '#define XV_MODE 1'
variant quad.frag quad_2.frag '#define XV_MODE 2'
printf '#!/bin/sh\nexec "%s" -Os "$@"\n' "$DEPS/toolchain/bin/glslang" >"$OUT/glslang.sh"
chmod +x "$OUT/glslang.sh"
make -s -C "$DEPS/xsdk" TOOLCHAIN="$DEPS/toolchain/bin/powerpc-xsdk-elf-" build/host/libxsc.so
cd "$OUT"
python3 "$DEPS/vulkan4xenon/tools/build_shaders.py" --xost "$DEPS/xsdk/xenos-toolchain" \
  --glslang "$OUT/glslang.sh" --optimize --output psx_shaders shaders/*
