#!/bin/sh
# get-sources.sh: clone what the tools work on.
#   src/<repo>, apps-installer/   the NextBSD repos with the Japanese
#                                 changes (sources.tsv), "upstream" being
#                                 NextBSD's own
#   ref/nextspace-j               the NeXTSTEP-style dictionaries the
#                                 translations start from (glossary.md)
# A directory that is there already is left alone.
set -e
cd "$(dirname "$0")/.."
F=https://github.com/wainohito
grep -v '^#' sources.tsv | while read -r repo base branch; do
	case $repo in apps-installer) d=apps-installer ;; *) d=src/$repo ;; esac
	[ -d "$d" ] && continue
	git clone -q -b "$branch" "$F/$repo.git" "$d"
	git -C "$d" remote add upstream "https://github.com/nextbsd/$repo.git"
	echo "$d: $branch, on NextBSD $base"
done
R=75d9b6f4581d2935ec404a85e6809f0a3a0fb86f
if [ ! -d ref/nextspace-j ]; then
	git clone -q --filter=blob:none --no-checkout "$F/nextspace-j.git" ref/nextspace-j
	git -C ref/nextspace-j checkout -q "$R"
	echo "ref/nextspace-j: ${R%"${R#????????}"}"
fi
