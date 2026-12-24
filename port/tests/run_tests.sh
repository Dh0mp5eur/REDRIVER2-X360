#!/usr/bin/env bash
# Build both host targets, then check that little and big endian agree.
B="$(cd "$(dirname "$0")" && pwd)"
OUT="${HOST_BUILD:-$B/../../build-host}"
"$B/../host/build.sh" both || exit 1
"$OUT/le/gte-test" >"$OUT/gte.le.txt" || exit 1
qemu-ppc "$OUT/be/gte-test" >"$OUT/gte.be.txt" || exit 1
if cmp -s "$OUT/gte.le.txt" "$OUT/gte.be.txt"; then
  echo "gte: OK, $(wc -l <"$OUT/gte.le.txt") identical lines"
else
  echo "gte: DIFF"; diff "$OUT/gte.le.txt" "$OUT/gte.be.txt" | head -20; exit 1
fi
