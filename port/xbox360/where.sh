#!/usr/bin/env bash
# Usage: port/xbox360/where.sh default.log, or addresses. Names the functions and
# lines of a crash's [fault] report, for the build in build-xbox360.
B="$(cd "$(dirname "$0")" && pwd)"
DEPS="${DEPS:-$B/../../../deps}"
if [ -f "$1" ]; then
  mapfile -t at < <(sed -n -E 's/.*\[fault\] code .* at ([0-9A-F]{8}), lr ([0-9A-F]{8}).*/\1\n\2/p; s/.*\[fault\] called from ([0-9A-F]{8}).*/\1/p' "$1")
else
  at=("$@")
fi
[ ${#at[@]} -gt 0 ] || { echo "no [fault] in $1"; exit 1; }
"${XSDK_TOOLCHAIN:-$DEPS/toolchain}/bin/powerpc-xsdk-elf-addr2line" -Cfipa -e "$B/../../build-xbox360/default" "${at[@]}"
