#!/bin/bash
# Test one fresh encode against its reference pictures and source audio.
set -euo pipefail
: "${CORE:?CORE must hold the path of mednafen_saturn_libretro.so}"
cd "$(dirname "$0")/.."
[ -f "out/$1/movie.yc" ] || { echo "Encode $1 first to generate out/$1/movie.yc" >&2; exit 1; }
FPS=$(PYTHONPATH=tests python3 -c 'import sys, svid; print(svid.Movie(sys.argv[1]).fps)' "$1")
make --no-print-directory -s check-host selftest "$1"
python3 tests/discs.py "$1"
python3 tests/selftest.py
python3 tests/check.py "$1" --encoder
python3 tests/check.py "$1" --encoder --pal
for p in 28 40; do
    make --no-print-directory -s slow PERCENT=$p MOVIE="$1"
    echo "$p% longer block rows"
    python3 tests/late.py SLOW "$FPS"
done
