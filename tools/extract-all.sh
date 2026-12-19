#!/bin/zsh
# Regenerates every English.lproj/Localizable.strings and its Japanese.lproj
# from the sources and dictionaries.  usage: tools/extract-all.sh [REPO...]
set -eu
here=${0:A:h:h}; T=$here/tools/extract-strings.py; M=$here/tools/make-ja.sh
cd $here/src
want=(${@:-apps-loginwindow apps-workspace nextbsd-theme apps-dock apps-settings apps-terminal apps-browser apps-help apps-preview apps-scanner apps-update apps-video apps-xlibre apps-textedit apps-software})
FW=(apps-settings/Frameworks/NBSettings/*.m)
srcs() { (cd $1; find . -name '*.m' -not -path '*/test*' -not -path '*/Tests/*' -not -path './xcb/*' | sed 's|^\./||' | sort) }
simple() {	# DIR DICT [extra sources relative to src/]
  local d=$1 dict=$2; shift 2
  (cd $d; python3 $T English.lproj/Localizable.strings $(srcs .) ${@/#/$here/src/} >/dev/null)
  [ $# -gt 0 ] && sed -i '' "s|$here/src/apps-settings/Frameworks/||g" $d/English.lproj/Localizable.strings
  sh $M $d $dict
}
for r in $want; do
  case $r in
  apps-loginwindow) simple apps-loginwindow loginwindow ;;
  apps-workspace)	# Background/ is a separate tool without tables.
    (cd apps-workspace; python3 $T English.lproj/Localizable.strings *.m >/dev/null); sh $M apps-workspace Workspace ;;
  nextbsd-theme) (cd nextbsd-theme; python3 $T -m NBThemeString English.lproj/Localizable.strings NextBSD.m NBHelpMenu.m >/dev/null); sh $M nextbsd-theme NextBSD-theme ;;
  apps-dock)
    (cd apps-dock; python3 $T English.lproj/Localizable.strings *.m >/dev/null); sh $M apps-dock Dock
    for x in apps-dock/Extras/*/English.lproj(N:h:t); do
      (cd apps-dock; python3 $T -m DockExtraString Extras/$x/English.lproj/Localizable.strings Extras/$x/*.m >/dev/null)
      sh $M apps-dock/Extras/$x Dock
    done ;;
  apps-settings)
    for a in apps-settings/*/English.lproj(N:h:t); do
      # The NBSettings text an app links (Shared/*.m holds none).
      (cd apps-settings; extra=()
       grep -v '^#' $a/GNUmakefile | grep -q NBSettings && extra=(Frameworks/NBSettings/*.m)
       python3 $T $a/English.lproj/Localizable.strings $a/*.m $extra >/dev/null)
      sh $M apps-settings/$a Settings
    done ;;
  apps-textedit)	# English.lproj is kept by hand; gorm text is in it too.
    sh $M apps-textedit TextEdit ;;
  apps-scanner|apps-update) simple $r MoreApps $FW ;;
  apps-xlibre) simple apps-xlibre/XLibre MoreApps ;;
  apps-software) simple apps-software/Software MoreApps ;;	# NBSettings/ is in it
  *) simple $r MoreApps ;;
  esac
done
