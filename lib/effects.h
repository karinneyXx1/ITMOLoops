#pragma once

#include <cmath>
#include <vector>

namespace itmoloops::effects {

class Effect {
public:
  virtual ~Effect() = default;
  virtual void Apply(std::vector<float> &samples) = 0;
};

class GainEffect : public Effect {
public:
  explicit GainEffect(float gain) : gain_(gain) {}
  void Apply(std::vector<float> &samples) override;

private:
  float gain_; // коэффициент на сколько меняется громкость
};

class EchoEffect : public Effect {
public:
  EchoEffect(float delay_seconds, float decay, int sample_rate)
      : delay_seconds_(delay_seconds), decay_(decay),
        sample_rate_(sample_rate) {}
  void Apply(std::vector<float> &samples) override;

private:
  float delay_seconds_; // длина задержки
  float decay_;         // как затухает(коэффицент)
  int sample_rate_;
};

class TremoloEffect : public Effect {
public:
  TremoloEffect(float frequency, float depth, int sample_rate)
      : frequency_(frequency), depth_(depth), sample_rate_(sample_rate) {}
  void Apply(std::vector<float> &samples) override;

private:
  float frequency_; // частота
  float depth_;     // амплитуда
  int sample_rate_; // частота дискретизации
};

} // namespace itmoloops::effects