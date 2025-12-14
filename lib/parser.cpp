#include "parser.h"
#include "model.h"
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace itmoloops::parser {

using namespace itmoloops::model;

Score ScoreParser::ParseFile(const std::string &path) {
  // сброс состояния
  score_ = Score();
  context_ = ParserContext();

  base_dir_ = std::filesystem::path(path).parent_path().string();

  std::ifstream input_file(path);
  if (!input_file)
    throw ParseException("Cannot open file: " + path);

  std::string line;
  while (std::getline(input_file, line)) {
    StripComment(line);
    ParseLine(line);
  }

  if (!score_.patterns.count("main"))
    throw ParseException("Missing required pattern 'main'");

  return score_;
}

void ScoreParser::StripComment(std::string &line) {
  std::string out;
  out.reserve(line.size());
  bool inside_pitch = false;
  for (size_t i = 0; i < line.size(); i++) {
    char c = line[i];
    // начало ноты буква A–G
    if (!inside_pitch && (c >= 'A' && c <= 'G')) {
      inside_pitch = true;
    }
    // конец ноты :цифра
    if (inside_pitch && std::isdigit(c)) {
      inside_pitch = false;
    }
    if (c == '#' && inside_pitch) {
      out.push_back(c);
      continue;
    }
    if (c == '#') {
      break;
    }
    out.push_back(c);
  }
  line = out;
}

void ScoreParser::ParseLine(const std::string &line) {
  std::vector<std::string> tokens = Tokenize(line);

  if (tokens.empty()) {
    return;
  }
  switch (context_.state) {
  case ParserState::kGlobal:
    ParseGlobal(tokens);
    break;
  case ParserState::kInInstrument:
    ParseInstrumentLine(tokens);
    break;
  case ParserState::kInPattern:
    ParsePatternLine(tokens);
    break;
  }
}

void ScoreParser::ParseGlobal(const std::vector<std::string> &tokens) {
  if (tokens[0] == "bpm") {
    if (tokens.size() != 2) {
      throw ParseException("BPM directive must have exactly one argument");
    }

    try {
      score_.bpm = std::stoi(tokens[1]);
    } catch (const std::exception &) {
      throw ParseException("Invalid BPM value: " + tokens[1]);
    }
  } else if (tokens[0] == "instrument") {
    BeginInstrument(tokens);
  } else if (tokens[0] == "pattern") {
    BeginPattern(tokens);
  } else {
    throw ParseException("Unknown directive: " + tokens[0]);
  }
}

void ScoreParser::BeginInstrument(const std::vector<std::string> &tokens) {
  // должно быть как минимум 3 токена instrument имя и тип
  if (tokens.size() < 3) {
    throw ParseException("Instrument declaration must contain name and type");
  }

  std::string name = tokens[1];
  std::string type = tokens[2];

  if (score_.instruments.find(name) != score_.instruments.end()) {
    throw ParseException("Instrument with name '" + name +
                         "' already declared");
  }

  InstrumentDef instrument;
  instrument.name = name;
  instrument.type = type;

  score_.instruments[name] = instrument;
  context_.state = ParserState::kInInstrument;
  context_.current_instrument = &score_.instruments[name];
  context_.current_pattern = nullptr;
}

void ScoreParser::ParseInstrumentLine(const std::vector<std::string> &tokens) {
  if (!context_.current_instrument)
    throw ParseException("Parser is not inside an instrument block");

  if (tokens[0] == "end") {
    EndInstrument();
    return;
  }

  if (tokens[0] == "effect") {
    if (tokens.size() < 2)
      throw ParseException("Effect directive must contain effect type");

    model::EffectDef eff;
    eff.type = tokens[1];

    for (size_t i = 2; i < tokens.size(); i++) {
      const auto &tok = tokens[i];
      auto eq = tok.find('=');
      if (eq == std::string::npos)
        throw ParseException(
            "Expected key=value format for effect parameter: " + tok);

      std::string key = tok.substr(0, eq);
      std::string value = tok.substr(eq + 1);

      eff.params.push_back({key, value});
    }

    context_.current_instrument->effects.push_back(std::move(eff));
    return;
  }

  for (const auto &tok : tokens) {
    auto eq = tok.find('=');
    if (eq == std::string::npos)
      throw ParseException("Expected key=value format, got: " + tok);

    std::string key = tok.substr(0, eq);
    std::string value = tok.substr(eq + 1);

    if (key == "sample") {
      std::filesystem::path p = value;
      std::filesystem::path resolved = std::filesystem::path(base_dir_) / p;

      if (!std::filesystem::exists(resolved)) {
        auto project_root = std::filesystem::path(base_dir_).parent_path();
        auto fallback = project_root / p;

        if (std::filesystem::exists(fallback)) {
          resolved = fallback;
        } else {
          throw ParseException("Sample file not found: " + value);
        }
      }

      value = resolved.lexically_normal().string();
    }

    context_.current_instrument->params.push_back({key, value});
  }
}

void ScoreParser::EndInstrument() {
  context_.state = ParserState::kGlobal;
  context_.current_instrument = nullptr;
}

void ScoreParser::BeginPattern(const std::vector<std::string> &tokens) {
  // надо минимум 2 токена pattern и имя
  if (tokens.size() < 2) {
    throw ParseException("Pattern declaration must contain a name");
  }
  std::string name = tokens[1];
  if (score_.patterns.find(name) != score_.patterns.end()) {
    throw ParseException("Pattern with name '" + name + "' already declared");
  }

  PatternDef pattern;
  pattern.name = name;
  pattern.resolution = 1;

  for (std::size_t i = 2; i < tokens.size(); i++) {
    if (tokens[i] == "resolution") {
      if (i + 1 >= tokens.size()) {
        throw ParseException("Resolution directive requires a value");
      }

      try {
        pattern.resolution = std::stoi(tokens[i + 1]);
        if (pattern.resolution <= 0) {
          throw ParseException("Resolution must be a positive number");
        }
      } catch (const std::exception &) {
        throw ParseException("Invalid resolution value: " + tokens[i + 1]);
      }
      break;
    }
  }

  score_.patterns[name] = pattern;
  context_.state = ParserState::kInPattern;
  context_.current_pattern = &score_.patterns[name];
  context_.current_instrument = nullptr;
}

bool ComparePatternEvents(const PatternEvent &a, const PatternEvent &b) {
  return a.start_unit < b.start_unit;
}

void ScoreParser::ParsePatternLine(const std::vector<std::string> &tokens) {
  if (tokens[0] == "end") {
    std::vector<PatternEvent> &events = context_.current_pattern->events;

    // сорт по времени начала(start_unit)
    std::sort(events.begin(), events.end(), ComparePatternEvents);
    context_.state = ParserState::kGlobal;
    context_.current_pattern = nullptr;

    return;
  }

  if (tokens.size() < 2) {
    throw ParseException("Pattern line must contain at least 2 arguments");
  }

  PatternEvent event;
  try {
    event.start_unit = std::stoi(tokens[0]);
  } catch (const std::exception &) {
    throw ParseException("Invalid start time: " + tokens[0]);
  }

  if (tokens[1][0] == '@') {
    event.type_ = PatternEventType::kCall;

    CallEvent call;
    call.start_unit = event.start_unit;
    call.pattern_name = tokens[1].substr(1);

    if (call.pattern_name.empty()) {
      throw ParseException("Called pattern name cannot be empty");
    }
    event.call = call;
  } else {
    event.type_ = PatternEventType::kNote;

    // у ноты 5 полей
    if (tokens.size() != 5) {
      throw ParseException("Note must contain 5 fields: time instrument "
                           "pitch duration velocity");
    }

    NoteEvent note;
    note.start_unit = event.start_unit;
    note.instrument = tokens[1];
    note.pitch = tokens[2];

    try {
      note.duration_unit = std::stoi(tokens[3]);
    } catch (const std::exception &) {
      throw ParseException("Invalid note duration: " + tokens[3]);
    }

    try {
      note.velocity = std::stoi(tokens[4]);
    } catch (const std::exception &) {
      throw ParseException("Invalid velocity value: " + tokens[4]);
    }

    if (note.velocity < 0 || note.velocity > 100) {
      throw ParseException("Velocity must be in range 0-100");
    }

    event.note = note;
  }

  context_.current_pattern->events.push_back(event);
}

std::vector<std::string> ScoreParser::Tokenize(const std::string &line) {
  std::vector<std::string> tokens;
  std::string current;

  for (size_t i = 0; i < line.size(); ++i) {
    char c = line[i];
    if (c == ' ' || c == '\t') {
      if (!current.empty()) {
        tokens.push_back(current);
        current.clear();
      }
    } else {
      current.push_back(c);
    }
  }

  if (!current.empty()) {
    tokens.push_back(current);
  }

  return tokens;
}

} // namespace itmoloops::parser