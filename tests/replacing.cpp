#include <notre.hpp>

#include <deque>
#include <gtest/gtest.h>
#include <string>
#include <string_view>

#include "check.hpp"

// A new text in the place of each match, as pcre2_substitute() puts it there.

using namespace std::string_view_literals;

/// Compares what comes out. A std::string that lives while compiling needs
/// C++20.
#if __cpp_lib_constexpr_string >= 201907L
#define CHECK_TEXT CHECK
#else
#define CHECK_TEXT CHECK_RUNNING
#endif
#define TEXT_NAME(line) CHECK_JOIN(new_text_, line)
#define REPLACES_WITH(function, pattern, text, subject, result)                \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  static constexpr auto TEXT_NAME(__LINE__) = ctll::fixed_string(text);        \
  CHECK_TEXT(function<PATTERN_NAME(__LINE__), TEXT_NAME(__LINE__)>(subject) == \
             result)
#define REPLACES(pattern, text, subject, result)                               \
  REPLACES_WITH(notre::replace_all, pattern, text, subject, result)

REPLACES("a", "b", "banana", "bbnbnb");
REPLACES("x", "y", "abc", "abc");
REPLACES("x", "y", "", "");
REPLACES("[a-z]", "", "a1b2", "12");
REPLACES("abc", "", "abc", "");

// Groups, by their numbers and names
REPLACES("(\\w+) (\\w+)", "$2 $1", "hello world foo bar",
         "world hello bar foo");
REPLACES("a(b)c", "+$1$0$1+", "=abc=", "=+babcb+=");
REPLACES("(a)", "$$$1$&$$1", "a", "$aa$1");
REPLACES("(a)", "$01$001${1}0", "a", "aaa0");
REPLACES("(?<year>\\d{4})-(?<m>\\d\\d)", "${m}/$year.$<m>", "on 2026-12!",
         "on 12/2026.12!");
REPLACES("(?|(?<n>a)|(?<n>b))", "<$n$1>", "ab", "<aa><bb>");
REPLACES("(a)|(b)", "[$1$2]", "abc", "[a][b]c");
REPLACES("(a)", "\\1\\n{1}", "a", "\\1\\n{1}");

// Empty matches count, and one can lie where another match ends
REPLACES("a*", "X", "aab", "XXbX");
REPLACES("a*", "X", "baac", "XbXXcX");
REPLACES("", "-", "ab", "-a-b-");
REPLACES("$", "!", "ab", "ab!");
REPLACES("(?=b)", "-", "abab", "a-ba-b");
REPLACES("\\b", "|", "ab cd", "|ab| |cd|");
REPLACES("a\\Kb", "X", "abab", "aXaX");

// Options, and texts with lines
REPLACES_WITH(notre::multiline_replace_all, "^", "> ", "a\nb\n", "> a\n> b\n");
static constexpr ctll::fixed_string letter = "a";
static constexpr ctll::fixed_string twice = "$0$0";
CHECK_TEXT(notre::replace_all<letter, twice, notre::case_insensitive>("Aba") ==
           "AAbaa");

// Characters that need several units
REPLACES(U"\U0001F600", u"\u00E4\U0001F601", U"-\U0001F600-"sv,
         U"-\u00E4\U0001F601-"sv);
REPLACES("a", u"\u00E4\U0001F601", u"-a-"sv, u"-\u00E4\U0001F601-"sv);
REPLACES("a", L"\u00E4", L"-a-", L"-\u00E4-");
// Not the whole text: for MSVC 14.29, one with such a char isn't equal to
// itself while compiling.
static constexpr ctll::fixed_string letter_a = "a";
static constexpr ctll::fixed_string umlaut = "\xE4";
CHECK_TEXT(notre::replace_all<letter_a, umlaut>("-a-")[1] == '\xE4');
#if __cpp_char8_t
REPLACES(u8"\u00E4", u8"ae", u8"K\u00E4se"sv, u8"Kaese"sv);
REPLACES("a(.)", u8"\u00E4$1\u20AC\U0001F600", u8"Ka\u00DFe"sv,
         u8"K\u00E4\u00DF\u20AC\U0001F600e"sv);
#endif

// The subjects of split, and a pipe
static constexpr ctll::fixed_string pair = "(.)(.)";
static constexpr ctll::fixed_string swapped = "$2$1";
static constexpr ctll::fixed_string either = "(a)|(b)";
static constexpr ctll::fixed_string both = "$2$1.";

TEST(Replacing, TakesContainers) {
  EXPECT_EQ((notre::replace_all<pair, swapped>(std::string("abcd"))), "badc");
  EXPECT_EQ((notre::replace_all<pair, swapped>(std::deque<char>{'a', 'b'})),
            "ba");
  // A group that isn't part of the match has iterators to nothing.
  EXPECT_EQ((notre::replace_all<either, both>(std::deque<char>{'a', 'b'})),
            "a.b.");
}

TEST(Replacing, StandsBehindPipe) {
  constexpr auto swap = notre::replace_all<pair, swapped>;
  EXPECT_EQ("abcde"sv | swap, "badce");
}

// A mistake in a new text is found, and where it is.
template <size_t N> constexpr int mistake_in(const char32_t (&text)[N]) {
  static_assert(N > 0);
  using type = notre::regex_builder<pair>::type;
  constexpr auto size = static_cast<int>(N - 1);
  return notre::detail::read_new_text<char, size>(
             text, size, notre::detail::pattern_of<type>::table.view())
      .problem;
}

CHECK(mistake_in(U"$2$1$0$&$$") == notre::detail::none);
CHECK(mistake_in(U"a$3") == 2);
CHECK(mistake_in(U"$10") == 1);
CHECK(mistake_in(U"$99999999999") == 1);
CHECK(mistake_in(U"$") == 1);
CHECK(mistake_in(U"$$$") == 3);
CHECK(mistake_in(U"$-") == 1);
CHECK(mistake_in(U"$x") == 1);
CHECK(mistake_in(U"$1x") == notre::detail::none);
CHECK(mistake_in(U"${1") == 3);
CHECK(mistake_in(U"${ 1 }") == 2);
CHECK(mistake_in(U"${1 }") == 3);
CHECK(mistake_in(U"${}") == 2);
CHECK(mistake_in(U"$<1>") == 2);
CHECK(mistake_in(U"$`") == 1);
CHECK(mistake_in(U"$'") == 1);
CHECK(mistake_in(U"$_") == 1);
