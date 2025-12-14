#include "model.h"
#include "parser.h"
#include "render.h"
#include <exception>
#include <iostream>
#include <string>
#include <vector>

using namespace itmoloops;

int main(int argc, char **argv) {

  if (argc < 3) {
    std::cout << "Usage:\n"
              << "  ./itmoloops <input_score.txt> <output.wav>\n";
    return 1;
  }

  std::string score_path = argv[1];
  std::string wav_path = argv[2];

  try {
    parser::ScoreParser parser;
    model::Score score = parser.ParseFile(score_path);

    render::TimelineBuilder builder;
    std::vector<render::TimelineEvent> events = builder.Build(score);

    render::TrackRenderer renderer;
    std::vector<float> samples = renderer.Render(events, score, 44100);

    render::WavWriter::WriteMono16(wav_path, samples, 44100);

    std::cout << "WAV successfully written to: " << wav_path << "\n";

  } catch (const std::exception &ex) {
    std::cerr << "ERROR: " << ex.what() << "\n";
    return 1;
  }

  return 0;
}