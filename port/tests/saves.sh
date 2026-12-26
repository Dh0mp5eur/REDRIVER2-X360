#!/usr/bin/env bash
# Usage: port/tests/saves.sh, after port/host/build.sh. Save files, as the game
# writes them: little endian saves with an option changed, big endian loads that
# at its start and saves again. Both must write the same bytes.
# The scripted pad names the replay: it erases the proposed name's last letter.
B="$(cd "$(dirname "$0")" && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir "$T/a" "$T/b"
# A folder of its own to run in: replays go there.
for d in a b; do mkdir "$T/$d/run"; ln -s "$(cd "${HOST_RUN:-$B/../../../game/run}" && pwd)"/{DRIVER2,config.ini} "$T/$d/run/"; done
run() { HOST_RUN="$HOME/run" HOST_SAVE=1 HOST_PAD=1 HOST_FRAMES=60 HOST_LOG="$T/$1.log" "$B/../host/run.sh" "$1" -nofmv -mission 50 -gametype 1 >"$T/$1.run" || { cat "$T/$1.run"; exit 1; }; }
HOME="$T/a" HOST_VIBRATION=1 run le
mkdir "$T/b/.driver2"; cp "$T/a/.driver2/config.dat" "$T/b/.driver2/"
HOME="$T/b" run be
for f in .driver2/config.dat .driver2/progress.dat run/Replays/Chase.D2RP; do
  [ -s "$T/a/$f" ] && cmp "$T/a/$f" "$T/b/$f" || { echo "saves: $f DIFF"; exit 1; }
done
# gVibration: the fifth word
[ "$(od -An -tu1 -j16 -N1 "$T/b/.driver2/config.dat" | tr -d ' ')" = 1 ] || { echo "saves: the option was not loaded"; exit 1; }
echo "saves: OK"
