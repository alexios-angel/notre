#include "check.hpp"
#include <ctre.hpp>
#include <string_view>

// The header for programs that were written for CTRE. It lets notre take the
// patterns that CTRE takes although they are wrong, with the meaning that they
// have there.

using namespace std::string_view_literals;

MATCHES("[z-a]|b", "b"sv);
DIFFERS("[b-a]", "b"sv);
MATCHES("[^]", "]"sv);
MATCHES("[a\\N]+", "ab"sv);
MATCHES("[:digit:]+", "dig:it"sv);
MATCHES("[.a.]+", ".a"sv);
MATCHES("a{1,0}", "aaa"sv);
DIFFERS("a{1,0}", ""sv);
DIFFERS("a{3,2}", "aa"sv);
DIFFERS("a{3,2}+", "aaa"sv);
MATCHES("a{3,2}?|b", "b"sv);
MATCHES("^*a$+", "a"sv);
MATCHES("a\\b?b", "ab"sv);
MATCHES("(?<n>a)(?<n>b)\\k<n>", "aba"sv);
DIFFERS("\\x{110000}", "a"sv);

// A count such as {3,2} is one part more than others. find_room() knows that.
constexpr bool has_room_for_counts() {
  constexpr char32_t text[]{U"ab{3,2}ab{3,2}ab{3,2}ab{3,2}ab{3,2}"
                            U"ab{3,2}ab{3,2}ab{3,2}ab{3,2}ab{3,2}"};
  constexpr int size = static_cast<int>(std::size(text)) - 1;
  const auto made = notre::detail::read<size>(text);
  const auto most = notre::detail::find_room(text, size);
  return made.problem == notre::detail::none &&
         made.count.nodes <= most.parts && made.count.items <= most.items;
}
CHECK(has_room_for_counts());

// Of two groups with one name, the first one has it.
static constexpr auto one_name = ctll::fixed_string("(b)(?<a>.)(?<a>.)");
static constexpr auto name = ctll::fixed_string("a");

constexpr bool finds_name(std::string_view text) {
  const auto match = ctre::match<one_name>(text);
  const auto group = match.get<name>();
  using by_name = ctre::id<'a'>;
  return group == "x" && group.get_id() == 2 && match.get<by_name>() == "x" &&
         ctre::get<3>(match) == "y";
}

CHECK(finds_name("bxy"));
