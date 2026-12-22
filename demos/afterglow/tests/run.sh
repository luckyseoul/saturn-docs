#!/bin/sh
# Usage from demos/afterglow: tests/run.sh /path/to/mednafen_saturn_libretro.so /path/to/yabause_libretro.so /tmp/results
set -eu
beetle=${1:?Beetle Saturn core}
yabause=${2:?Yabause core}
out=${3:?Output directory}
mkdir -p "$out"
unset OPTIONS IPL STILLS NOIMAGE SKIP BUTTONS
export EVERY=120
# Optional CAPTURE=1 records only the first run, in NTSC.
STILLS='900 1800 2850 3780 4561 5730 6690' python3 tests/play.py "$beetle" 7270 "$out/show"
unset CAPTURE
OPTIONS='beetle_saturn_region=Europe' EVERY=280 python3 tests/play.py "$beetle" 6160 "$out/pal"
EVERY=345 python3 tests/play.py "$yabause" 7480 "$out/disc"
BUTTONS='100,3,8 630,3,10' NOIMAGE=1 python3 tests/play.py "$beetle" 1640 "$out/repeat"
BUTTONS='105,0,6 190,11,43 290,7,6 410,11,22 480,0,5 612,11,20 685,7,6 812,11,25 887,7,9 1011,11,34 1094,0,5 1294,11,40 1400,7,10 1600,11,80 1760,8,6 1830,6,6' \
    NOIMAGE=1 python3 tests/play.py "$beetle" 1930 "$out/pad"
BUTTONS='650,11,540 1730,11,530 2530,11,710 3510,11,630 4510,11,650 5390,11,730 6420,11,570' \
    NOIMAGE=1 STILLS='900 1800 2850 3780 4561 5730 6690' python3 tests/play.py "$beetle" 7010 "$out/compare"
if [ "${STRESS:-0}" = 1 ]; then
    # Repeat the finale, cross the interlaced chapter in both directions,
    # then leave the pad idle for a full automatic loop.
    BUTTONS='100,6,8 460,3,7 1810,3,5 2210,6,8 2420,6,8 2570,6,8 2710,7,8 2840,6,8 3050,7,8 3210,7,8 3460,7,8 3750,6,8 4040,7,8' \
        NOIMAGE=1 python3 tests/play.py "$beetle" 11630 "$out/stress"
fi
python3 tests/audit.py "$out"
