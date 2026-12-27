// Crow-like phrases. A phrase is the stretch of sound around a peak that stays within `drop` dB of it and `margin` dB above the
// background, with pauses of at most `gap` ms. It is crow-like if it is long enough, nearly continuous, periodic, not too low, and
// begins and ends inside the recording. The limits were set on ESC-50 (40 rooster and 40 hen clips), see crow_check.cpp.
#pragma once
#include "calls.hpp"
#include <map>
struct Limits { double shortest = 1.35, longest = 3.1, filled = 0.80, periodic = 0.45, pitch = 530; };
struct Phrase {
  double seconds, filled, periodic, pitch, peak; bool whole;
  bool crow(const Limits& m) const { return whole && seconds >= m.shortest && seconds <= m.longest && filled >= m.filled && periodic >= m.periodic && pitch >= m.pitch; }
};
struct PhraseFinder {
  Analyser a; double bg = NAN; std::vector<long> order; std::map<long, std::pair<double, double>> memo;
  static Params params() { Params p; p.envWin = 0.020; return p; }
  PhraseFinder(const Vec& x, double fs) : a(x, fs, params()) {
    Vec live; for (double v : a.env) if (v > -100) live.push_back(v);                 // digital silence is not background
    bg = quantile(live, 0.10); order.resize(a.env.size()); for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](long i, long j) { return a.env[i] > a.env[j]; });
  }
  std::vector<Phrase> find(double drop = 20, long gap = 250, double margin = 4) {
    const Vec& e = a.env; long n = e.size(); std::vector<char> used(n, 0); std::vector<Phrase> out;
    for (long i : order) {                                                            // loudest first
      if (!(e[i] >= bg + 15)) break;
      if (used[i]) continue;
      double th = std::max(e[i] - drop, bg + margin), on = 0, per = 0, all = 0; long l = i, r = i, q = 0; Vec f0;
      for (long j = i; j >= 0 && !used[j]; j--) { if (e[j] >= th) { l = j; q = 0; } else if (++q > gap) break; }
      q = 0; for (long j = i; j < n && !used[j]; j++) { if (e[j] >= th) { r = j; q = 0; } else if (++q > gap) break; }
      for (long j = l; j <= r; j++) { used[j] = 1; on += e[j] >= th; }
      double d = (r - l + 1) / 1000.0; if (d < 1.2 || d > 4 || on < 700 * d) continue;   // far from the limits: skip the pitch
      for (long j = l; j <= r; j += 10) if (e[j] >= th) { auto it = memo.find(j); if (it == memo.end()) it = memo.emplace(j, a.pitch(j / 1000.0)).first; all++; if (it->second.second > 0.6) { per++; f0.push_back(it->second.first); } }
      out.push_back({d, on / (1000 * d), per / all, f0.empty() ? 0 : quantile(f0, 0.5), e[i], l > 0 && r < n - 1});
    }
    return out;
  }
};
inline int crows(const Vec& x, double fs) { PhraseFinder p(x, fs); int n = 0; for (auto& q : p.find()) n += q.crow(Limits{}); return n; }
