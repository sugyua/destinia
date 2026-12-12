#!/usr/bin/env bash
# Isolated host tests, no game assets, saves or IPA writes.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
cxx="${CXX:-clang++}"
flags=(-std=c++17 -O2 -Wall -Wextra -Werror)
"$cxx" "${flags[@]}" TCIProbe/destinia_monsters_test.cpp TCIProbe/destinia_monsters.cpp -o "$tmp/monsters"
"$cxx" "${flags[@]}" TCIProbe/destinia_map_test.cpp TCIProbe/destinia_map.cpp -o "$tmp/map"
"$tmp/monsters"
"$tmp/map"
if [[ -f TCIProbe/test_vectors_u4.txt && -f TCIProbe/test_vectors_map.txt ]]; then
    "$tmp/monsters" TCIProbe/test_vectors_u4.txt
    "$tmp/map" TCIProbe/test_vectors_map.txt
else
    echo "Smoke tests completed; differential vectors missing. NOT release validation." >&2
    exit 3
fi
