#include "effects.h"
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

namespace itmoloops::effects {

void GainEffect::Apply(std::vector<float> &samples) {
  for (size_t i = 0; i < samples.size(); ++i) {
    samples[i] *= gain_;
  }
}

void EchoEffect::Apply(std::vector<float> &samples) {
  if (samples.empty() || decay_ == 0.0f || delay_seconds_ <= 0.0f)
    return;

  int delay_samples = static_cast<int>(delay_seconds_ * sample_rate_);
  if (delay_samples <= 0)
    return;

  std::vector<float> result(samples);

  for (size_t i = delay_samples; i < samples.size(); ++i) {
    result[i] += decay_ * samples[i - delay_samples];
  }

  samples = std::move(result);
}

void TremoloEffect::Apply(std::vector<float> &samples) {
  // Проверка граничных случаев
  if (samples.empty() || depth_ == 0.0f || frequency_ <= 0.0f) {
    return;
  }

  float phase_increment =
      2.0f * M_PI * frequency_ / static_cast<float>(sample_rate_);

  float phase = 0.0f;

  for (size_t i = 0; i < samples.size(); ++i) {
    float sine_value = std::sin(phase);
    float modulator = 1.0f - depth_ + depth_ * sine_value;

    samples[i] = samples[i] * modulator;

    phase = phase + phase_increment;
    if (phase > 2.0f * M_PI) {
      phase = phase - 2.0f * M_PI;
    }
  }
}

} // namespace itmoloops::effects