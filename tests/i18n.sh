#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 src/embed_lang.py > "$tmp/bundled_lang.inc"
"${CXX:-c++}" -std=c++23 -fno-exceptions -Wall -Wextra -Wpedantic -Werror \
    -Isrc -I"$tmp" src/i18n.cpp src/lang_json.cpp tests/i18n.cpp -o "$tmp/test"
"$tmp/test" "$tmp/data"
