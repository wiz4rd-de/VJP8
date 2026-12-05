#include "support/dsp.h"

#include <algorithm>

namespace tst {

void fft(std::vector<cd>& a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(a[i], a[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    const double ang = -2.0 * kPi / static_cast<double>(len);
    for (size_t i = 0; i < n; i += len) {
      for (size_t k = 0; k < len / 2; ++k) {
        const cd w(std::cos(ang * k), std::sin(ang * k));
        const cd u = a[i + k], v = a[i + k + len / 2] * w;
        a[i + k] = u + v;
        a[i + k + len / 2] = u - v;
      }
    }
  }
}

std::vector<double> bh7(size_t n) {
  static const double c[7] = {0.27105140069342, -0.43329793923448, 0.21812299954311, -0.06592544638803,
                              0.01081174209837, -0.00077658482522, 0.00001388721735};
  std::vector<double> w(n);
  for (size_t i = 0; i < n; ++i) {
    double s = 0.0;
    for (int k = 0; k < 7; ++k) s += c[k] * std::cos(2.0 * kPi * k * static_cast<double>(i) / n);
    w[i] = s;
  }
  return w;
}

std::vector<double> hann(size_t n) {
  std::vector<double> w(n);
  for (size_t i = 0; i < n; ++i) w[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / n);
  return w;
}

std::vector<double> amplitudeSpectrum(const std::vector<double>& x, size_t offset, size_t n) {
  const auto w = bh7(n);
  double mean = 0.0;
  for (size_t i = 0; i < n; ++i) mean += x[offset + i];
  mean /= n;
  double wsum = 0.0;
  std::vector<cd> a(n);
  for (size_t i = 0; i < n; ++i) {
    a[i] = (x[offset + i] - mean) * w[i];
    wsum += w[i];
  }
  fft(a);
  std::vector<double> m(n / 2 + 1);
  for (size_t i = 0; i <= n / 2; ++i) m[i] = 2.0 * std::abs(a[i]) / wsum;
  return m;
}

double toneAmplitude(const std::vector<double>& x, size_t offset, size_t n, double fs, double f) {
  // Solve the 3x3 normal equations for a cos + b sin + c.
  double cc = 0, ss = 0, cs = 0, c1 = 0, s1 = 0, xc = 0, xs = 0, x1 = 0;
  for (size_t i = 0; i < n; ++i) {
    const double ph = 2.0 * kPi * f * static_cast<double>(i) / fs;
    const double c = std::cos(ph), s = std::sin(ph), v = x[offset + i];
    cc += c * c; ss += s * s; cs += c * s; c1 += c; s1 += s;
    xc += v * c; xs += v * s; x1 += v;
  }
  const double N = static_cast<double>(n);
  // matrix [[cc cs c1][cs ss s1][c1 s1 N]] * [a b c] = [xc xs x1]
  double M[3][4] = {{cc, cs, c1, xc}, {cs, ss, s1, xs}, {c1, s1, N, x1}};
  for (int i = 0; i < 3; ++i) {
    int p = i;
    for (int r = i + 1; r < 3; ++r)
      if (std::fabs(M[r][i]) > std::fabs(M[p][i])) p = r;
    for (int k = 0; k < 4; ++k) std::swap(M[i][k], M[p][k]);
    for (int r = 0; r < 3; ++r) {
      if (r == i) continue;
      const double fct = M[r][i] / M[i][i];
      for (int k = 0; k < 4; ++k) M[r][k] -= fct * M[i][k];
    }
  }
  const double a = M[0][3] / M[0][0], b = M[1][3] / M[1][1];
  return std::sqrt(a * a + b * b);
}

cd Transfer::at(double f) const {
  const double pos = f / binHz;
  const size_t i = static_cast<size_t>(std::floor(pos));
  if (i + 1 >= h.size()) return h.back();
  const double t = pos - static_cast<double>(i);
  return h[i] * (1.0 - t) + h[i + 1] * t;
}

Transfer welch(const std::vector<double>& in, const std::vector<double>& out, double fs, size_t len) {
  const auto w = hann(len);
  std::vector<cd> pxy(len / 2 + 1, 0.0);
  std::vector<double> pxx(len / 2 + 1, 0.0), pyy(len / 2 + 1, 0.0);
  const size_t n = std::min(in.size(), out.size());
  std::vector<cd> a(len), b(len);
  for (size_t start = 0; start + len <= n; start += len / 2) {
    for (size_t i = 0; i < len; ++i) {
      a[i] = in[start + i] * w[i];
      b[i] = out[start + i] * w[i];
    }
    fft(a);
    fft(b);
    for (size_t i = 0; i <= len / 2; ++i) {
      pxy[i] += std::conj(a[i]) * b[i];
      pxx[i] += std::norm(a[i]);
      pyy[i] += std::norm(b[i]);
    }
  }
  Transfer t;
  t.binHz = fs / static_cast<double>(len);
  t.h.resize(len / 2 + 1);
  t.coherence.resize(len / 2 + 1);
  for (size_t i = 0; i <= len / 2; ++i) {
    t.h[i] = pxy[i] / pxx[i];
    t.coherence[i] = std::norm(pxy[i]) / (pxx[i] * pyy[i]);
  }
  return t;
}

double crossingFrequency(const std::vector<double>& x, size_t offset, size_t n, double fs, bool up,
                         double level) {
  double first = -1.0, last = -1.0;
  long count = 0;
  for (size_t i = offset + 1; i < offset + n; ++i) {
    const double a = x[i - 1] - level, b = x[i] - level;
    const bool hit = up ? (a < 0.0 && b >= 0.0) : (a > 0.0 && b <= 0.0);
    if (!hit) continue;
    const double t = static_cast<double>(i - 1) + a / (a - b);
    if (first < 0.0) first = t;
    last = t;
    ++count;
  }
  if (count < 2) return 0.0;
  return (count - 1) * fs / (last - first);
}

std::vector<double> whiteNoise(size_t n, double r, uint32_t seed) {
  std::vector<double> v(n);
  uint32_t x = seed;
  const double scale = r * std::sqrt(3.0);
  for (size_t i = 0; i < n; ++i) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    v[i] = scale * (static_cast<double>(x) / 4294967296.0 * 2.0 - 1.0);
  }
  return v;
}

double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }

double rms(const std::vector<double>& x, size_t offset, size_t n) {
  double s = 0.0;
  for (size_t i = 0; i < n; ++i) s += x[offset + i] * x[offset + i];
  return std::sqrt(s / n);
}

}  // namespace tst

namespace tst {
double refineFrequency(const std::vector<double>& x, size_t offset, size_t n, double fs, double f0) {
  const size_t h = n / 2;
  auto amp = [&](size_t start) {
    // Hann-weighted complex amplitude at f0, phase referenced to sample 0 of x.
    cd acc = 0.0;
    for (size_t i = 0; i < h; ++i) {
      const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / h);
      const double ph = -2.0 * kPi * f0 * static_cast<double>(start + i) / fs;
      acc += w * x[start + i] * cd(std::cos(ph), std::sin(ph));
    }
    return acc;
  };
  const cd a = amp(offset), b = amp(offset + h);
  const double dphi = std::arg(b / a);
  return f0 + dphi * fs / (2.0 * kPi * static_cast<double>(h));
}
}  // namespace tst
