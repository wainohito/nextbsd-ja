#!/bin/sh
# ime-terminal.sh [NBIME]: ime-terminal/, the localized Terminal (src/apps-terminal)
# with nextbsd-japanese-input's input method patch, built for this user.
# NBIME: a checkout of github.com/wainohito/nextbsd-japanese-input
# (default ../nextbsd-japanese-input). tools/l10n-install.sh puts it in
# ~/Applications, and the NextBSD-ja package ships it as the system's.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
nbime=${1:-$here/../nextbsd-japanese-input}
P=$nbime/terminal/nbime-input-method.patch
[ -f "$P" ] || { echo "no $P" >&2; exit 1; }
cd "$here"
rm -rf ime-terminal
git -C src/apps-terminal archive --prefix=ime-terminal/ HEAD | tar -xf -
(cd ime-terminal && patch -s -p1 < "$P")
gmake -C ime-terminal GNUSTEP_INSTALLATION_DOMAIN=USER >/dev/null
echo "ime-terminal/Terminal.app: built"
