#!/usr/bin/env bash
# Usage: port/tests/trace_all.sh [frames] [set...]
# Compares LE and BE traces, one set after the other, $JOBS missions at a time.
# Sets: story (cities, times, weathers, special cars), games (driving games),
# multi (split screen), menu (front end driven by the pad, then demos),
# cars (special cars, pause, map). Default: all. Host bench must be built.
B="$(cd "$(dirname "$0")" && pwd)"
frames="${1:-200}"; shift
[ $# = 0 ] && set -- story games multi menu cars
export HOST_TIMEOUT="${HOST_TIMEOUT:-150}" LINES_MAX=4
rc=0
for s in "$@"; do
  if [ $s = menu ]; then
    unset HOST_PAD2
    printf '%s\n' 0 2 7 11 100 | xargs -P "${JOBS:-7}" -I{} bash -c 'HOST_PAD={} "$0/trace.sh" menu{} $(($1 * 4))' "$B" "$frames" | cut -c1-200
    [ "${PIPESTATUS[1]}" = 0 ] || rc=1
    continue
  fi
  if [ $s = cars ]; then # special cars, with the pause menu and the map
    unset HOST_PAD2
    printf '%s\n' "50 8" "50 9" "50 10" "52 8" "52 9" "52 11" "54 8" "54 10" "54 12" "56 8" "56 9" "56 11" | HOST_PAD=101 \
      xargs -P "${JOBS:-7}" -L1 bash -c '"$0/trace.sh" c$2-$3 "$1" -playercar $3 -mission $2' "$B" "$frames" | cut -c1-200
    [ "${PIPESTATUS[1]}" = 0 ] || rc=1
    continue
  fi
  case $s in
    story) list="1:0 4:0 5:0 7:0 9:0 11:0 14:0 15:0 16:0 17:0 20:0 21:0 25:0 26:0 28:0 31:0 32:0 33:0 35:0 40:0 401:1";;
    games) list="50:1 51:1 53:1 55:1 57:1 70:3 78:3 86:3 94:3 102:4 110:4 118:4 126:4 134:5 143:5 158:5 196:6 204:6 220:6 260:7 276:7 292:8 308:8 481:13";;
    multi) list="58:1 59:1 61:1 63:1 65:1 228:6 244:6 352:12 377:12 420:11 436:11 484:13";;
    *) echo "unknown set $s"; exit 2;;
  esac
  # entries are mission:GAMETYPE
  extra=; unset HOST_PAD2; [ $s = multi ] && { extra="-players 2"; export HOST_PAD2=1; }
  echo $list | tr ' :' '\n ' | xargs -P "${JOBS:-7}" -L1 bash -c '"$0/trace.sh" m$2 "$1" '"$extra"' -mission $2 -gametype $3' "$B" "$frames" | cut -c1-200
  [ "${PIPESTATUS[2]}" = 0 ] || rc=1
done
exit $rc
