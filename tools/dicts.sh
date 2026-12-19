# The dictionary list make-ja.sh uses, for other tools: . tools/dicts.sh APP
here=$(cd "$(dirname "${BASH_SOURCE:-$0}")/.." 2>/dev/null && pwd)
N=$here/ref/nextspace-j/Localization/Japanese
DICTS="$N/Extra.json $N/Apps.json $N/Terminal.json $N/TextEdit.json $N/DesktopKit.json $N/Preferences.json $N/Workspace.json $N/Common.json $here/dict/NextBSD.json"
[ -f "$here/dict/$1.json" ] && DICTS="$DICTS $here/dict/$1.json"
