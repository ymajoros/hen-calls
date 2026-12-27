// Accuracy of the measurements on signals whose true values are known.
// Pulse trains with every other pulse scaled by (1-a), in white noise at a given level; prints one CSV row per condition.
#include "calls.hpp"
#include <random>
int main() {
  const double fs = 32000; std::mt19937 g(1); std::normal_distribution<double> N; std::uniform_real_distribution<double> U;
  printf("kind,duration_ms,attenuation,snr_db,n,detected,duration_bias_ms,duration_sd_ms,f0_median_abs_err_pct,octave_errors,subharmonic_pct\n");
  for (int kind = 0; kind < 2; kind++) for (double a : {0., .1, .2, .4, .6}) for (double snr : {15., 20., 40.}) {
    if (!kind && a) continue; const int n = 30; double D = kind ? 0.8 : 0.05; int det = 0, oct = 0, sub = 0, tot = 0; Vec db, fe;
    for (int i = 0; i < n; i++) {
      double f = 520 + 380 * U(g), ph = 0, y1 = 0; long m = std::lround((D + 0.6) * fs), o = std::lround(0.3 * fs); int cyc = 0; Vec x(m, 0); double e = 0;
      for (long k = 0; k < std::lround(D * fs); k++) { ph += f / fs; if (ph >= 1) { ph -= 1; cyc++; } double s = ph < .5 ? std::pow(std::sin(2 * PI * ph), 2) * (cyc % 2 ? 1 - a : 1) : 0, r = std::min({1., k / fs / .005, (D - k / fs) / .005}); y1 += .4 * (s - .25 - y1); x[o + k] = r * y1; e += x[o + k] * x[o + k]; }
      double sd = std::sqrt(e / (D * fs)) * std::pow(10, -snr / 20) * std::sqrt(16000 / 4500.); for (double& v : x) v += sd * N(g);
      Analyser A(x, fs, {}); auto c = A.run(0, m / fs); if (c.empty()) continue; auto b = *std::max_element(c.begin(), c.end(), [](auto& u, auto& v) { return u.dur() < v.dur(); }); det++; db.push_back(1000 * (b.dur() - D));
      if (b.f0 == b.f0) { double r = b.f0 / f; if (r > 1.8 || r < .55) oct++; else fe.push_back(100 * std::abs(r - 1)); } for (auto& z : b.fr) if (z.sub == z.sub) { tot++; sub += z.sub > 10; }
    }
    double m = 0, s = 0; for (double v : db) m += v / db.size(); for (double v : db) s += (v - m) * (v - m) / db.size();
    printf("%s,%.0f,%.1f,%.0f,%d,%d,%.1f,%.1f,%.2f,%d,%.0f\n", kind ? "long" : "short", D * 1000, a, snr, n, det, m, std::sqrt(s), quantile(fe, .5), oct, tot ? 100. * sub / tot : NAN);
  }
}
