# hen-calls

Acoustic measurements of clucks and long calls in open recordings of domestic chickens and red junglefowl, and a small synthesiser of these calls.

> **Work in progress: this is not the final version.** The recordings have been checked by ear by one listener only so far, so the measurements may change. The synthesiser does not yet sound like real hens and is being reworked.

Not peer reviewed. The article is [article.pdf](https://ymajoros.github.io/hen-calls/article.pdf).

## The synthesiser

**[Play it in your browser](https://ymajoros.github.io/hen-calls/)**: eight calls, clucking and cackle phrases, settings, spectrogram, WAV download, and links that give back the same sound. Nothing to install. The page is the single file [index.html](index.html), which also works offline once downloaded.

`synth/hencall.js` is one JavaScript file without dependencies or recorded sound. To write a call to a WAV file (Node.js 18 or later):

```
node synth/render-call.mjs cluck.wav type=cluck f=700
node synth/render-call.mjs long.wav type=long f=650 d=1.5 throat=3
```

| Option | Meaning |
|---|---|
| `type` | `cluck`, `soft`, `hard`, `rising`, `trill`, `moan`, `rumble`, `long` |
| `f` | target frequency (Hz) |
| `d` | duration of long calls (s) |
| `throat` | 0 to 3: size, roughness and breathiness |
| `variant` | index of the variant within the type |

In a page or a program, `hencall(options)` returns the samples of one call as an array at 32 kHz (`HZ`):

```js
import { hencall, HZ } from "./synth/hencall.js";
const samples = hencall({ type: "cluck", f: 700 });
```

To change the page, edit `web/page.html` and run `make index.html`. The clucking and cackle phrases of the page are simple sequences of calls (0.2 s between notes, varied at random); they are not models of a recorded sequence.

The equations are in section 6 of the article, and the comparison with the recordings in section 7. Known departures: no fall in pitch at the opening of long calls, too much energy above 1.8 kHz, roughness that sets in too fast.

## Reproducing the article

```
make            # analysis, tables, figures, PDF
make analysis   # everything except the PDF
```

Needs a C++17 compiler, FFmpeg, Node.js, Python 3 and [Tectonic](https://tectonic-typesetting.github.io) (or `make TECTONIC=...`). The analysis takes about a minute on six threads.

The crowing rules (`src/crow.hpp`) are checked separately, on the rooster and hen clips of [ESC-50](https://github.com/karolpiczak/ESC-50), which are not included here: `make crow ESC50=path/to/ESC-50/audio` writes `results/crow_check.csv`.

| Path | Content |
|---|---|
| `src/analyse.cpp`, `calls.hpp`, `dsp.hpp` | detection, measurements, figure panels |
| `src/screen.cpp`, `crow.hpp`, `crow_check.cpp` | sorting of the files before listening, crowing rules and their check |
| `src/check.cpp` | accuracy on artificial signals with known values |
| `src/render.mjs` | the synthetic calls that are analysed (fixed random seed) |
| `data/screening.csv` | the 66 files screened, with source, author, licence, decision and reason |
| `data/listening.csv` | answers of the check by ear of every measured note |
| `data/listening_stopped.csv` | answers of two listening sessions that were stopped early (file names are observation-sound numbers of iNaturalist) |
| `data/recordings.csv` | the 11 recordings kept and the segments analysed |
| `results/`, `figures/` | output of the analysis |

## Licences

- **Code** (`src/`, `synth/`, `web/`, `index.html`, `Makefile`): MIT, see [LICENSE](LICENSE). Sounds you make with the synthesiser are yours to use freely.
- **Article, figures, tables and data** (`article.*`, `references.bib`, `figures/`, `results/`, `data/`): [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), Yannick Majoros.
- **Recordings** (`recordings/`): not covered by the two licences above. They belong to their authors and keep their own licences (public domain, CC0, CC BY, CC BY-SA 3.0). Authors, links and licences are in `data/screening.csv` and in Table 3 of the article. `3.ogg` ("Voice of Poland chicken", Nokia ST) is under CC BY-SA 3.0; the figure panels made from it (`figures/long_PL1a.png`, `figures/long_PL1b.png`) are shared under CC BY-SA 4.0.
