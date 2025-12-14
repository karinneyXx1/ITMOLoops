#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace itmoloops::model {

// для параметров инструментов и эффектов
struct ParamKv {
  std::string key;
  std::string value;
};

struct EffectDef {
  std::string type;
  std::vector<ParamKv> params;
};

struct InstrumentDef {
  std::string name;
  std::string type;
  std::vector<ParamKv> params;
  std::vector<EffectDef> effects;
};

struct NoteEvent {
  int start_unit = 0;
  std::string instrument;
  std::string pitch; // высота ноты там например С5
  int duration_unit = 0;
  int velocity = 0; // громкость ноты
};

struct CallEvent {
  int start_unit = 0;
  std::string pattern_name;
};

enum class PatternEventType { kNote, kCall };

struct PatternEvent {
  PatternEventType type_;
  int start_unit = 0;
  std::optional<NoteEvent> note;
  std::optional<CallEvent> call;
};

struct PatternDef {
  std::string name;
  int resolution = 1; // сколько юнитов в одной доле
  std::vector<PatternEvent> events;
};

struct Score {
  int bpm = 120;
  std::map<std::string, InstrumentDef> instruments;
  std::map<std::string, PatternDef> patterns;
};

} // namespace itmoloops::model