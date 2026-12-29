#include "check.hpp"
#include "parts.hpp"
#include <notre-unicode.hpp>
#include <notre/matching.hpp>

// What the compiler works out once for each pattern, worked out once more when
// the test runs. Both have to agree, and a sanitizer sees how it is done.

using namespace notre::detail;

template <const auto &Text>
inline constexpr auto text_read =
    read<static_cast<int>(Text.size())>(Text.begin());
template <const auto &Text>
inline constexpr auto text_table = cut_to_size<text_read<Text>>();

/// Whether all of these are true. Between && clang would work them out while
/// compiling, but arguments wait until the test runs.
template <typename... Facts> constexpr bool are_true(Facts... each) {
  return (each && ...);
}

/// Whether all is the same again, and there are so many groups and callouts.
template <const auto &Text> constexpr bool agrees(int groups, int callouts) {
  constexpr const auto &table = text_table<Text>;
  constexpr int count = table.count.nodes;
  constexpr const auto &plans = plans_of<table, lines, true>;
  return are_true(find_problem<text_read<Text>, true>() == none,
                  are_same(cut_to_size<text_read<Text>>().view(), table.view()),
                  are_same(make_plans<table>(lines, true).at, plans.at, count),
                  make_whole_plan<table, lines, true>() == plans.at[count - 1],
                  make_list<table, list_groups>().count == groups,
                  make_list<table, list_callouts>().count == callouts);
}

#define AGREES(pattern, groups, callouts)                                      \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(agrees<PATTERN_NAME(__LINE__)>(groups, callouts))

AGREES("", 0, 0);
AGREES("abc|[a-f0-9_]+|\\d{2,4}?|[^\\s-]*+", 0, 0);
AGREES("(a(b)?)(?|(c)|(d))(?:e)", 3, 0); // two groups have number 3
AGREES("(?C1)a(?C'two')b(?C)", 0, 3);
AGREES("^(?<name>\\w+)=\\k<name>(?(name)x|y)\\b", 1, 0);
AGREES("(?>a|ab)(?=c)(?<!d)(?i)e(?-i)$", 0, 0);
AGREES("(\\((?:[^()]|(?1))*\\))\\K", 1, 0);
AGREES("[\\p{Lu}\\d]\\P{L}*\\p{Script=Greek}", 0, 0);

// A property that doesn't exist is found where its name is used.
static constexpr auto wrong = ctll::fixed_string("[a\\p{Lu}\\p{Nope}]");
CHECK(find_problem<text_read<wrong>, false>() == none);
CHECK(find_problem<text_read<wrong>, true>() == 8);
