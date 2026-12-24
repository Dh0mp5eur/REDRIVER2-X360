#!/usr/bin/env bash
# Build both host targets, then check that little and big endian agree: GTE, sound, then
# frame traces of a few missions. All missions: trace_all.sh.
B="$(cd "$(dirname "$0")" && pwd)"
OUT="${HOST_BUILD:-$B/../../build-host}"
("$B/../host/build.sh" le & a=$!; "$B/../host/build.sh" be; b=$?; wait $a && exit $b; exit 1) || exit 1
"$OUT/le/gte-test" >"$OUT/gte.le.txt" || exit 1
qemu-ppc "$OUT/be/gte-test" >"$OUT/gte.be.txt" || exit 1
if cmp -s "$OUT/gte.le.txt" "$OUT/gte.be.txt"; then
  echo "gte: OK, $(wc -l <"$OUT/gte.le.txt") identical lines"
else
  echo "gte: DIFF"; diff "$OUT/gte.le.txt" "$OUT/gte.be.txt" | head -20; exit 1
fi

"$OUT/le/spu-test" >"$OUT/spu.le.txt" || { grep FAILED "$OUT/spu.le.txt"; exit 1; }
qemu-ppc "$OUT/be/spu-test" >"$OUT/spu.be.txt" || { grep FAILED "$OUT/spu.be.txt"; exit 1; }
cmp -s "$OUT/spu.le.txt" "$OUT/spu.be.txt" || { echo "spu: DIFF"; diff "$OUT/spu.le.txt" "$OUT/spu.be.txt"; exit 1; }
echo "spu: OK, $(tail -n 1 "$OUT/spu.le.txt")"

# LINES_MAX, HOST_TIMEOUT: see trace.sh
printf '%s\n' "attract 500" "m1 300 -mission 1 -gametype 0" "m9 200 -mission 9 -gametype 0" "m55 300 -mission 55" |
  HOST_TIMEOUT=150 xargs -P 4 -L1 "$B/trace.sh" || exit 1
"$B/saves.sh"
