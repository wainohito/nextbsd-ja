#!/bin/sh
# l10n-install.sh [-n]: put the localized builds over the installed apps.
# Each installed bundle is first saved to ~/l10n-backup/STAMP/. Only the
# executable and English.lproj/Japanese.lproj are replaced; the running
# copy keeps its old file (mv), so the change shows on the next launch.
# -n: only compare, change nothing. Run on NextBSD, as the desktop user,
# after building each repo in src/ (and apps-installer/, ime-terminal/).
dry=no; [ "$1" = -n ] && dry=yes
here=$(cd "$(dirname "$0")/.." && pwd)
R=$here/src
B=$HOME/l10n-backup/$(date +%Y%m%d-%H%M%S)
[ $dry = no ] && mkdir -p "$B"

overlay() {	# SRC DST SUDO
  src=$1 dst=$2 su=$3
  if [ ! -d "$src" ] || [ ! -d "$dst" ]; then echo "SKIP $dst (missing)"; return; fi
  exe=$(sed -n 's/.*NSExecutable = "*\([^";]*\)"*;.*/\1/p' "$dst/Resources/Info-gnustep.plist")
  bexe=$(sed -n 's/.*NSExecutable = "*\([^";]*\)"*;.*/\1/p' "$src/Resources/Info-gnustep.plist")
  if [ "$exe" != "$bexe" ] || [ ! -f "$src/$bexe" ]; then echo "SKIP $dst (exe $exe vs $bexe)"; return; fi
  extra=$( (cd "$dst/Resources" && ls) | sort > /tmp/l10n-a; (cd "$src/Resources" && ls) | sort > /tmp/l10n-b; comm -23 /tmp/l10n-b /tmp/l10n-a | grep -v '^Japanese.lproj$' | tr '\n' ' ')
  [ -n "$extra" ] && echo "  note: build has resources the installed copy lacks: $extra"
  echo "$dst"
  [ $dry = yes ] && return
  name=$(basename "$dst")
  $su tar -C "$(dirname "$dst")" -cf "$B/$(echo "$dst" | tr / _).tar" "$name"
  $su cp "$src/$exe" "$dst/.$exe.new" && $su chmod 755 "$dst/.$exe.new" && $su mv -f "$dst/.$exe.new" "$dst/$exe"
  for l in English Japanese; do
    [ -d "$src/Resources/$l.lproj" ] || continue
    $su rm -rf "$dst/Resources/$l.lproj.new"
    $su cp -R "$dst/Resources/$l.lproj" "$dst/Resources/$l.lproj.new" 2>/dev/null || $su mkdir "$dst/Resources/$l.lproj.new"
    $su cp -R "$src/Resources/$l.lproj/." "$dst/Resources/$l.lproj.new/"
    $su rm -rf "$dst/Resources/$l.lproj"
    $su mv "$dst/Resources/$l.lproj.new" "$dst/Resources/$l.lproj"
  done
}
SU="sudo"
SA=/System/Applications; SP=$SA/Preferences; CS=/System/Library/CoreServices
overlay $R/apps-loginwindow/loginwindow.app $CS/loginwindow.app "$SU"
overlay $R/apps-workspace/Workspace.app $CS/Workspace.app "$SU"
overlay $R/apps-dock/Dock.app $CS/Dock.app "$SU"
for x in $R/apps-dock/Extras/*/*.dockextra; do overlay "$x" "/System/Library/DockExtras/$(basename "$x")" "$SU"; done
overlay $R/nextbsd-theme/NextBSD.theme /System/Library/Themes/NextBSD.theme "$SU"
overlay $R/apps-help/Help.app $CS/Help.app "$SU"
overlay $R/apps-settings/Welcome/Welcome.app $CS/Welcome.app "$SU"
for a in Bluetooth:Bluetooth DateTime:"Date & Time" Displays:Displays Energy:Energy Keyboard:Keyboard LanguageRegion:"Language & Region" Mouse:Mouse Network:Network Printers:Printers Sound:Sound Trackpad:Trackpad UsersLogin:"Users & Login"; do
  overlay "$R/apps-settings/${a%%:*}/${a%%:*}.app" "$SP/${a#*:}.app" "$SU"
done
overlay $R/apps-settings/Screenshot/Screenshot.app $SA/Screenshot.app "$SU"
overlay $R/apps-settings/Webcam/Webcam.app $SA/Webcam.app "$SU"
for a in terminal:Terminal preview:Preview scanner:Scanner update:Update video:Video textedit:TextEdit; do
  overlay "$R/apps-${a%%:*}/${a#*:}.app" "$SA/${a#*:}.app" "$SU"
done
overlay $R/apps-xlibre/XLibre/XLibre.app $SA/XLibre.app "$SU"
overlay $R/apps-software/Software/Software.app $SA/Software.app "$SU"
overlay $here/apps-installer/Installer.app $SA/Installer.app "$SU"
overlay $R/apps-browser/Browser.app $HOME/Applications/Browser.app ""
# Terminal with Japanese input (tools/ime-terminal.sh), for this user.
overlay $here/ime-terminal/Terminal.app $HOME/Applications/Terminal.app ""
[ $dry = no ] && echo "backup: $B"
