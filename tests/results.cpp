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

// Every group has a place in the result, also one that is only there to be
// called, so the numbers are those of the pattern.
static constexpr auto with_define =
    ctll::fixed_string("(?(DEFINE)(?<pair>\\w\\w))((?&pair))-(?&pair)");

constexpr bool has_all_groups(std::string_view text) {
  const auto match = notre::match<with_define>(text);
  return match.count() == 3 && !match.get<1>() && match.get<2>() == "ab";
}

CHECK(has_all_groups("ab-cd"));

// A group in a look at what comes before is part of the result.
static constexpr auto with_look = ctll::fixed_string("(?<=(a|ba))c");

constexpr bool finds_group_before(std::string_view text) {
  const auto match = notre::search<with_look>(text);
  return match == "c" && match.get<1>() == "ba";
}

CHECK(finds_group_before("bac"));
