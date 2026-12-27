// Small, dependency-free signal-processing helpers (C++17).
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using Vec = std::vector<double>;
constexpr double PI = 3.14159265358979323846;
inline double dB(double p) { return 10 * std::log10(p + 1e-20); }

/// Mono 32-bit float or 16-bit PCM WAV reader.
inline Vec readWav(const std::string& path, double& fs) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  std::vector<char> b((std::istreambuf_iterator<char>(f)), {});
  auto u32 = [&](size_t o) { uint32_t v; std::memcpy(&v, &b[o], 4); return v; };
  auto u16 = [&](size_t o) { uint16_t v; std::memcpy(&v, &b[o], 2); return v; };
  size_t o = 12; int bits = 0, ch = 1; Vec x;
  while (o + 8 <= b.size()) {
    std::string id(&b[o], 4); size_t n = u32(o + 4), d = o + 8;
    if (id == "fmt ") { ch = u16(d + 2); fs = u32(d + 4); bits = u16(d + 14); }
    if (id == "data") {
      n = std::min(n, b.size() - d);
      if (ch != 1 || (bits != 32 && bits != 16)) throw std::runtime_error("mono 16/32 bit expected: " + path);
      for (size_t i = 0; i + bits / 8 <= n; i += bits / 8) {
        if (bits == 32) { float v; std::memcpy(&v, &b[d + i], 4); x.push_back(v); }
        else { int16_t v; std::memcpy(&v, &b[d + i], 2); x.push_back(v / 32768.0); }
      }
      break;
    }
    o = d + n + (n & 1);
  }
  return x;
}

/// In-place radix-2 FFT.
inline void fft(std::vector<std::complex<double>>& a) {
  size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
  for (size_t len = 2; len <= n; len <<= 1) {
    std::complex<double> wl = std::polar(1.0, -2 * PI / len);
    std::vector<std::complex<double>> w(len / 2, 1.0);
    for (size_t k = 1; k < len / 2; k++) w[k] = w[k - 1] * wl;
    for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; k++) { auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
  }
}

/// Power spectrum of a Hann-windowed frame centred on sample c, zero-padded to nfft.
inline Vec frameSpectrum(const Vec& x, long c, int win, int nfft) {
  std::vector<std::complex<double>> a(nfft); double e = 0;
  for (int i = 0; i < win; i++) { long j = c - win / 2 + i; double w = 0.5 - 0.5 * std::cos(2 * PI * (i + 0.5) / win); e += w * w; a[i] = (j >= 0 && j < (long)x.size()) ? x[j] * w : 0; }
  fft(a); Vec p(nfft / 2 + 1); for (int k = 0; k <= nfft / 2; k++) p[k] = std::norm(a[k]) / e; return p;
}

/// Second-order Butterworth section, run forwards then backwards (zero phase, 4th order overall).
inline void butter2(Vec& x, double fc, double fs, bool high) {
  double w = std::tan(PI * fc / fs), q = std::sqrt(2.0), n = 1 / (1 + q * w + w * w);
  double b0 = high ? n : w * w * n, b1 = high ? -2 * b0 : 2 * b0, a1 = 2 * (w * w - 1) * n, a2 = (1 - q * w + w * w) * n;
  for (int pass = 0; pass < 2; pass++) { double z1 = 0, z2 = 0; for (double& v : x) { double y = b0 * v + z1; z1 = b1 * v - a1 * y + z2; z2 = b0 * v - a2 * y; v = y; } std::reverse(x.begin(), x.end()); }
}

inline double quantile(Vec v, double q) { if (v.empty()) return NAN; std::sort(v.begin(), v.end()); double p = q * (v.size() - 1); size_t i = (size_t)p; return i + 1 < v.size() ? v[i] + (p - i) * (v[i + 1] - v[i]) : v[i]; }

/// 8-bit greyscale PNG with stored (uncompressed) deflate blocks.
inline void writePng(const std::string& path, int w, int h, const std::vector<uint8_t>& g) {
  static uint32_t T[256]; if (!T[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; T[i] = c; }
  auto be = [](std::string& s, uint32_t v) { for (int k = 24; k >= 0; k -= 8) s += (char)(v >> k); };
  std::ofstream f(path, std::ios::binary); f.write("\x89PNG\r\n\x1a\n", 8);
  auto chunk = [&](std::string t, const std::string& d) { std::string s; be(s, d.size()); t += d; uint32_t c = ~0u; for (unsigned char ch : t) c = T[(c ^ ch) & 255] ^ (c >> 8); s += t; be(s, ~c); f << s; };
  std::string hd; be(hd, w); be(hd, h); hd += std::string("\x08\x00\x00\x00\x00", 5); chunk("IHDR", hd);
  std::string raw; for (int y = 0; y < h; y++) { raw += '\0'; raw.append((const char*)&g[(size_t)y * w], w); }
  std::string z("\x78\x01", 2); uint32_t a = 1, b = 0; for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  for (size_t o = 0; o < raw.size(); o += 65535) { size_t n = std::min<size_t>(65535, raw.size() - o); z += (char)(o + n >= raw.size()); z += (char)(n & 255); z += (char)(n >> 8); z += (char)(~n & 255); z += (char)((~n >> 8) & 255); z.append(raw, o, n); }
  be(z, (b << 16) | a); chunk("IDAT", z); chunk("IEND", "");
}
