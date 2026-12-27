# Decodes the rooster and hen clips of ESC-50 (https://github.com/karolpiczak/ESC-50, folder audio/) and checks the crow detector.
# Usage: sh src/crow_check.sh ESC-50/audio
mkdir -p build/esc50
for f in "$1"/*-1.wav "$1"/*-6.wav; do ffmpeg -nostdin -v error -y -i "$f" -ac 1 -ar 32000 -c:a pcm_f32le "build/esc50/$(basename "$f")"; done
./build/crow_check build/esc50 > results/crow_check.csv
