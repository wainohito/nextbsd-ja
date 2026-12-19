#!/bin/sh
# make-pkg.sh OUTDIR: build the NextBSD-ja package on NextBSD, from the
# localized system as it is installed now (after tools/l10n-install.sh,
# tools/help-install.sh and the libs-gui install).
#
# The package installs only into /usr/local/share/nextbsd-ja, so it never
# conflicts with NextBSD's own packages. Its post-install script, nbja
# apply, backs up each file it replaces and puts the localized one in
# place; pre-deinstall, nbja restore, puts the backups back. Executables
# and libgnustep-gui are only for the NextBSD build they were made for;
# on any other build only the translations are put in place.
set -e
out=${1:-$HOME}
here=$(cd "$(dirname "$0")" && pwd)
SV=/System/Library/CoreServices/SystemVersion.plist
ver=$(plutil -extract ProductVersion raw "$SV" 2>/dev/null ||
      sed -n '/ProductVersion/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' "$SV")
build=$(sed -n '/ProductBuildVersion/{n;s/.*<string>\(.*\)<\/string>.*/\1/p;}' "$SV")
stamp=$(date +%Y%m%d)
name=NextBSD-ja
pver="$ver.$build.$stamp"
stage=/tmp/nbja-stage
share=/usr/local/share/nextbsd-ja
P=$stage$share/payload
rm -rf "$stage"; mkdir -p "$P"
: > "$stage$share/binaries"

add() {	# PATH [binary]: copy an installed file or directory into the payload
  [ -e "$1" ] || return 0
  mkdir -p "$P$(dirname "$1")"
  cp -Rp "$1" "$P$1"
  if [ "$2" = binary ]; then echo "$1" >> "$stage$share/binaries"; fi
}

# Bundles: the executable, English.lproj/Localizable.strings and the whole
# Japanese.lproj.
sh "$here/../tools/l10n-install.sh" -n 2>/dev/null | grep '^/System/' | sort -u |
while IFS= read -r b; do
  exe=$(sed -n 's/.*NSExecutable = "*\([^";]*\)"*;.*/\1/p' "$b/Resources/Info-gnustep.plist")
  add "$b/$exe" binary
  add "$b/Resources/English.lproj/Localizable.strings"
  add "$b/Resources/Japanese.lproj"
done

# Terminal: the one with input method support (tools/ime-terminal.sh,
# localized like the rest), so Japanese can be typed in it with NextBSD-ja-input.
T=$HOME/Applications/Terminal.app/Terminal
if [ -x "$T" ] && strings "$T" | grep -q setMarkedText; then
  cp -p "$T" "$P/System/Applications/Terminal.app/Terminal"
  echo "Terminal: with input method support"
fi

# Help books: every Book.help/Japanese.lproj under /System.
find /System -path '*.help/Japanese.lproj' -type d | while IFS= read -r d; do
  add "$d"
done

# libs-gui: the library (kinsoku) and its Japanese strings and panels.
G=/System/Library/Libraries/gnustep-gui/Versions/0.32/Resources/Japanese.lproj
add /System/Library/Libraries/libgnustep-gui.so.0.32.0 binary
add "$G"

# Fonts: Noto Sans JP and Noto Sans Mono CJK JP (SIL OFL), for everyone.
F=/Local/Library/Fonts/NotoSansJP
mkdir -p "$P$F"
for f in "$HOME"/Library/Fonts/NotoSansJP/*.otf "$HOME"/Library/Fonts/NotoSansJP/OFL.txt; do
  cp -p "$f" "$P$F/"
done
[ -f "$P$F/NotoSansJP-Regular.otf" ] || { echo "no Noto Sans JP in ~/Library/Fonts/NotoSansJP" >&2; exit 1; }

mkdir -p "$P/etc/fonts/conf.d"
cp "$here/61-nextbsd-ja.conf" "$P/etc/fonts/conf.d/"

find "$P" -name '._*' -delete
echo "$ver $build" > "$stage$share/build"
install -m 755 "$here/nbja" "$stage$share/nbja"
mkdir -p "$stage/usr/local/sbin"
ln -s "$share/nbja" "$stage/usr/local/sbin/nbja"

# The plist: every file, then the directories, deepest first.
( cd "$stage" && find . ! -type d | sed 's|^\.||' ) > /tmp/nbja-plist
( cd "$stage" && find ./usr/local/share/nextbsd-ja -type d | sed 's|^\.|@dir |' | sort -r ) >> /tmp/nbja-plist

cat > /tmp/nbja-manifest <<EOF
name: "$name"
version: "$pver"
origin: "nextbsd/ja-localization"
comment: "Japanese for NextBSD $ver ($build): apps, help, panels, fonts"
desc: <<EOD
Japanese translations of the NextBSD desktop apps, settings apps, Dock,
login window, theme and help books, GNUstep's panels, and kinsoku line
breaking in libgnustep-gui.

The files are kept in $share and put in place by
"nbja apply" when the package is installed; the files they replace are
kept in $share/backup and put back by "nbja restore" when the
package is removed. Executables and libgnustep-gui are put in place only
on NextBSD $ver build $build; on other builds only the translations are.

It also installs Noto Sans JP and Noto Sans Mono CJK JP (SIL Open Font
License) in /Local/Library/Fonts, and makes Japanese the system's language
in /etc/login.conf, with GNUstep's string encoding set to UTF-8.

Log out and in again, or restart, to see NextBSD in Japanese.
EOD
maintainer: "wainohito"
www: "https://github.com/wainohito/nextbsd-ja"
prefix: "/"
categories: [ "japanese" ]
scripts: {
  post-install: "$share/nbja apply"
  pre-deinstall: "$share/nbja restore"
}
EOF
mkdir -p "$out"
pkg create -M /tmp/nbja-manifest -p /tmp/nbja-plist -r "$stage" -o "$out"
ls -la "$out/$name-$pver.pkg"
