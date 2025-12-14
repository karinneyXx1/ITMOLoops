#include "model.h"
#include "parser.h"
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace itmoloops::parser {

class TempFile {
public:
  TempFile(const std::string &content) {
    std::string filename = "test_" + std::to_string(rand()) + ".txt";
    path_ = fs::temp_directory_path() / filename;

    std::ofstream file(path_);
    if (!file.is_open()) {
      throw std::runtime_error("Failed to create temporary file");
    }
    file << content;
    file.close();
  }

  ~TempFile() {
    if (fs::exists(path_)) {
      fs::remove(path_);
    }
  }

  std::string Path() const { return path_.string(); }

private:
  fs::path path_;
};

TEST(ParserTest, ParsesSimpleScore) {
  std::string content = R"(
bpm 120

instrument piano sine
    attack=0.01
    release=0.1
end

pattern main resolution 8
    00 piano C5 4 80
    04 piano D5 4 80
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);
    EXPECT_EQ(score.patterns.size(), 1);

    auto it = score.instruments.find("piano");
    ASSERT_NE(it, score.instruments.end());
    EXPECT_EQ(it->second.name, "piano");
    EXPECT_EQ(it->second.type, "sine");
    EXPECT_EQ(it->second.params.size(), 2);

    auto pat_it = score.patterns.find("main");
    ASSERT_NE(pat_it, score.patterns.end());
    EXPECT_EQ(pat_it->second.name, "main");
    EXPECT_EQ(pat_it->second.resolution, 8);
    EXPECT_EQ(pat_it->second.events.size(), 2);

    const auto &event = pat_it->second.events[0];
    EXPECT_EQ(event.type_, model::PatternEventType::kNote);
    EXPECT_TRUE(event.note.has_value());
    EXPECT_EQ(event.note->instrument, "piano");
    EXPECT_EQ(event.note->pitch, "C5");
    EXPECT_EQ(event.note->duration_unit, 4);
    EXPECT_EQ(event.note->velocity, 80);
  });
}

TEST(ParserTest, SortsEventsByTime) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern main resolution 8
    13 test C5 2 50
    00 test D5 2 50  
    28 test E5 2 50
    05 test F5 2 50
end
)";

  TempFile temp(content);
  ScoreParser parser;

  auto score = parser.ParseFile(temp.Path());
  auto &events = score.patterns["main"].events;

  for (size_t i = 1; i < events.size(); i++) {
    EXPECT_LE(events[i - 1].start_unit, events[i].start_unit);
  }

  EXPECT_EQ(events[0].start_unit, 0);
  EXPECT_EQ(events[1].start_unit, 5);
  EXPECT_EQ(events[2].start_unit, 13);
  EXPECT_EQ(events[3].start_unit, 28);
}

TEST(ParserTest, ThrowsWhenNoMainPattern) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern not_main resolution 8
    00 test C5 4 100
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnDuplicateInstrument) {
  std::string content = R"(
bpm 120

instrument piano sine
end

instrument piano square
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnInvalidBPM) {
  std::string content = R"(
bpm not_a_number

instrument test sine
end

pattern main resolution 8
    00 test C5 4 100
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnInvalidNoteFormat) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern main resolution 8
    00 test C5 4
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnInvalidVelocity) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern main resolution 8
    00 test C5 4 150
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnInvalidInstrumentParam) {
  std::string content = R"(
bpm 120

instrument test sine
    attack 0.1
end

pattern main resolution 8
    00 test C5 4 100
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnEmptyPatternCall) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern main resolution 8
    00 @
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, ThrowsOnNonPositiveResolution) {
  std::string content = R"(
bpm 120

instrument test sine
end

pattern main resolution 0
    00 test C5 4 100
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_THROW({ parser.ParseFile(temp.Path()); }, ParseException);
}

TEST(ParserTest, IgnoresComments) {
  std::string content = R"(
bpm 120

instrument piano sine
    attack=0.01
    release=0.1
end

pattern main resolution 8
    00 piano C5 4 80
end
)";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);
    EXPECT_EQ(score.patterns.size(), 1);

    auto &params = score.instruments["piano"].params;
    EXPECT_EQ(params.size(), 2);
  });
}

