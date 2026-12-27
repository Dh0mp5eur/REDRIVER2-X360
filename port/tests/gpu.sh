#!/usr/bin/env bash
# Usage: port/tests/gpu.sh. Checks that PsyCross's primitive parser, which gives
# the console's renderer its vertices and draws, does the same on little and big
# endian: frame traces as in run_tests.sh, in build-host/gpu/.
B="$(cd "$(dirname "$0")" && pwd)"
export HOST_BUILD="${HOST_BUILD:-$B/../../build-host}/gpu" HOST_CMAKE=-DHOST_GPU=ON
("$B/../host/build.sh" le & a=$!; "$B/../host/build.sh" be; b=$?; wait $a && exit $b; exit 1) || exit 1
printf '%s\n' "attract 250" "g9 150 -mission 9 -gametype 0" "g55 150 -mission 55" "g52 150 -mission 52 -gametype 1" |
  HOST_TIMEOUT=150 xargs -P 4 -L1 "$B/trace.sh" || exit 1
# The full-screen map, from the pause menu.
HOST_KEYS="340:800 380:4000 420:40" HOST_TIMEOUT=150 "$B/trace.sh" map 200 -mission 50 -gametype 1 || exit 1
