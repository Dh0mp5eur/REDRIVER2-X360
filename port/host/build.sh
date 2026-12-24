#!/usr/bin/env bash
# Usage: port/host/build.sh [le|be|both]. Full logs in $OUT/*.log.
# HOST_CMAKE: more options for CMake.
set -u
B="$(cd "$(dirname "$0")" && pwd)"
OUT="${HOST_BUILD:-$B/../../build-host}"
mkdir -p "$OUT"
# The menu shows the build's time: the same for both, or their traces differ.
export SOURCE_DATE_EPOCH=946684800
which="${1:-both}"; rc=0
for pair in le:i686 be:ppc; do
  n=${pair%:*}; t=${pair#*:}
  [ "$which" = both ] || [ "$which" = $n ] || continue
  log="$OUT/$n.log"
  if cmake -S "$B" -B "$OUT/$n" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$B/toolchain-$t.cmake" ${HOST_CMAKE:-} >"$log" 2>&1 &&
     cmake --build "$OUT/$n" -- -j4 -k 0 >>"$log" 2>&1; then
    echo "$n: OK -> $OUT/$n/redriver2-host"
  else
    echo "$n: FAIL, $(grep -cE 'error|undefined reference' "$log") error lines in $log"
    grep -E 'error|undefined reference' "$log" | head -20; rc=1
  fi
done
exit $rc
