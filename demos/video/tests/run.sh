#!/bin/bash
# tests/run.sh NAME   every check for a movie made by encode.sh. CORE is the path of mednafen_saturn_libretro.so.
set -e -o pipefail
: "${CORE:?CORE must hold the path of mednafen_saturn_libretro.so}"
cd "$(dirname "$0")/.."
[ -f "out/$1/movie.yc" ] || { echo "out/$1 has no reference pictures: run encode.sh for this movie first" >&2; exit 1; }
FPS=$(python3 -c 'import struct,sys; print(struct.unpack(">I", open(sys.argv[1], "rb").read(16)[12:])[0])' "movies/$1.VID")
make --no-print-directory -s selftest "$1"
python3 tests/claims.py
python3 tests/selftest.py
python3 tests/check.py "$1"
python3 tests/film.py "$1"
echo -n "PAL, "; python3 tests/late.py "$1" "$FPS" beetle_saturn_region=Europe
for p in 28 40; do
    make --no-print-directory -s slow PERCENT=$p MOVIE="$1" 2>/dev/null
    echo -n "$p% slower, "; python3 tests/late.py SLOW "$FPS"
done
rm -f dist/SLOW.* dist/SELFTEST.zip
