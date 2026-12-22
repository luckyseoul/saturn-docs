#!/bin/sh
# Run from demos/ram. Optional CAPTURE=1 retains raw NTSC recordings.
set -eu
beetle=${1:?Beetle Saturn libretro core}
yabause=${2:?Yabause libretro core}
out=${3:?Scratch directory}
record=${CAPTURE:-}
unset OPTIONS IPL STILLS NOIMAGE SKIP BUTTONS CAPTURE
play=../afterglow/tests/play.py
export EVERY=120 CART=4
for title in VESPERS BREAKWATER; do
    export DISC=dist/$title.cue
    root="$out/$title"
    mkdir -p "$root"
    CAPTURE="$record" python3 "$play" "$beetle" 4460 "$root/ntsc" &
    nt=$!
    OPTIONS=beetle_saturn_region=Europe python3 "$play" "$beetle" 3750 "$root/pal" &
    pal=$!
    python3 "$play" "$yabause" 4640 "$root/disc" &
    disc=$!
    for cart in 0 1 backup; do
        CART="$cart" python3 "$play" "$beetle" 90 "$root/refuse-$cart"
    done
    BUTTONS="540,3,9 628,7,33 704,6,32 791,3,8 860,0,8 910,11,8 960,4,19 1000,5,19 1060,7,38 1115,6,37 1200,8,7" \
        python3 "$play" "$beetle" 1300 "$root/pad"
    wait "$nt"
    wait "$pal"
    wait "$disc"
done
python3 tests/audit.py "$out"
