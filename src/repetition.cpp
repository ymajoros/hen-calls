// Repetition rate of the pulses inside short notes, from 180 to 1500 Hz, without assuming a pitch above 400 Hz.
//   repetition <recordings.csv> <calls.csv> <wav dir> <results dir>   measures the notes found by analyse
//   repetition test                                                  known signals: pulses that make a resonance ring (CSV on stdout)
// A note counts as repetitive when its waveform repeats more regularly than noise of the same spectrum and envelope does (95th percentile, for each recording).
#include "dsp.hpp"
#include <array>
#include <fstream>
#include <future>
#include <map>
#include <random>
#include <sstream>
using std::string; using std::vector;
const double fs = 32000; const int LO = std::floor(fs / 1500), HI = std::ceil(fs / 180), W = std::lround(0.012 * fs);
struct Rng { std::mt19937_64 g; Rng(unsigned s) : g(s) {} double u() { return (g() >> 11) * 0x1p-53; } double n() { return std::sqrt(-2 * std::log(1 - u())) * std::cos(2 * PI * u()); } };
struct Rate { double hz = 0, r = 0; };

/// Normalised autocorrelation in 12 ms windows every 2 ms; the smoothest path of periods with the highest mean correlation; then the shortest whole fraction of that period that is nearly as good (85 %).
Rate track(const Vec& x, long a, long b) {
  vector<Vec> r;
  for (long c = a; c + W <= std::max(b, a + W) + 32; c += 64) {
    if (c - HI < 0 || c + W + HI + 2 >= (long)x.size()) continue;
    Vec q(HI + 2, -1); for (int L = LO - 1; L <= HI + 1; L++) { long d = c - L / 2; double s = 0, u = 0, v = 0; for (int i = 0; i < W; i++) { double p = x[d + i], w = x[d + i + L]; s += p * w; u += p * p; v += w * w; } q[L] = s / std::sqrt(u * v + 1e-30); }
    r.push_back(q);
  }
  if (r.empty()) return {};
  vector<Vec> D(r.size(), Vec(HI + 2, -1e9)); vector<vector<int>> B(r.size(), vector<int>(HI + 2, 0));
  auto best = [&](int top, double& score) {
    for (size_t t = 0; t < r.size(); t++) for (int L = LO; L <= top; L++) { double m = t ? -1e9 : 0; int w = L; if (t) for (int z = std::max(LO, int(L * .94) - 1); z <= std::min(top, int(L * 1.06) + 1); z++) if (D[t - 1][z] > m) { m = D[t - 1][z]; w = z; } D[t][L] = m + r[t][L]; B[t][L] = w; }
    size_t T = r.size() - 1; int L = LO; for (int z = LO; z <= top; z++) if (D[T][z] > D[T][L]) L = z;
    score = D[T][L] / r.size(); Vec p; for (int t = T; t >= 0; t--) { p.push_back(L); L = B[t][L]; } return quantile(p, .5);
  };
  double s, L = best(HI, s), top = s, F = L;
  for (int k = 6; k >= 2; k--) { int m = std::lround(L / k * 1.08); if (m <= LO + 1) continue; double s2, l = best(m, s2); if (s2 >= .85 * top && std::fabs(l * k / L - 1) < .1) { F = l; s = s2; break; } }
  return {fs / F, s};
}
Vec prepare(Vec x) { butter2(x, 250, fs, true); return x; }

/// Noise with the spectrum (smoothed over 400 Hz) and the envelope of one note; the note is centred at sample 4096.
Vec surrogate(const Vec& raw, const Vec& x, long a, long b, Rng& g) {
  const int n = 8192, h = std::lround(200 * n / fs); Vec p = frameSpectrum(raw, (a + b) / 2, std::max<long>(b - a, 800), n), c(p.size() + 1); for (size_t i = 0; i < p.size(); i++) c[i + 1] = c[i] + p[i];
  vector<std::complex<double>> z(n); for (auto& v : z) v = g.n();
  fft(z); for (int k = 0; k <= n / 2; k++) { int u = std::max(0, k - h), v = std::min<int>(p.size(), k + h + 1); z[k] *= std::sqrt((c[v] - c[u]) / (v - u)); if (k && k < n / 2) z[n - k] = std::conj(z[k]); }
  for (auto& v : z) v = std::conj(v);
  fft(z); Vec o(n); for (int i = 0; i < n; i++) { long j = (a + b) / 2 - n / 2 + i; double e = 0; int m = 0; for (long q = j - 80; q <= j + 80; q += 4) if (q >= 0 && q < (long)x.size()) { e += x[q] * x[q]; m++; } o[i] = z[i].real() * std::sqrt(m ? e / m : 0); }
  return prepare(o);
}

