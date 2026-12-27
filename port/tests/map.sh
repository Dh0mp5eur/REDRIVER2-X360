#!/usr/bin/env bash
# Usage: port/tests/map.sh [DRIVER2 folder...], ../game/run's by default. The buttons at the bottom of the
# full-screen map: which ones are shown, for known and random layouts, then in the game. There, the map is
# opened, turned, moved and closed in four cities, under data/config.ini, with the layout of versions up to
# 0.10, without a button to turn it, and at 30 frames per second. x86 and PowerPC must do the same.
# To see it: port/render/shot.sh.
B="$(cd "$(dirname "$0")" && pwd)"; R="$B/../.."
O="$(cd "${HOST_BUILD:-$R/build-host}" && pwd)"; rc=0
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
"$O/le/map-test" >"$T/le" || rc=1; cat "$T/le"
qemu-ppc "$O/be/map-test" | cmp - "$T/le" && echo "map-test: same as PowerPC" || rc=1
[ $# = 0 ] && set -- "${HOST_RUN:-$R/../game/run}/DRIVER2"
menu='/^\[controls_menu\]/,/^$/'
i=0
for d in "$@"; do
  i=$((i + 1))
  for n in new old none fps30; do
    mkdir "$T/$i-$n"; ln -s "$(cd "$d" && pwd)" "$T/$i-$n/DRIVER2"; cp "$R/data/config.ini" "$T/$i-$n/"
  done
  sed -i "$menu{s/^circle=.*/circle=b/;s/^triangle=.*/triangle=y/}" "$T/$i-old/config.ini"
  sed -i "$menu{s/^circle=.*/circle=NONE/;s/^triangle=.*/triangle=NONE/}" "$T/$i-none/config.ini"
  sed -i 's/^fps30=.*/fps30=1/' "$T/$i-fps30/config.ini"
  # layout, city, the buttons that turn and close
  printf '%s\n' "$i new 50 y b" "$i old 52 b y" "$i none 54 x a" "$i fps30 56 y b"
done | HOST_PAD=1 HOST_TIMEOUT="${HOST_TIMEOUT:-150}" xargs -P "${JOBS:-2}" -L1 bash -c '
  export HOST_RUN="$1/$2-$3" HOST_PAD360="400-404:start 420-424:dpdown 440-444:a 470-474:$5 490-520:dpright+-lefty 530-534:$6"
  "$0/trace.sh" map-$2-$3 220 -mission $4 -gametype 1' "$B" "$T" || rc=1
exit $rc
