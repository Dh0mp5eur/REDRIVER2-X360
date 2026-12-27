#!/usr/bin/env bash
# Usage: port/tests/pages.sh [DRIVER2 folder...], ../game/run's by default. The options' controller pages made
# from each one's pictures, for three layouts, as x86 and PowerPC: they must be the same, and show the player's
# own disc, so look at build-host/pages/*.png but never publish them.
# Then the game itself goes through the options to both pages.
B="$(cd "$(dirname "$0")" && pwd)"; R="$B/../.."
O="$(cd "${HOST_BUILD:-$R/build-host}" && pwd)"; mkdir -p "$O/pages"
[ $# = 0 ] && set -- "${HOST_RUN:-$R/../game/run}/DRIVER2"
one() { # number, folder, layout, controls
  local i=$1 d=$2 n=$3; shift 3
  local f="$O/pages/$i-$n" a b
  a=$("$O/le/page-test" "$d/DATA/CARCONT.RAW" "$d/DATA/TANCONT.RAW" "$f.ppm" "$@") &&
    b=$(qemu-ppc "$O/be/page-test" "$d/DATA/CARCONT.RAW" "$d/DATA/TANCONT.RAW" "$f.be.ppm" "$@") &&
    [ "$a" = "$b" ] && cmp -s "$f.ppm" "$f.be.ppm" || { echo "$f: FAIL $a $b"; return 1; }
  rm "$f.be.ppm"; python3 -I "$R/port/render/ppm2png.py" "$f.ppm" && rm "$f.ppm"
  echo "$i-$n: OK $a"
}
rc=0; i=0
# The game itself: Options, its second line, Controller, the other page, back.
keys=""; t=330
for b in dpup dpup a dpdown a dpup dpup a "" a "" b; do [ -n "$b" ] && keys+="$t-$((t + 10)):$b "; t=$((t + 26)); done
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
ln -s "$(cd "$1" && pwd)" "$T/DRIVER2"; cp "$R/data/config.ini" "$T/"
HOST_RUN="$T" HOST_PAD=1 HOST_PAD360="$keys" HOST_TIMEOUT="${HOST_TIMEOUT:-150}" "$B/trace.sh" pages 200 -nofmv & game=$!
for d in "$@"; do
  i=$((i + 1)); jobs=()
  one $i "$d" new & jobs+=($!)
  one $i "$d" playstation cross=a square=x circle=b triangle=y l2=lefttrigger r2=righttrigger l3=leftstick r3=rightstick menu_triangle=y & jobs+=($!)
  one $i "$d" odd cross=-righty square=righty circle=rightstick triangle=leftshoulder l1=y+x r1=back l2=dpup r2=dpright l3=start+rightshoulder r3=b menu_cross=x & jobs+=($!)
  for j in "${jobs[@]}"; do wait "$j" || rc=1; done
done
wait $game || rc=1
exit $rc
