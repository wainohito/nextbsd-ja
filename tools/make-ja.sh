#!/bin/sh
# Japanese.lproj/Localizable.strings for one app from its English.lproj:
# nextspace-j's dictionaries (app-specific first, so Common wins), then
# NextBSD's shared one, then the app's own (dict/APP.json), which win.
# usage: tools/make-ja.sh APPDIR APP   (e.g. apps-installer Installer)
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
N=$here/ref/nextspace-j/Localization/Japanese
app=$1; name=$2
mkdir -p "$app/Japanese.lproj"
dicts="$N/Extra.json $N/Apps.json $N/Terminal.json $N/TextEdit.json $N/DesktopKit.json $N/Preferences.json $N/Workspace.json $N/Common.json $here/dict/NextBSD.json"
[ -f "$here/dict/$name.json" ] && dicts="$dicts $here/dict/$name.json"
python3 "$here/tools/translate.py" "$app/English.lproj/Localizable.strings" \
	"$app/Japanese.lproj/Localizable.strings" $dicts
