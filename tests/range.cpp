#include <notre.hpp>

#include <string_view>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string("(?<first>[0-9])[0-9]++");
[[maybe_unused]] static constexpr auto name = ctll::fixed_string("first");

// The numbers in a text, and the first digit of each by the group's name and by
// its number.
constexpr int sum_of_first_digits(std::string_view text) {
  int sum = 0;
#if NOTRE_CNTTP_COMPILER_CHECK
  for (auto match : notre::search_all<"(?<first>[0-9])[0-9]++">(text))
    sum += *match.get<"first">().begin() - '0';
#else
  for (auto match : notre::search_all<pattern>(text))
    sum += *match.get<name>().begin() - '0';
#endif
  int again = 0;
  for (auto match : notre::search_all<pattern>(text))
    again += *match.get<1>().begin() - '0';
  return sum == again ? sum : -1;
}

CHECK(sum_of_first_digits("123,456,768") == 12);
CHECK(sum_of_first_digits("") == 0);
