#!/bin/sh
# help-install.sh: copy each translated help book (Book.help/Japanese.lproj
# under src/ and apps-installer/ of this tree) into the installed Book.help
# of the same name. Run on NextBSD; needs sudo for /System.
R=$(cd "$(dirname "$0")/.." && pwd)
find $R/src $R/apps-installer -path '*.help/Japanese.lproj' -type d 2>/dev/null |
  grep -v '/obj/\|\.app/' | while read -r j; do
  book=$(basename "$(dirname "$j")")
  find /System/Applications /System/Library/CoreServices "$HOME/Applications" \
       -maxdepth 5 -type d -name "$book" -path '*/Resources/*' 2>/dev/null |
    while read -r dst; do
      echo "$dst"
      sudo rm -rf "$dst/Japanese.lproj.new"
      sudo cp -R "$j" "$dst/Japanese.lproj.new" &&
        sudo rm -rf "$dst/Japanese.lproj" &&
        sudo mv "$dst/Japanese.lproj.new" "$dst/Japanese.lproj"
    done
done
