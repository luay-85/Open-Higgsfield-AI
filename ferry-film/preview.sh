#!/bin/bash
# Render proof frames: ./preview.sh 0,96,150 [width]
set -eu
cd "$(dirname "$0")"
W=${2:-640}; H=$((W*9/16))
mkdir -p build proofs
clang++ -std=c++20 -O3 -march=native -fno-math-errno -ffp-contract=fast src/ferry.cpp -o build/ferry
for f in ${1//,/ }; do
  ./build/ferry $W $H $f 1 | ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s ${W}x${H} -i - -frames:v 1 proofs/f$(printf %03d $f).png &
done
wait
