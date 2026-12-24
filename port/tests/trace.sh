#!/usr/bin/env bash
# Usage: port/tests/trace.sh <name> <frames> [game arguments]
# Runs both hosts at once with the same scripted pad (HOST_PAD, default 1) and
# compares frame traces and save files. Files: build-host/trace/<name>.*
# On a difference, rerun with HOST_DUMP=<frame> to list its primitives.
B="$(cd "$(dirname "$0")" && pwd)"
OUT="${HOST_BUILD:-$B/../../build-host}/trace"; mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"
name="$1"; frames="$2"; shift 2
export HOST_PAD="${HOST_PAD:-1}" HOST_FRAMES="$frames"
for n in le be; do
  rm -f "$OUT/$name.$n" "$OUT/$name.$n".*
  HOST_TRACE="$OUT/$name.$n" HOST_LOG="$OUT/$name.$n.log" "$B/../host/run.sh" $n -nofmv "$@" >"$OUT/$name.$n.run" 2>&1 &
done; wait
rc=0
for n in le be; do grep -q 'exit 0' "$OUT/$name.$n.run" || { echo "$name: $n FAIL"; head -40 "$OUT/$name.$n.run"; rc=1; }; done
for ext in "" .replay .game .config; do
  # no replay is saved in menus and demos
  [ $ext. = .replay. ] && [ ! -e "$OUT/$name.le$ext" ] && [ ! -e "$OUT/$name.be$ext" ] && [ $rc = 0 ] && continue
  cmp -s "$OUT/$name.le$ext" "$OUT/$name.be$ext" || { echo "$name: DIFF${ext:- in frames}"; rc=1; }
done
if [ $rc = 0 ]; then echo "$name: OK, $(wc -l <"$OUT/$name.le") identical lines, last: $(tail -n 1 "$OUT/$name.le")"
else diff "$OUT/$name.le" "$OUT/$name.be" | head -${LINES_MAX:-8}; fi
exit $rc
