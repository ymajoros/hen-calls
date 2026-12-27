// Reproduces every number, table and figure panel. Usage: analyse data/recordings.csv build/wav results
#include "calls.hpp"
#include <map>
#include <sstream>
#include <thread>
#include <atomic>
using std::string; using std::vector;
static vector<string> split(const string& s, char d) { vector<string> o; string t; std::istringstream i(s); while (std::getline(i, t, d)) o.push_back(t); return o; }
struct Rec { string code, file, taxon, sex, use; vector<string> sensRows; vector<std::pair<double, double>> okS, okL; vector<std::pair<double, double>> seg; vector<Call> shorts, longs; Vec ioi, ioiP, spS, spL; double secs = 0; bool synth = false; };
static const double SNR = 15;
static const int NF = Analyser::NF;

static void addSpectrum(Vec& acc, const Analyser& A, const Call& c) {   // background-subtracted, each call normalised to unit energy
  Vec s(NF / 2 + 1, 0); for (double t = c.t0 + 0.004; t < c.t1; t += 0.008) { Vec p = frameSpectrum(A.x, std::lround(t * A.fs), 1024, NF); for (size_t k = 0; k < s.size(); k++) s[k] += p[k]; }
  double n = std::max(1.0, std::ceil((c.dur() - 0.004) / 0.008)), e = 0; for (size_t k = 0; k < s.size(); k++) { s[k] = std::max(0.0, s[k] / n - A.bg[k]); double f = A.hz(k); if (f > 300 && f < 6000) e += s[k]; }
  if (acc.empty()) acc.assign(s.size(), 0); for (size_t k = 0; k < s.size(); k++) acc[k] += s[k] / (e + 1e-30);
}

static bool inside(const vector<std::pair<double, double>>& w, const Call& c) { if (w.empty()) return true; for (auto [a, b] : w) if (c.t0 > a - 0.05 && c.t1 < b + 0.05) return true; return false; }

// "Opening" of a long note: the instant with the largest rise of the level above 1.8 kHz (medians over 100 ms on each side).
// "fall" is the largest drop found the same way: the reference for a rise that is positive by construction.
struct Open { double at, rise, f0, f1, s0, s1, fall = -1e9; int i = -1; };
static Open opening(const Call& c) {
  Open o{NAN, -1e9, NAN, NAN, NAN, NAN}; const int H = 10; auto& f = c.fr; auto med = [&](int a, int b, int w) { Vec v; for (int i = std::max(0, a); i < std::min<int>(b, f.size()); i++) { double u = w == 0 ? 10 * std::log10(f[i].high + 1e-6) : w == 1 ? (f[i].clarity > 0.6 ? f[i].f0 : NAN) : f[i].sub; if (u == u) v.push_back(u); } return v; };
  for (int i = H; i + H < (int)f.size(); i++) { double d = quantile(med(i, i + H, 0), .5) - quantile(med(i - H, i, 0), .5); if (d > o.rise) { o.rise = d; o.at = i; } o.fall = std::max(o.fall, -d); }
  if (o.at != o.at) return o; int i = o.i = o.at; auto fr = [](Vec v) { if (v.size() < 3) return (double)NAN; double n = 0; for (double u : v) n += u > 10; return n / v.size(); };
  o.f0 = quantile(med(i - H - 2, i - 2, 1), .5); o.f1 = quantile(med(i + 2, i + 2 + H, 1), .5); o.s0 = fr(med(0, i, 2)); o.s1 = fr(med(i, f.size(), 2)); o.at = (f[i].t - c.t0) / c.dur(); return o;
}

