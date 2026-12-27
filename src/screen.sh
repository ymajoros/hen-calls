#!/bin/sh
# Sorts sound files with src/screen.cpp. Usage: sh src/screen.sh DIRECTORY (the files listed in data/screening.csv).
set -e; mkdir -p build/screen results
python3 -c "import csv; [print(r['file']) for r in csv.DictReader(open('data/screening.csv'))]" > build/screen/list.txt
xargs -P 4 -I{} sh -c 'o="build/screen/$2.wav"; [ -s "$o" ] || ffmpeg -nostdin -v error -y -i "$1/$2" -map 0:a:0 -ac 1 -ar 32000 -c:a pcm_f32le "$o"' _ "$1" {} < build/screen/list.txt
make -s build/screen_tool
xargs -P 4 -n 6 ./build/screen_tool build/screen < build/screen/list.txt | sort > build/screen/rows.csv
{ ./build/screen_tool; cat build/screen/rows.csv; } > results/screening_auto.csv
