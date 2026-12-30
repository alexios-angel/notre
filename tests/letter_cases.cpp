#include "check.hpp"
#include <gtest/gtest.h>
#include <notre.hpp>
#include <string_view>

// Letters beyond ASCII have cases, too, in all texts whose characters are not
// just bytes.

using namespace std::string_view_literals;

namespace {

template <const auto &Pattern, typename Text>
constexpr bool matches(const Text &text) {
  return static_cast<bool>(
      notre::match<Pattern, notre::case_insensitive>(text));
}

template <const auto &Pattern, typename Text>
constexpr bool finds(const Text &text, std::size_t at) {
  const auto found = notre::search<Pattern, notre::case_insensitive>(text);
  return found && found.begin() == text.begin() + static_cast<long>(at);
}

} // namespace

#define SAME(pattern, subject)                                                 \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(matches<PATTERN_NAME(__LINE__)>(subject))
#define OTHER(pattern, subject)                                                \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(!matches<PATTERN_NAME(__LINE__)>(subject))
#define FOUND(pattern, subject, at)                                            \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(finds<PATTERN_NAME(__LINE__)>(subject, at))

// Each kind of text.
SAME(U"\u00E9t\u00C9", U"\u00C9T\u00E9"sv);
SAME(u"\u00E9t\u00C9", u"\u00C9T\u00E9"sv);
SAME(L"\u00E9t\u00C9", L"\u00C9T\u00E9"sv);
SAME(U"\u0416\u0438\u0437\u043D\u044C", U"\u0436\u0418\u0417\u041D\u042C"sv);
SAME(U"\U00010428", U"\U00010400"sv);
OTHER(U"\u00E9", U"\u00C8"sv);
MATCHES(U"\u00E9", U"\u00E9"sv);
DIFFERS(U"\u00E9", U"\u00C9"sv);

// Bytes can be of any alphabet, so only ASCII has cases there.
SAME("\xE9", "\xE9"sv);
OTHER("\xE9", "\xC9"sv);
OTHER("[\xE0-\xEF]", "\xC9"sv);
OTHER(U"\u00E9", "\xC9"sv);

// Some letters are the same as two or three others.
SAME(U"\u03C3\u03C3\u03C2\u03C2\u03A3\u03A3",
     U"\u03C2\u03A3\u03C3\u03A3\u03C3\u03C2"sv);
SAME(U"\u00B5\u00B5\u03BC\u03BC\u039C\u039C",
     U"\u03BC\u039C\u00B5\u039C\u00B5\u03BC"sv);
SAME(U"\u00E5\u00E5\u00C5\u00C5\u212B\u212B",
     U"\u00C5\u212B\u00E5\u212B\u00E5\u00C5"sv);
SAME(U"\u03B8\u03B8\u03B8\u03F4\u03F4\u03F4",
     U"\u03D1\u0398\u03F4\u03B8\u03D1\u0398"sv);
SAME(U"\u00DF\u1E9E\u00FF\u0178", U"\u1E9E\u00DF\u0178\u00FF"sv);

// A letter of ASCII is never the same as one that isn't.
OTHER(U"k", U"\u212A"sv);
OTHER(U"K", U"\u212A"sv);
OTHER(U"\u212A", U"k"sv);
SAME(U"\u212A", U"\u212A"sv);
OTHER(U"s", U"\u017F"sv);
OTHER(U"\u017F", U"S"sv);
OTHER(U"[a-z]", U"\u212A"sv);
SAME(U"[^a-z]", U"\u212A"sv);
OTHER(U"i", U"\u0130"sv);
OTHER(U"\u0131", U"I"sv);

// Sets.
SAME(U"[\u00E0-\u00F6]+", U"\u00C0\u00E9\u00D6\u00F6"sv);
OTHER(U"[\u00E0-\u00F6]", U"\u00D8"sv);
OTHER(U"[^\u00E9]", U"\u00C9"sv);
SAME(U"[^\u00E9]", U"\u00C8"sv);
OTHER(U"[^\u00E0-\u00F6]", U"\u00C9"sv);
SAME(U"[\u0178\u1E9E\u039C\u212B]+", U"\u00FF\u00DF\u00B5\u00E5\u00C5"sv);
SAME(U"[x\u0430-\u044F]+", U"X\u0410\u042F\u044F"sv);
OTHER(U"[\u0430-\u044F]", U"\u0401"sv);
SAME(U"[\u0100-\u0101]", U"\u0101"sv);

