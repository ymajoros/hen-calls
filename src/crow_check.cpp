// Checks the crow detector on the rooster (class 1) and hen (class 6) clips of ESC-50, decoded by crow_check.sh.
// Prints: clips flagged with the limits of crow.hpp; the same with pink noise added; and a cross-validation in which the settings
// and the limits are set again without one source recording, then applied to it. Usage: crow_check DIRECTORY
#include "crow.hpp"
#include <filesystem>
#include <random>
#include <set>
struct Clip { std::string name, source; bool rooster; Vec x; std::vector<std::vector<Phrase>> grid; };
struct Rule { size_t k; Limits m; };
constexpr double S[4] = {0.15, 0.03, 0.05, 40}, LONG = 0.3;                           // comfortable margin for each limit
static void feats(const Phrase& p, double* v) { v[0] = p.seconds; v[1] = p.filled; v[2] = p.periodic; v[3] = p.pitch; }
static Rule train(const std::vector<Clip>& C, const std::string& without) {           // widest gap between classes; limits halfway into it
  Rule best{0, {}}; std::pair<int, double> top{-1000, -1e9};
  for (size_t k = 0; k < C[0].grid.size(); k++) {
    double lo[4] = {1e9, 1e9, 1e9, 1e9}, hi = 0, g = 3, v[4]; int miss = 0;
    for (auto& c : C) if (c.rooster && c.source != without) {
      const Phrase* m = nullptr; double loud = -1e9; for (auto& p : c.grid[k]) loud = std::max(loud, p.peak);
      double file = -1e9; for (auto& p : c.grid[0]) file = std::max(file, p.peak); loud = std::max(loud, file);
      for (auto& p : c.grid[k]) if (p.whole && p.peak >= loud - 0.1 && (!m || p.seconds > m->seconds)) m = &p;
      if (!m) { miss++; continue; } feats(*m, v); for (int i = 0; i < 4; i++) lo[i] = std::min(lo[i], v[i]); hi = std::max(hi, m->seconds);
    }
    for (auto& c : C) if (!c.rooster && c.source != without) for (auto& p : c.grid[k]) if (p.whole) { feats(p, v); double d = (v[0] - hi) / LONG; for (int i = 0; i < 4; i++) d = std::max(d, (lo[i] - v[i]) / S[i]); g = std::min(g, d); }
    if (std::pair<int, double> s{-miss, g}; s > top) { top = s; double h = std::max(0.0, g) / 2; best = {k, {lo[0] - h * S[0], hi + h * LONG, lo[1] - h * S[1], lo[2] - h * S[2], lo[3] - h * S[3]}}; }
  }
  return best;
}
int main(int, char** v) {
  std::vector<Clip> C; std::vector<std::filesystem::path> files; for (auto& f : std::filesystem::directory_iterator(v[1])) if (f.path().extension() == ".wav") files.push_back(f.path());
  std::sort(files.begin(), files.end()); double fs = 0; std::set<std::string> sources;
  for (auto& f : files) { std::string s = f.stem(); size_t a = s.find('-'), b = s.find('-', a + 1); bool r = s.ends_with("-1"); if (!r && !s.ends_with("-6")) continue; C.push_back({s, s.substr(a + 1, b - a - 1), r, readWav(f, fs), {}}); sources.insert(C.back().source); }
  std::mt19937 rng(1); std::normal_distribution<double> w; Vec pink; double s0 = 0, s1 = 0, s2 = 0, e = 0;
  for (int i = 0; i < 5 * fs; i++) { double u = w(rng); s0 = .99765 * s0 + u * .0990460; s1 = .963 * s1 + u * .2965164; s2 = .57 * s2 + u * 1.0526913; pink.push_back(s0 + s1 + s2 + u * .1848); e += pink.back() * pink.back(); }
  e = std::sqrt(e / pink.size()); puts("test,rooster_flagged,rooster_clips,hen_flagged,hen_clips");
  auto line = [&](const char* name, auto flag) { int f[2] = {}, n[2] = {}; for (auto& c : C) { n[c.rooster]++; f[c.rooster] += flag(c); } printf("%s,%d,%d,%d,%d\n", name, f[1], n[1], f[0], n[0]); };
  line("as recorded", [&](Clip& c) { return crows(c.x, fs) > 0; });
  for (int db : {30, 20}) line(("noise " + std::to_string(db) + " dB below the loudest 20 ms").c_str(), [&](Clip& c) {
    double m = 0; size_t B = fs / 50; for (size_t i = 0; i + B <= c.x.size(); i += B) { double p = 0; for (size_t j = i; j < i + B; j++) p += c.x[j] * c.x[j]; m = std::max(m, std::sqrt(p / B)); }
    Vec y = c.x; double g = m * std::pow(10, -db / 20.0) / e; for (size_t i = 0; i < y.size(); i++) y[i] += g * pink[i % pink.size()]; return crows(y, fs) > 0; });
  for (auto& c : C) { PhraseFinder p(c.x, fs); for (double margin : {2, 3, 4}) for (double drop : {18, 19, 20, 21, 22}) for (long gap : {150, 175, 200, 225, 250}) c.grid.push_back(p.find(drop, gap, margin)); }
  std::map<std::string, Rule> rule; for (auto& s : sources) rule[s] = train(C, s);
  line(("cross-validation over " + std::to_string(sources.size()) + " sources").c_str(), [&](Clip& c) { auto& r = rule[c.source]; for (auto& p : c.grid[r.k]) if (p.crow(r.m)) return true; return false; });
}
