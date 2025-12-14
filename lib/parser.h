#pragma once
#include "model.h"
#include <stdexcept>
#include <string>
#include <vector>

namespace itmoloops::parser {

class ParseException : public std::runtime_error {
public:
  explicit ParseException(const std::string &msg) : std::runtime_error(msg) {}
};

enum class ParserState { kGlobal, kInInstrument, kInPattern };

class ParserContext {
public:
  ParserState state = ParserState::kGlobal;

  model::InstrumentDef *current_instrument = nullptr;
  model::PatternDef *current_pattern = nullptr;

  void Reset() {
    state = ParserState::kGlobal;
    current_instrument = nullptr;
    current_pattern = nullptr;
  }
};

class ScoreParser {
public:
  model::Score ParseFile(const std::string &path);

private:
  void StripComment(std::string &line);
  void ParseLine(const std::string &line);
  static std::vector<std::string> Tokenize(const std::string &line);
  void ParseGlobal(const std::vector<std::string> &tokens);
  void BeginInstrument(const std::vector<std::string> &tokens);
  void ParseInstrumentLine(const std::vector<std::string> &tokens);
  void EndInstrument();
  void BeginPattern(const std::vector<std::string> &tokens);
  void ParsePatternLine(const std::vector<std::string> &tokens);
  void EndPattern();

private:
  std::string base_dir_;
  ParserContext context_; // состояние парсера
  model::Score score_;
};

} // namespace itmoloops::parser