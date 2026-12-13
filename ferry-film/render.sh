#!/bin/bash
# Render the 12 s picture: ./render.sh OUT.mp4 [width]  (4 parallel chunks, 288 frames)
set -eu
cd "$(dirname "$0")"
OUT=$1; W=${2:-1280}; H=$((W*9/16)); N=288; J=$(nproc)
mkdir -p build
clang++ -std=c++20 -O3 -march=native -fno-math-errno -ffp-contract=fast src/ferry.cpp -o build/ferry
tmp=$(mktemp -d build/.chunks.XXXX)
step=$(( (N+J-1)/J ))
for ((i=0;i<J;i++)); do
  s=$((i*step)); c=$(( s+step>N ? N-s : step )); [ $c -le 0 ] && continue
  ( ./build/ferry $W $H $s $c | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s ${W}x${H} -framerate 24 -i - \
      -c:v libx264 -preset slow -crf 14 -tune film -pix_fmt yuv420p -g 24 $tmp/c$i.mp4 ) &
done
wait
ls $tmp/c*.mp4 | sort -V | sed "s|^|file '$PWD/|;s|$|'|" > $tmp/list.txt
ffmpeg -hide_banner -loglevel error -y -f concat -safe 0 -i $tmp/list.txt -c copy "$OUT"
rm -r "$tmp"
ffprobe -v error -count_frames -show_entries stream=nb_read_frames,width,height,r_frame_rate -of csv=p=0 "$OUT"
