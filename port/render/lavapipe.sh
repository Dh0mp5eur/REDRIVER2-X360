#!/usr/bin/env bash
# Usage: port/render/lavapipe.sh. Unpacks Debian's 32-bit software Vulkan into
# deps/lavapipe, for port/render/shot.sh. Installs nothing. Needs Debian's apt.
set -e
D="${DEPS:-$(cd "$(dirname "$0")" && pwd)/../../../deps}/lavapipe"
mkdir -p "$D"; D="$(cd "$D" && pwd)"
mkdir -p $D/state/lists/partial $D/cache/archives/partial $D/root; : > $D/status
A="-o Dir::State=$D/state -o Dir::State::status=$D/status -o Dir::Cache=$D/cache -o APT::Architecture=i386 -o APT::Architectures=i386 -o Debug::NoLocking=1 -o APT::Sandbox::User= -o APT::Install-Recommends=0"
apt-get $A update
apt-get $A -y --download-only install mesa-vulkan-drivers libvulkan1 libstdc++6
for f in $D/cache/archives/*.deb; do dpkg-deb -x "$f" $D/root; done
ls $D/root/usr/share/vulkan/icd.d; du -sh $D/root