static void analyse(Rec& r, const Vec& x, double fs, Params P) {
  Params Q = P; Q.drop = 25; Q.gap = 0.040;
  for (auto [a, b] : r.seg) {
    r.secs += b - a; Analyser A(x, fs, P), B(x, fs, Q); auto core = A.run(a, b), ext = B.run(a, b); vector<Call> L;
    for (auto& e : ext) for (auto& c : core) if (r.use.find('L') != string::npos && inside(r.okL, c) && c.dur() >= 0.2 && c.clarity > 0.5 && c.snr >= SNR && c.t0 >= e.t0 - 0.01 && c.t1 <= e.t1 + 0.01) { L.push_back(e); break; }
    for (auto& e : L) addSpectrum(r.spL, B, e);
    vector<Call> S; for (auto& c : core) { bool in = false; for (auto& e : L) in |= c.t0 < e.t1 + 0.15 && c.t1 > e.t0; if (!in && r.use.find('S') != string::npos && inside(r.okS, c) && c.dur() >= 0.02 && c.dur() < 0.15 && c.snr >= SNR) { S.push_back(c); addSpectrum(r.spS, A, c); } }
    for (size_t i = 1; i < S.size(); i++) { double d = S[i].t0 - S[i - 1].t0; bool cut = false; for (auto& e : L) cut |= e.t0 < S[i].t0 && e.t1 > S[i - 1].t0; if (d < 0.6 && !cut) { r.ioi.push_back(d); if (S[i].f0 == S[i].f0 && S[i - 1].f0 == S[i - 1].f0) r.ioiP.push_back(d); } }
    r.shorts.insert(r.shorts.end(), S.begin(), S.end()); r.longs.insert(r.longs.end(), L.begin(), L.end());
  }
}
template <class F> static Vec col(const vector<Call>& v, F f) { Vec o; for (auto& c : v) { double u = f(c); if (u == u) o.push_back(u); } return o; }
static string num(double v, int d) { if (v != v) return "--"; char b[32]; snprintf(b, 32, "%.*f", d, v); return b; }
static string iqr(const Vec& v, double k, int d) { return v.empty() ? "--" : num(k * quantile(v, .5), d) + " (" + num(k * quantile(v, .25), d) + "--" + num(k * quantile(v, .75), d) + ")"; }

static void panel(const string& path, const Vec& raw, double fs, double from, double len, int win) {   // grey spectrogram, 0-5 kHz, 50 dB below the panel maximum
  const int W = 900, H = 300; Vec x = raw; butter2(x, 250, fs, true); vector<Vec> c; double top = 0;
  for (int i = 0; i < W; i++) { c.push_back(frameSpectrum(x, std::lround((from + len * (i + .5) / W) * fs), win, 4096)); for (int k = 300 * 4096 / fs; k < 5000 * 4096 / fs; k++) top = std::max(top, c.back()[k]); }
  vector<uint8_t> g(W * H); for (int i = 0; i < W; i++) for (int j = 0; j < H; j++) { double k = (H - 1 - j + .5) / H * 5000 * 4096 / fs; int q = k; double v = dB(c[i][q] + (k - q) * (c[i][q + 1] - c[i][q])) - dB(top); g[j * W + i] = std::lround(255 * std::min(1.0, std::max(0.0, -v / 50))); }
  writePng(path, W, H, g);
}

