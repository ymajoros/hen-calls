// Call detection and measurement. Every constant that affects a number is in Params.
#pragma once
#include "dsp.hpp"

struct Params {
  double hp = 500, lp = 5000;      // analysis band of the envelope (Hz)
  double envWin = 0.010;           // envelope window (s); hop is 1 ms
  double detect = 12;              // an event's peak must exceed the background by this much (dB)
  double drop = 10;                // duration is measured this far below the event's own peak (dB)
  double gap = 0.020;              // dips shorter than this do not end an event (s)
  double above = 6;                // ... but never closer than this to the background (dB)
  double fLow = 400, fHigh = 1500; // search range of the main fundamental (Hz)
  double bright = 1800;            // the opening of a long note is sought in the share of energy above this (Hz)
};
struct Frame { double t, f0, clarity, sub, high; };   // sub: prominence of the f0/2 series (dB); high: energy share above P.bright
struct Call { double t0, t1, snr, peakHz, medHz, share, f0, clarity; std::vector<Frame> fr; double dur() const { return t1 - t0; } };

struct Analyser {
  Vec x, env; double fs; Params P; Vec bg; double floor_ = 0;
  static constexpr int NF = 8192;
  double hz(int k) const { return k * fs / NF; }

  Analyser(Vec raw, double fs_, Params p) : fs(fs_), P(p) {
    x = raw; butter2(x, 250, fs, true);
    Vec y = raw; butter2(y, P.hp, fs, true); butter2(y, P.lp, fs, false);
    long hop = std::lround(fs / 1000), w = std::lround(P.envWin * fs);
    Vec c(y.size() + 1); for (size_t i = 0; i < y.size(); i++) c[i + 1] = c[i] + y[i] * y[i];
    for (long i = 0; i < (long)y.size(); i += hop) { long a = std::max(0L, i - w / 2), b = std::min<long>(y.size(), i + w / 2); env.push_back(dB((c[b] - c[a]) / (b - a))); }
  }

  /// Fundamental by normalised autocorrelation, 25 ms window: the clearest period, then the shortest one that is nearly as clear.
  std::pair<double, double> pitch(double t) const {
    int W = std::lround(0.025 * fs), lo = std::floor(fs / P.fHigh), hi = std::ceil(fs / P.fLow); long c = std::lround(t * fs) - (W + hi) / 2;
    if (c < 0 || c + W + hi + 2 >= (long)x.size()) return {0, 0};
    Vec r(hi + 2);
    for (int L = lo - 1; L <= hi + 1; L++) { double s = 0, a = 0, b = 0; for (int i = 0; i < W; i++) { double u = x[c + i], v = x[c + i + L]; s += u * v; a += u * u; b += v * v; } r[L] = s / std::sqrt(a * b + 1e-30); }
    double best = 0; for (int L = lo; L <= hi; L++) if (r[L] >= r[L - 1] && r[L] >= r[L + 1]) best = std::max(best, r[L]);
    for (int L = lo; L <= hi; L++) if (r[L] >= r[L - 1] && r[L] >= r[L + 1] && r[L] > 0 && r[L] >= 0.85 * best) { double d = r[L - 1] - 2 * r[L] + r[L + 1], e = d ? 0.5 * (r[L - 1] - r[L + 1]) / d : 0; return {octave(t, fs / (L + e)), r[L]}; }
    return {0, 0};
  }

  /// A strong second harmonic can hide the fundamental: go one octave down if there is a partial at f/2 within 12 dB of the strongest one.
  double octave(double t, double f) const {
    if (f / 2 < P.fLow) return f;
    Vec p = frameSpectrum(x, std::lround(t * fs), 1024, NF); double top = 0, half = 0, side = 0;
    for (size_t k = 0; k < p.size(); k++) { double u = hz(k); if (u > 300 && u < 6000) top = std::max(top, p[k]); if (std::abs(u - f / 2) < 0.05 * f) half = std::max(half, p[k]); if (std::abs(u - 0.75 * f) < 0.05 * f) side = std::max(side, p[k]); }
    return dB(half) > dB(top) - 12 && half > 2 * side ? f / 2 : f;
  }

  /// Period doubling: how far the partials at (k-1/2) f0 rise above the gaps at (k-1/4) f0 and (k-3/4) f0, mean over k = 1..5 (dB).
  double subharmonic(const Vec& p, double f) const {
    auto lev = [&](double g) { double m = 0; for (int k = std::floor((g - 0.05 * f) * NF / fs); k <= std::ceil((g + 0.05 * f) * NF / fs); k++) m = std::max(m, p[k]); return dB(m); };
    double s = 0; for (int k = 1; k <= 5; k++) s += lev((k - 0.5) * f) - 0.5 * (lev((k - 0.25) * f) + lev((k - 0.75) * f)); return s / 5;
  }

