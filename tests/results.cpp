#include <notre.hpp>

#include <array>
#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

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

TEST(Results, PointIntoTheText) {
  const std::string_view text = "ab 456";
  const auto match = notre::search<pattern>(text);
  EXPECT_EQ(std::data(match), text.data() + 3);
  EXPECT_EQ(std::data(match.get<1>()), text.data() + 3);
}

// A result can be a constant, which the program reads later.
static constexpr auto kept = notre::search<pattern>(std::string_view("ab 456"));
CHECK(kept);
CHECK(*kept.begin() == '4');
CHECK(kept.size() == 3);
CHECK(kept.to_view() == "456");
CHECK(kept.get<1>().to_view() == "4");
CHECK(kept.to_number() == 456);
CHECK(kept.to_optional_number<long>() == 456L);
CHECK(kept.to_optional_view() == std::string_view("456"));

// A string can't stay from the compiler to the program, but functions that run
// while compiling can use one.
#if defined(__cpp_lib_constexpr_string) && __cpp_lib_constexpr_string >= 201907L
CHECK(kept.to_string() == "456");
CHECK(kept.str().size() == 3);
CHECK(kept.to_optional_string() == "456");
CHECK(kept.get<1>().to_optional_string() == "4");
CHECK(static_cast<std::string>(kept) == "456");
#endif

// Every group has a place in the result, also one that is only there to be
// called, so the numbers are those of the pattern.
static constexpr auto with_define =
    ctll::fixed_string("(?(DEFINE)(?<pair>\\w\\w))((?&pair))-(?&pair)");

constexpr bool has_all_groups(std::string_view text) {
  const auto match = notre::match<with_define>(text);
  return match.count() == 3 && !match.get<1>() && match.get<2>() == "ab";
}

CHECK(has_all_groups("ab-cd"));

// The groups of (?|...) that share a number are one group of the result, and
// the name of one is the name of all.
static constexpr auto sharing = ctll::fixed_string("(?|(x)|(?<y>y)(z))(w)");
static constexpr auto name_of_shared = ctll::fixed_string("y");

constexpr bool shares_group(std::string_view text) {
  const auto match = notre::match<sharing>(text);
  return match.count() == 4 && match.get<1>() == text.substr(0, 1) &&
         match.get<name_of_shared>() == match.get<1>().to_view() &&
         match.get<3>() == "w";
}

CHECK(shares_group("xw"));
CHECK(shares_group("yzw"));

// A group in a look at what comes before is part of the result.
static constexpr auto with_look = ctll::fixed_string("(?<=(a|ba))c");

constexpr bool finds_group_before(std::string_view text) {
  const auto match = notre::search<with_look>(text);
  return match == "c" && match.get<1>() == "ba";
}

CHECK(finds_group_before("bac"));

// Three ways to ask for a group: by its name, by a type and by its number.
static constexpr auto two_names = ctll::fixed_string("(b)(?<ab>.)(?<a>.)");
static constexpr auto name = ctll::fixed_string("a");

constexpr bool finds_name(std::string_view text) {
  const auto match = notre::match<two_names>(text);
  const auto group = match.get<name>();
  using by_name = notre::id<'a'>;
  return group == "y" && group.get_id() == 3 && match.get<by_name>() == "y" &&
         notre::get<2>(match) == "x";
}

CHECK(finds_name("bxy"));

// In a pattern that is written as a type, the numbers can have any order.
constexpr bool finds_numbers(std::string_view text) {
  using namespace notre;
  using type = sequence<capture<3, character<'a'>>, capture<1, character<'b'>>>;
  const auto found = regular_expression<type>::match(text);
  return found.count() == 3 && found.get<3>() == "a" && found.get<1>() == "b";
}

CHECK(finds_numbers("ab"));

// A group that isn't part of the match has no text, and is neither like one
// nor unlike it. Without a match, the result differs from every text.
static constexpr auto either = ctll::fixed_string("(?:(a)|(b))c");

constexpr bool has_no_text(std::string_view text) {
  const auto match = notre::search<either>(text);
  const auto group = match.get<1>();
  const bool is_empty = !group && group.size() == 0 && group.unit_size() == 0 &&
                        group.begin() == group.end() && group.data() == nullptr;
  const bool compares =
      !(group == "") && !("" == group) && !(group != "b") && !("b" != group);
  return match.get<2>() == "b" && is_empty && compares &&
         !group.to_optional_view();
}

CHECK(has_no_text("abc"));

constexpr bool differs(std::string_view text) {
  const auto match = notre::match<either>(text);
  return !match && match == false && match.size() == 0 && !(match == "") &&
         !("" == match) && match != "" && "" != match &&
         !match.to_optional_view() && !match.get<2>();
}

CHECK(differs("abc"));

// What a match can be turned into

constexpr bool is_view(std::string_view text) {
  const auto match = notre::search<pattern>(text);
  const std::string_view view = match;
  const std::optional<std::string_view> maybe = match;
  const auto [whole, first] = match;
  return view == "456" && maybe == view && match.view() == view &&
         match.to_optional_view() == view && whole.to_view() == view &&
         first.to_optional_view() == std::string_view("4");
}

