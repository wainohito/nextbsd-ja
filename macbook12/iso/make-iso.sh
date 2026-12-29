#!/bin/sh
# make-iso.sh UPSTREAM.iso PKGDIR FBSDSRC OUT.iso
# Puts the packages in PKGDIR into the root of NextBSD's own live ISO and packs
# it again, as nextbsd/nextbsd's build.sh does. Run as root on NextBSD 27.0
# (amd64), with about 8 GB free in the current directory. FBSDSRC holds FreeBSD's
# release/amd64/mkisoimages.sh, release/scripts/tools.subr, tools/boot/install-boot.sh.
set -e
up=$(realpath "$1"); pk=$(realpath "$2"); fb=$(realpath "$3"); out=$4
W=$PWD/isowork; R=$W/rootfs; I=$W/isoroot
say() { echo "$(date +%T) $*"; }
undo() {
	umount "$R/dev" "$W/ro" "$W/cd" 2>/dev/null || true
	[ -z "$m2" ] || mdconfig -d -u "$m2" || true
	[ -z "$m1" ] || mdconfig -d -u "$m1" || true
}
trap undo EXIT
[ ! -e "$W" ] || { echo "make-iso: $W is there already; take it away first" >&2; exit 1; }
mkdir -p "$W/cd" "$W/ro" "$R" "$I/boot/loader.conf.d" "$I/etc"

say "unpacking $(basename "$up")"
m1=$(mdconfig -a -t vnode -o readonly -f "$up"); mount -t cd9660 -o ro "/dev/$m1" "$W/cd"
m2=$(mdconfig -a -t vnode -o readonly -f "$W/cd/rootfs.uzip")
n=0; while [ ! -c "/dev/$m2.uzip" ] && [ $n -lt 20 ]; do n=$((n+1)); sleep 1; done
mount -o ro "/dev/$m2.uzip" "$W/ro"
cpdup -i0 "$W/ro" "$R"

say "adding the packages"
mount -t devfs devfs "$R/dev"
mkdir "$R/private/tmp/pk"; cp "$pk"/*.pkg "$R/private/tmp/pk/"
for p in NextBSD-ja-27 NextBSD-ja-input NextBSD-wifi-macbook NextBSD-macbook81 NextBSD-sleep-macbook; do
	f=$(cd "$pk" && ls "$p"*.pkg)
	chroot "$R" env ASSUME_ALWAYS_YES=yes HOME=/root pkg add "/tmp/pk/$f"
done
# The MacBook8,1's SSD: to install on it the live system has to see it.
chroot "$R" /usr/local/share/nextbsd-macbook81/nbmacbook ssd on
ln -sf /usr/share/zoneinfo/Asia/Tokyo "$R/private/etc/localtime"
umount "$R/dev"
rm -rf "$R/private/tmp/pk" "$R/private/var/db/pkg/repos"
find "$R/private/var/cache/pkg" "$R/private/tmp" "$R/private/var/tmp" "$R/private/var/run" -mindepth 1 -delete 2>/dev/null || true
rm -f "$R"/private/etc/ssh/ssh_host_* "$R/private/etc/hostid" "$R/private/etc/machine-id"

say "packing the root"
makefs -t ffs -B little -o version=2,label=NBROOT "$W/rootfs.ufs" "$R" > /dev/null
mkuzip -o "$I/rootfs.uzip" "$W/rootfs.ufs"; rm "$W/rootfs.ufs"

say "making the ISO"
cp -R "$R/boot/." "$I/boot/"
cp "$W/cd/boot/mfsroot.img" "$I/boot/"
cp "$W/cd/boot/loader.conf.d/zz-live.conf" "$I/boot/loader.conf.d/"
for f in passwd group master.passwd; do cp "$R/etc/$f" "$I/etc/"; done
env TARGET=amd64 MAKEFS=makefs MKIMG=mkimg ETDUMP=etdump sh "$fb/release/amd64/mkisoimages.sh" -b NEXTBSD "$out" "$I"
say "done"; ls -l "$out"; sha256sum "$out"
