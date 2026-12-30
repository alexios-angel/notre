#include <notre.hpp>

#include <gmock/gmock.h>
#include <iterator>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#if __cplusplus >= 202002L && __has_include(<ranges>)
#include <ranges>
#include <span>
#endif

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

static constexpr auto letters = ctll::fixed_string("a*");
static constexpr auto comma = ctll::fixed_string(",");

// How many places there are between two iterators. Each is another place, even
// when an empty match lies where the one before it ends.
template <typename Range> constexpr int count_places(const Range &all) {
  int count = 0;
  for (auto i = all.begin(); i != all.end(); ++i) {
    auto next = i;
    if (i != next || !(i == next) || i == ++next || next == i) {
      return -1;
    }
    ++count;
  }
  return count;
}

CHECK(count_places(notre::search_all<letters>(std::string_view("aab"))) == 3);
CHECK(count_places(notre::search_all<letters>(std::string_view(""))) == 1);
CHECK(count_places(notre::split<comma>(std::string_view(",a,"))) == 3);
CHECK(count_places(notre::search_all<comma>(std::string_view(","))) == 1);

// The end of a C string is only found on the way.
CHECK(*++notre::split<comma>("a,bc").begin() == "bc");

// An iterator is less than those that come after it.
constexpr bool are_in_order(std::string_view text) {
  const auto one = notre::iterator<comma>(text);
  auto two = one;
  ++two;
  return one < two && !(one < one) && one <= two && one <= one &&
         !(two <= one) && two > one && !(two > two) && two >= one &&
         two >= two && !(one >= two);
}

CHECK(are_in_order(",,"));

// The end can stand on both sides.
CHECK(notre::sentinel == notre::iterator<comma>("a"));
CHECK(!(notre::sentinel == notre::iterator<comma>(",")));
CHECK(notre::sentinel != notre::iterator<comma>(","));
CHECK(!(notre::sentinel != notre::iterator<comma>("a")));

// Matches can be counted without a look at them. Empty ones count, too.
using namespace std::string_view_literals;
static constexpr auto pair = ctll::fixed_string("..");
static constexpr auto line = ctll::fixed_string("^.$");

CHECK(notre::count<pair>("abcde") == 2);
CHECK(notre::count<pair>("a") == 0);
CHECK(notre::count<letters>("aab") == 3);
CHECK(notre::count<letters, notre::case_insensitive>("AbA") == 4);
CHECK(notre::count<line>("a\nb") == 0);
CHECK(notre::multiline_count<line>("a\nb\n\nc") == 3);
CHECK(("abcde"sv | notre::count<pair>) == 2);
CHECK(("a\nb"sv | notre::multiline_count<line>) == 2);
static_assert(std::is_same_v<decltype(notre::count<pair>("")), std::size_t>);
#if __cpp_char8_t
CHECK(notre::count<pair>(u8"\u00E4\u00F6\u00FC\u4E2D") == 2);
#endif

TEST(Range, CountsInContainers) {
  EXPECT_EQ(notre::count<pair>(std::string("abcd")), 2U);
  EXPECT_EQ(notre::count<comma>(std::vector<char>{',', 'a', ','}), 2U);
}

// The match of *i++ stays, although the iterator that had it is gone.
constexpr bool keeps_match() {
  const auto all = notre::search_all<pattern>(std::string_view("12,34"));
  auto i = all.begin();
  const auto &match = *i++;
  return match.to_view() == "12" && (*i).to_view() == "34";
}

CHECK(keeps_match());

// A text can have more matches, and more characters, than an int can count.
template <typename Iterator>
inline constexpr bool counts_all =
    std::is_same_v<typename std::iterator_traits<Iterator>::difference_type,
                   std::ptrdiff_t>;
static_assert(counts_all<decltype(notre::search_all<pattern>("").begin())>);
static_assert(counts_all<decltype(notre::split<pattern>("").begin())>);
#if __cpp_char8_t
static_assert(counts_all<notre::utf8_iterator>);
#endif

static constexpr std::string_view lines[]{"x", "12", "y", "34"};

// Many subjects in a range, which can be constant.
struct all_lines {
  constexpr const std::string_view *begin() const { return lines; }
  constexpr const std::string_view *end() const { return lines + 4; }
};

constexpr int count_numbers() {
  const auto numbers = all_lines{} | notre::match<pattern>;
  int count = 0;
  for (auto i = numbers.begin(); numbers.end() != i; i++) {
    count += i == numbers.end() ? 100 : 1;
  }
  return count;
}

CHECK(count_numbers() == 2);

constexpr bool keeps_number() {
  const auto numbers = all_lines{} | notre::match<pattern>;
  auto i = numbers.begin();
  const auto &match = *i++;
  return match.to_view() == "12" && (*i).to_view() == "34";
}

