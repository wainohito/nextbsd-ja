#!/bin/sh
# make-wifi-pkg.sh OUTDIR: build NextBSD-wifi-macbook on NextBSD (amd64).
# Run in this directory. SRC: nextbsd-kernel-extensions' BroadcomFMAC (beta
# branch, d664b6a). SDK: nextbsd-kernel's beta-build kernel-sdk-amd64,
# unpacked. FW: linux-firmware's brcmfmac4350c2-pcie.bin, brcmfmac4350-pcie.bin,
# brcmfmac43602-pcie.bin and LICENCE.broadcom_bcm43xx, unmodified.
set -e
out=${1:-$HOME}; here=$(cd "$(dirname "$0")" && pwd)
: "${SRC:?}" "${SDK:?}" "${FW:?}"
abi=$(cat "$SDK/KERNEL-ABI-VERSION"); kver=$(cat "$SDK/KERNEL-VERSION")
name=NextBSD-wifi-macbook; ver=$kver.${VER:-$(date +%Y%m%d)}
share=/usr/local/share/nextbsd-wifi-macbook
sum() { [ "$(sha256 -q "$FW/$1")" = "$2" ] || { echo "$1: not the expected file" >&2; exit 1; }; }
sum brcmfmac4350c2-pcie.bin 423c2373faf403ce39c822312f8f4810e63f5b67ea62bfd60552af119591b115
sum brcmfmac4350-pcie.bin 5691d1e0ceb70baf18efb7a0ec6cb84feb9edd2d0700c525b42930c4e7e4b845
sum brcmfmac43602-pcie.bin bf4cfc23ee952a3d82ef33a0f5f87853201c98f1bed034876a910f354f37862d

W=$(mktemp -d /tmp/nbwifi.XXXXXX); stage=$W/stage; D=$stage$share
cp -R "$SRC" "$W/src"; rm -f "$W"/src/*.o "$W"/src/*.ko
(cd "$W/src" && patch -s -p1 < "$here/macbook-pcie.patch"); cp "$here/Makefile.kmod" "$W/src/Makefile"
env -u MAKEOBJDIRPREFIX make -C "$W/src" -j4 SYSDIR="$SDK/sys" KERNBUILDDIR="$SDK/obj" MK_CTF=no > "$W/build.log" 2>&1 ||
	{ tail "$W/build.log"; exit 1; }

N=BroadcomFMACPCIe; K=$D/$N.kext/Contents
mkdir -p "$K/MacOS" "$K/Resources/firmware" "$D/LICENSES" "$stage/usr/local/sbin"
install -m 555 "$W/src/if_brcmfmac.ko" "$K/MacOS/$N"
install -m 644 "$FW/brcmfmac4350c2-pcie.bin" "$FW/brcmfmac4350-pcie.bin" "$FW/brcmfmac43602-pcie.bin" "$FW/LICENCE.broadcom_bcm43xx" "$K/Resources/firmware/"
sed "s/@ABI@/$abi/g" "$here/Info.plist.in" > "$K/Info.plist"; plutil -lint "$K/Info.plist" 2>/dev/null || true
install -m 644 "$SRC/src/LICENSE" "$D/LICENSES/brcmfmac-ISC.txt"
install -m 644 "$FW/LICENCE.broadcom_bcm43xx" "$D/LICENSES/"
install -m 755 "$here/nbwifi" "$D/nbwifi"; ln -s "$share/nbwifi" "$stage/usr/local/sbin/nbwifi"
( cd "$stage" && find . ! -type d | sed 's|^\.||'; find ".$share" -type d | sed 's|^\.|@dir |' | sort -r ) > "$W/plist"
cat > "$W/manifest" <<EOF
name: "$name"
version: "$ver"
origin: "wainohito/nextbsd-wifi-macbook"
comment: "Experimental Wi-Fi driver for MacBooks with a Broadcom BCM4350 or BCM43602 (NextBSD 27.0)"
desc: <<EOD
BroadcomFMACPCIe.kext: narqo's brcmfmac (ISC), as NextBSD ships it for the
Raspberry Pi, built for amd64 and PCI Express, with Broadcom's firmware.
For Wi-Fi chips with PCI ids 14e4:43a3 (BCM4350: 12-inch MacBook, some 13-inch
MacBook Pros) and 14e4:43ba-43bc (BCM43602: most 2015-2017 MacBook Pros).
EXPERIMENTAL. For the NextBSD 27.0 kernel only. Restart after installing.
Broadcom's firmware is under LICENCE.broadcom_bcm43xx, in $share/LICENSES.
EOD
maintainer: "wainohito"
www: "https://github.com/wainohito/nextbsd-ja/tree/main/wifi"
prefix: "/"
categories: [ "net" ]
scripts: {
  post-install: "$share/nbwifi apply"
  pre-deinstall: "$share/nbwifi remove"
}
EOF
mkdir -p "$out"; pkg create -M "$W/manifest" -p "$W/plist" -r "$stage" -o "$out"
ls -la "$out/$name-$ver.pkg"; rm -rf "$W"
