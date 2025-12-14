#include "render.h"
#include "effects.h"
#include "model.h"
#include "pitch.h"
#include "synth.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace itmoloops::render {

std::vector<TimelineEvent> TimelineBuilder::Build(const model::Score &score) {
  auto it = score.patterns.find("main");
  if (it == score.patterns.end())
    throw std::runtime_error("Score does not contain required pattern 'main'");

  std::vector<TimelineEvent> result;
  ExpandPattern(it->second, score, 0.0f, result);
  // Сортировка по времени
  std::sort(result.begin(), result.end(),
            [](const TimelineEvent &a, const TimelineEvent &b) {
              return a.start_sec < b.start_sec;
            });

  return result;
}

void TimelineBuilder::ExpandPattern(const model::PatternDef &pattern,
                                    const model::Score &score,
                                    float base_time_sec,
                                    std::vector<TimelineEvent> &out) {
  // Перевод из юнитов в секунды
  float sec_per_unit = (60.0f / score.bpm) / pattern.resolution;
  for (const auto &event : pattern.events) {
    float abs_time = base_time_sec + event.start_unit * sec_per_unit;
    if (event.type_ == model::PatternEventType::kNote) {
      const auto &note = event.note.value();
      TimelineEvent te;
      te.start_sec = abs_time;
      te.duration_sec = note.duration_unit * sec_per_unit;
      te.velocity = note.velocity;
      te.instrument = note.instrument;
      te.frequency = itmoloops::synth::PitchToFrequency(note.pitch);
      out.push_back(te);
    } else if (event.type_ == model::PatternEventType::kCall) {
      const auto &call = event.call.value();
      auto it = score.patterns.find(call.pattern_name);
      if (it == score.patterns.end())
        throw std::runtime_error("Unknown pattern: " + call.pattern_name);
      ExpandPattern(it->second, score, abs_time, out);
    }
  }
}

void InstrumentBus::AddVoice(const TimelineEvent &event,
                             synth::Instrument &instrument) {
  std::vector<float> note = instrument.RenderNote(
      event.frequency, event.duration_sec, event.velocity, sample_rate_);

  if (note.empty())
    return;

  int start_index = static_cast<int>(event.start_sec * sample_rate_);
  start_index = std::max(0, start_index);

  size_t end_index = static_cast<size_t>(start_index) + note.size();
  if (end_index > mix_.size()) {
    mix_.resize(end_index, 0.0f);
  }

  for (size_t i = 0; i < note.size(); i++) {
    size_t pos = static_cast<size_t>(start_index) + i;
    if (pos < mix_.size()) {
      mix_[pos] += note[i];
    }
  }
}

std::vector<float> InstrumentBus::Mix() const { return mix_; }

