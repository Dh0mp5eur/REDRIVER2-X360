#!/usr/bin/env bash
# Usage: port/tests/video.sh. Movies, about a minute: every one decodes undamaged on
# little endian; on both, the same pictures, sound, text and end. Needs a build
# (run_tests.sh) and the movies in game/run (extract_disc.py). Files: build-host/video/.
B="$(cd "$(dirname "$0")" && pwd)"
export OUT="$(cd "${HOST_BUILD:-$B/../../build-host}" && pwd)" B
M="${HOST_RUN:-$B/../../../game/run}/DRIVER2/FMV"
mkdir -p "$OUT/video"; rm -f "$OUT/video"/*
ls "$M"/*/*.STR >/dev/null || exit 1

one() { # name, keys, game arguments
  name="$1" keys="$2"; shift 2
  for n in le be; do
    HOST_PAD=1 HOST_KEYS="$keys" HOST_FRAMES=$FRAMES HOST_TRACE="$OUT/video/$name.$n" HOST_LOG="$OUT/video/$name.$n.log" \
      HOST_TIMEOUT=150 "$B/../host/run.sh" $n "$@" >"$OUT/video/$name.$n.run" 2>&1 &
  done; wait
  # what the log says of the time taken differs
  for n in le be; do sed -n 's/^.*\[movie\] \(.*damaged\).*/\1/p' "$OUT/video/$name.$n.log" >"$OUT/video/$name.$n.said"; done
  if grep -q 'exit 0' "$OUT/video/$name.le.run" && grep -q 'exit 0' "$OUT/video/$name.be.run" &&
     cmp -s "$OUT/video/$name.le" "$OUT/video/$name.be" && cmp -s "$OUT/video/$name.le.said" "$OUT/video/$name.be.said"
  then echo "$name: OK, $(wc -l <"$OUT/video/$name.le") identical lines; $(tr '\n' ';' <"$OUT/video/$name.le.said")"
  else echo "$name: FAIL"; diff "$OUT/video/$name.le" "$OUT/video/$name.be" | head -4; tail -n 3 "$OUT/video/$name".*.run; fi
}
{ FRAMES=330 one end "1:0" -playfmv 99 & 
  FRAMES=300 one skip "200:40" -playfmv 5 &
  FRAMES=1300 one credits "1:0" -playfmv 28 &
  FRAMES=300 HOST_NOSOUND=1 one nosound "1:0" -playfmv 99 & 
  wait; } | tee "$OUT/video/results"
ls "$M"/*/*.STR | xargs -P 6 -I{} "$OUT/le/str-test" {} >"$OUT/video/decoded"
bad=$(grep -vc ' 0 damaged.* 0 out of place' "$OUT/video/decoded")
echo "decoder: $(wc -l <"$OUT/video/decoded") movies, $bad bad"
[ "$bad" = 0 ] && [ "$(grep -c ': OK' "$OUT/video/results")" = 4 ]