// Options in the pattern.
MATCHES(U"(?i)\u00E9", U"\u00C9"sv);
MATCHES(U"(?i:\u00E9)\u00E9", U"\u00C9\u00E9"sv);
DIFFERS(U"(?i:\u00E9)\u00E9", U"\u00C9\u00C9"sv);
OTHER(U"(?-i)\u00E9", U"\u00C9"sv);
OTHER(U"(?-i:[\u00E0-\u00F6])", U"\u00C9"sv);

// The text of a group.
SAME(U"(\u00E9+)-\\1", U"\u00E9\u00C9-\u00C9\u00E9"sv);
SAME(U"(.)\\1", U"\u00E9\u00C9"sv);
OTHER(U"(\\w)\\1", U"k\u212A"sv);
MATCHES(U"(.)(?i:\\1)", U"\u03C3\u03A3"sv);
DIFFERS(U"(.)\\1", U"\u03C3\u03A3"sv);
OTHER("(.)\\1", "\xE9\xC9"sv);

// A loop has to give back what comes behind it, whatever its case is.
SAME(U"\u00E9*\u00C9", U"\u00E9\u00E9"sv);
SAME(U"\u00FF*\u0178", U"\u0178\u00FF"sv);
SAME(U"\u0178*\u00FF", U"\u0178\u00FF"sv);
SAME(U"[\u0430-\u044F]*\u0416", U"\u0416\u0436"sv);
SAME(U"[^\u00E9]*\u00C9", U"abc\u00E9"sv);
SAME(U"(?:\u00E9|\u00C9x)y", U"\u00C9xy"sv);
SAME(U"(?:[\u00DF]|\u1E9Ex)y", U"\u00DFxy"sv);

// A search.
FOUND(U"\u00E9t\u00E9", U"L'\u00C9T\u00C9 INDIEN"sv, 2);
FOUND(U"[\u0430-\u044F]+", U"C++ \u041F\u0420\u0418"sv, 4);
FOUND(U"x\u00E9", U"X\u00C8X\u00C9"sv, 2);
FOUND(u"\u0436", u"\u0400\u0416"sv, 1);

#if __cpp_char8_t
SAME(u8"\u00E9t\u00C9", u8"\u00C9T\u00E9"sv);
SAME(u8"[\u00E0-\u00F6]+", u8"\u00C0\u00E9\u00D6\u00F6"sv);
SAME(u8"\u00E9*\u00C9", u8"\u00E9\u00E9"sv);
SAME(u8"(\u0436+)-\\1", u8"\u0436\u0416-\u0416\u0436"sv);
OTHER(u8"k", u8"\u212A"sv);
SAME(u8"\U00010428+", u8"\U00010400\U00010428"sv);
static constexpr auto summer = ctll::fixed_string(u8"\u00E9t\u00E9");
CHECK(notre::search<summer, notre::case_insensitive>(
          u8"En \u00C9T\u00C9, on nage"sv) == u8"\u00C9T\u00C9"sv);
static constexpr auto letters = ctll::fixed_string(u8"[\u00E0-\u00FE]");
CHECK(notre::count<letters, notre::case_insensitive>(
          u8"\u00C9t\u00E9 \u00E0 No\u00CBl"sv) == 4);
#endif

// Every walk through the letters that are the same comes back to where it
// began, and never to ASCII.
TEST(letter_cases, all) {
  int with_cases = 0;
  int pairs = 0;
  for (char32_t c = 0; c < 0x110000; ++c) {
    int others = 0;
    for (char32_t i = notre::detail::next_case(c); i != c && others < 4;
         i = notre::detail::next_case(i)) {
      ASSERT_GT(i, U'\x7F') << std::hex << static_cast<unsigned>(c);
      ++others;
    }
    ASSERT_LT(others, 4) << std::hex << static_cast<unsigned>(c);
    with_cases += others > 0 ? 1 : 0;
    pairs += others;
  }
  EXPECT_EQ(with_cases, 2940); // as PCRE2 10.50 has them, of Unicode 17
  EXPECT_EQ(pairs, 3030);
}
