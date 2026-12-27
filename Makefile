# make          : analysis, tables, figures, PDF
# make analysis : everything except the PDF
CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall
TECTONIC ?= tectonic
all: article.pdf index.html
build/%: src/%.cpp src/calls.hpp src/dsp.hpp ; @mkdir -p build && $(CXX) $(CXXFLAGS) -o $@ $<
build/wav/done: ; sh src/decode.sh && touch $@
build/wav/synthetic_truth.csv: src/render.mjs synth/hencall.js build/wav/done ; node src/render.mjs synth/hencall.js build/wav
results/numbers.tex: build/analyse build/check data/recordings.csv build/wav/synthetic_truth.csv ; @mkdir -p results figures && ./build/check > results/check.csv && ./build/analyse data/recordings.csv build/wav results
analysis: results/numbers.tex
results/table_credits.tex: src/credits.py data/screening.csv data/recordings.csv ; @mkdir -p results && python3 src/credits.py
article.pdf: results/table_credits.tex article.tex references.bib results/numbers.tex ; $(TECTONIC) article.tex
index.html: web/page.html web/build.mjs synth/hencall.js ; node web/build.mjs
.PHONY: all analysis
