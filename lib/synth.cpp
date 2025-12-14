#include "synth.h"
#include "model.h"
#include "pitch.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif
namespace itmoloops::synth {

void ADSR::Apply(std::vector<float> &samples, float duration_sec,
                 int sample_rate) const {
  int total = static_cast<int>(samples.size());
  if (total == 0)
    return;

  int attack_samples = static_cast<int>(attack_ * sample_rate);
  int release_samples = static_cast<int>(release_ * sample_rate);

  attack_samples = std::max(attack_samples, 0);
  release_samples = std::max(release_samples, 0);

  int release_start = total - release_samples;
  if (release_start < attack_samples) {
    release_start = attack_samples;
  }

  if (attack_samples > 0) {
    for (int i = 0; i < attack_samples && i < total; ++i) {
      float t = static_cast<float>(i) / attack_samples;
      samples[i] *= t;
    }
  }

  if (release_samples > 0) {
    int release_end = std::min(release_start + release_samples, total);

    for (int i = release_start; i < release_end; ++i) {
      float t = static_cast<float>(i - release_start) / release_samples;
      samples[i] *= (1.0f - t);
    }
  }
}

SineInstrument::SineInstrument(const model::InstrumentDef &def) {
  for (auto &p : def.params) {
    if (p.key == "attack")
      adsr_.SetAttack(std::stof(p.value));

    if (p.key == "release")
      adsr_.SetRelease(std::stof(p.value));
  }
}

std::vector<float> SineInstrument::RenderNote(float frequency,
                                              float duration_sec,
                                              float velocity, int sample_rate) {
  int count = static_cast<int>(duration_sec * sample_rate);
  std::vector<float> samples(count);

  float amp = velocity / 100.0f;

  for (int i = 0; i < count; i++) {
    float t = static_cast<float>(i) / sample_rate;
    samples[i] = amp * std::sin(2.0f * M_PI * frequency * t);
  }

  adsr_.Apply(samples, duration_sec, sample_rate);
  ApplyEffects(samples);
  return samples;
}

SquareInstrument::SquareInstrument(const model::InstrumentDef &def) {
  for (auto &p : def.params) {
    if (p.key == "duty")
      duty_ = std::stof(p.value) / 100.0f;

    if (p.key == "attack")
      adsr_.SetAttack(std::stof(p.value));

    if (p.key == "release")
      adsr_.SetRelease(std::stof(p.value));
  }
}

std::vector<float> SquareInstrument::RenderNote(float frequency,
                                                float duration_sec,
                                                float velocity,
                                                int sample_rate) {
  int count = static_cast<int>(duration_sec * sample_rate);
  std::vector<float> samples(count);

  float amp = velocity / 100.0f;
  if (frequency <= 0.0f)
    return samples;
  float period = sample_rate / frequency;
  float duty_samples = period * duty_;

  for (int i = 0; i < count; i++) {
    float pos = std::fmod(i, period);
    samples[i] = (pos < duty_samples) ? amp : -amp;
  }

  adsr_.Apply(samples, duration_sec, sample_rate);
  ApplyEffects(samples);
  return samples;
}

TriangleInstrument::TriangleInstrument(const model::InstrumentDef &def) {
  for (auto &p : def.params) {
    if (p.key == "attack")
      adsr_.SetAttack(std::stof(p.value));

    if (p.key == "release")
      adsr_.SetRelease(std::stof(p.value));
  }
}

std::vector<float> TriangleInstrument::RenderNote(float frequency,
                                                  float duration_sec,
                                                  float velocity,
                                                  int sample_rate) {
  int count = static_cast<int>(duration_sec * sample_rate);
  std::vector<float> samples(count);

  float amp = velocity / 100.0f;

  for (int i = 0; i < count; i++) {
    float t = static_cast<float>(i) / sample_rate;
    float v = std::fmod(t * frequency, 1.0f);
    float tri = (v < 0.5f) ? (v * 4.0f - 1.0f) : (3.0f - v * 4.0f);
    samples[i] = amp * tri;
  }

  adsr_.Apply(samples, duration_sec, sample_rate);
  ApplyEffects(samples);
  return samples;
}

std::unique_ptr<Instrument>
InstrumentFactory::Create(const model::InstrumentDef &def) {
  if (def.type == "sine")
    return std::make_unique<SineInstrument>(def);

  if (def.type == "square")
    return std::make_unique<SquareInstrument>(def);

  if (def.type == "triangle")
    return std::make_unique<TriangleInstrument>(def);

  if (def.type == "sampler")
    return std::make_unique<SamplerInstrument>(def);

  throw std::runtime_error("Unsupported instrument: " + def.type);
}

static std::vector<float> LoadWavMono16(const std::string &path,
                                        int &out_rate) {
  std::ifstream f(path, std::ios::binary);
  if (!f.is_open())
    throw std::runtime_error("Cannot open WAV file: " + path);

  char riff[4];
  f.read(riff, 4);
  if (std::strncmp(riff, "RIFF", 4) != 0)
    throw std::runtime_error("Invalid WAV (no RIFF): " + path);

  f.ignore(4);

  char wave[4];
  f.read(wave, 4);
  if (std::strncmp(wave, "WAVE", 4) != 0)
    throw std::runtime_error("Invalid WAV (no WAVE): " + path);

  char fmt_id[4];
  int32_t fmt_size;
  f.read(fmt_id, 4);
  f.read(reinterpret_cast<char *>(&fmt_size), 4);

  if (std::strncmp(fmt_id, "fmt ", 4) != 0)
    throw std::runtime_error("Invalid WAV: missing fmt chunk");

  int16_t audio_format, num_channels, bits_per_sample;
  int32_t sample_rate, byte_rate;

  int16_t block_align;

  f.read(reinterpret_cast<char *>(&audio_format), 2);
  f.read(reinterpret_cast<char *>(&num_channels), 2);
  f.read(reinterpret_cast<char *>(&sample_rate), 4);
  f.read(reinterpret_cast<char *>(&byte_rate), 4);
  f.read(reinterpret_cast<char *>(&block_align), 2);
  f.read(reinterpret_cast<char *>(&bits_per_sample), 2);
  out_rate = sample_rate;
  if (audio_format != 1)
    throw std::runtime_error("WAV is not PCM");
  if (num_channels != 1)
    throw std::runtime_error("WAV must be mono");
  if (bits_per_sample != 16)
    throw std::runtime_error("WAV must be 16-bit PCM");

  if (fmt_size > 16)
    f.ignore(fmt_size - 16);
  char data_id[4];
  int32_t data_size;
  f.read(data_id, 4);
  f.read(reinterpret_cast<char *>(&data_size), 4);

  if (std::strncmp(data_id, "data", 4) != 0)
    throw std::runtime_error("Invalid WAV: no data chunk");

  std::vector<float> samples;
  samples.reserve(data_size / 2);

  for (int i = 0; i < data_size / 2; i++) {
    int16_t sample;
    f.read(reinterpret_cast<char *>(&sample), 2);
    samples.push_back(sample / 32768.0f);
  }

  return samples;
}

SamplerInstrument::SamplerInstrument(const model::InstrumentDef &def) {
  for (auto &p : def.params) {
    if (p.key == "sample") {
      sample_data_ = LoadWavMono16(p.value, source_rate_);
    } else if (p.key == "root") {
      root_frequency_ = itmoloops::synth::PitchToFrequency(p.value);
    } else if (p.key == "loop") {
      auto pos = p.value.find(',');
      if (pos == std::string::npos)
        throw std::runtime_error("loop must be: start,end");

      loop_start_ = std::stoi(p.value.substr(0, pos));
      loop_end_ = std::stoi(p.value.substr(pos + 1));
    } else if (p.key == "attack") {
      adsr_.SetAttack(std::stof(p.value));
    } else if (p.key == "release") {
      adsr_.SetRelease(std::stof(p.value));
    }
  }

  if (sample_data_.empty())
    throw std::runtime_error("Sampler has no sample loaded");
  int size = static_cast<int>(sample_data_.size());
  if (loop_start_ >= 0 && loop_end_ > loop_start_) {
    loop_start_ = std::clamp(loop_start_, 0, size - 1);
    loop_end_ = std::clamp(loop_end_, loop_start_ + 1, size);
  }
}

std::vector<float> SamplerInstrument::RenderNote(float frequency,
                                                 float duration_sec,
                                                 float velocity,
                                                 int sample_rate) {
  float pitch_ratio = frequency / root_frequency_;
  pitch_ratio = std::max(pitch_ratio, 0.1f);

  float playback_speed = pitch_ratio;
  float sample_rate_ratio = static_cast<float>(source_rate_) / sample_rate;
  float step = sample_rate_ratio * playback_speed;

  int output_len = static_cast<int>(duration_sec * sample_rate);
  std::vector<float> out(output_len, 0.0f);

  if (sample_data_.empty() || step <= 0.0f)
    return out;

  float amp = velocity / 100.0f;
  int sample_size = static_cast<int>(sample_data_.size());

  for (int i = 0; i < output_len; ++i) {
    float t = i * step;

    if (loop_start_ >= 0 && loop_end_ > loop_start_ && t >= loop_end_) {
      float loop_len = loop_end_ - loop_start_;
      t = loop_start_ + std::fmod(t - loop_start_, loop_len);
    }

    if (t >= sample_size - 1)
      break;

    int i0 = static_cast<int>(t);
    int i1 = i0 + 1;
    float frac = t - i0;
    if (i0 < 0 || i1 >= sample_size)
      break;

    float s0 = sample_data_[i0];
    float s1 = (i1 < sample_size) ? sample_data_[i1] : s0;

    out[i] = amp * (s0 + (s1 - s0) * frac);
  }

  adsr_.Apply(out, duration_sec, sample_rate);
  ApplyEffects(out);
  return out;
}

} // namespace itmoloops::synth