int main(int, char** v) {
  string rec = v[1], wav = v[2], out = v[3]; Params P; vector<Rec> R; std::map<string, Vec> X; double fs = 0;
  { std::ifstream f(rec); string l; std::getline(f, l); while (std::getline(f, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); auto c = split(l, ','); Rec r; r.code = c[0]; r.file = c[1]; r.taxon = c[2]; r.sex = c[3]; for (auto& s : split(c[4], ';')) { auto t = split(s, '-'); r.seg.push_back({stod(t[0]), stod(t[1])}); } r.use = c[5]; R.push_back(r); } }
  { Rec r; r.code = r.file = "S0"; r.taxon = "synthetic"; r.synth = true; r.use = "SL"; std::ifstream f(wav + "/synthetic_truth.csv"); string l; while (std::getline(f, l)) { auto c = split(l, ','); if (c[0] == r.code) (c[3] == "short" ? r.okS : r.okL).push_back({stod(c[1]), stod(c[1]) + stod(c[2])}); } R.push_back(r); }
  std::ofstream calls(out + "/calls.csv"), frames(out + "/long_frames.csv"), sum(out + "/summary.csv"), mac(out + "/numbers.tex"), sens(out + "/sensitivity.csv"), opens(out + "/openings.csv");
  opens << "recording,call,position,rise_db,f0_before,f0_after,subharmonic_before,subharmonic_after,largest_fall_db\n";
  calls << "recording,kind,t0,duration_ms,snr_db,peak_hz,median_hz,share_600_1200,f0_hz,clarity\n"; frames << "recording,call,time,f0,clarity,subharmonic_db,high_share\n"; sum << "recording,seconds,n_short,short_ms,ioi_ms,n_ioi,short_peak_hz,short_share,n_long,long_ms,long_f0,long_share\n";
  sens << "recording,drop_db,n_short,short_ms_median\n";
  std::ofstream tS(out + "/table_short.tex"), tL(out + "/table_long.tex");
  for (auto& r : R) { X[r.code] = readWav(wav + "/" + r.file + ".wav", fs); if (r.synth) r.seg = {{0, X[r.code].size() / fs}}; }
  { std::atomic<size_t> next{0}; vector<std::thread> T; for (int t = 0; t < 6; t++) T.emplace_back([&] { for (size_t i; (i = next++) < R.size();) { Rec& r = R[i]; const Vec& x = X.at(r.code); Rec q = r; analyse(r, x, fs, P); for (double d : {6., 10., 15.}) { Params Q = P; Q.drop = d; Rec u = d == 10 ? r : q; if (d != 10) analyse(u, x, fs, Q); r.sensRows.push_back(r.code + "," + num(d, 0) + "," + std::to_string(u.shorts.size()) + "," + num(1000 * quantile(col(u.shorts, [](auto& c) { return c.dur(); }), .5), 0)); } } }); for (auto& t : T) t.join(); }
  for (auto& r : R) {
    for (auto& l : r.sensRows) sens << l << '\n';
    for (auto& c : r.shorts) calls << r.code << ",short," << num(c.t0, 3) << ',' << num(c.dur() * 1000, 0) << ',' << num(c.snr, 1) << ',' << num(c.peakHz, 0) << ',' << num(c.medHz, 0) << ',' << num(c.share, 3) << ',' << num(c.f0, 0) << ',' << num(c.clarity, 2) << '\n';
    int k = 0; Vec oa, od, ofa, of, os0, os1; int no = 0, fall = 0, sup = 0, octx = 0, fa = 0, fo = 0;
    for (auto& c : r.longs) {
      calls << r.code << ",long," << num(c.t0, 3) << ',' << num(c.dur() * 1000, 0) << ',' << num(c.snr, 1) << ',' << num(c.peakHz, 0) << ',' << num(c.medHz, 0) << ',' << num(c.share, 3) << ',' << num(c.f0, 0) << ',' << num(c.clarity, 2) << '\n';
      for (auto& z : c.fr) frames << r.code << ',' << k << ',' << num((z.t - c.t0) / c.dur(), 3) << ',' << num(z.f0, 0) << ',' << num(z.clarity, 2) << ',' << num(z.sub, 1) << ',' << num(z.high, 3) << '\n';
      Open o = opening(c); k++; double ch = o.f1 / o.f0 - 1; opens << r.code << ',' << k - 1 << ',' << num(o.at, 2) << ',' << num(o.rise, 1) << ',' << num(o.f0, 0) << ',' << num(o.f1, 0) << ',' << num(o.s0, 2) << ',' << num(o.s1, 2) << ',' << num(o.fall, 1) << '\n';
      if (o.rise == o.rise && o.rise > -1e8) { oa.push_back(o.at); od.push_back(o.rise); ofa.push_back(o.fall); for (int j = o.i; j < (int)c.fr.size(); j++) if (c.fr[j].clarity > 0.6 && o.f0 == o.f0) { fa++; double u = c.fr[j].f0 / o.f0; fo += u > 1.75 || u < 0.58; } if (ch == ch && (ch < -0.42 || ch > 0.75)) octx++; /* octave switch of the tracker, not a glide */ else if (ch == ch) { no++; of.push_back(ch); fall += ch < -0.03; } if (o.s0 == o.s0 && o.s1 == o.s1) { os0.push_back(o.s0); os1.push_back(o.s1); sup += o.s1 > o.s0; } }
    }
    Vec du = col(r.shorts, [](auto& c) { return c.dur(); }), pk = col(r.shorts, [](auto& c) { return c.peakHz; }), sh = col(r.shorts, [](auto& c) { return c.share; }), dl = col(r.longs, [](auto& c) { return c.dur(); }), fl = col(r.longs, [](auto& c) { return c.f0; }), sl = col(r.longs, [](auto& c) { return c.share; });
    Vec mf = col(r.shorts, [](auto& c) { return c.medHz; }), vo = col(r.shorts, [](auto& c) { return c.f0; });
    auto q = [](const Vec& u, double m, int d) { return num(m * quantile(u, .5), d); };
    sum << r.code << ',' << num(r.secs, 1) << ',' << du.size() << ',' << q(du, 1000, 0) << ',' << q(r.ioi, 1000, 0) << ',' << r.ioi.size() << ',' << q(pk, 1, 0) << ',' << q(sh, 1, 2) << ',' << dl.size() << ',' << q(dl, 1000, 0) << ',' << q(fl, 1, 0) << ',' << q(sl, 1, 2) << '\n';
    auto sgn = [](string s) { return s == "-0" ? string("0") : s[0] == '-' && s[1] != '-' ? "$-$" + s.substr(1) : s; };
    string name = r.synth ? string("Synthetic") : r.code + (r.taxon == "junglefowl" ? "$^{j}$" : "");
    if (r.code == "S0") { tS << "\\midrule\n"; tL << "\\midrule\n"; }
    if (du.size() >= 5) tS << name << " & " << du.size() << " & " << iqr(du, 1000, 0) << " & " << (r.synth || r.ioi.size() < 5 ? "--" : std::to_string(r.ioi.size())) << " & " << (r.synth || r.ioi.size() < 5 ? "--" : iqr(r.ioi, 1000, 0)) << " & " << iqr(pk, 1, 0) << " & " << q(mf, 1, 0) << " & " << iqr(sh, 100, 0) << " & " << num(100. * vo.size() / du.size(), 0) << " \\\\\n";
    if (dl.size() >= 2) tL << name << " & " << dl.size() << " & " << iqr(dl, 1000, 0) << " & " << iqr(fl, 1, 0) << " & " << iqr(sl, 100, 0) << " & " << q(od, 1, 0) << "/" << q(ofa, 1, 0) << " & " << sgn(q(of, 100, 0)) << " & " << fall << "/" << no << " & " << q(os0, 100, 0) << " $\\to$ " << q(os1, 100, 0) << " & " << sup << "/" << os0.size() << " \\\\\n";
    for (int w = 0; w < 2; w++) { Vec& s = w ? r.spL : r.spS; if (s.empty() || (w ? dl.size() < 2 : du.size() < 5)) continue; std::ofstream f(out + "/spectrum_" + (w ? "long_" : "short_") + r.code + ".dat"); Vec y; double m = -1e9; for (double g = 300; g <= 6000; g *= std::pow(2, 1 / 12.)) { double e = 0; for (int i = std::ceil(g / 1.06 * NF / fs); i <= g * 1.06 * NF / fs; i++) e += s[i]; y.push_back(dB(e)); m = std::max(m, y.back()); } double g = 300; for (double u : y) { f << num(g, 1) << ' ' << num(std::max(-50.0, u - m), 1) << '\n'; g *= std::pow(2, 1 / 12.); } }
    if (!r.shorts.empty()) { std::ofstream f(out + "/dur_" + r.code + ".dat"); for (double u : du) f << num(u * 1000, 0) << '\n'; }
    if (r.longs.size() > 9) {   // medians aligned on the opening
      std::ofstream f(out + "/aligned_" + r.code + ".dat"); f << "t high f0 sub\n";
      for (int d = -50; d <= 60; d += 2) { Vec h, p; double s = 0, n = 0; for (auto& c : r.longs) { Open o = opening(c); if (o.i < 0) continue; for (int j = o.i + d; j < o.i + d + 2; j++) { if (j < 0 || j >= (int)c.fr.size()) continue; auto& z = c.fr[j]; if (z.high == z.high) h.push_back(10 * std::log10(z.high + 1e-6)); if (z.clarity > 0.6) p.push_back(z.f0 / o.f0); if (z.sub == z.sub) { n++; s += z.sub > 10; } } }
        if (h.size() >= 10) f << num(d * 0.01, 2) << ' ' << num(quantile(h, .5), 1) << ' ' << num(quantile(p, .5), 3) << ' ' << num(n ? 100 * s / n : 0, 0) << '\n'; }
    }
    { string K; for (char c : r.code) K += isdigit(c) ? string(1, "ABCDEFGHIJ"[c - '0']) : string(1, c); auto M = [&](string n, string val) { mac << "\\newcommand{\\" << K << n << "}{" << val << "}\n"; }; M("nS", std::to_string(du.size())); M("nL", std::to_string(dl.size())); M("durS", q(du, 1000, 0)); M("ioi", q(r.ioi, 1000, 0)); M("durL", q(dl, 1000, 0)); M("fL", q(fl, 1, 0)); M("rise", q(od, 1, 0)); M("drop", q(ofa, 1, 0)); M("octx", std::to_string(octx)); M("octf", num(fa ? 100. * fo / fa : 0, 0)); M("fall", std::to_string(fall) + " of " + std::to_string(no)); M("dF", q(of, 100, 0)); M("pos", q(oa, 1, 2)); M("subA", q(os0, 100, 0)); M("subB", q(os1, 100, 0)); M("subUp", std::to_string(sup) + " of " + std::to_string(os0.size())); }
    fprintf(stderr, "%s short %zu long %zu\n", r.code.c_str(), du.size(), dl.size());
  }
  {   // aggregates over the recordings (one median per recording, so that long recordings do not dominate)
    auto M = [&](string n, string val) { mac << "\\newcommand{\\All" << n << "}{" << val << "}\n"; }; Vec d, i, ip, vf, md, mj, pd, pj, sd, sj; int nS = 0, nL = 0, nR = 0, rL = 0, nI = 0; double sec = 0;
    for (auto& r : R) if (!r.synth) { nR++; sec += r.secs; nS += r.shorts.size(); nL += r.longs.size(); rL += !r.longs.empty(); if (r.ioi.size() >= 5) { i.push_back(1000 * quantile(r.ioi, .5)); nI += r.ioi.size(); } if (r.ioiP.size() >= 5) ip.push_back(1000 * quantile(r.ioiP, .5)); if (r.shorts.size() >= 5) { bool j = r.taxon == "junglefowl"; vf.push_back(100. * col(r.shorts, [](auto& c) { return c.f0; }).size() / r.shorts.size()); (j ? mj : md).push_back(quantile(col(r.shorts, [](auto& c) { return c.medHz; }), .5)); d.push_back(1000 * quantile(col(r.shorts, [](auto& c) { return c.dur(); }), .5)); (j ? pj : pd).push_back(quantile(col(r.shorts, [](auto& c) { return c.peakHz; }), .5)); (j ? sj : sd).push_back(100 * quantile(col(r.shorts, [](auto& c) { return c.share; }), .5)); } }
    auto rng = [&](Vec v) { return num(quantile(v, 0), 0) + "--" + num(quantile(v, 1), 0); };
    M("voR", rng(vf)); M("mdD", rng(md)); M("mdJ", rng(mj)); M("ioiP", num(quantile(ip, .5), 0)); M("ioiPR", rng(ip)); M("ioiPRec", std::to_string(ip.size())); M("Rec", std::to_string(nR)); M("Sec", num(sec, 0)); M("S", std::to_string(nS)); M("L", std::to_string(nL)); M("LRec", std::to_string(rL)); M("SRec", std::to_string(d.size())); M("dur", num(quantile(d, .5), 0)); M("durR", rng(d)); M("ioi", num(quantile(i, .5), 0)); M("ioiR", rng(i)); M("ioiRec", std::to_string(i.size())); M("ioiN", std::to_string(nI)); M("pkD", rng(pd)); M("pkJ", rng(pj)); M("shD", rng(sd)); M("shJ", rng(sj));
    for (double q : {6., 15.}) { Vec v; for (auto& r : R) if (!r.synth && r.shorts.size() >= 5) for (auto& l : r.sensRows) { auto c = split(l, ','); if (stod(c[1]) == q) v.push_back(stod(c[3])); } M(q == 6 ? "durSix" : "durFifteen", num(quantile(v, .5), 0)); }
  }
  // Figure panels: name, source, start, length, window
  struct Pan { const char *name, *code; double t, len; int win; };
  for (Pan q : {Pan{"short_WM2", "WM2", 8.58, 1.6, 512}, {"short_DE1", "DE1", 25.85, 1.6, 512}, {"short_US1", "US1", 5.0, 1.6, 512}, {"short_KH1", "KH1", 6.55, 1.6, 512}, {"short_Sa", "demo_short_a", 0, 1.6, 512}, {"short_Sb", "demo_short_b", 0, 1.6, 512}, {"long_PL1a", "PL1", 12.35, 2.7, 1024}, {"long_PL1b", "PL1", 57.0, 2.7, 1024}, {"long_DE2", "DE2", 3.05, 2.7, 1024}, {"long_US3", "US3", 1.8, 2.7, 1024}, {"long_Sa", "demo_long_a", 0, 2.7, 1024}, {"long_Sb", "demo_long_b", 0, 2.7, 1024}}) {
    string c = q.code; if (!X.count(c)) X[c] = readWav(wav + "/" + c + ".wav", fs); panel("figures/" + string(q.name) + ".png", X[c], fs, q.t, q.len, q.win);
  }
}
