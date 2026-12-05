// Analysis helpers for the engine criteria (SPEC §13 Test patch): FFT, Welch
// transfer functions, spectra and pitch measurement. Test-only code.
#pragma once

#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace tst {

using cd = std::complex<double>;
constexpr double kPi = 3.14159265358979323846;

void fft(std::vector<cd>& a);

// 7-term Blackman-Harris window (side lobes below -180 dB) for spectra.
std::vector<double> bh7(size_t n);
std::vector<double> hann(size_t n);

// Magnitude spectrum (amplitude-normalised so a sine of amplitude A gives A at its peak bin).
std::vector<double> amplitudeSpectrum(const std::vector<double>& x, size_t offset, size_t n);

// Amplitude of a sinusoid at frequency f (Hz) in x (sample rate fs) by correlation over an
// integer number of samples (least squares fit of a cos + b sin + c).
double toneAmplitude(const std::vector<double>& x, size_t offset, size_t n, double fs, double f);

// Welch transfer-function estimate H = Pxy / Pxx, Hann segments of len with 50 % overlap.
struct Transfer {
  double binHz;
  std::vector<cd> h;
  std::vector<double> coherence;
  cd at(double f) const;
  double dbAt(double f) const { return 20.0 * std::log10(std::abs(at(f))); }
};
Transfer welch(const std::vector<double>& in, const std::vector<double>& out, double fs, size_t len);

// Mean frequency from the timing of level crossings in one direction (rising if up).
double crossingFrequency(const std::vector<double>& x, size_t offset, size_t n, double fs, bool up,
                         double level = 0.0);

// Deterministic white noise (uniform, given RMS).
std::vector<double> whiteNoise(size_t n, double rms, uint32_t seed = 12345);

double cents(double f, double ref);
double rms(const std::vector<double>& x, size_t offset, size_t n);

}  // namespace tst

namespace tst {
// Refines the frequency of a sinusoidal component near fApprox from the phase advance of its
// complex amplitude between the first and second half of the interval.
double refineFrequency(const std::vector<double>& x, size_t offset, size_t n, double fs, double fApprox);
}  // namespace tst
