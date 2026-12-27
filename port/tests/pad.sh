#!/usr/bin/env bash
# Usage: port/tests/pad.sh. Plays the same drive with the PlayStation's buttons (HOST_KEYS) and with
# an Xbox 360 controller (HOST_PAD360) under data/config.ini, then under the layout of versions up to
# 0.10: the traces and replays must be the same. Then the pause menu, with buttons held on the way in and out.
B="$(cd "$(dirname "$0")" && pwd)"; R="$B/../.."
export HOST_BUILD="${HOST_BUILD:-$R/build-host}"
OUT="$(cd "$HOST_BUILD" && pwd)/trace"; mkdir -p "$OUT"
GAME="$(cd "${HOST_RUN:-$R/../game/run}" && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
for d in new old; do mkdir "$T/$d"; ln -s "$GAME/DRIVER2" "$T/$d/DRIVER2"; cp "$R/data/config.ini" "$T/$d/config.ini"; done
sed -i -e '/^\[controls_game\]/,/^\[controls_menu\]/{s/^cross=.*/cross=a/;s/^square=.*/square=x/;s/^circle=.*/circle=b/;s/^triangle=.*/triangle=y/
s/^l2=.*/l2=lefttrigger/;s/^r2=.*/r2=righttrigger/;s/^l3=.*/l3=leftstick/;s/^r3=.*/r3=rightstick/}' \
  -e '/^\[controls_menu\]/,/^$/{s/^circle=.*/circle=b/;s/^triangle=.*/triangle=y/}' "$T/old/config.ini"

# from-to, PlayStation buttons (stubs/trace.cpp), new layout, old layout. Out of the car, in again with
# the action button, a drive (with both pedals the brake wins), out as soon as it's stopped, a walk.
cat >"$T/drive" <<'D'
300-308 400 y rightstick
380-420 10 a y
580-600 40 righttrigger a
600-620 80040 righttrigger+-leftx a+-leftx
620-640 20050 righttrigger+a+leftx a+y+leftx
640-652 8044 righttrigger+leftshoulder+dpleft a+leftshoulder+dpleft
652-664 48 righttrigger+rightshoulder a+rightshoulder
664-680 41 righttrigger+-rightx a+lefttrigger
680-696 42 righttrigger+rightx a+righttrigger
696-704 240 righttrigger+x a+leftstick
704-712 240 righttrigger+righty a+leftstick
712-716 100 back back
716-740 c0 righttrigger+lefttrigger a+x
740-752 20 b b
752-804 80 lefttrigger x
804-812 400 y rightstick
904-932 10000 -lefty -lefty
932-960 40 righttrigger a
960-1000 80 lefttrigger x
D
keys=$(awk '{split($1,a,"-"); for (v=a[1]; v<a[2]; v+=4) printf "%d:%s ", v, $2}' "$T/drive")
new=$(awk '{printf "%s:%s ", $1, $3}' "$T/drive"); old=$(awk '{printf "%s:%s ", $1, $4}' "$T/drive")
game=(-mission 50 -gametype 1); rc=0
run() { # name, folder, frames
  HOST_RUN="$T/$2" HOST_TIMEOUT="${HOST_TIMEOUT:-300}" "$B/trace.sh" "$1" "$3" "${game[@]}"
}
# Two at a time, each on both PCs.
all() {
HOST_KEYS="$keys" run pad-ps1 new 250 &
HOST_PAD360="$new" run pad-new new 250 & wait
HOST_PAD360="$old" run pad-old old 250 &
# handbrake held while pausing: must stay paused until the end
HOST_PAD360="300-600:a 400-404:start" run pad-pause new 200 & wait
# then A let go and pressed: Continue; or into the second line's page, and B twice
HOST_PAD360="300-450:a 400-404:start 500-520:a" run pad-continue new 200 &
HOST_PAD360="400-404:start 420-424:dpdown 440-444:a 470-474:b 500-504:b" run pad-back new 200 & wait
}
log="$(all)"; echo "$log"
[ "$(grep -c '^pad-[a-z0-9]*: OK' <<<"$log")" = 6 ] || rc=1
for n in new old; do for e in "" .replay; do
  cmp "$OUT/pad-ps1.le$e" "$OUT/pad-$n.le$e" && echo "pad: OK, $n layout, same ${e:-frames}" || rc=1
done; done

# The game's clock (cnt) stops while paused. frames: a line per frame, so count those with the same clock.
stopped() { awk '{n[$3]++} END {m=0; for (c in n) if (n[c] > m) m = n[c]; print m}' "$OUT/$1.le"; }
check() { # name, least, most
  local s; s=$(stopped "$1"); if [ "$s" -ge "$2" ] && [ "$s" -le "$3" ]; then echo "$1: OK, stopped for $s frames"; else echo "$1: FAIL, stopped for $s frames, not $2 to $3"; rc=1; fi
}
check pad-pause 100 200; check pad-continue 20 80; check pad-back 20 80
exit $rc
