// extract_into() is noexcept: the with<Adapter> annotations of the structures
// nested in a requested member must be noexcept too. The structures may be
// recursive, and may be held by an optional, a container, a map, etc.
#include "simdjson.h"
#include <map>
#include <memory>
#include <optional>
#include <queue>
#include <string>
#include <vector>

#if SIMDJSON_STATIC_REFLECTION

using namespace simdjson;

struct yes_no {
#if COMPILATION_TEST_USE_FAILING_CODE
  static error_code deserialize(ondemand::value &v, bool &out) {
#else
  static error_code deserialize(ondemand::value &v, bool &out) noexcept {
#endif
    std::string_view s;
    SIMDJSON_TRY(v.get_string().get(s));
    out = (s == "yes");
    return SUCCESS;
  }
};

struct Feature {
  [[= simdjson::with<yes_no>]] bool enabled{};
  std::unique_ptr<Feature> next{};
};

struct Product {
  std::map<std::string, std::queue<std::vector<std::optional<Feature>>>> features{};
};

int main() {
  auto json = R"({"features":{"a":[[{"enabled":"yes","next":null}]]}})"_padded;
  ondemand::parser parser;
  ondemand::document doc;
  if (parser.iterate(json).get(doc)) { return 1; }
  Product product{};
  auto error = doc.extract_into<"features">(product);
  return (error == SUCCESS && product.features["a"].front()[0]->enabled) ? 0 : 1;
}

#else
int main() { return 0; }
#endif