int test() {
  puts("true_low_hz,true_high_hz,snr_db,jitter_pct,attenuation,n,correct_pct,too_low_pct,too_high_pct,read_at_half_pct");
  const double band[][2] = {{220, 390}, {420, 800}, {800, 1250}}; const int n = 200; unsigned seed = 1;
  for (auto& bb : band) for (double snr : {15., 25.}) for (double j : {0., .04}) for (double att : {0., .2, .4, .6}) {
    if (att > 0 && j == 0) continue;
    Rng g(seed++); int ok = 0, lo = 0, hi = 0, half = 0;
    for (int i = 0; i < n; i++) {   // 45 ms; every pulse makes a resonance at 0.9-1.3 kHz ring for about 1.2 ms; pitch glides by up to 15 %; att weakens every other pulse
      double f = bb[0] * std::pow(bb[1] / bb[0], g.u()), rf = 900 + 400 * g.u(), gl = 1 + .3 * (g.u() - .5), t = .08; Vec x(6400, 0), rate; int m = 0;
      while (t < .125) { double A = (.75 + .25 * g.u()) * (m++ % 2 ? 1 - att : 1); long o = t * fs; for (int k = 0; k < 320; k++) if (o + k < 6400) x[o + k] += A * std::exp(-k / fs / .0012) * std::sin(2 * PI * rf * k / fs); double T = 1 / (f * std::pow(gl, (t - .1) / .045)) * (1 + j * g.n()); rate.push_back(1 / T); t += T; }
      double e = 0; for (double v : x) e += v * v; double sd = std::sqrt(e / 1440) * std::pow(10, -snr / 20); for (double& v : x) v += sd * g.n();
      double q = track(prepare(x), 2560, 4000).hz / quantile(rate, .5); if (q > .88 && q < 1.12) ok++; else if (q < 1) { lo++; half += q > .44 && q < .56; } else hi++;
    }
    printf("%.0f,%.0f,%.0f,%.0f,%.1f,%d,%.1f,%.1f,%.1f,%.1f\n", bb[0], bb[1], snr, 100 * j, att, n, 100. * ok / n, 100. * lo / n, 100. * hi / n, 100. * half / n);
  }
  return 0;
}

