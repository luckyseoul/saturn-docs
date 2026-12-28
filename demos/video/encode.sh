#!/bin/bash
# encode.sh INPUT NAME [FPS] [KB/s] [START] [SECONDS]
# Any video ffmpeg can read -> movies/NAME.VID. Then "make NAME" puts it on a disc.
#   NAME     capital letters, digits and _, it is also the name of the disc
#   FPS      24 (default) or 30
#   KB/s     most the stream may average, sound included. 283 at 24 fps, 255 at 30 fps where the CPUs are the tighter limit
#   START    where to begin, and SECONDS how long, for a part of the input
#   SHAPE=fit      keep the whole picture, black bars where it is not 4:3 (default)
#   SHAPE=fill     crop to 4:3 and fill the screen
#   SHAPE=stretch  use every pixel as is, for captures that are already 320x224 or a multiple
# out/NAME keeps the reference picture and sound that the tests compare with.
set -e -o pipefail
IN=$(realpath "$1") NAME=$2 FPS=${3:-24}
[[ $NAME =~ ^[A-Z0-9_]{1,32}$ ]] || { echo "NAME: capital letters, digits and _ only" >&2; exit 1; }
KBS=${4:-$([ $FPS = 30 ] && echo 255 || echo 283)}
case $FPS in 24) SPF=1344;; 30) SPF=1152;; *) echo "FPS must be 24 or 30" >&2; exit 1;; esac
[ "$KBS" -le 290 ] || { echo "over 290 KB/s a double speed drive cannot keep up" >&2; exit 1; }
CUT=(${5:+-ss $5} ${6:+-t $6})
cd "$(dirname "$0")"; OUT=out/$NAME; mkdir -p build movies "$OUT"
gcc -O3 -march=native -fopenmp -ffast-math encoder/enc.c -o build/enc -lm
gcc -O2 encoder/adpcm.c -o build/adpcm
RATE=$((SPF * FPS))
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
ffmpeg -v error -y "${CUT[@]}" -i "$IN" -an -vf "fps=$FPS,$VF" -f rawvideo "$OUT/source.rgb"
N=$(($(stat -c %s "$OUT/source.rgb") / 215040))
LENGTH=$(python3 -c "print($N/$FPS)")
if [ -n "$(ffprobe -v error -select_streams a:0 -show_entries stream=index -of csv=p=0 "$IN")" ]; then
    ffmpeg -v error -y "${CUT[@]}" -i "$IN" -vn -ar $RATE -ac 2 -af apad -t "$LENGTH" -f s16le "$OUT/movie.pcm"
else
    ffmpeg -v error -y -f lavfi -i anullsrc=r=$RATE:cl=stereo -t "$LENGTH" -f s16le "$OUT/movie.pcm"
fi
build/adpcm $SPF < "$OUT/movie.pcm" > "$OUT/movie.adp"
build/enc "$OUT/source.rgb" $N $((KBS - (SPF + 8) * FPS / 1000 - 1)) 6 "$OUT/movie" $FPS 2>&1 | grep --line-buffered -E '^pass|PSNR'
python3 tools/mux.py "$OUT/movie" "$OUT/movie.adp" $SPF $RATE $FPS "movies/$NAME.VID"