std::vector<float>
TrackRenderer::Render(const std::vector<TimelineEvent> &events,
                      const model::Score &score, int sample_rate) {
  using namespace itmoloops::synth;
  using namespace itmoloops::effects;
  std::map<std::string, std::unique_ptr<Instrument>> instruments;

  for (const auto &it : score.instruments) {
    std::unique_ptr<Instrument> instr = InstrumentFactory::Create(it.second);

    for (const auto &effect_def : it.second.effects) {
      if (effect_def.type == "echo") {
        float delay = 0.0f;
        float decay = 0.0f;

        for (const auto &param : effect_def.params) {
          if (param.key == "delay")
            delay = std::stof(param.value);
          else if (param.key == "decay")
            decay = std::stof(param.value);
        }

        instr->AddEffect(
            std::make_unique<EchoEffect>(delay, decay, sample_rate));
      } else if (effect_def.type == "gain") {
        float gain = 1.0f;
        for (const auto &param : effect_def.params) {
          if (param.key == "gain")
            gain = std::stof(param.value);
        }
        instr->AddEffect(std::make_unique<GainEffect>(gain));
      } else if (effect_def.type == "tremolo") {
        float freq = 5.0f;
        float depth = 0.5f;

        for (const auto &param : effect_def.params) {
          if (param.key == "freq")
            freq = std::stof(param.value);
          else if (param.key == "depth")
            depth = std::stof(param.value);
        }

        instr->AddEffect(
            std::make_unique<TremoloEffect>(freq, depth, sample_rate));
      }
    }

    instruments[it.first] = std::move(instr);
  }

  std::map<std::string, float> instrument_tail_sec;

  for (const auto &it : score.instruments) {
    float release_sec = 0.0f;
    float echo_tail = 0.0f;

    for (const auto &p : it.second.params) {
      if (p.key == "release") {
        try {
          release_sec = std::stof(p.value);
        } catch (...) {
        }
      }
    }

    for (const auto &eff : it.second.effects) {
      if (eff.type != "echo")
        continue;

      float delay = 0.0f;
      float decay = 0.0f;

      for (const auto &p : eff.params) {
        if (p.key == "delay")
          delay = std::stof(p.value);
        else if (p.key == "decay")
          decay = std::stof(p.value);
      }

      if (delay > 0.0f && decay > 0.0f && decay < 1.0f) {
        int repeats =
            static_cast<int>(std::ceil(std::log(0.001f) / std::log(decay)));
        if (repeats < 1)
          repeats = 1;
        if (repeats > 32)
          repeats = 32;
        echo_tail = std::max(echo_tail, delay * repeats);
      }
    }

    instrument_tail_sec[it.first] = release_sec + echo_tail + 0.02f;
  }

  std::map<std::string, InstrumentBus> buses;
  for (const auto &it : instruments) {
    buses[it.first] = InstrumentBus(sample_rate);
  }

  for (const auto &event : events) {
    auto it_instr = instruments.find(event.instrument);
    auto it_bus = buses.find(event.instrument);

    if (it_instr == instruments.end() || it_bus == buses.end()) {
      throw std::runtime_error("Unknown instrument: " + event.instrument);
    }

    TimelineEvent e = event;

    auto tail_it = instrument_tail_sec.find(event.instrument);
    if (tail_it != instrument_tail_sec.end()) {
      e.duration_sec += tail_it->second;
    }

    it_bus->second.AddVoice(e, *(it_instr->second));
  }

  size_t max_len = 0;
  for (auto &bus : buses) {
    auto mix = bus.second.Mix();
    max_len = std::max(max_len, mix.size());
  }

  if (max_len == 0) {
    return {};
  }

  std::vector<float> final(max_len, 0.0f);

  for (auto &bus : buses) {
    auto mix = bus.second.Mix();
    for (size_t i = 0; i < mix.size(); ++i) {
      final[i] +=
          mix[i] * 0.8f; // уменьшение громкости для предотвращения клиппинга
    }
  }

  float peak = 0.0f;
  for (float v : final) {
    peak = std::max(peak, std::abs(v));
  }

  if (peak > 1.0f) {
    float scale = 1.0f / peak;
    for (float &v : final) {
      v *= scale;
    }
  }

  for (float &v : final) {
    if (v > 1.0f)
      v = 1.0f;
    else if (v < -1.0f)
      v = -1.0f;
  }

  final.resize(final.size() + static_cast<size_t>(sample_rate * 0.1f), 0.0f);

  return final;
}

static int16_t FloatToPCM16(float x) {
  x = std::clamp(x, -1.0f, 1.0f);
  return static_cast<int16_t>(x * 32767.0f);
}

void WavWriter::WriteMono16(const std::string &path,
                            const std::vector<float> &samples,
                            int sample_rate) {
  std::ofstream f(path, std::ios::binary);
  if (!f.is_open()) {
    throw std::runtime_error("Cannot open WAV file for writing: " + path);
  }

  uint32_t data_chunk_size = samples.size() * sizeof(int16_t);
  uint32_t fmt_chunk_size = 16;
  uint32_t riff_chunk_size = 4 + (8 + fmt_chunk_size) + (8 + data_chunk_size);

  f.write("RIFF", 4);
  f.write(reinterpret_cast<const char *>(&riff_chunk_size), 4);
  f.write("WAVE", 4);
  f.write("fmt ", 4);
  f.write(reinterpret_cast<const char *>(&fmt_chunk_size), 4);

  uint16_t audio_format = 1;
  uint16_t num_channels = 1;
  uint32_t sample_rate_u = sample_rate;
  uint16_t bits_per_sample = 16;
  uint16_t block_align = num_channels * bits_per_sample / 8;
  uint32_t byte_rate = sample_rate_u * block_align;
  f.write(reinterpret_cast<const char *>(&audio_format), 2);
  f.write(reinterpret_cast<const char *>(&num_channels), 2);
  f.write(reinterpret_cast<const char *>(&sample_rate_u), 4);
  f.write(reinterpret_cast<const char *>(&byte_rate), 4);
  f.write(reinterpret_cast<const char *>(&block_align), 2);
  f.write(reinterpret_cast<const char *>(&bits_per_sample), 2);
  f.write("data", 4);
  f.write(reinterpret_cast<const char *>(&data_chunk_size), 4);
  for (float s : samples) {
    int16_t pcm = FloatToPCM16(s);
    f.write(reinterpret_cast<const char *>(&pcm), sizeof(int16_t));
  }
  f.close();
}

} // namespace itmoloops::render