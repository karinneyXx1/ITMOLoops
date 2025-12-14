#pragma once

#include <string>
#include <vector>

#include "model.h"
#include "synth.h"

namespace itmoloops::render {

struct TimelineEvent {
  float start_sec = 0.0f;
  float duration_sec = 0.0f;
  float frequency = 0.0f; // частота ноты
  float velocity = 0.0f;  // громкость
  std::string instrument;
};

class TimelineBuilder {
public:
  std::vector<TimelineEvent> Build(const model::Score &score);

private:
  void ExpandPattern(const model::PatternDef &pattern,
                     const model::Score &score, float base_time_sec,
                     std::vector<TimelineEvent> &out);
};

class InstrumentBus {
public:
  InstrumentBus() : sample_rate_(44100) {}
  InstrumentBus(int sample_rate) : sample_rate_(sample_rate) {}

  void AddVoice(const TimelineEvent &event, synth::Instrument &instrument);
  std::vector<float> Mix() const;
  void Clear();

private:
  std::vector<float> mix_;
  int sample_rate_; // Частота дискретизации
};

class TrackRenderer {
public:
  std::vector<float> Render(const std::vector<TimelineEvent> &events,
                            const model::Score &score, int sample_rate = 44100);
};

class WavWriter {
public:
  static void WriteMono16(const std::string &path,
                          const std::vector<float> &samples,
                          int sample_rate = 44100);
};

} // namespace itmoloops::render