# hen-calls

Acoustic measurements of clucks and long calls in open recordings of domestic chickens and red junglefowl, and a small synthesiser of these calls.

> **Work in progress: this is not the final version.** The recordings have been checked by ear by one listener only so far, so the measurements may change.

Not peer reviewed. The article is [article.pdf](https://ymajoros.github.io/hen-calls/article.pdf).

## The synthesiser

**[Play it in your browser](https://ymajoros.github.io/hen-calls/)**: single clucks, clucking and cackle, 60 different hens, a real hen to compare with, spectrogram, WAV download, and links that give back the same sound. The page is the single file [index.html](index.html), which also works offline once downloaded.

`synth/hencall3.js`, with the two files it uses (`hencall2.js`, `henphys.js`), has no dependencies and contains no recorded sound. To write a call to a WAV file (Node.js 18 or later):

```
node synth/render-call3.mjs clucks.wav type=series hen=7
node synth/render-call3.mjs cackle.wav type=cackle hen=12 seed=3
```

| Option | Meaning |
|---|---|
| `type` | `clucks` (a few, close together), `series` (clucking), `cackle` |
| `hen` | which bird: size, pitch, hoarseness and tempo |
| `seed` | same seed, same sound |
| `d` | length of the long note of the cackle (s) |
| `hoarse` | 0 to 1: hoarseness; by default it depends on the bird |
| `low` | `1`: low clucks, about 250-340 pulses per second; `0`: clear clucks near 800 Hz; by default it depends on the bird |
| `room` | 0 to 1: reflections of a small room |

```js
import { hencall3, HZ } from "./synth/hencall3.js";
const samples = hencall3({ type: "cackle", hen: 7, seed: 1 });   // 32 kHz
```

This is the third version. Its clucks come from the physical model described below and its long note from the signal-based second version (`synth/hencall2.js`); the combination was chosen by ear, by one listener. Its constants were set from measurements of recordings, among them the hen clips of ESC-50; none of these sounds is in it. Its clucks are of two kinds, clear or low and pulsed, both found in the recordings. It has not been tested in a listening experiment. The article describes it and compares it with the recordings (sections 6 and 7).

### The henograph

**[Open the henograph](https://ymajoros.github.io/hen-calls/henograph.html)** (in English, with a button for French): a simulated hen seen from outside and from inside. Eight sliders set the organs that make the sound (air sacs, membranes of the syrinx, trachea, beak, breathing), and the drawing and the voice change together.

It uses `synth/henphys.js`, an experimental physical model. The synthesiser above takes only its clucks from it. The role of the organs comes from the literature; the values of the settings are assumptions fitted to recordings, clucks and the long note need two different settings, and the settings of the henograph have not been checked by ear. The article describes the model as used for the clucks, not the henograph.

To change the pages, edit `web/page.html` or `web/henograph.html` and run `make index.html`. The real hens of the page (`web/real/`) are cut from a recording by Christoph Moning (clucks and cackle; iNaturalist [66788695](https://www.inaturalist.org/observations/66788695), CC BY) and one by damienxw (clucking; iNaturalist [336201886](https://www.inaturalist.org/observations/336201886), CC0), high-pass filtered at 250 Hz.

## Reproducing the article

```
make            # analysis, tables, figures, PDF
make analysis   # everything except the PDF
```

Needs a C++17 compiler, FFmpeg, Node.js, Python 3 and [Tectonic](https://tectonic-typesetting.github.io) (or `make TECTONIC=...`). The analysis takes a few minutes.

The crowing rules (`src/crow.hpp`) are checked separately, on the rooster and hen clips of [ESC-50](https://github.com/karolpiczak/ESC-50), which are not included here: `make crow ESC50=path/to/ESC-50/audio` writes `results/crow_check.csv`.

| Path | Content |
|---|---|
| `src/analyse.cpp`, `calls.hpp`, `dsp.hpp` | detection, measurements, figure panels |
| `src/screen.cpp`, `crow.hpp`, `crow_check.cpp` | sorting of the files before listening, crowing rules and their check |
| `src/check.cpp` | accuracy on artificial signals with known values |
| `src/check_pitch.cpp` | test of a 200 Hz lower limit for the pitch search (not adopted) |
| `src/repetition.cpp` | repetition rate of the pulses in short notes (180-1500 Hz), and its test on artificial signals |
| `src/render.mjs` | the synthetic calls that are analysed (fixed random seed) |
| `data/screening.csv` | the 66 files screened, with source, author, licence, decision and reason |
| `data/listening.csv` | answers of the check by ear of every measured note |
| `data/listening_stopped.csv` | answers of two listening sessions that were stopped early (file names are observation-sound numbers of iNaturalist) |
| `data/recordings.csv` | the 11 recordings kept and the segments analysed |
| `results/robustness.csv` | intervals, weight of each recording, effect of the settings |
| `results/pitch_limit.csv`, `check_pitch.csv` | pitch with a 400 and a 200 Hz lower limit, on the recordings and on artificial signals |
| `results/repetition.csv`, `repetition_summary.csv`, `check_repetition.csv` | repetition rate of every short note, per recording, and on artificial signals |
| `results/set_aside.csv` | short and long notes found by the program but not used |
| `results/`, `figures/` | output of the analysis |

## Licences

- **Code** (`src/`, `synth/`, `web/`, `index.html`, `henograph.html`, `Makefile`): MIT, see [LICENSE](LICENSE). Sounds you make with the synthesiser are yours to use freely.
- **Article, figures, tables and data** (`article.*`, `references.bib`, `figures/`, `results/`, `data/`): [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), Yannick Majoros.
- **Recordings** (`recordings/`): not covered by the two licences above. They belong to their authors and keep their own licences (public domain, CC0, CC BY, CC BY-SA 3.0). Authors, links and licences are in `data/screening.csv` and in Table 4 of the article. `3.ogg` ("Voice of Poland chicken", Nokia ST) is under CC BY-SA 3.0; the figure panels made from it (`figures/long_PL1a.png`, `figures/long_PL1b.png`) are shared under CC BY-SA 4.0.
