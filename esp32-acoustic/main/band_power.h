#ifndef BAND_POWER_H
#define BAND_POWER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Estimates the signal power (relative units) inside a frequency band of an
 * audio window sampled via the ADC.
 *
 *   samples     - buffer of ADC readings (already centred)
 *   n           - number of samples in the window
 *   sample_rate - sample rate in Hz
 *   band_lo_hz  - lower band edge
 *   band_hi_hz  - upper band edge
 *
 * Returns a unitless power estimate in (0, +inf). Thresholds are applied on
 * the Raspberry Pi (see rpi-core/skysentry.json acoustic_band_power).
 *
 * Implemented with a Goertzel-style filter bank over the band to keep the
 * ESP32 cost small (O(N) per window, no FFT tables).
 */
float band_power_estimate(const int16_t *samples, uint32_t n,
                          uint32_t sample_rate,
                          uint32_t band_lo_hz, uint32_t band_hi_hz);

/* L2-ish "loudness": RMS of the centred window (unitless, 0..~32767). */
float window_rms(const int16_t *samples, uint32_t n);

/* Peak absolute sample in the window. */
int16_t window_peak(const int16_t *samples, uint32_t n);

/* Variance of the window (unitless). */
float window_variance(const int16_t *samples, uint32_t n);

#ifdef __cplusplus
}
#endif

#endif /* BAND_POWER_H */
