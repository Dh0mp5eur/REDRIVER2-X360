#!/usr/bin/env bash
# Usage: port/host/run.sh le|be [run dir]. Log in <run dir>/<le|be>.log; a crash
# backtrace is resolved to source lines.
B="$(cd "$(dirname "$0")" && pwd)"
n="$1"; bin="${HOST_BUILD:-$B/../../build-host}/$n/redriver2-host"
cd "${2:-$B/../../../game/run}" || exit 1
a2l=i686-linux-gnu-addr2line; qemu=()
[ "$n" = be ] && { a2l=powerpc-linux-gnu-addr2line; qemu=(qemu-ppc); }
timeout "${HOST_TIMEOUT:-60}" "${qemu[@]}" "$bin" >"$n.log" 2>&1; rc=$?
echo "$n: exit $rc, $(wc -l <"$n.log") lines in $PWD/$n.log"
tail -n 12 "$n.log"
addr=$(sed -n 's/.*backtrace://p' "$n.log")
[ -n "$addr" ] && $a2l -Cfip -e "$bin" $addr | sed 's|/.*/src_rebuild/||'
exit $rc