struct Note { double t, d, f400; Rate r; };
struct Out { string code, rows; int n = 0, rep = 0, low = 0, cmp = 0, high = 0, bg = 0, bgLow = 0; double limit = 0; Vec f; std::map<string, std::pair<double, Vec>> ex; };
Out measure(string code, string file, vector<Note> L) {
  Out o; o.code = code; o.n = L.size(); double rate = 0; Vec raw = readWav(file, rate), x = prepare(raw), noise; Rng g(1); if (rate != fs) { fprintf(stderr, "%s: 32 kHz expected\n", file.c_str()); exit(1); }
  for (auto& t : L) { long a = t.t * fs, b = (t.t + t.d) * fs, h = (b - a) / 2; for (int k = 0; k < 6; k++) noise.push_back(track(surrogate(raw, x, a, b, g), 4096 - h, 4096 + h).r); }
  o.limit = quantile(noise, .95);
  for (auto& t : L) {
    long a = t.t * fs, b = (t.t + t.d) * fs; t.r = track(x, a, b); bool rep = t.r.r > o.limit; char s[160]; snprintf(s, sizeof s, "%s,%.3f,%.0f,%.0f,%.3f,%.3f,%d\n", code.c_str(), t.t, 1000 * t.d, t.r.hz, t.r.r, o.limit, rep); o.rows += s; if (!rep) continue;
    o.rep++; o.f.push_back(t.r.hz); o.low += t.r.hz < 400; if (t.f400 > 0) { o.cmp++; o.high += t.f400 > 1.15 * t.r.hz; }
    for (string k : {"low", "high"}) if ((k == "low") == (t.r.hz < 400) && t.r.r > o.ex[k].first) { long c = (a + b) / 2 - 320; Vec w(x.begin() + c, x.begin() + c + 641); double m = 0; for (double v : w) m = std::max(m, std::fabs(v)); for (double& v : w) v /= m; o.ex[k] = {t.r.r, w}; }
  }
  // the same measurement where the program found no note
  for (double t = L[0].t; t < L.back().t; t += .05) { bool free = true; for (auto& z : L) if (t < z.t + z.d + .08 && t + .045 > z.t - .08) free = false; if (!free) continue; Rate r = track(x, t * fs, (t + .045) * fs); o.bg++; o.bgLow += r.r > o.limit && r.hz < 400; }
  return o;
}
int main(int c, char** v) {
  if (c == 2 && string(v[1]) == "test") return test();
  if (c != 5) { fprintf(stderr, "usage: repetition <recordings.csv> <calls.csv> <wav dir> <results dir> | repetition test\n"); return 1; }
  auto split = [](const string& l) { vector<string> t; std::stringstream s(l); string a; while (getline(s, a, ',')) t.push_back(a); return t; };
  std::map<string, string> file; vector<string> order; string l; { std::ifstream f(v[1]); getline(f, l); while (getline(f, l)) { auto t = split(l); order.push_back(t[0]); file[t[0]] = t[1]; } } order.push_back("S0"); file["S0"] = "S0";
  std::map<string, vector<Note>> L; { std::ifstream f(v[2]); getline(f, l); while (getline(f, l)) { auto t = split(l); if (t[1] == "short") L[t[0]].push_back({stod(t[2]), stod(t[3]) / 1000, t[8] == "--" ? 0 : stod(t[8]), {}}); } }
  vector<std::future<Out>> jobs; for (auto& k : order) if (L.count(k)) jobs.push_back(std::async(std::launch::async, measure, k, string(v[3]) + "/" + file[k] + ".wav", L[k]));
  const string R = string(v[4]) + "/"; std::ofstream csv(R + "repetition.csv"), sum(R + "repetition_summary.csv"), tab(R + "table_repetition.tex"), num(R + "repetition.tex");
  csv << "recording,t0,duration_ms,rate_hz,correlation,limit,repetitive\n"; sum << "recording,n,repetitive,median_hz,q25_hz,q75_hz,below_400,compared,search_400_too_high,background_windows,background_below_400\n";
  const std::map<string, string> name = {{"WM2", "WMC"}, {"US1", "USB"}, {"US2", "USC"}, {"US3", "USD"}, {"KH1", "KHB"}, {"KH2", "KHC"}, {"TH1", "THB"}, {"DE1", "DEB"}, {"DE2", "DEC"}, {"S0", "SA"}}; int A = 0, B = 0, C = 0, D = 0;
  for (auto& j : jobs) {
    Out o = j.get(); csv << o.rows; double m = quantile(o.f, .5), q1 = quantile(o.f, .25), q3 = quantile(o.f, .75); char s[400];
    snprintf(s, sizeof s, "%s,%d,%d,%.0f,%.0f,%.0f,%d,%d,%d,%d,%d\n", o.code.c_str(), o.n, o.rep, m, q1, q3, o.low, o.cmp, o.high, o.bg, o.bgLow); sum << s;
    bool wild = o.code[0] == 'K' || o.code[0] == 'T', syn = o.code == "S0"; if (syn) tab << "\\midrule\n";
    snprintf(s, sizeof s, "%s%s & %d & %d & %.0f & %.0f--%.0f & %d & %d/%d & %.0f \\\\\n", syn ? "Synthetic" : o.code.c_str(), wild ? "$^{j}$" : "", o.n, o.rep, m, q1, q3, o.low, o.high, o.cmp, o.bg ? 100. * o.bgLow / o.bg : 0); tab << s;
    const string n = name.count(o.code) ? name.at(o.code) : o.code; auto def = [&](string k, double z) { char b[80]; snprintf(b, sizeof b, "\\newcommand{\\Rep%s%s}{%.0f}\n", n.c_str(), k.c_str(), z); num << b; }; def("n", o.n); def("k", o.rep); def("hz", m); def("low", o.low); def("qa", q1); def("qb", q3); def("pct", 100. * o.rep / o.n);
    if (!syn) { if (o.low >= 0.1 * o.n) { A += o.high; B += o.cmp; } else { C += o.high; D += o.cmp; } }
    for (auto& [k, e] : o.ex) if ((o.code == "US1" && k == "low") || (o.code == "DE2" && k == "high") || syn) { std::ofstream w(R + "wave_" + o.code + "_" + k + ".dat"); w << "ms v\n"; for (size_t i = 0; i < e.second.size(); i++) { snprintf(s, sizeof s, "%.4f %.4f\n", 1000 * i / fs, e.second[i]); w << s; } }
  }
  num << "\\newcommand{\\RepLowHigh}{" << A << "}\n\\newcommand{\\RepLowCmp}{" << B << "}\n\\newcommand{\\RepHighHigh}{" << C << "}\n\\newcommand{\\RepHighCmp}{" << D << "}\n";
}
