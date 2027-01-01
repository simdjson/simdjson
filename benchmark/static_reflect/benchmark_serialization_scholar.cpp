#include <simdjson.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "benchmark_utils/benchmark_helper.h"

enum class Field {
  Medicine, Biology, Chemistry,
  ComputerScience [[= simdjson::rename<"Computer Science">]],
  Engineering, Physics,
  MaterialsScience [[= simdjson::rename<"Materials Science">]],
  Psychology,
  PoliticalScience [[= simdjson::rename<"Political Science">]],
  Art, Mathematics, History, Sociology, Geography, Economics, Business,
  Philosophy, Geology,
  EnvironmentalScience [[= simdjson::rename<"Environmental Science">]]
};

struct Paper {
  std::string id;
  std::vector<Field> fieldsOfStudy;
};

int main() {
  simdjson::padded_string json;
  std::vector<Paper> papers;
  if (auto error = simdjson::padded_string::load(
          SIMDJSON_BENCHMARK_DATA_DIR "semanticscholar-corpus.json").get(json)) {
    std::fprintf(stderr, "%s\n", simdjson::error_message(error));
    return EXIT_FAILURE;
  }
  if (auto error = simdjson::from(json).get(papers)) {
    std::fprintf(stderr, "%s\n", simdjson::error_message(error));
    return EXIT_FAILURE;
  }

  // Time the subject index only, excluding parsing and buffer allocation.
  simdjson::builder::string_builder output;
  auto write = [&] {
    output.clear();
    simdjson::builder::append(output, papers);
    std::string_view view;
    if (auto error = output.view().get(view)) {
      std::fprintf(stderr, "%s\n", simdjson::error_message(error));
      std::exit(EXIT_FAILURE);
    }
  };
  write();
  const size_t bytes = output.size();
  std::printf("# %zu papers, %zu output bytes\n", papers.size(), bytes);
  pretty_print(papers.size(), bytes, "bench_simdjson_scholar", bench(write));
}
