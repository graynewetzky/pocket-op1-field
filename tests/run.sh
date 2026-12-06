#!/bin/sh
# Host tests for src/pocket.cpp: the real source compiled on this computer with the base's calls stubbed.
# Needs python3 and clang++ (or set CXX), and an open-field checkout at the pinned commit (see BUILDING.md):
#   OPEN_FIELD=/path/to/open-field sh tests/run.sh      (run from the root of this repository)
# This proves logic only, never hardware behaviour.
set -e
: "${OPEN_FIELD:?set OPEN_FIELD to an open-field checkout}"
CXX=${CXX:-clang++}
T=$(mktemp -d)
python3 -I - "$T" "$OPEN_FIELD" <<'PY'
import re, sys
s = open(sys.argv[2] + '/module/build_r6e_card.h').read()
open(sys.argv[1] + '/build_r6e_card.h', 'w').write(re.sub(r'static_assert\(.*?\);', '', s, flags=re.S))
PY
$CXX -std=gnu++11 -O1 -I"$T" -Isrc -Wno-everything -o "$T/test_pocket" tests/test_pocket.cpp
"$T/test_pocket" | tee "$T/out" | grep -v "^ok" | tail -40
grep -q "ALL PASSED" "$T/out" && r=0 || r=1
rm -rf "$T"
exit $r
