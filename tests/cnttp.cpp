#include <notre.hpp>

#include <string_view>

#include "check.hpp"

struct name {
  bool has;
  std::string_view first, family;
};

constexpr name extract(std::string_view text) noexcept {
#if NOTRE_CNTTP_COMPILER_CHECK
  if (auto [whole, first, family] =
          notre::match<"([A-Za-z]+?),([A-Za-z]+?)">(text);
      whole) {
#else
  using namespace notre::literals;
  if (auto [whole, first, family] =
          "([A-Za-z]+?),([A-Za-z]+?)"_notre.match(text);
      whole) {
#endif
    return name{true, first, family};
  }
  return name{false, std::string_view(), std::string_view()};
}

CHECK(extract("Ada,Lovelace").has);
CHECK(extract("Ada,Lovelace").first == "Ada");
CHECK(extract("Ada,Lovelace").family == "Lovelace");
CHECK(!extract("Ada").has);
