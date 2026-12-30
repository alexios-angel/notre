#include <cstddef>
#include <gtest/gtest.h>
#include <string>
#include <string_view>

#include <notre-unicode.hpp>

#include "check.hpp"

// The tables of Unicode, and the names of what is in them.

static std::u32string make_all_characters() {
  std::u32string all;
  for (char32_t c = 0; c <= 0x10FFFF; ++c) {
    all += c;
  }
  return all;
}

template <typename Range> static std::size_t count_characters(Range matches) {
  std::size_t count = 0;
  for (const auto &match : matches) {
    count += match.size();
  }
  return count;
}

static const std::u32string all_characters = make_all_characters();

/// How many characters have a property. PCRE2 10.50 says the same.
#define HAS(name, count)                                                       \
  static constexpr auto PATTERN_NAME(__LINE__) =                               \
      ctll::fixed_string(U"\\p{" name "}+");                                   \
  TEST(Properties, CHECK_NAME(__LINE__)) {                                     \
    const auto matches = notre::search_all<PATTERN_NAME(__LINE__)>(            \
        std::u32string_view(all_characters));                                  \
    EXPECT_EQ(count_characters(matches), std::size_t{count});                  \
  }

// General categories, and sets of them.
HAS("L", 145672)
HAS("Lu", 1886)
HAS("L&", 4200)
HAS("No", 915)
HAS("P", 856)
HAS("So", 7468)
HAS("Zs", 17)
HAS("Cn", 814730)

// Scripts, with what they share with others or without it.
HAS("Greek", 531)
HAS("sc=Greek", 518)
HAS("Hiragana", 433)
HAS("sc=Hira", 381)
HAS("Han", 103659)
HAS("Common", 9123)
HAS("Inherited", 684)
HAS("Unknown", 954246)

// Scripts that came with Unicode 16 and 17.
HAS("Garay", 72)
HAS("Todhri", 58)
HAS("Sidetic", 26)
HAS("Tolong_Siki", 54)
HAS("Beria_Erfe", 50)
HAS("Tai_Yo", 55)

// Classes for bidirectional text.
HAS("bidi_class=AL", 1731)
HAS("bc=EN", 178)
HAS("bc=control", 12)

// Other properties.
HAS("Alphabetic", 147421)
HAS("Uppercase", 2006)
HAS("White_Space", 25)
HAS("Emoji", 1438)
HAS("Emoji_Presentation", 1219)
HAS("Extended_Pictographic", 2848)
HAS("ID_Start", 145916)
HAS("XID_Continue", 149221)
HAS("Math", 2322)
HAS("Dash", 31)
HAS("Ideographic", 110943)
HAS("Default_Ignorable_Code_Point", 4174)
HAS("Diacritic", 1247)
HAS("Grapheme_Base", 157494)
HAS("Case_Ignorable", 2794)
HAS("Cased", 4632)

// What only PCRE2 has.
HAS("Any", 1114112)
HAS("Xan", 147596)
HAS("Xps", 26)
HAS("Xsp", 26)
HAS("Xwd", 149665)
HAS("Xuc", 1111907)

// Capitals, spaces, _ and - don't matter in a name.
MATCHES(U"\\p{ l_U }", U"A");
MATCHES(U"\\p{White-Space}\\p{whitespace}\\p{WSpace}", U" \t\u2003");
MATCHES(U"\\p{sc: greek}\\p{Script = GREK}", U"\u03B1\u03B2");
MATCHES(U"\\p{oldpersian}", U"\U000103A0");

// ^ asks for all others, once and in front of everything else.
MATCHES(U"\\p{^Lu}\\p{ ^ Lu}[\\p{^Lu}]\\P{^Lu}", U"aaaA");
DIFFERS(U"\\p{^Lu}", U"A");

#define REFUSES(pattern)                                                       \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(pattern);  \
  CHECK(!notre::valid<PATTERN_NAME(__LINE__)>)

REFUSES(U"\\p{^^Lu}");
REFUSES(U"\\p{L^u}");
REFUSES(U"\\p{}");
REFUSES(U"\\p{^}");
REFUSES(U"\\p{digit}");
REFUSES(U"\\p{Greek|Latin}");
REFUSES(U"\\p{sc=Lu}");
REFUSES(U"\\p{Lu=Lu}");
REFUSES(U"\\p{bc=Greek}");
REFUSES(U"\\p{sc=sc=Greek}");

// A program can ask the tables, too.
CHECK(uni::cp_category(U'A') == uni::category::lu);
CHECK(uni::cp_category(0x378) == uni::category::unassigned);
CHECK(uni::cp_category_is<uni::category::letter>(U'a'));
CHECK(uni::cp_script(U'\u03B1') == uni::script::greek);
CHECK(uni::cp_script_is<uni::script::common>(U'!'));
CHECK(uni::cp_age(U'\U0001F929') == uni::version::v10_0);
CHECK(uni::cp_age(U'\U00010940') == uni::version::v17_0);
CHECK(uni::cp_block(U'\u00E4') == uni::block::latin_1_supplement);
CHECK(uni::cp_block(0x2FE0) == uni::block::no_block);
CHECK(uni::cp_property_is<uni::property::emoji>(U'\U0001F600'));
CHECK(!uni::cp_property_is<uni::property::emoji>(U'a'));
CHECK(uni::cp_is_assigned(U'a') && !uni::cp_is_assigned(0x378));
CHECK(uni::cp_is_ascii(0x7F) && !uni::cp_is_ascii(0x80));
CHECK(uni::cp_is_valid(0x10FFFF) && !uni::cp_is_valid(0x110000));

constexpr bool is_fraction(char32_t c, long long above, int below) {
  const uni::numeric_value value = uni::cp_numeric_value(c);
  return value.is_valid() && value.numerator() == above &&
         value.denominator() == below;
}

CHECK(is_fraction(U'7', 7, 1));
CHECK(is_fraction(U'\u00BD', 1, 2));
CHECK(uni::cp_numeric_value(U'\u00BD').value() == 0.5);
CHECK(!uni::cp_numeric_value(U'a').is_valid());

constexpr int count_scripts(char32_t c) {
  int count = 0;
  for (const uni::script one : uni::cp_script_extensions(c)) {
    count += one == uni::script::unknown ? 0 : 1;
  }
  return count;
}

CHECK(count_scripts(U'a') == 1);
CHECK(count_scripts(U'\u30FC') == 2); // for long vowels in both kinds of kana
