#!/bin/sh
# Decodes the kept recordings to mono 32 kHz 32-bit float WAV.
set -e; mkdir -p build/wav
tail -n +2 data/recordings.csv | tr -d '\r' | while IFS=, read -r code file rest; do
  f=$(ls recordings/"$file".* 2>/dev/null | head -1)
  ffmpeg -nostdin -v error -y -i "$f" -map 0:a:0 -ac 1 -ar 32000 -c:a pcm_f32le build/wav/"$file".wav
done
