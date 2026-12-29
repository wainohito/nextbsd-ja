#!/bin/sh
# make-pkg.sh OUTDIR: build NextBSD-macbook81 on NextBSD 27.0 (amd64), in this
# directory. VER=20261230.1 names a second build of a day. SDK: nextbsd-kernel's beta-build kernel-sdk-amd64, unpacked.
# QEMUTEST=1 makes a package for a QEMU VM's NVMe disk and pci-serial instead.
set -e
out=${1:-$HOME}; here=$(cd "$(dirname "$0")" && pwd); : "${SDK:?}"
name=NextBSD-macbook81; ver=27.0.0.${VER:-$(date +%Y%m%d)}
btid="0x9ce38086 0x9d278086"; nvf=; btf=
[ -n "$QEMUTEST" ] && { name=$name-qemutest; btid=0x00021b36; nvf=-DAPPLENVME_TEST; btf=-DAPPLEBT_TEST; }
share=/usr/local/share/nextbsd-macbook81
W=$(mktemp -d /tmp/nbmb.XXXXXX); D=$W/stage$share; mkdir -p "$D" "$W/stage/usr/local/sbin"
kmod() { # DIR FLAGS FILES...
	d=$W/$1; f=$2; shift 2; mkdir -p "$d"; cp "$@" "$d/"; mv "$d/Makefile.kmod" "$d/Makefile"
	env -u MAKEOBJDIRPREFIX make -C "$d" SYSDIR="$SDK/sys" KERNBUILDDIR="$SDK/obj" MK_CTF=no "DEBUG_FLAGS=$f" > "$d.log" 2>&1 || { tail "$d.log"; exit 1; }
}
kext() { # NAME KO PLIST
	c=$D/$1.kext/Contents; mkdir -p "$c/MacOS"
	install -m 555 "$2" "$c/MacOS/$1"; sed "s/0x9ce38086 0x9d278086/$btid/" "$3" > "$c/Info.plist"; chmod 644 "$c/Info.plist"
}
kmod top "" "$here"/atopcase* "$here/Makefile.kmod"
kmod bt "$btf" "$here"/bt/*.[ch] "$here/bt/Makefile.kmod"
kmod nvme "$nvf" "$here"/nvme/*.c "$here/nvme/Makefile.kmod"
kmod spi "" "$here"/spi/*.[ch] "$here/spi/Makefile.kmod"
kmod hda "" "$here"/hda/*.[ch] "$here/hda/Makefile.kmod"
kext AppleSPITopcase "$W/top/atopcase.ko" "$here/Info.plist"
kext AppleBTUART "$W/bt/applebtuart.ko" "$here/bt/Info.plist"
install -m 555 "$W/nvme/applenvme.ko" "$W/hda/applehda.ko" "$W/spi/intelspi.ko" "$D/"
cc -O2 -Wall -o "$D/nbkeys" "$here/keys/nbkeys.c"; chmod 755 "$D/nbkeys"
install -m 644 "$here/macbook81.conf" "$here/bt/btstart.plist" "$here/keys/nbkeys.plist" "$D/"; install -m 755 "$here/bt/btstart" "$here/nbmacbook" "$here/nbkeepstick" "$D/"
for f in nbmacbook nbkeepstick; do ln -s "$share/$f" "$W/stage/usr/local/sbin/$f"; done
(cd "$W/stage" && find . ! -type d | sed 's|^\.||'; find ".$share" -type d | sed 's|^\.|@dir |' | sort -r) > "$W/plist"
cat > "$W/manifest" <<EOM
name: "$name"
version: "$ver"
origin: "wainohito/nextbsd-macbook81"
comment: "Keyboard, trackpad, function key, Bluetooth, sound and SSD support for the MacBook8,1 and 10,1 (NextBSD 27.0)"
desc: "For the 12-inch MacBook of 2015 (MacBook8,1) and 2017 (MacBook10,1). FreeBSD's atopcase(4) as a kext and the ACPI setting it needs; intelspi(4) with a fix for 2-second stalls, in place of NextBSD's (put back when this package goes); a UART driver for the Bluetooth chip; nbkeys for the brightness, keyboard light and volume keys; for the 2015 one, a driver for its sound (speakers with an equalizer, headphones, internal microphone; switch the Mac off and on once, a restart is not enough), and nvme(4) limited to one command at a time for the internal SSD (off until 'nbmacbook ssd on'). nbkeepstick, run by hand, stops a USB stick NextBSD runs from being ejected at logout. For sleep see NextBSD-sleep-macbook. EXPERIMENTAL. For the NextBSD 27.0 kernel. Restart after installing."
maintainer: "wainohito"
www: "https://github.com/wainohito/nextbsd-ja"
prefix: "/"
categories: [ "sysutils" ]
scripts: { post-install: "$share/nbmacbook apply", pre-deinstall: "$share/nbmacbook remove" }
EOM
mkdir -p "$out"; pkg create -M "$W/manifest" -p "$W/plist" -r "$W/stage" -o "$out"; rm -rf "$W"; ls -l "$out/$name-$ver.pkg"
