#include "band_power.h"

#include <math.h>
#include <stdint.h>

/* Band power via a small Goertzel filter bank. We pick a handful of discrete
 * frequencies inside [band_lo, band_hi] and average their squared magnitude.
 * dtmf-like frequencies spread across the band keep it cheap while remaining
 * sensitive to rotor-whine / propeller drone signatures.
 */
#define FILTER_COUNT 6u

static float goertzel_mag2(const int16_t *samples, uint32_t n,
                           uint32_t sample_rate, float target_hz) {
  const float k = (float)((2u * 3.14159265f * target_hz) / sample_rate);
  const float coeff = 2.0f * cosf(k);
  float s_prev = 0.0f, s_prev2 = 0.0f;
  for (uint32_t i = 0; i < n; ++i) {
    const float s = (float)samples[i] + coeff * s_prev - s_prev2;
    s_prev2 = s_prev;
    s_prev = s;
  }
  const float power = s_prev * s_prev + s_prev2 * s_prev2 - coeff * s_prev * s_prev2;
  return power / (float)n;
}

float band_power_estimate(const int16_t *samples, uint32_t n,
                          uint32_t sample_rate,
                          uint32_t band_lo_hz, uint32_t band_hi_hz) {
  if (n == 0)
    return 0.0f;
  const uint32_t band = band_hi_hz - band_lo_hz;
  if (band == 0)
    return goertzel_mag2(samples, n, sample_rate, (float)band_lo_hz);
  float total = 0.0f;
  for (uint32_t f = 0; f < FILTER_COUNT; ++f) {
    const float hz = (float)band_lo_hz +
                     (float)f * (float)band / (float)(FILTER_COUNT - 1);
    total += goertzel_mag2(samples, n, sample_rate, hz);
  }
  return total / (float)FILTER_COUNT;
}

float window_rms(const int16_t *samples, uint32_t n) {
  if (n == 0)
    return 0.0f;
  double acc = 0.0;
  for (uint32_t i = 0; i < n; ++i) {
    const double v = (double)samples[i];
    acc += v * v;
  }
  return (float)sqrt(acc / (double)n);
}

int16_t window_peak(const int16_t *samples, uint32_t n) {
  int16_t mx = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const int16_t a = samples[i] < 0 ? (int16_t)-samples[i] : samples[i];
    if (a > mx)
      mx = a;
  }
  return mx;
}

float window_variance(const int16_t *samples, uint32_t n) {
  if (n == 0)
    return 0.0f;
  double mean = 0.0;
  for (uint32_t i = 0; i < n; ++i)
    mean += (double)samples[i];
  mean /= (double)n;
  double acc = 0.0;
  for (uint32_t i = 0; i < n; ++i) {
    const double d = (double)samples[i] - mean;
    acc += d * d;
  }
  return (float)(acc / (double)n);
}
