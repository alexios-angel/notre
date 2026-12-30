#include <notre.hpp>

#include <gtest/gtest.h>
#include <string_view>

#include "check.hpp"

// Which characters the classes have: as in PCRE2 without its option UCP, only
// \h and \v know more than ASCII.

constexpr bool is_one_of(std::u32string_view all, char32_t c) {
  for (const char32_t one : all) {
    if (one == c) {
      return true;
    }
  }
  return false;
}

/// Whether a class has these characters and its opposite all others, up to the
/// last one that is asked for.
template <const auto &Class, const auto &Opposite, typename Char>
constexpr bool has_only(std::u32string_view all, char32_t last) {
  for (char32_t c = 0; c <= last; ++c) {
    const Char text[]{static_cast<Char>(c)};
    const std::basic_string_view<Char> subject(text, 1);
    const bool is_in = static_cast<bool>(notre::match<Class>(subject));
    const bool is_out = static_cast<bool>(notre::match<Opposite>(subject));
    if (is_in != is_one_of(all, c) || is_in == is_out) {
      return false;
    }
  }
  return true;
}

#define OPPOSITE_NAME(line) CHECK_JOIN(opposite_, line)
#define TEST_NAME(line) CHECK_JOIN(HaveOnly, line)

/// All bytes are tried while compiling, too. Nothing beyond U+FFFF is in one of
/// these classes.
#define HAS_ONLY(name, opposite, ...)                                          \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(name);     \
  static constexpr auto OPPOSITE_NAME(__LINE__) =                              \
      ctll::fixed_string(opposite);                                            \
  CHECK(has_only<PATTERN_NAME(__LINE__), OPPOSITE_NAME(__LINE__), char>(       \
      __VA_ARGS__, 0xFF));                                                     \
  TEST(Classes, TEST_NAME(__LINE__)) {                                         \
    EXPECT_TRUE(                                                               \
        (has_only<PATTERN_NAME(__LINE__), OPPOSITE_NAME(__LINE__), char32_t>(  \
            __VA_ARGS__, 0x1FFFF)));                                           \
  }

#define DIGITS U"0123456789"
#define UPPER U"ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define LOWER U"abcdefghijklmnopqrstuvwxyz"
#define SIGNS U"!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"
#define SPACES U"\t\n\v\f\r "

HAS_ONLY("\\d", "\\D", DIGITS)
HAS_ONLY("\\w", "\\W", DIGITS UPPER LOWER U"_")
HAS_ONLY("\\s", "\\S", SPACES)
HAS_ONLY("\\h", "\\H",
         U"\t \u00A0\u1680\u180E\u2000\u2001\u2002\u2003\u2004\u2005\u2006"
         U"\u2007\u2008\u2009\u200A\u202F\u205F\u3000")
HAS_ONLY("\\v", "\\V", U"\n\v\f\r\u0085\u2028\u2029")

HAS_ONLY("[[:alnum:]]", "[[:^alnum:]]", DIGITS UPPER LOWER)
HAS_ONLY("[[:alpha:]]", "[[:^alpha:]]", UPPER LOWER)
HAS_ONLY("[[:blank:]]", "[[:^blank:]]", U"\t ")
HAS_ONLY("[[:digit:]]", "[[:^digit:]]", DIGITS)
HAS_ONLY("[[:graph:]]", "[[:^graph:]]", DIGITS UPPER LOWER SIGNS)
HAS_ONLY("[[:lower:]]", "[[:^lower:]]", LOWER)
HAS_ONLY("[[:print:]]", "[[:^print:]]", DIGITS UPPER LOWER SIGNS U" ")
HAS_ONLY("[[:punct:]]", "[[:^punct:]]", SIGNS)
HAS_ONLY("[[:space:]]", "[[:^space:]]", SPACES)
HAS_ONLY("[[:upper:]]", "[[:^upper:]]", UPPER)
HAS_ONLY("[[:word:]]", "[[:^word:]]", DIGITS UPPER LOWER U"_")
HAS_ONLY("[[:xdigit:]]", "[[:^xdigit:]]", DIGITS U"ABCDEFabcdef")

// The first control character is 0, so a view of them needs their number.
#define CONTROLS                                                               \
  U"\0\1\2\3\4\5\6\7\10\11\12\13\14\15\16\17"                                  \
  U"\20\21\22\23\24\25\26\27\30\31\32\33\34\35\36\37\177"

HAS_ONLY("[[:cntrl:]]", "[[:^cntrl:]]", std::u32string_view(CONTROLS, 33))
HAS_ONLY("[[:ascii:]]", "[[:^ascii:]]",
         std::u32string_view(CONTROLS U" " DIGITS UPPER LOWER SIGNS, 128))
