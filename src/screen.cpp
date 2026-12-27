// Sorts sound files before listening. Two rules, applied to the whole file:
//   1. at least 20 % of the energy above 300 Hz lies below 2.4 kHz (otherwise adult clucks cannot be measured);
//   2. at least five notes stand 15 dB above the background: short (20-150 ms), or long (200 ms or more) and periodic.
// It also counts crow-like phrases, see crow.hpp.
// This finds crowing, not males: roosters also cluck, and their clucks are not told from those of hens.
// The last word belongs to the listener, see listen.mjs.
// Usage: screen DIRECTORY FILE...   prints one CSV line per file and writes DIRECTORY/FILE.notes (start, end of each note, s).
#include "crow.hpp"
constexpr double LOW = 0.20, SNR = 15; constexpr int NOTES = 5;
int main(int n, char** v) {
  if (n < 3) { puts("file,seconds,low_share,short_notes,long_notes,crow_phrases,decision,reason"); return 0; }
  for (int i = 2; i < n; i++) {
    std::string path = std::string(v[1]) + "/" + v[i]; double fs, low = 0, tot = 0; Vec x = readWav(path + ".wav", fs);
    for (long c = 512; c < (long)x.size(); c += 4096) { Vec p = frameSpectrum(x, c, 1024, 1024); for (size_t k = 0; k < p.size(); k++) { double f = k * fs / 1024; if (f >= 300) tot += p[k]; if (f >= 300 && f < 2400) low += p[k]; } }
    Analyser a(x, fs, Params{}); int s = 0, l = 0; std::ofstream o(path + ".notes");
    for (auto& c : a.run(0, x.size() / fs)) { if (c.snr < SNR) continue; bool sh = c.dur() >= 0.02 && c.dur() < 0.15, lg = c.dur() >= 0.2 && c.clarity > 0.5; s += sh; l += lg; if (sh || lg) o << c.t0 << ' ' << c.t1 << '\n'; }
    bool okBand = low >= LOW * tot, okNotes = s + l >= NOTES;
    printf("%s,%.1f,%.2f,%d,%d,%d,%s,%s\n", v[i], x.size() / fs, low / (tot + 1e-30), s, l, x.size() / fs < 200 ? crows(x, fs) : 0, okBand && okNotes ? "listen" : "excluded", !okBand ? "little energy below 2.4 kHz" : !okNotes ? "fewer than five clear notes" : "");
  }
}
