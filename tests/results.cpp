#include <notre.hpp>

#include <iterator>
#include <string_view>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string("(?<first>[0-9])[0-9]++");

// Results and groups compare with text from both sides, and tell where they
// are.
constexpr bool compares(std::string_view text) {
  const auto match = notre::search<pattern>(text);
  const auto group = match.get<1>();
  const bool whole =
      match == "456" && "456" == match && match != "768" && "768" != match;
  const bool part =
      group == "4" && "4" == group && group != "7" && "7" != group;
  return whole && part && std::size(match) == 3 && std::size(group) == 1;
}

CHECK(compares("456,768"));
CHECK(!compares("768,456"));

static bool points_into_text() {
  const std::string_view text = "ab 456";
  const auto match = notre::search<pattern>(text);
  return std::data(match) == text.data() + 3 &&
         std::data(match.get<1>()) == text.data() + 3;
}

CHECK_RUNNING(points_into_text());
