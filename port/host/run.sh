#!/usr/bin/env bash
# Usage: port/host/run.sh le|be [game arguments]. Log in $HOST_LOG or
# <run dir>/<le|be>.log; a crash backtrace is resolved to source lines.
# HOST_RUN: run directory; HOST_TIMEOUT: seconds; trace variables: stubs/trace.cpp.
B="$(cd "$(dirname "$0")" && pwd)"
n="$1"; shift; bin="${HOST_BUILD:-$B/../../build-host}/$n/redriver2-host"
cd "${HOST_RUN:-$B/../../../game/run}" || exit 1
log="${HOST_LOG:-$PWD/$n.log}"
a2l=i686-linux-gnu-addr2line; qemu=()
[ "$n" = be ] && { a2l=powerpc-linux-gnu-addr2line; qemu=(qemu-ppc); }
timeout "${HOST_TIMEOUT:-60}" "${qemu[@]}" "$bin" "$@" >"$log" 2>&1; rc=$?
echo "$n: exit $rc, $(wc -l <"$log") lines in $log"
[ $rc = 0 ] && exit 0
tail -n 12 "$log"
addr=$(sed -n 's/.*backtrace://p' "$log" | tr '\n' ' ')
[ -n "$addr" ] && $a2l -Cfip -e "$bin" $addr | sed 's|/.*/src_rebuild/||'
exit $rc