  std::vector<Call> run(double from, double to) {
    long a = std::max(0L, std::lround(from * 1000)), b = std::min<long>(env.size(), std::lround(to * 1000));
    Vec seg(env.begin() + a, env.begin() + b); floor_ = quantile(seg, 0.10);
    bg.assign(NF / 2 + 1, 0); int nb = 0; for (long i = a; i < b; i += 8) if (env[i] < floor_ + 3) { Vec p = frameSpectrum(x, std::lround(i * fs / 1000), 1024, NF); for (size_t k = 0; k < p.size(); k++) bg[k] += p[k]; nb++; } for (double& v : bg) v /= std::max(1, nb);
    std::vector<char> used(b - a, 0); std::vector<std::pair<double, long>> order; for (long i = a; i < b; i++) order.push_back({env[i], i}); std::sort(order.rbegin(), order.rend());
    std::vector<Call> out; long g = std::lround(P.gap * 1000);
    for (auto [e, i] : order) {                         // loudest first; each event claims its -drop dB neighbourhood
      if (e < floor_ + P.detect) break;
      if (used[i - a]) continue;
      double th = std::max(e - P.drop, floor_ + P.above);
      long l = i, r = i, q = 0; for (long j = i; j >= a && !used[j - a]; j--) { if (env[j] >= th) { l = j; q = 0; } else if (++q > g) break; }
      q = 0; for (long j = i; j < b && !used[j - a]; j++) { if (env[j] >= th) { r = j; q = 0; } else if (++q > g) break; }
      bool tail = (l > a && used[l - a - 1]) || (r + 1 < b && used[r + 1 - a]);   // shoulder of a louder event: not a call
      long L = l, Z = r; while (L > a && !used[L - 1 - a] && env[L - 1] < env[L] + 0.5 && l - L < 60 && env[L - 1] > floor_ + 3) L--; while (Z + 1 < b && !used[Z + 1 - a] && env[Z + 1] < env[Z] + 0.5 && Z - r < 60 && env[Z + 1] > floor_ + 3) Z++;
      for (long j = L; j <= Z; j++) used[j - a] = 1;
      if (tail || r - l < 8) continue;
      Call c{}; c.t0 = l / 1000.0; c.t1 = (r + 1) / 1000.0; c.snr = e - floor_; measure(c); out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](auto& u, auto& v) { return u.t0 < v.t0; }); return out;
  }

  void measure(Call& c) const {
    Vec s(NF / 2 + 1, 0); int n = 0; for (double t = c.t0 + 0.004; t < c.t1; t += 0.008, n++) { Vec p = frameSpectrum(x, std::lround(t * fs), 1024, NF); for (size_t k = 0; k < s.size(); k++) s[k] += p[k]; }
    double tot = 0, band = 0, m = 0; for (size_t k = 0; k < s.size(); k++) { double f = hz(k), v = std::max(0.0, s[k] / n - bg[k]); s[k] = v; if (f < 300 || f > 6000) continue; tot += v; if (f >= 600 && f <= 1200) band += v; if (v > m) { m = v; c.peakHz = f; } }
    double cum = 0; for (size_t k = 0; k < s.size(); k++) { double f = hz(k); if (f < 300 || f > 6000) continue; cum += s[k]; if (cum >= tot / 2) { c.medHz = f; break; } }
    c.share = band / (tot + 1e-30);
    double step = c.dur() > 0.15 ? 0.010 : 0.005; Vec fs0, cl;
    for (double t = c.t0 + step / 2; t < c.t1; t += step) {
      auto [f, q] = pitch(t); Frame z{t, f, q, NAN, NAN};
      if (f > 0) { cl.push_back(q); if (q > 0.6) fs0.push_back(f); }
      if (f > 0 && c.dur() > 0.15) { Vec p = frameSpectrum(x, std::lround(t * fs), 2048, NF); if (q > 0.6) z.sub = subharmonic(p, f); double h = 0, w = 0; for (size_t k = 0; k < p.size(); k++) { double u = hz(k), v = std::max(0.0, p[k] - bg[k]); if (u < 300 || u > 6000) continue; w += v; if (u > P.bright) h += v; } z.high = h / (w + 1e-30); }
      c.fr.push_back(z);
    }
    c.f0 = quantile(fs0, 0.5); c.clarity = quantile(cl, 0.5);
  }
};
