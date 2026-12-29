#!/bin/sh
# make-pkg.sh OUTDIR: build NextBSD-sleep-macbook on NextBSD 27.0 (amd64), here.
# SDK: nextbsd-kernel's kernel-sdk-amd64, unpacked. FIXED: a directory with
# configd, wland and bluetoothd built from nextbsd-userland (the beta-build tag)
# with mach-rcv-interrupted.diff.
set -e
out=${1:-$HOME}; here=$(cd "$(dirname "$0")" && pwd); : "${SDK:?}" "${FIXED:?}"
name=NextBSD-sleep-macbook; ver=27.0.0.${VER:-$(date +%Y%m%d)}; S=/usr/local/share/nextbsd-sleep-macbook
W=$(mktemp -d /tmp/nbsl.XXXXXX); D=$W/stage$S; mkdir -p "$D/S2Idle.kext/Contents/MacOS" "$W/stage/usr/local/sbin" "$W/k"
cp "$here/s2idle.c" "$here/Makefile" "$W/k/"
env -u MAKEOBJDIRPREFIX make -C "$W/k" SYSDIR="$SDK/sys" KERNBUILDDIR="$SDK/obj" MK_CTF=no DEBUG_FLAGS= > "$W/k.log" 2>&1 || { tail "$W/k.log"; exit 1; }
install -m 555 "$W/k/s2idle.ko" "$D/S2Idle.kext/Contents/MacOS/S2Idle"; install -m 644 "$here/Info.plist" "$D/S2Idle.kext/Contents/"
cc -O2 -Wall -o "$D/s2idled" "$here/s2idled.c"; cc -O2 -Wall -o "$D/unload" "$here/unload.c"
install -m 644 "$here/s2idled.plist" "$here/originals" "$D/"; install -m 755 "$here/nbsleep" "$D/"
for f in configd wland bluetoothd; do install -m 555 "$FIXED/$f" "$D/$f"; done
ln -s $S/nbsleep "$W/stage/usr/local/sbin/nbsleep"
(cd "$W/stage" && find . ! -type d | sed 's|^\.||'; find ".$S" -type d | sed 's|^\.|@dir |' | sort -r) > "$W/plist"
cat > "$W/manifest" <<EOM
name: "$name"
version: "$ver"
origin: "wainohito/nextbsd-sleep-macbook"
comment: "Sleep on closing the lid for the 12-inch MacBooks (NextBSD 27.0)"
desc: "For the 12-inch MacBook (MacBook8,1, 9,1 and 10,1; tried on 8,1 and 10,1). Closing the lid stops the processes and turns the display and keyboard off; opening it or the power button brings them back. A light sleep: S3, which hangs on these, is turned off, and the battery drains faster than in S3. Holds S2Idle.kext, s2idled, and configd, wland and bluetoothd with a fix without which they stop answering after a sleep (NextBSD's come back when this package goes). 'nbsleep status' shows how it is. EXPERIMENTAL. For the NextBSD 27.0 kernel. Restart after installing."
maintainer: "wainohito"
www: "https://github.com/wainohito/nextbsd-ja"
prefix: "/"
categories: [ "sysutils" ]
scripts: { post-install: "$S/nbsleep apply", pre-deinstall: "$S/nbsleep remove" }
EOM
mkdir -p "$out"; pkg create -M "$W/manifest" -p "$W/plist" -r "$W/stage" -o "$out"; rm -rf "$W"; ls -l "$out/$name-$ver.pkg"
