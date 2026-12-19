#!/bin/sh
# snap.sh APP.app OUTDIR "actions..." [delay]: run the app in Japanese with NBSnap, windows to OUTDIR
. "$(dirname "$0")/env.sh"
app=$1; out=$2; rm -rf "$out"; mkdir -p "$out"
exe="$app/$(basename "$app" .app)"
NBSNAP_DIR=$out NBSNAP_ACTIONS="$3" NBSNAP_DELAY=${4:-3} timeout 60 "$exe" -NSLanguages '(Japanese, English)' \
  -GSAppKitUserBundles "($(cd "$(dirname "$0")" && pwd)/snapbundle/NBSnap.bundle)" -GSTheme $(cd "$(dirname "$0")/.." && pwd)/src/nextbsd-theme/NextBSD.theme $EXTRA >/dev/null 2>"$out/stderr.txt"
echo "exit $?"; cat "$out"/*.txt | grep -v -E "MESA|zone|Zone|^$|slow process|TZ=|NSUserDefault|application, or|defaults write|environment" | head -20
cd "$out" && tar czf /tmp/snap-out.tgz *.png *.txt
