#!/bin/bash
# make_update.sh STAGE OUT: a small installer with only what changed since the first version that has a number.
# STAGE is the folder with all files of the full installer.
set -e
cd "$(dirname "$0")/.."
STAGE="$1"; OUT="$2"
BASE=$(cat installer/update-base.txt)
git cat-file -e "$BASE^{commit}" 2>/dev/null || git fetch --quiet --depth 1 origin "$BASE"
win() { if command -v cygpath > /dev/null; then cygpath -w "$1"; else echo "$1"; fi; }
STAGE=$(cd "$STAGE" && pwd)
LIST=$(pwd)/update-list.nsh
: > "$LIST"
put() {
	# The path inside of the game's folder.
	local dir; dir=$(dirname "$1")
	if [ "$dir" = . ]; then echo 'SetOutPath "$INSTDIR"' >> "$LIST"; else echo "SetOutPath \"\$INSTDIR\\${dir//\//\\}\"" >> "$LIST"; fi
	echo "File \"$(win "$STAGE/$1")\"" >> "$LIST"
}
# What was made by the compiler always comes along.
(cd "$STAGE"; ls | grep -iE '\.(exe|dll)$|^version.txt$') | while read -r f; do put "$f"; done
git -c core.quotepath=off -c diff.renames=false diff --name-status "$BASE" HEAD -- data images shaders sounds controls credits.txt copyright changelog license.txt android/app/src/main/assets/battle \
| while IFS=$'\t' read -r how f; do
	f=${f#android/app/src/main/assets/}
	if [ "$how" = D ]; then echo "Delete \"\$INSTDIR\\${f//\//\\}\"" >> "$LIST"
	elif [ -f "$STAGE/$f" ]; then put "$f"; fi
done
SIZE=$(git cat-file -s "$BASE:android/app/src/main/assets/battle/game.js")
LINES_IN=$(git cat-file -p "$BASE:android/app/src/main/assets/battle/game.js" | wc -l)
sed -i 's/\$\$/$/g' "$LIST"
echo "$(grep -c '^File' "$LIST") files in the update"
MAKE=$(command -v makensis || true)
D=-D; [ -n "$MSYSTEM" ] && export MSYS2_ARG_CONV_EXCL='*'
"${MAKE:-makensis}" -V2 "${D}VERSION=$(cat VERSION)" "${D}BASE_SIZE=$SIZE" "${D}BASE_SIZE_CRLF=$((SIZE + LINES_IN))" "${D}OUT=$(win "$(pwd)")$( [ -n "$MSYSTEM" ] && echo '\' || echo / )$OUT" "${D}ICON=$(win "$(pwd)/icons/WinApp.ico")" "${D}LIST=$(win "$LIST")" "$(win "$(pwd)/installer/update.nsi")"
ls -l "$OUT"
