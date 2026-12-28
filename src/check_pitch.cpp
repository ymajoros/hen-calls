// Can the lower limit of the pitch search be set at 200 Hz instead of 400 Hz? Test on signals of known pitch.
// Harmonic pulse trains in white noise, with every other pulse weakened by a (period doubling), and with the odd partials weakened
// (a true low fundamental hidden by strong even harmonics, which looks like period doubling of a pitch twice as high).
// Rule fixed before the first run. 200 Hz is accepted if, for the pitches that both limits can reach (420-1200 Hz):
//   1. without doubling, at most 5 % of the signals of any condition get the wrong octave;
//   2. with doubling, the share of wrong octaves is at most 5 points above that obtained with 400 Hz, in every condition.
// Prints one CSV row per condition and limit; the last lines, on stderr, give the verdict.
#include "calls.hpp"
#include <random>
int main() {
  const double fs = 32000; const int n = 100; bool ok1 = true, ok2 = true;
  printf("signal,duration_ms,attenuation,snr_db,true_low_hz,true_high_hz,limit_hz,n,measured,octave_down,octave_up,other_error,median_abs_err_pct\n");
  struct Band { double lo, hi; }; const Band bands[] = {{220, 390}, {420, 800}, {800, 1200}};
  for (int odd = 0; odd < 2; odd++) for (double D : {0.05, 0.8}) for (double a : {0., .1, .2, .4, .6}) for (double snr : {15., 20., 40.}) for (auto b : bands) {
    if (odd && (a > 0 || b.lo != 220)) continue;
    double wrong[2] = {}; for (int L = 0; L < 2; L++) {
      std::mt19937 g(1); auto U = [&] { return g() / 4294967296.0; }; auto N = [&] { return std::sqrt(-2 * std::log(U() + 1e-12)) * std::cos(2 * PI * U()); };
      Params P; P.fLow = L ? 200 : 400; int m = 0, dn = 0, up = 0, ot = 0; Vec er;
      for (int i = 0; i < n; i++) {
        double f = b.lo * std::pow(b.hi / b.lo, U()), e = 0; long o = std::lround(0.3 * fs), K = std::lround(D * fs); Vec x(std::lround((D + 0.6) * fs), 0), y(K); double ph[13]; for (double& p : ph) p = 2 * PI * U();
        for (long k = 0; k < K; k++) { double c = k * f / fs, s = 0, w = std::min({1., k / fs / .005, (D - k / fs) / .005});
          if (odd) for (int h = 1; h <= 12; h++) s += (h % 2 ? 0.1 : 1) / h * std::sin(2 * PI * h * c + ph[h]);                                   // odd partials 20 dB down
          else { double q = c - std::floor(c); s = q < .5 ? std::pow(std::sin(2 * PI * q), 2) * (std::lround(std::floor(c)) % 2 ? 1 - a : 1) - .25 * (1 - a / 2) : -.25 * (1 - a / 2); }
          y[k] = w * s; e += y[k] * y[k]; }
        double sd = std::sqrt(e / K) * std::pow(10, -snr / 20) * std::sqrt(16000 / 4500.); for (size_t k = 0; k < x.size(); k++) x[k] = sd * N() + ((long)k >= o && (long)k < o + K ? y[k - o] : 0);
        Analyser A(x, fs, P); Vec fr; double st = D > .15 ? .010 : .005; for (double t = .3 + st / 2; t < .3 + D; t += st) { auto [h, q] = A.pitch(t); if (h > 0 && q > .6) fr.push_back(h); }
        if (fr.empty()) continue;
        m++; double r = quantile(fr, .5) / f; if (r > .45 && r < .55) dn++; else if (r > 1.8 && r < 2.2) up++; else if (std::abs(r - 1) > .05) ot++; else er.push_back(100 * std::abs(r - 1));
      }
      wrong[L] = m ? 100. * (dn + up + ot) / m : 100;
      printf("%s,%.0f,%.1f,%.0f,%.0f,%.0f,%.0f,%d,%d,%d,%d,%d,%.2f\n", odd ? "weak odd partials" : "pulses", D * 1000, a, snr, b.lo, b.hi, P.fLow, n, m, dn, up, ot, quantile(er, .5));
    }
    if (!odd && b.lo > 400) { if (a == 0) ok1 &= wrong[1] <= 5; else ok2 &= wrong[1] <= wrong[0] + 5; }
  }
  fprintf(stderr, "rule 1 (no doubling): %s\nrule 2 (doubling): %s\n", ok1 ? "met" : "NOT met", ok2 ? "met" : "NOT met");
}
