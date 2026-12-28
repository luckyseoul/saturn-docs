#!/bin/bash
# encode.sh INPUT NAME [FPS] [KB/s] [START] [SECONDS]
# Any video ffmpeg can read -> movies/NAME.VID. Then "make NAME" puts it on a disc.
#   NAME     capital letters, digits and _, it is also the name of the disc
#   FPS      15, 24 (default), 25 (pal), or 30. See ./encode.sh --profiles
#   KB/s     optional target average including stereo sound
#   START    where to begin, and SECONDS how long, for a part of the input
#   SHAPE=fit      keep the whole picture, black bars where it is not 4:3 (default)
#   SHAPE=fill     crop to 4:3 and fill the screen
#   SHAPE=stretch  use every pixel as is, for captures that are already 320x224 or a multiple
#   MOTION_COST    override the profile's four-vector penalty, in virtual bytes
# out/NAME keeps the reference picture and sound that the tests compare with.
set -euo pipefail
profile() {
    case ${1,,} in
        15|15fps) FPS=15 SPF=2304 KBS=283 COST=0;;
        24|24fps) FPS=24 SPF=1344 KBS=283 COST=0;;
        25|25fps|pal) FPS=25 SPF=1360 KBS=280 COST=0;;
        30|30fps) FPS=30 SPF=1152 KBS=255 COST=16;;
        *) echo "Choose 15, 24, 25 (pal) or 30 fps" >&2; exit 1;;
    esac
}
if [[ $# == 1 && $1 == --profiles ]]; then
    echo "ChromaLift 320x224   KB/s including sound   Stereo Hz   Four-vector cost"
    for preset in 15 24 25 30; do
        profile "$preset"
        printf '%2d fps%22d%21d%16d\n' "$FPS" "$KBS" "$((SPF * FPS))" "$COST"
    done
    echo "Usage  $0 INPUT NAME [15|24|25|30] [KB/s] [START] [SECONDS]"
    exit 0
fi
if (( $# < 2 || $# > 6 )); then
    echo "usage: $0 INPUT NAME [FPS] [KB/s] [START] [SECONDS]" >&2
    exit 1
fi
IN=$(realpath -- "$1")
NAME=$2
[[ $NAME =~ ^[A-Z0-9_]{1,32}$ ]] || { echo "NAME: capital letters, digits and _ only" >&2; exit 1; }
profile "${3:-24}"
KBS=${4:-$KBS}
export MOTION_COST=${MOTION_COST:-$COST} SPF
VIDEO_MIN=$(( (SPF + 8) * FPS / 1000 + 2 ))
if [[ ! $MOTION_COST =~ ^[0-9]{1,3}$ ]]; then
    echo "MOTION_COST must be an integer from 0 to 999" >&2
    exit 1
fi
if ! [[ $KBS =~ ^[1-9][0-9]{1,2}$ ]] || (( KBS < VIDEO_MIN || KBS > 290 )); then
    echo "Choose an integer rate from $VIDEO_MIN to 290 KB/s including sound" >&2
    exit 1
fi
CUT=()
if [[ -n ${5:-} ]]; then CUT+=(-ss "$5"); fi
if [[ -n ${6:-} ]]; then CUT+=(-t "$6"); fi
cd "$(dirname "$0")"; OUT=out/$NAME; mkdir -p build movies "$OUT"
# The encoder parallelizes over 14 rows. Large thread pools waste time at each
# frame boundary. Use private executables when two different clips encode at once.
export OMP_NUM_THREADS=${OMP_NUM_THREADS:-6}
gcc -O3 -march=native -fopenmp -ffast-math encoder/enc.c -o "$OUT/enc" -lm
gcc -O2 encoder/adpcm.c -o "$OUT/adpcm"
RATE=$((SPF * FPS))
echo "ChromaLift $FPS fps, $KBS KB/s target, $RATE Hz stereo, four-vector cost $MOTION_COST"
probe() { ffprobe -v error -select_streams v:0 -show_entries stream=$1 -of default=nw=1:nk=1 "$IN" | sed -n 1p; }
case $(probe color_space) in
    bt709) MATRIX=bt709;; smpte170m|bt470bg|fcc) MATRIX=bt601;; *) [ "$(probe height)" -ge 720 ] && MATRIX=bt709 || MATRIX=bt601;;
esac
TAIL="flags=area:in_color_matrix=$MATRIX,format=rgb24"
case ${SHAPE:-fit} in
    fit) VF="scale=w='if(gte(dar,4/3),320,2*round(120*dar))':h='if(gte(dar,4/3),2*round(448/3/dar),224)':$TAIL,pad=320:224:(ow-iw)/2:(oh-ih)/2";;
    fill) VF="crop=w='if(gte(dar,4/3),iw*4/3/dar,iw)':h='if(gte(dar,4/3),ih,ih*dar*3/4)',scale=320:224:$TAIL";;
    stretch) VF="scale=320:224:$TAIL";;
    *) echo "SHAPE is fit, fill or stretch" >&2; exit 1;;
esac
# An input-side cut can include an extra frame after rate conversion.
ffmpeg -v error -y "${CUT[@]}" -i "$IN" -an -vf "fps=$FPS:start_time=0,$VF" \
    ${6:+-t "$6"} -f rawvideo "$OUT/source.rgb"
N=$(($(stat -c %s "$OUT/source.rgb") / 215040))
(( N > 0 )) || { echo "Input interval has no video frames" >&2; exit 1; }
LENGTH=$(python3 -c "print($N/$FPS)")
if [ -n "$(ffprobe -v error -select_streams a:0 -show_entries stream=index -of csv=p=0 "$IN")" ]; then
    # Preserve an audio track that starts later than the picture, including after a cut.
    ffmpeg -v error -y "${CUT[@]}" -i "$IN" -vn -ar $RATE -ac 2 \
        -af "apad,aresample=$RATE:first_pts=0" -t "$LENGTH" -f s16le "$OUT/movie.pcm"
else
    ffmpeg -v error -y -f lavfi -i anullsrc=r=$RATE:cl=stereo -t "$LENGTH" -f s16le "$OUT/movie.pcm"
fi
"$OUT/adpcm" "$SPF" < "$OUT/movie.pcm" > "$OUT/movie.adp"
"$OUT/enc" "$OUT/source.rgb" "$N" $((KBS - (SPF + 8) * FPS / 1000 - 1)) 6 "$OUT/movie" "$FPS" \
    2>&1 | tee "$OUT/encode.log" | grep --line-buffered -vE '^(scene |cut at |training vectors:|  reseeded )'
python3 tools/mux.py "$OUT/movie" "$OUT/movie.adp" $SPF $RATE $FPS "movies/$NAME.VID"
