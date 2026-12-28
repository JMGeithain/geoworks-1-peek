#!/bin/sh
# Peek fuer GeoWorks 1.* bauen (Ensemble-1.2-Profil).
# Aufruf: SDK=/pfad/zu/pcgeos-1-sdk-v2 sh build.sh
#   -> out/PEEK.GEO (deutsch) und out/en/PEEKEN.GEO (englisch)
set -eu
cd "$(dirname "$0")"
HERE=$(pwd)
SDK=${SDK:-"$HERE/../pcgeos-1-sdk-v2"}
if [ ! -f "$SDK/sdk.pl" ]; then
    echo "SDK nicht gefunden: $SDK" >&2
    echo "SDK auf das pcgeos-1-sdk-v2-Verzeichnis setzen." >&2
    exit 2
fi
mkdir -p out/en
python3 tools/build_icon.py icon out/icon >/dev/null

# $1 Sprache, $2 Programmname, $3 Ziel, $4 Langname, $5 Token
build() {
    P="$HERE/out/app_$1"
    rm -rf "$P"; mkdir -p "$P"
    cp app/*.nasm app/*.inc "$P"/
    python3 tools/gen_texts.py "$1" "$P/texts.inc"
    if [ "$1" = en ]; then echo '%define LANG_EN 1'; else echo '; deutsch'; fi > "$P/lang.inc"
    sed -e "s/\"name\": \"peek\"/\"name\": \"$2\"/" \
        -e "s/\"long_name\": \"Peek\"/\"long_name\": \"$4\"/" \
        -e "s/\"token\": \"PEEK\"/\"token\": \"$5\"/" app/project.json > "$P/project.json"
    (cd "$SDK" && perl sdk.pl check --project "$P" >/dev/null && perl sdk.pl build --project "$P" >/dev/null)
    D=$(dirname "$HERE/out/$3")
    # Hilfetext; 8a und 8e sind die Chunks cel und pel in postbuild.pl
    GA_LANG=$1 python3 tools/gen_helptext.py 8a 8e "$D" >/dev/null
    SDK="$SDK" perl tools/postbuild.pl "$SDK/build/$2/$2.geo" "$HERE/out/$3" "$HERE/out/icon" 560 224 "$1"
}
build de peek   PEEK.GEO      'Peek'    PEEK
build en peeken en/PEEKEN.GEO 'Peek EN' PEKE
