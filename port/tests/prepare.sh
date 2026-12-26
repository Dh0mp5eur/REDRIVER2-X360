#!/usr/bin/env bash
# Usage: port/tests/prepare.sh IMAGE.bin...
# The two discs of every version there is to test, in any order; English and French needed.
# The console's first start (port/prepare) on PC, little and big endian: the same files
# as prepare.py makes, in every version; stopped again and again; and what it refuses.
# A few minutes, and 6 GB beside the images, which are only read (hard links: the work
# folder must be on their drive). Needs build.sh. PREPARE_WORK: that folder.
# PREPARE_PARTS: "en fr ge it sp us refusals", or some of them. JOBS: how many at once (3).
set -u
[ $# -ge 4 ] || { sed -n 2,9p "$0"; exit 1; }
B="$(cd "$(dirname "$0")" && pwd)"
OUT="$(cd "${HOST_BUILD:-$B/../../build-host}" && pwd)"
W="${PREPARE_WORK:-$OUT/prepare}"
mkdir -p "$W"; rm -rf "$W"/*
# images: English, French, German, Italian, Spanish, American; disc 1 then 2 of each.
versions=(English French German Italian Spanish American) codes=(en fr ge it sp us) images=()
while IFS=$'\t' read -r at f; do images[at]="$f"; done < <(python3 -I - "$B/../tools" "$@" <<'P'
import sys
from pathlib import Path
sys.path.insert(0, sys.argv[1])
import prepare
order = ["English", "French", "German", "Italian", "Spanish", "American"]
for f in sys.argv[2:]:
    version, number, image = prepare.identify(Path(f).resolve())
    print(order.index(version) * 2 + number - 1, image, sep="\t")
P
)
for i in 0 1 2 3; do [ "${images[i]:-}" ] || { echo "the English and French discs are needed"; exit 1; }; done
run() { local n=$1; shift; if [ $n = be ]; then qemu-ppc "$OUT/be/prepare-test" "$@"; else "$OUT/le/prepare-test" "$@"; fi; }
fresh() { rm -rf "$1"; mkdir -p "$1"; cp -r "$B/../../data/DRIVER2" "$1/"; }
said() { if [ "$1" = 0 ]; then echo "OK    $2"; else echo "FAIL  $2"; touch "$W/failed"; fi; }
same() { # folder, reference: the files identical, nothing else left but DRIVER2
  diff -r "$1/DRIVER2" "$W/$2/DRIVER2" >"$1.diff" 2>&1 && [ "$(ls "$1")" = DRIVER2 ]; }

both() { # version's code
  local l=$1 i n d a b
  for i in ${!codes[@]}; do [ ${codes[i]} = $l ] && break; done; i=$((i * 2))
  python3 -I "$B/../tools/prepare.py" --out "$W/ref-$l" "${images[$((i + 1))]}" "${images[$i]}" >"$W/ref-$l.log" || { cat "$W/ref-$l.log"; touch "$W/failed"; return; }
  for n in le be; do (
    d="$W/$l-$n"; fresh "$d"
    ln "${images[$i]}" "$d/disc1.bin"; ln "${images[$((i + 1))]}" "$d/disc2.bin"
    run $n "$d" $l >"$d.log"; a=$?
    run $n "$d" $l >>"$d.log"; b=$?
    [ $a = 2 ] && [ $b = 0 ] && same "$d" ref-$l
    said $? "$l $n: same files as prepare.py ($(find "$d/DRIVER2" -type f | wc -l)), images deleted, ready at the next start"
    rm -rf "$d"
  ) & done; wait
}

# The power goes again and again, then at the very last report, with the images still there.
stopped() {
  d="$W/stopped"; fresh "$d"; ln "${images[2]}" "$d/a.BIN"; ln "${images[3]}" "$d/b.bin"
  runs=0 parts=0 early=0
  for stop in 2 {1..10}; do	# 2: just begun
    # A file that is there already takes one report: this goes on for about 80 MB each time.
    [ $runs = 0 ] || stop=$(($(find "$d/DRIVER2" -newer "$d.log.0" -type f | wc -l) + 80))
    [ $runs = 0 ] && touch "$d.log.0"
    PREPARE_STOP=$stop run le "$d" fr >"$d.log"; [ $? = 9 ] || early=1
    [ -e "$d/a.BIN" ] && [ -e "$d/b.bin" ] && [ -e "$d/DRIVER2/prepare.tmp" ] || early=1
    runs=$((runs + 1)); [ -z "$(find "$d" -name '*.part')" ] || parts=$((parts + 1))
  done
  # The voices are not reported when they are there already: look for the last report.
  cp -rl "$d" "$d.copy"; last=$(run le "$d.copy" fr | sed -n 's/.*, \([0-9]*\) reports/\1/p'); rm -rf "$d.copy"
  PREPARE_STOP=$last run le "$d" fr >"$d.log"; a=$?
  [ -e "$d/a.BIN" ] && [ -e "$d/DRIVER2/prepare.end" ]; kept=$?
  run le "$d" fr >>"$d.log"; b=$?
  [ $early = 0 ] && [ $a = 9 ] && [ $kept = 0 ] && [ $b = 0 ] && [ $parts -gt 0 ] && same "$d" ref-fr
  said $? "stopped $((runs + 1)) times ($parts in the middle of a file): same files, images deleted at the end only"
  rm -rf "$d"
}

# Refusals: name, text expected, then files as NAME=IMAGE. Nothing may change.
refuse() {
  local name="$1" expected="$2" d="$W/refused" f; shift 2
  [ -d "$d" ] || fresh "$d"
  for f in "$@"; do ln "${f#*=}" "$d/${f%%=*}"; done
  local before="$(cd "$d" && find . | sort)" rc=0 n
  for n in le be; do
    run $n "$d" en >"$W/refused.$n"; [ $? = 1 ] || rc=1
    run $n "$d" fr >"$W/refused.fr"; [ $? = 1 ] || rc=1
  done
  cmp -s "$W/refused.le" "$W/refused.be" || rc=1
  grep -q "$expected" "$W/refused.le" || rc=1
  [ "$before" = "$(cd "$d" && find . | sort)" ] || rc=1
  said $rc "refused: $name"
  { echo "--- $name"; sed -n '/^==/,$p' "$W/refused.le" "$W/refused.fr"; } >>"$W/refusals.txt"
  rm -rf "$d"
}
# What it says is kept in refusals.txt.
refusals() {
  head -c 300000000 "${images[1]}" >"$W/short.bin"
  head -c 3000000 /dev/zero >"$W/zero.bin"
  python3 -I - "${images[0]}" "$W/other.bin" <<'P'
import sys
d = open(sys.argv[1], "rb").read(2352 * 400)
open(sys.argv[2], "wb").write(d.replace(b"SLES_029.93", b"SCES_012.34"))
P
  refuse "no image" "needs your two discs"
  refuse "one disc" "Disc 2 is missing" x.bin="${images[0]}"
  refuse "the same disc twice" "Disc 1 is missing" x.bin="${images[1]}" y.bin="${images[1]}"
  refuse "two languages" "Two different versions" x.bin="${images[0]}" y.bin="${images[3]}"
  [ "${images[4]:-}" ] && [ "${images[7]:-}" ] && refuse "German and Italian" "x.bin is the German disc 1, but y.bin is the Italian disc 2" x.bin="${images[4]}" y.bin="${images[7]}"
  [ "${images[11]:-}" ] && {
    refuse "a European and an American disc" "x.bin is the English disc 1, but y.bin is the American disc 2" x.bin="${images[0]}" y.bin="${images[11]}"
    for v in 0 2; do	# on the PC too
      python3 -I "$B/../tools/prepare.py" --out "$W/mixed" "${images[v]}" "${images[11]}" >"$W/mixed.log"
      [ $? = 1 ] && grep -q "both discs must be of the same version" "$W/mixed.log" && [ ! -e "$W/mixed" ]
      said $? "refused by prepare.py: ${versions[v / 2]} and American"
    done; }
  refuse "four discs" "One version only" 1.bin="${images[0]}" 2.bin="${images[1]}" 3.bin="${images[2]}" 4.bin="${images[3]}"
  refuse "an image cut short" "short.bin is incomplete" x.bin="${images[0]}" short.bin="$W/short.bin"
  refuse "not an image" "zero.bin is not a raw" x.bin="${images[0]}" zero.bin="$W/zero.bin"
  refuse "another game" "it is SCES_012.34" other.bin="$W/other.bin"
  mkdir "$W/refused"
  refuse "no DRIVER2 folder" "Files are missing" x.bin="${images[0]}" y.bin="${images[1]}"
}

# Begun with the English discs, gone on with the French ones.
changed() {
  d="$W/changed"; fresh "$d"; ln "${images[0]}" "$d/1.bin"; ln "${images[1]}" "$d/2.bin"
  PREPARE_STOP=60 run le "$d" >"$d.log"; rm "$d"/*.bin; ln "${images[2]}" "$d/1.bin"; ln "${images[3]}" "$d/2.bin"
  run le "$d" >"$d.log"; [ $? = 1 ] && grep -q "begun with the English" "$d.log" && [ -e "$d/1.bin" ]; said $? "refused: discs of another language on the way"
  rm -rf "$d"
}

# A hole in the second image, as a copy that failed leaves; the good image then ends the work.
hole() {
  d="$W/hole"; fresh "$d"; ln "${images[0]}" "$d/1.bin"; cp "${images[1]}" "$d/2.bin"
  dd if=/dev/zero of="$d/2.bin" bs=1M seek=400 count=1 conv=notrunc status=none
  run be "$d" >"$d.log"; a=$?; grep -q "2.bin is damaged" "$d.log"; b=$?; [ -e "$d/1.bin" ] && [ -e "$d/2.bin" ]; c=$?
  rm "$d/2.bin"; ln "${images[1]}" "$d/2.bin"; run be "$d" >>"$d.log"
  [ $? = 2 ] && [ $a$b$c = 100 ] && same "$d" ref-en; said $? "a damaged image: said, kept, and the work goes on with a good one"
  rm -rf "$d"
}

# Drives too small, without and with the check of the free space (which a full drive passes over).
small() {
  cat >"$W/small.sh" <<'S'
  mount -t tmpfs -o size=$1 none "$2" && cp -r "$3" "$2/" && ln -s "$4" "$2/1.bin" && ln -s "$5" "$2/2.bin" || exit 7
  "$6" "$2" >"$2.log"; echo $? >"$2.rc"; ls "$2" "$2/DRIVER2" >"$2.ls"; find "$2" -name '*.part' >"$2.parts"
S
  mkdir "$W/small"
  unshare -rm bash "$W/small.sh" 300m "$W/small" "$B/../../data/DRIVER2" "${images[0]}" "${images[1]}" "$OUT/le/prepare-test"
  [ "$(cat "$W/small.rc")" = 1 ] && grep -q "MB more are needed" "$W/small.log" && grep -q 1.bin "$W/small.ls" && ! grep -q "^prepare" "$W/small.ls"
  said $? "refused: not enough space ($(grep -om1 '[0-9]* MB more' "$W/small.log" | head -1))"
  [ -x "$OUT/le/prepare-test-full" ] && {
    unshare -rm bash "$W/small.sh" 300m "$W/small" "$B/../../data/DRIVER2" "${images[0]}" "${images[1]}" "$OUT/le/prepare-test-full"
    [ "$(cat "$W/small.rc")" = 1 ] && grep -q "couldn't be written" "$W/small.log" && grep -q 1.bin "$W/small.ls" && [ ! -s "$W/small.parts" ]
    said $? "the drive full on the way: said, images kept, no unfinished file"; }
}

sums="$(stat -c '%s %Y %n' "${images[@]}")"
parts=(${PREPARE_PARTS:-${codes[*]} refusals})
for p in "${parts[@]}"; do
  while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-3}" ]; do wait -n; done
  case $p in
    en) both en; hole;;
    fr) both fr; stopped;;
    refusals) refusals; changed; small;;
    *) for i in ${!codes[@]}; do
         [ ${codes[i]} = $p ] && if [ "${images[i * 2]:-}" ] && [ "${images[i * 2 + 1]:-}" ]; then both $p; else echo "--    $p: no discs given"; fi
       done;;
  esac >"$W/part-$p.txt" 2>&1 &
done; wait
{ [ "$sums" = "$(stat -c '%s %Y %n' "${images[@]}")" ]; said $? "the player's images on this PC are untouched"; } >"$W/part-z.txt"
cat "$W"/part-*.txt; rm -f "$W"/*.bin; echo "messages: $W/refusals.txt"
[ ! -e "$W/failed" ]
