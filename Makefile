# make          : analysis, tables, figures, PDF
# make analysis : everything except the PDF
CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall
TECTONIC ?= tectonic
all: article.pdf index.html henograph.html
build/%: src/%.cpp src/calls.hpp src/dsp.hpp ; @mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $<
build/wav/done: ; sh src/decode.sh && touch $@
build/wav/synthetic_truth.csv: src/render.mjs synth/hencall3.js synth/hencall2.js synth/henphys.js build/wav/done ; node src/render.mjs synth/hencall3.js build/wav
results/numbers.tex: build/analyse build/check data/recordings.csv build/wav/synthetic_truth.csv ; @mkdir -p results figures && ./build/check > results/check.csv && ./build/analyse data/recordings.csv build/wav results
# Repetition rate of the pulses in short notes, 180-1500 Hz, and its test on known signals
results/repetition.tex: build/repetition results/numbers.tex ; ./build/repetition data/recordings.csv results/calls.csv build/wav results
results/check_repetition.csv: build/repetition ; @mkdir -p results && ./build/repetition test > $@
# Test of a lower limit for the pitch search (about 2 min); the verdict is printed
results/check_pitch.csv: build/check_pitch ; @mkdir -p results && ./build/check_pitch > $@
build/screen_tool: src/screen.cpp src/crow.hpp src/calls.hpp src/dsp.hpp ; @mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $<
# Crow detector: make crow ESC50=path/to/ESC-50/audio (not part of "all": the clips are not in this repository)
build/crow_check: src/crow_check.cpp src/crow.hpp src/calls.hpp src/dsp.hpp ; @mkdir -p build && $(CXX) $(CXXFLAGS) -std=c++20 -o $@ $<
crow: build/crow_check ; sh src/crow_check.sh $(ESC50)
analysis: results/numbers.tex results/check_pitch.csv results/repetition.tex results/check_repetition.csv
results/table_credits.tex: src/credits.py data/screening.csv data/recordings.csv ; @mkdir -p results && python3 src/credits.py
article.pdf: results/table_credits.tex article.tex references.bib results/numbers.tex results/repetition.tex ; $(TECTONIC) article.tex
index.html henograph.html: web/page.html web/henograph.html web/henograph.js web/build.mjs synth/hencall2.js synth/henphys.js synth/hencall3.js ; node web/build.mjs
.PHONY: all analysis crow