CHECK(keeps_number());

using open_texts = std::vector<std::string>;

template <typename Texts> open_texts find_numbers(Texts texts) {
  open_texts all;
  for (const auto &match : texts | notre::match<pattern>) {
    all.push_back(match.to_string());
  }
  return all;
}

TEST(Range, TakesContainers) {
  using testing::ElementsAre;
  EXPECT_THAT(find_numbers<open_texts>({"12", "x", "345"}),
              ElementsAre("12", "345"));
  EXPECT_THAT(find_numbers<const open_texts>({"12", "x", "345"}),
              ElementsAre("12", "345"));
}

// Only a range that holds its subjects itself can start without any.
template <typename Texts>
inline constexpr bool can_be_empty =
    std::is_default_constructible_v<decltype(std::declval<Texts>() |
                                             notre::match<pattern>)>;
static_assert(can_be_empty<all_lines>);
static_assert(!can_be_empty<open_texts &>);
static_assert(!can_be_empty<const open_texts &>);

// What kinds of ranges they are.
using all_matches = decltype(notre::search_all<pair>(""sv));
using all_pieces = decltype(notre::split<pair>(""sv));
template <typename Texts>
using matches_in = decltype(std::declval<Texts>() | notre::match<pattern>);
static_assert(notre::is_range<all_matches> && notre::is_range<all_pieces> &&
              notre::is_range<matches_in<all_lines>> &&
              !notre::is_range<all_lines>);

#if defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 201911L
// Iterators outlive a range that only points to its subjects.
using some_texts = std::span<const std::string_view>;
static_assert(std::ranges::borrowed_range<all_matches> &&
              std::ranges::borrowed_range<all_pieces> &&
              std::ranges::borrowed_range<matches_in<some_texts>> &&
              !std::ranges::borrowed_range<matches_in<open_texts>>);
static_assert(std::ranges::view<matches_in<some_texts>>);
#endif

#if NOTRE_CNTTP_COMPILER_CHECK

// All pieces in a row, each in brackets.
struct pieces {
  char text[100]{};
  size_t size{0};

  constexpr void put(char c) { text[size++] = c; }

  template <typename Range> constexpr explicit pieces(Range range) {
    for (auto piece : range) {
      put('[');
      for (char c : piece.to_view()) {
        put(c);
      }
      put(']');
    }
  }

  friend constexpr bool operator==(const pieces &one, std::string_view other) {
    return std::string_view(one.text, one.size) == other;
  }
};

template <ctll::fixed_string Pattern> constexpr pieces all(const char *text) {
  return pieces(notre::search_all<Pattern>(std::string_view(text)));
}
template <ctll::fixed_string Pattern> constexpr pieces parts(const char *text) {
  return pieces(notre::split<Pattern>(std::string_view(text)));
}
template <ctll::fixed_string Pattern>
constexpr pieces tokens(const char *text) {
  return pieces(notre::tokenize<Pattern>(std::string_view(text)));
}

// Behind an empty match the search goes on at the same place, but not with an
// empty match again. The answers are those of PCRE2.
CHECK(all<"a*">("baac") == "[][aa][][]");
CHECK(all<"">("ab") == "[][][]");
CHECK(all<"\\b">("ab c") == "[][][][]");
CHECK(all<"$|a">("aa") == "[a][a][]");
CHECK(all<"|a">("aa") == "[][a][][a][]");
CHECK(all<"a\\K">("aa") == "[][]");
CHECK(all<"(?(DEFINE)(a\\K))(?=(?1))a?">("aa") == "[][]");
CHECK(all<"(?(DEFINE)(a\\K))(?=(?1))">("a") == "");
CHECK(all<"(?<=a)">("aba") == "[][]");
CHECK(all<"^a|b">("aab") == "[a][b]");
CHECK(all<"\\G\\d">("12a3") == "[1][2]");
CHECK(all<"x">("ab") == "");

// The pieces between these matches, as in Python.
CHECK(parts<",">("a,b,,c") == "[a][b][][c]");
CHECK(parts<",">("a,") == "[a][]");
CHECK(parts<",">("") == "[]");
CHECK(parts<"">("ab") == "[][a][b][]");
CHECK(parts<"^a">("aaa") == "[][aa]");
CHECK(parts<" *">("a  b") == "[][a][][b][]");

// Tokens begin where the last one ended, and there is none at the end.
CHECK(tokens<"[a-z]|[0-9]+">("a12b-c") == "[a][12][b]");
CHECK(tokens<"a*">("aab") == "[aa][]");
CHECK(tokens<"a*">("aa") == "[aa]");
CHECK(tokens<"|b">("bb") == "[][b][][b]");

#endif