CHECK(is_view("a 456"));

TEST(Results, TurnIntoStrings) {
  const auto match = notre::search<pattern>("a 456");
  std::ostringstream out;
  out << match << ' ' << match.get<1>();
  EXPECT_EQ(out.str(), "456 4");
  EXPECT_EQ(match.to_string(), "456");
  EXPECT_EQ(match.str(), "456");
  EXPECT_EQ(static_cast<std::string>(match), "456");
  EXPECT_EQ(match.to_optional_string(), "456");
  EXPECT_EQ(static_cast<std::optional<std::string>>(match), "456");
  EXPECT_FALSE(notre::match<pattern>("a").to_optional_string());
}

TEST(Results, TurnIntoNumbers) {
  const auto match = notre::search<pattern>("a 456");
  EXPECT_EQ(match.to_number(), 456);
  EXPECT_EQ(match.to_number<long>(16), 0x456);
  EXPECT_EQ(match.get<1>().to_optional_number<short>(), short{4});
  const auto none = notre::match<pattern>("a");
  EXPECT_EQ(none.to_number(), 0);
  EXPECT_FALSE(none.to_optional_number());
}

// Text that doesn't lie in one piece has no pointer, and one that is read
// backwards no order that a string_view knows. Both can be copied.
template <typename Iterator> std::string copy(Iterator begin, Iterator end) {
  return notre::search<pattern>(begin, end).to_string();
}

TEST(Results, CopyTextInPieces) {
  const std::string_view text = "a 456 b";
  const std::list<char> list(text.begin(), text.end());
  EXPECT_EQ(copy(list.begin(), list.end()), "456");
  EXPECT_EQ(copy(text.rbegin(), text.rend()), "654");
}

// Nor can one see at once which of two places in it comes first. This match
// would end before it begins.
static constexpr auto beyond =
    ctll::fixed_string("(?(DEFINE)(ab\\K))(?=(?1))a|b");

TEST(Results, EndBehindTheirBegin) {
  const std::list<char> list{'a', 'b'};
  EXPECT_EQ(notre::search<beyond>(list).to_string(), "b");
}

// A result is made for one kind of iterator and number of groups, and is as
// simple to copy as its iterators.
using result = decltype(notre::match<pattern>(std::string_view()));
static_assert(std::is_trivially_copyable_v<result>);
static_assert(std::is_nothrow_default_constructible_v<result>);
static_assert(std::is_convertible_v<result, bool>);
static_assert(!std::is_convertible_v<decltype(result().get<1>()), bool>);
static_assert(std::tuple_size_v<result> == 2);
static_assert(notre::is_regex_results_v<result>);
static_assert(!notre::is_regex_results_v<decltype(result().get<1>())>);

#if defined(__cpp_concepts) && __cpp_concepts >= 202002L
static_assert(notre::capture_group<decltype(result().get<1>())>);
static_assert(notre::capture_groups<result>);
#endif

#ifdef NOTRE_ENABLE_UTF8_RANGE

// In UTF-8 a character has several units.
constexpr bool counts_units(std::u8string_view text) {
  const notre::utf8_range range(text);
  const auto match = notre::search<U"\u010D+">(range.begin(), range.end());
  return match.size() == 2 && match.unit_size() == 4 &&
         match.to_view() == u8"\u010D\u010D" && notre::match<"..">(match);
}

CHECK(counts_units(u8"a\u010D\u010Db"));

constexpr bool has_unset_group(std::u8string_view text) {
  const auto match = notre::search<U"(a)|(b)">(text);
  return !match.get<1>() && match.get<2>() == u8"b";
}

CHECK(has_unset_group(u8"\u010Db"));

// A match in a string_view points into its text.
static_assert(std::is_same_v<decltype(notre::search<"a">(u8"a").begin()),
                             const char8_t *>);

TEST(Results, CopyAllUnits) {
  const notre::utf8_range range(u8"a\u010Db");
  const auto match = notre::search<U"\u010D+">(range.begin(), range.end());
  EXPECT_TRUE(match.to_string() == u8"\u010D");
}

// Whatever has UTF-8 in one piece is read as such, and a match in it, too.
template <typename Text> constexpr bool has_one_letter(const Text &text) {
  int matches = 0;
  for (const auto match : notre::search_all<".">(text)) {
    matches += match.unit_size() == 2 ? 1 : 0;
  }
  const auto match = notre::match<"(.)">(text);
  return matches == 1 && match && notre::match<".">(match) &&
         notre::match<".">(match.template get<1>());
}

constexpr std::array<char8_t, 2> letter{0xC4, 0x8D};
CHECK(has_one_letter(letter));
CHECK(has_one_letter(std::u8string_view(letter.data(), letter.size())));
TEST(Results, ReadUtf8InContainers) {
  using row = std::vector<char8_t>;
  EXPECT_TRUE(has_one_letter(std::u8string(letter.begin(), letter.end())));
  EXPECT_TRUE(has_one_letter(row(letter.begin(), letter.end())));
}
#endif