TEST(ParserTest, HandlesWhitespace) {
  std::string content =
      "  bpm\t120  \n\n  instrument  \t piano  \tsine  \n    "
      "attack=0."
      "01\nend\n\npattern\tmain\tresolution\t8\n\t00\tpiano\tC5\t4\t80\nend";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);
    EXPECT_EQ(score.patterns.size(), 1);
    EXPECT_EQ(score.instruments["piano"].type, "sine");
  });
}

TEST(ParserTest, ParsesEffectsWithParameters) {
  std::string content = R"(
bpm 120

instrument test sine
    effect echo delay=0.3 decay=0.2
    effect gain gain=0.5
    effect tremolo freq=5.0 depth=0.8
end

pattern main resolution 4
    00 test C5 4 100
end
)";

  TempFile temp(content);
  ScoreParser parser;

  auto score = parser.ParseFile(temp.Path());
  const auto &effects = score.instruments["test"].effects;

  EXPECT_EQ(effects.size(), 3);

  EXPECT_EQ(effects[0].type, "echo");
  EXPECT_EQ(effects[0].params.size(), 2);
  EXPECT_EQ(effects[0].params[0].key, "delay");
  EXPECT_EQ(effects[0].params[0].value, "0.3");
  EXPECT_EQ(effects[0].params[1].key, "decay");
  EXPECT_EQ(effects[0].params[1].value, "0.2");

  EXPECT_EQ(effects[1].type, "gain");
  EXPECT_EQ(effects[1].params.size(), 1);
  EXPECT_EQ(effects[1].params[0].key, "gain");
  EXPECT_EQ(effects[1].params[0].value, "0.5");
}

TEST(ParserTest, HandlesTabsOnly) {
  std::string content = "\tbpm\t120\n"
                        "\tinstrument\tpiano\tsine\n"
                        "\tattack=0.5\n"
                        "end\n"
                        "\tpattern\tmain\tresolution\t8\n"
                        "\t00\tpiano\tC5\t4\t80\n"
                        "end\n";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);
    EXPECT_EQ(score.patterns.size(), 1);

    EXPECT_EQ(score.instruments["piano"].type, "sine");
    EXPECT_EQ(score.instruments["piano"].params.size(), 1);

    auto &events = score.patterns["main"].events;
    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].note->instrument, "piano");
    EXPECT_EQ(events[0].note->pitch, "C5");
  });
}

TEST(ParserTest, HandlesMixedTabsAndSpaces) {
  std::string content = "  bpm\t\t120\n"
                        "instrument \t piano   sine\n"
                        "   attack=0.01\t\t\n"
                        "end\n"
                        "pattern\t main   resolution\t8\n"
                        "   00\tpiano\tC5   4\t80\n"
                        "end";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);
    EXPECT_EQ(score.patterns.size(), 1);
    EXPECT_EQ(score.instruments["piano"].type, "sine");

    auto &events = score.patterns["main"].events;
    EXPECT_EQ(events.size(), 1);
  });
}

TEST(ParserTest, HandlesWeirdTabPlacement) {
  std::string content = "\tbpm  \t120\t\n"
                        "instrument\tpiano\t sine\t\n"
                        "\tattack=0.02\t\n"
                        "end\n"
                        "pattern\tmain\tresolution\t8\n"
                        "\t00\tpiano\tC5\t4\t80\t\n"
                        "end";

  TempFile temp(content);
  ScoreParser parser;

  EXPECT_NO_THROW({
    auto score = parser.ParseFile(temp.Path());

    EXPECT_EQ(score.bpm, 120);
    EXPECT_EQ(score.instruments.size(), 1);

    auto &inst = score.instruments["piano"];
    EXPECT_EQ(inst.type, "sine");
    EXPECT_EQ(inst.params.size(), 1);

    auto &events = score.patterns["main"].events;
    EXPECT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].start_unit, 0);
  });
}

} // namespace itmoloops::parser