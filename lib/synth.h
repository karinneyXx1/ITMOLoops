#pragma once

#include "effects.h"
#include "model.h"

#include <cmath>
#include <memory>
#include <vector>

namespace itmoloops::synth {

class ADSR {
public:
  ADSR() = default;
  ADSR(float attack, float release) : attack_(attack), release_(release) {}

  void Apply(std::vector<float> &samples, float duration_sec,
             int sample_rate) const;

  float GetAttack() const { return attack_; }
  float GetRelease() const { return release_; }

  void SetAttack(float attack) { attack_ = attack; }
  void SetRelease(float release) { release_ = release; }

private:
  float attack_ = 0.0f;  // длина атаки
  float release_ = 0.0f; // длина релиза
};

class Instrument {
public:
  virtual ~Instrument() = default;
  virtual std::vector<float> RenderNote(float frequency, float duration_sec,
                                        float velocity, int sample_rate) = 0;

  void AddEffect(std::unique_ptr<effects::Effect> effect) {
    effects_.push_back(std::move(effect));
  }

protected:
  void ApplyEffects(std::vector<float> &samples) {
    for (auto &effect : effects_) {
      effect->Apply(samples);
    }
  }

  ADSR adsr_;
  std::vector<std::unique_ptr<effects::Effect>> effects_;
};

class SamplerInstrument : public Instrument {
public:
  explicit SamplerInstrument(const model::InstrumentDef &def);
  std::vector<float> RenderNote(float frequency, float duration_sec,
                                float velocity, int sample_rate) override;

private:
  std::vector<float> sample_data_;
  int source_rate_ = 44100;

  float root_frequency_ = 440.0f; // частота корневой ноты
  int loop_start_ = -1; // начало зацикленной области.
  int loop_end_ = -1;   // конец зацикленной области.
};

class SineInstrument : public Instrument {
public:
  explicit SineInstrument(const model::InstrumentDef &def);

  std::vector<float> RenderNote(float frequency, float duration_sec,
                                float velocity, int sample_rate) override;
};

class SquareInstrument : public Instrument {
public:
  explicit SquareInstrument(const model::InstrumentDef &def);

  std::vector<float> RenderNote(float frequency, float duration_sec,
                                float velocity, int sample_rate) override;

private:
  float duty_ = 0.5f;
};

class TriangleInstrument : public Instrument {
public:
  explicit TriangleInstrument(const model::InstrumentDef &def);

  std::vector<float> RenderNote(float frequency, float duration_sec,
                                float velocity, int sample_rate) override;
};

class InstrumentFactory {
public:
  static std::unique_ptr<Instrument> Create(const model::InstrumentDef &def);
};

} // namespace itmoloops::synth