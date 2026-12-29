// Reproduces every number, table and figure panel. Usage: analyse data/recordings.csv build/wav results
#include "calls.hpp"
#include <map>
#include <sstream>
#include <thread>
#include <atomic>
#include <random>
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
static string cell(double v, int d) { return v != v ? "nan" : num(v, d); }   // empty cell of a curve, skipped by the plots
static string iqr(const Vec& v, double k, int d) { return v.empty() ? "--" : num(k * quantile(v, .5), d) + " (" + num(k * quantile(v, .25), d) + "--" + num(k * quantile(v, .75), d) + ")"; }

// 95 % percentile interval of the median of the group medians: recordings are drawn first, then notes inside each one.
static std::pair<double, double> boot(const vector<Vec>& g) {
  std::mt19937_64 r(1); Vec o; for (int b = 0; b < 10000; b++) { Vec m; for (size_t i = 0; i < g.size(); i++) { const Vec& u = g[r() % g.size()]; Vec w(u.size()); for (double& x : w) x = u[r() % u.size()]; m.push_back(quantile(w, .5)); } o.push_back(quantile(m, .5)); }
  return {quantile(o, .025), quantile(o, .975)};
}
static std::pair<double, double> boot1(const Vec& u, bool mean) {   // the same for the median or the mean of independent values (calls)
  std::mt19937_64 r(1); Vec o; for (int b = 0; b < 10000; b++) { Vec w(u.size()); double s = 0; for (double& x : w) s += x = u[r() % u.size()]; o.push_back(mean ? s / w.size() : quantile(w, .5)); }
  return {quantile(o, .025), quantile(o, .975)};
}
static double mean(const Vec& v) { double s = 0; for (double u : v) s += u; return v.empty() ? NAN : s / v.size(); }
// Number of independent values that the notes are worth, from the one-way intraclass correlation of their logarithms.
static double effective(const vector<Vec>& g) {
  double N = 0, S = 0, q = 0; for (auto& v : g) { N += v.size(); q += double(v.size()) * v.size(); for (double u : v) S += std::log(u); }
  double k = g.size(), B = 0, W = 0; for (auto& v : g) { double m = 0; for (double u : v) m += std::log(u) / v.size(); B += v.size() * (m - S / N) * (m - S / N); for (double u : v) W += (std::log(u) - m) * (std::log(u) - m); }
  B /= k - 1; W /= N - k; double n0 = (N - q / N) / (k - 1), icc = std::max(0.0, (B - W) / (B + (n0 - 1) * W)); return N / (1 + (N / k - 1) * icc);
}
// Course of a long note around its opening i, call by call: pitch 0.4 s later relative to before; share of doubled frames in [a, b) frames.
static double pitchAt(const Call& c, const Open& o) { Vec v; for (int j = o.i + 35; j < o.i + 45 && j < (int)c.fr.size(); j++) if (c.fr[j].clarity > 0.6) v.push_back(c.fr[j].f0); return v.empty() ? NAN : quantile(v, .5) / o.f0; }
static double doubled(const Call& c, int a, int b) { double n = 0, k = 0; for (int j = std::max(0, a); j < b && j < (int)c.fr.size(); j++) if (c.fr[j].sub == c.fr[j].sub) { n++; k += c.fr[j].sub > 10; } return n < 3 ? NAN : k / n; }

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
    if (du.size() >= 5) tS << name << " & " << du.size() << " & " << iqr(du, 1000, 0) << " & " << (r.ioi.size() < 5 ? "--" : std::to_string(r.ioi.size())) << " & " << (r.ioi.size() < 5 ? "--" : iqr(r.ioi, 1000, 0)) << " & " << iqr(pk, 1, 0) << " & " << q(mf, 1, 0) << " & " << iqr(sh, 100, 0) << " & " << num(100. * vo.size() / du.size(), 0) << " \\\\\n";
    if (dl.size() >= 2) tL << name << " & " << dl.size() << " & " << iqr(dl, 1000, 0) << " & " << iqr(fl, 1, 0) << " & " << iqr(sl, 100, 0) << " & " << q(od, 1, 0) << "/" << q(ofa, 1, 0) << " & " << (of.size() < 3 ? string("--") : sgn(q(of, 100, 0))) << " & " << fall << "/" << no << " & " << q(os0, 100, 0) << " $\\to$ " << q(os1, 100, 0) << " & " << sup << "/" << os0.size() << " \\\\\n";
    for (int w = 0; w < 2; w++) { Vec& s = w ? r.spL : r.spS; if (s.empty() || (w ? dl.size() < 2 : du.size() < 5)) continue; std::ofstream f(out + "/spectrum_" + (w ? "long_" : "short_") + r.code + ".dat"); Vec y; double m = -1e9; for (double g = 300; g <= 6000; g *= std::pow(2, 1 / 12.)) { double e = 0; for (int i = std::ceil(g / 1.06 * NF / fs); i <= g * 1.06 * NF / fs; i++) e += s[i]; y.push_back(dB(e)); m = std::max(m, y.back()); } double g = 300; for (double u : y) { f << num(g, 1) << ' ' << num(std::max(-50.0, u - m), 1) << '\n'; g *= std::pow(2, 1 / 12.); } }
    if (!r.shorts.empty()) { std::ofstream f(out + "/dur_" + r.code + ".dat"); for (double u : du) f << num(u * 1000, 0) << '\n'; }
    if (r.longs.size() > 9) {   // medians aligned on the opening
      std::ofstream f(out + "/aligned_" + r.code + ".dat"); f << "t high f0 sub\n";
      for (int d = -50; d <= 60; d += 2) { Vec h, p; double s = 0, n = 0; for (auto& c : r.longs) { Open o = opening(c); if (o.i < 0) continue; for (int j = o.i + d; j < o.i + d + 2; j++) { if (j < 0 || j >= (int)c.fr.size()) continue; auto& z = c.fr[j]; if (z.high == z.high) h.push_back(10 * std::log10(z.high + 1e-6)); if (z.clarity > 0.6) p.push_back(z.f0 / o.f0); if (z.sub == z.sub) { n++; s += z.sub > 10; } } }
        if (h.size() >= 10) f << cell(d * 0.01, 2) << ' ' << cell(quantile(h, .5), 1) << ' ' << cell(quantile(p, .5), 3) << ' ' << cell(n ? 100 * s / n : 0, 0) << '\n'; }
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
  {   // uncertainty, weight of each recording, sensitivity to the settings; also written to robustness.csv
    std::ofstream rb(out + "/robustness.csv"), pl(out + "/pitch_limit.csv"), sa(out + "/set_aside.csv"), tP(out + "/table_pitch.tex"); rb << "quantity,value,low,high\n";
    auto M = [&](string n, string val) { mac << "\\newcommand{\\Rob" << n << "}{" << val << "}\n"; }; auto med = [](const Vec& v) { return quantile(v, .5); };
    auto put = [&](string n, double v, double lo, double hi, int d) { rb << n << ',' << num(v, d) << ',' << num(lo, d) << ',' << num(hi, d) << '\n'; };
    auto ms = [](Vec v) { for (double& u : v) u *= 1000; return v; }; auto durs = [&](const Rec& r) { return ms(col(r.shorts, [](auto& c) { return c.dur(); })); };
    const std::map<string, string> place{{"DE1", "DE"}, {"DE2", "DE"}, {"KH1", "KH"}, {"KH2", "KH"}, {"US1", "HI"}, {"US2", "HI"}};   // pairs made by one recordist at one place
    for (int w = 0; w < 2; w++) {
      string n = w ? "ioi" : "dur"; vector<Vec> g; std::map<string, Vec> pl2; Vec m; for (auto& r : R) { Vec v = w ? ms(r.ioi) : durs(r); if (r.synth || v.size() < 5) continue; g.push_back(v); m.push_back(med(v)); pl2[place.count(r.code) ? place.at(r.code) : r.code].push_back(med(v)); }
      auto [lo, hi] = boot(g); put(n + " median of recording medians (ms)", med(m), lo, hi, 0); M(n + "CI", num(lo, 0) + "--" + num(hi, 0));
      Vec loo; for (size_t i = 0; i < m.size(); i++) { Vec u = m; u.erase(u.begin() + i); loo.push_back(med(u)); } put(n + " leaving one recording out (ms)", med(m), quantile(loo, 0), quantile(loo, 1), 0); M(n + "Loo", num(quantile(loo, 0), 0) + "--" + num(quantile(loo, 1), 0));
      Vec pm; for (auto& [k, v] : pl2) pm.push_back(med(v)); put(n + " one value per place (ms)", med(pm), quantile(pm, 0), quantile(pm, 1), 0); M(n + "Place", num(med(pm), 0)); M(n + "PlaceN", std::to_string(pm.size()));
      M(n + "Eff", num(effective(g), 0)); put(n + " number of independent values", effective(g), NAN, NAN, 0);
    }
    {   // regularity of the rhythm: coefficient of variation of the intervals
      auto cv = [&](const Vec& v) { double m = mean(v), s = 0; for (double u : v) s += (u - m) * (u - m); return std::sqrt(s / v.size()) / m; }; Vec c; for (auto& r : R) if (r.ioi.size() >= 5) { if (r.synth) { M("cvS", num(cv(r.ioi), 2)); put("interval variation, synthetic", cv(r.ioi), NAN, NAN, 2); } else c.push_back(cv(r.ioi)); }
      M("cvR", num(quantile(c, 0), 2) + "--" + num(quantile(c, 1), 2)); put("interval variation, recordings", med(c), quantile(c, 0), quantile(c, 1), 2); }
    {   // share of short notes whose -15 dB point is hidden by the background (peak less than 15 + 6 dB above it), hence shortened
      Vec h; int k = 0, n = 0; for (auto& r : R) if (!r.synth && r.shorts.size() >= 5) { int j = 0; for (auto& c : r.shorts) j += c.snr < 15 + P.above; k += j; n += r.shorts.size(); h.push_back(100. * j / r.shorts.size()); } M("hidden", num(100. * k / n, 0)); M("hiddenMax", num(quantile(h, 1), 0)); put("short notes limited by the background at 15 dB (%)", 100. * k / n, quantile(h, 0), quantile(h, 1), 0); }
    for (auto& r : R) if (r.code == "PL1" || r.synth) {   // long calls, one value per call
      string K = r.synth ? "S" : "P"; Vec f, a, b, e; int over = 0, over3 = 0, dn = 0, nb = 0, na = 0; for (auto& c : r.longs) { Open o = opening(c); if (o.i < 0) continue; over += o.rise > o.fall; over3 += o.rise > o.fall + 3; nb += o.i >= 50; na += (int)c.fr.size() - o.i >= 60; double u = pitchAt(c, o); if (u == u) { f.push_back(100 * (u - 1)); dn += u < .97; } double x = doubled(c, o.i - 20, o.i), y = doubled(c, o.i + 40, o.i + 60), z = doubled(c, o.i, o.i + 30); if (x == x) a.push_back(100 * x); if (z == z) b.push_back(100 * z); if (y == y) e.push_back(100 * y); }
      auto [l1, h1] = boot1(f, false); auto [l2, h2] = boot1(e, true); auto [l3, h3] = boot1(a, true);
      put(r.code + " pitch change after 0.4 s (%), " + std::to_string(f.size()) + " calls", med(f), l1, h1, 0); put(r.code + " doubled frames 0.4-0.6 s after (%), " + std::to_string(e.size()) + " calls", mean(e), l2, h2, 0); put(r.code + " doubled frames 0-0.3 s after (%), " + std::to_string(b.size()) + " calls", mean(b), NAN, NAN, 0); put(r.code + " doubled frames in the 0.2 s before (%), " + std::to_string(a.size()) + " calls", mean(a), l3, h3, 0);
      M(K + "fall", num(-med(f), 0)); M(K + "fallCI", num(-h1, 0) + "--" + num(-l1, 0)); M(K + "fallN", std::to_string(f.size())); M(K + "fallDown", std::to_string(dn)); M(K + "dbl", num(mean(e), 0)); M(K + "dblCI", num(l2, 0) + "--" + num(h2, 0)); M(K + "dblN", std::to_string(e.size())); M(K + "dblSoon", num(mean(b), 0)); M(K + "dblPre", num(mean(a), 0)); M(K + "over", std::to_string(over)); M(K + "overThree", std::to_string(over3)); M(K + "endsA", std::to_string(nb)); M(K + "endsB", std::to_string(na));
      if (!r.synth) for (double cut : {1500., 2200.}) { Params Q = P; Q.bright = cut; Rec u; u.use = r.use; u.seg = r.seg; analyse(u, X.at(r.code), fs, Q); int k = 0, n = 0; for (auto& c : u.longs) { Open o = opening(c); if (o.i >= 0) { n++; k += o.rise > o.fall; } } put(r.code + " calls in which the rise exceeds the fall, cut at " + num(cut, 0) + " Hz, of " + std::to_string(n), k, NAN, NAN, 0); M(cut < 1800 ? "overLow" : "overHigh", std::to_string(k)); }
    }
    {   // brightness of the synthetic long notes relative to PL1, medians aligned on the opening, before and in the 0.6 s after
      auto al = [&](const Rec& r, int d) { Vec h; for (auto& c : r.longs) { Open o = opening(c); for (int j = o.i + d; o.i >= 0 && j < o.i + d + 2; j++) if (j >= 0 && j < (int)c.fr.size() && c.fr[j].high == c.fr[j].high) h.push_back(10 * std::log10(c.fr[j].high + 1e-6)); } return quantile(h, .5); };
      const Rec *p1 = nullptr, *s0 = nullptr; for (auto& r : R) { if (r.code == "PL1") p1 = &r; if (r.synth) s0 = &r; } for (int w = 0; w < 2; w++) { Vec d; for (int k = w ? 0 : -50; k < (w ? 60 : 0); k += 2) d.push_back(al(*s0, k) - al(*p1, k)); M(w ? "brightB" : "brightA", num(med(d), 0)); put(string("synthetic minus PL1 above 1.8 kHz, ") + (w ? "after" : "before") + " the opening (dB)", med(d), quantile(d, 0), quantile(d, 1), 0); } }
    // the same recordings with the pitch searched from 200 Hz (see check_pitch.cpp: not adopted)
    pl << "recording,kind,n,periodic_400_pct,periodic_200_pct,f0_400_hz,f0_200_hz\n";
    for (auto& r : R) { Params Q = P; Q.fLow = 200; Rec u; u.use = r.use; u.seg = r.seg; u.okS = r.okS; u.okL = r.okL; analyse(u, X.at(r.code), fs, Q); string row[2];
      for (int w = 0; w < 2; w++) { auto &a = w ? r.longs : r.shorts, &b = w ? u.longs : u.shorts; auto f = [](auto& c) { return c.f0; }; if (a.size() < (w ? 2 : 5)) { row[w] = w ? "-- & --" : "-- & -- & -- & --"; continue; } Vec x = col(a, f), y = col(b, f); double px = 100. * x.size() / a.size(), py = 100. * y.size() / b.size();
        pl << r.code << ',' << (w ? "long" : "short") << ',' << a.size() << ',' << num(px, 0) << ',' << num(py, 0) << ',' << num(med(x), 0) << ',' << num(med(y), 0) << '\n'; row[w] = (w ? "" : num(px, 0) + " & " + num(py, 0) + " & ") + num(med(x), 0) + " & " + num(med(y), 0); if (!w) { string k; for (char h : r.code) k += isdigit(h) ? string(1, "ABCDEFGHIJ"[h - '0']) : string(1, h); M("per" + k, num(py, 0)); M("low" + k, num(med(y), 0)); } }
      if (r.synth) tP << "\\midrule\n"; tP << (r.synth ? string("Synthetic") : r.code + (r.taxon == "junglefowl" ? "$^{j}$" : "")) << " & " << row[0] << " & " << row[1] << " \\\\\n"; }
    // notes found by the program but set aside before the check by ear, because of the column "use" of recordings.csv
    sa << "recording,kind,n,duration_ms,peak_hz,share_600_1200\n"; Vec all, pkd; int ns = 0; for (auto& r : R) if (!r.synth) { Rec u; u.use = "SL"; u.seg = r.seg; analyse(u, X.at(r.code), fs, P);
      for (int w = 0; w < 2; w++) if (r.use.find(w ? 'L' : 'S') == string::npos && !(w ? u.longs : u.shorts).empty()) { auto& v = w ? u.longs : u.shorts; double d = 1000 * med(col(v, [](auto& c) { return c.dur(); })), k = med(col(v, [](auto& c) { return c.peakHz; })), h = med(col(v, [](auto& c) { return c.share; })); sa << r.code << ',' << (w ? "long" : "short") << ',' << v.size() << ',' << num(d, 0) << ',' << num(k, 0) << ',' << num(h, 2) << '\n'; if (!w) { string K = r.code == "PL1" ? "P" : "U"; M("aside" + K + "n", std::to_string(v.size())); M("aside" + K + "dur", num(d, 0)); M("aside" + K + "pk", num(k, 0)); M("aside" + K + "sh", num(100 * h, 0)); if (v.size() >= 5) { all.push_back(d); pkd.push_back(k); ns += v.size(); } } }
      if (r.use.find('S') != string::npos && r.shorts.size() >= 5) { all.push_back(med(durs(r))); ns += r.shorts.size(); if (r.taxon != "junglefowl") pkd.push_back(med(col(r.shorts, [](auto& c) { return c.peakHz; }))); } }
    M("withDur", num(med(all), 0)); M("withDurR", num(quantile(all, 0), 0) + "--" + num(quantile(all, 1), 0)); M("withRec", std::to_string(all.size())); M("withN", std::to_string(ns)); M("withPk", num(quantile(pkd, 0), 0) + "--" + num(quantile(pkd, 1), 0)); put("duration with the short notes set aside (ms)", med(all), quantile(all, 0), quantile(all, 1), 0);
  }
  // Figure panels: name, source, start, length, window
  struct Pan { const char *name, *code; double t, len; int win; };
  for (Pan q : {Pan{"short_WM2", "WM2", 8.58, 1.6, 512}, {"short_DE1", "DE1", 25.85, 1.6, 512}, {"short_US1", "US1", 5.0, 1.6, 512}, {"short_KH1", "KH1", 6.55, 1.6, 512}, {"short_Sa", "demo_short_a", 0, 1.6, 512}, {"short_Sb", "demo_short_b", 0, 1.6, 512}, {"long_PL1a", "PL1", 12.35, 2.7, 1024}, {"long_PL1b", "PL1", 57.0, 2.7, 1024}, {"long_DE2", "DE2", 3.05, 2.7, 1024}, {"long_US3", "US3", 1.8, 2.7, 1024}, {"long_Sa", "demo_long_a", 0, 2.7, 1024}, {"long_Sb", "demo_long_b", 0, 2.7, 1024}}) {
    string c = q.code; if (!X.count(c)) X[c] = readWav(wav + "/" + c + ".wav", fs); panel("figures/" + string(q.name) + ".png", X[c], fs, q.t, q.len, q.win);
  }
}
