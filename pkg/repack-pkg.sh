#!/bin/sh
# repack-pkg.sh OLD.pkg MANIFEST OVERLAY OUTDIR: a new NextBSD-ja package
# from an earlier one for the same NextBSD build, with the files under
# OVERLAY (as they lie under /) in place of its own. For changes to the
# translations alone: the programs stay the ones that were tested.
# MANIFEST is the old package's +MANIFEST (not +COMPACT_MANIFEST, which has
# no scripts) without its files, and with the new version. Each file in OVERLAY
# must be in the old package already.
set -e
grep -q 'nbja apply' "$2" || { echo "$2 has no post-install script" >&2; exit 1; }
old=$1 man=$2 ov=$3 out=$4
share=/usr/local/share/nextbsd-ja
top=$(mktemp -d /tmp/nbja-repack.XXXXXX)
tar -xpf "$old" -C "$top" 2>/dev/null
rm -f "$top"/+*
( cd "$ov" && find . -type f ! -name '._*' ) | while IFS= read -r f; do
  t=$top$share/payload/$f
  [ -f "$t" ] || { echo "not in $old: $f" >&2; exit 1; }
  cat "$ov/$f" > "$t"; echo "replaced $f"
done
( cd "$top" && find . ! -type d | sed 's|^\.||' ) > "$top.plist"
( cd "$top" && find ".$share" -type d | sed 's|^\.|@dir |' | sort -r ) >> "$top.plist"
mkdir -p "$out"
pkg create -M "$man" -p "$top.plist" -r "$top" -o "$out"
rm -rf "$top" "$top.plist"
