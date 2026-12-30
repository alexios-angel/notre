#include "check.hpp"
#include <notre.hpp>

#if NOTRE_CNTTP_COMPILER_CHECK

#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

// A search tries a pattern only where a match can begin. It has to find what
// the machine finds, which tries all places.

/// A text of some of the letters. Its memory ends where the text does, so that
/// a sanitizer sees whether a search goes too far.
std::vector<char> some_text(std::string_view letters, unsigned &seed) {
  const auto next = [&seed](std::size_t below) {
    seed = seed * 1103515245U + 12345U;
    return (seed >> 16) % below;
  };
  std::vector<char> text(next(120));
  for (char &c : text) {
    c = letters[next(letters.size())];
  }
  return text;
}

/// The characters of a text.
std::string_view read(std::string_view text) { return text; }
#ifdef NOTRE_ENABLE_UTF8_RANGE
notre::utf8_range read(std::u8string_view text) { return text; }
#endif

template <ctll::fixed_string Pattern, typename Text, typename It>
auto ask_machine(const Text &in, It from) {
  using namespace notre::detail;
  using pattern = typename notre::regex_builder<Pattern>::type;
  return find_with_machine<goal::search, pattern, ctll::list<notre::singleline>,
                           It>(
      subject<It, decltype(in.end())>{in.begin(), from, in.end()});
}

/// Compares all matches in one text, and counts them. It says -1 when one is
/// wrong.
template <ctll::fixed_string Pattern, typename Text> int compare(Text text) {
  int matches = 0;
  const auto in = read(text);
  auto from = in.begin();
  for (const auto &found : notre::search_all<Pattern>(text)) {
    const auto right = ask_machine<Pattern>(in, from);
    if (!right || found.begin() != right.begin() ||
        found.end() != right.end()) {
      return -1;
    }
    from = right.end();
    ++matches;
  }
  return ask_machine<Pattern>(in, from) ? -1 : matches;
}

/// Whether the matches in 500 texts are those of the machine, and more than a
/// few.
template <ctll::fixed_string Pattern, typename Unit = char>
testing::AssertionResult is_like_machine(std::string_view letters) {
  unsigned seed = 1;
  int all = 0;
  for (int i = 0; i < 500; ++i) {
    const std::vector<char> text = some_text(letters, seed);
    const int matches = compare<Pattern>(std::basic_string_view<Unit>(
        reinterpret_cast<const Unit *>(text.data()), text.size()));
    if (matches < 0) {
      return testing::AssertionFailure()
             << "another match in " << std::string(text.begin(), text.end());
    }
    all += matches;
  }
  if (all <= 20) {
    return testing::AssertionFailure() << "only " << all << " matches";
  }
  return testing::AssertionSuccess();
}

/// The first match in a text whose end is known. Only there a search looks for
/// needles.
template <ctll::fixed_string Pattern>
std::string_view first_match(std::string_view in) {
  return notre::search<Pattern>(in).to_view();
}

TEST(Searching, OneNeedle) {
  EXPECT_TRUE(is_like_machine<"abcab">("abc"));
  EXPECT_TRUE(is_like_machine<"(?i)abCa">("abcABC"));
  EXPECT_TRUE(is_like_machine<"(?i)x@">("xX@`"));
  EXPECT_TRUE(is_like_machine<"(?i)[ab]x">("aBcxX"));
  EXPECT_TRUE(is_like_machine<"[a-c]ada">("abcd"));
  EXPECT_TRUE(is_like_machine<"[ab][^c]{5}c">("abcd"));
  EXPECT_TRUE(is_like_machine<"[0-9]+">("ab1"));
  EXPECT_TRUE(is_like_machine<"(?<=a)bc(?!d)">("abcd"));
  EXPECT_TRUE(is_like_machine<"a\\x00">({"ab\0", 3}));
  EXPECT_TRUE(is_like_machine<"\\x00">({"ab\0", 3}));
  EXPECT_TRUE(is_like_machine<"[\\x80-\\xFF]a">("a\x80\xFF-"));
  EXPECT_TRUE(is_like_machine<"a\\xE9">("ab\xE9\xC3\xA9"));
  EXPECT_TRUE(is_like_machine<U"[\u0100-\u0200]a|bab">("ab"));
}

TEST(Searching, SeveralNeedles) {
  EXPECT_TRUE(is_like_machine<"ab[b-d]+|ca[a-c]+">("abcd"));
  EXPECT_TRUE(is_like_machine<"aab|bba|cdd|dc">("abcd."));
  EXPECT_TRUE(is_like_machine<"ab.{3,6}cd|cd.{3,6}ab">("abcd"));
  EXPECT_TRUE(is_like_machine<"([ab]cda|[ab]dd)\\s">("abcd "));
  EXPECT_TRUE(is_like_machine<"(?:ab|cd)(?:e|f|g)">("abcdefg"));
  EXPECT_TRUE(is_like_machine<"(?:ab|ca)(?:bc|dd)">("abcd"));
  EXPECT_TRUE(is_like_machine<"aa|ab|ac|ad|ba|bb|bc|bd|cad">("abcd.."));
  EXPECT_TRUE(is_like_machine<"(?:jj|jkk|jq|jx|jz|kj|kk|kq|kx)q">("jkqxz"));
  EXPECT_TRUE(is_like_machine<"(?:jj|jkk|jq|jx|jz|kj|kk|kq|kx|)e">("jkqxze"));
  EXPECT_TRUE(is_like_machine<"([jq])\\1x">("jqx"));
}

TEST(Searching, SomethingInFront) {
  EXPECT_TRUE(is_like_machine<"[ab]+cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"[ab]*cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"[ab]+?cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"[ab]++cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"([ab]+)cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"([ab]+)c\\1">("abbc"));
  EXPECT_TRUE(is_like_machine<"[ab]{3,}cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"[ab]{2,4}cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"[a-c]+cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"\\b\\w+aa\\b">("aab "));
  EXPECT_TRUE(is_like_machine<".{0,2}(abc|bcd|dda)">("abcd"));
  EXPECT_TRUE(is_like_machine<".{2,4}(abc|bcd|dda)">("abcd"));
  EXPECT_TRUE(is_like_machine<"\\s[ab]{0,4}cd\\s">("abcd  "));
  EXPECT_TRUE(is_like_machine<"\\s[a-d]{0,9}cd\\s">("cd "));
  EXPECT_TRUE(is_like_machine<"[a-d]+cdb">("bcd "));
  EXPECT_TRUE(is_like_machine<"[ab]+[bc]{1,3}[cd]{0,2}cda">("abcd"));
  EXPECT_TRUE(is_like_machine<"['\"][^'\"]{0,5}[?!.][\"']">("a'\"?."));
  EXPECT_TRUE(is_like_machine<"(?:[ab]c)+dd">("abcd"));
  EXPECT_TRUE(is_like_machine<"(?:[ab][^a])+j">("abj"));
}

// a loop in front of them that is longer than a block
TEST(Searching, LongLoopInFront) {
  EXPECT_TRUE(is_like_machine<"[a-y]+z">("abcdefgxyabcdefgxy.z"));
  EXPECT_TRUE(is_like_machine<"[ax]+b">("axaxaxaxaxaxaxaxaxbc"));
  EXPECT_TRUE(is_like_machine<"[acx]+b">("acxacxacxacxacxacxbd"));
  EXPECT_TRUE(is_like_machine<"[acxz]+b">("acxzacxzacxzacxzacxzbd"));
  EXPECT_TRUE(is_like_machine<"[^b]+b">("aaaaaaaaaaaaaaaaaaab"));
  EXPECT_TRUE(is_like_machine<"(?i)[a-c]+d">("abcABCabcABCabcABCdD."));
  EXPECT_TRUE(is_like_machine<"\\x00?[^\\s\\S]*b">(
      {"\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0b", 19}));
  EXPECT_TRUE(is_like_machine<"[ax]{0,20}b">("axaxaxaxaxaxaxaxaxbc"));
  EXPECT_TRUE(is_like_machine<"[ax]{3,18}b">("axaxaxaxaxaxaxaxaxbc"));
  EXPECT_TRUE(is_like_machine<"c[ax]{0,30}b">("axaxaxaxaxaxaxaxaxbc"));
  EXPECT_TRUE(is_like_machine<"[ax]+?b">("axaxaxaxaxaxaxaxaxbc"));
  EXPECT_TRUE(is_like_machine<"[ax]++b">("axaxaxaxaxaxaxaxaxbc"));
}

// what the search knows about this loop, when a match begins behind its start
TEST(Searching, StartBehindTheLoop) {
  EXPECT_EQ(first_match<"[a-z]{0,10}ing">("abcingdefghijing"), "abcing");
  EXPECT_EQ(first_match<"[a-z]{0,12}ing">("abcdefghijklmnoping"),
            "efghijklmnoping");
  EXPECT_EQ(first_match<"(x?)[a-z]{2,11}ing\\1">("xabcdefghijking"),
            "abcdefghijking");
  EXPECT_TRUE(is_like_machine<"(c?)[a-c]{2,11}d\\1">("abcabcabcabcabcabcd"));
  EXPECT_TRUE(is_like_machine<"[a-c]{0,10}ca">("abcabcabcabcd"));
  EXPECT_TRUE(is_like_machine<"[a-c]{0,10}ca(?!a)">("abcabcabcabcd"));
  EXPECT_TRUE(is_like_machine<"(c?)[a-c]{0,9}ab\\1">("abc"));
  EXPECT_TRUE(is_like_machine<"(c*)[a-c]+ab\\1d">("abcd"));
  EXPECT_TRUE(is_like_machine<"d?[a-c]{2,}bd">("abcd"));
}

// The machine matches these at run time, too, but it doesn't try all places.
TEST(Searching, WithTheMachine) {
  EXPECT_TRUE(is_like_machine<"(ab)c(?1)c">("abc"));
  EXPECT_TRUE(is_like_machine<"(?1)c(ab)">("abc"));
  EXPECT_TRUE(is_like_machine<"(?(DEFINE)(a[bc]))(?1)+d">("abcd"));
  EXPECT_TRUE(is_like_machine<"x(?:[^xy]|(?R))*y">("abxy"));
  EXPECT_TRUE(is_like_machine<"(a)?(?(1)b)c">("abc"));
  EXPECT_TRUE(is_like_machine<"(?(?=a)ab)cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"(?(?=a)ab|c)d?">("abcd"));
  EXPECT_TRUE(is_like_machine<"(a|b\\1)+c">("abc"));
  EXPECT_TRUE(is_like_machine<"a\\K[bc]+d">("abcd"));
  EXPECT_TRUE(is_like_machine<"^a\\Kb+">("ab"));
  EXPECT_TRUE(is_like_machine<"(?:[ab]+c?)+cd">("abcd"));
  EXPECT_TRUE(is_like_machine<"(?<=a|bc*)dd">("abcd"));
}

TEST(Searching, NothingToLookFor) {
  EXPECT_TRUE(is_like_machine<"\\w+">("ab "));
  EXPECT_TRUE(is_like_machine<"[ab]+c*">("abcd"));
  EXPECT_TRUE(is_like_machine<"(?m)^ab">("ab\n"));
  EXPECT_TRUE(is_like_machine<"[ab]+$">("abc"));
  EXPECT_TRUE(is_like_machine<"c?(?:cc|dc)*?[ab]+$">("abcd"));
  EXPECT_TRUE(is_like_machine<"(?:ac)?[ab]+$">("abc"));
  EXPECT_TRUE(is_like_machine<"[ab]{3,}\\b">("abc "));
  EXPECT_TRUE(is_like_machine<"^[ab]+|([ab]+?)$">("abc"));
  EXPECT_TRUE(is_like_machine<"(?m)^[a\\s]+b|[a\\s]+$">("aab\n"));
  EXPECT_TRUE(is_like_machine<"(?:[ab]+|\\Gc|[ab]*b)(?<=ab|c)\\b">("abc "));
}

// Where the pattern has failed behind a run of spaces, it isn't tried at each
// of them. That would take minutes here.
TEST(Searching, LongRunWithoutMatch) {
  const std::string spaces(2000000, ' ');
  const std::string text = 'x' + spaces + "x ";
  EXPECT_FALSE(notre::search<",?\\s+$">(spaces + 'x'));
  EXPECT_EQ(first_match<"^\\s+|\\s+$">(text), " ");
}

TEST(Searching, OnlyWhereTheTextBegins) {
  EXPECT_TRUE(is_like_machine<"^ab?">("ab"));
  EXPECT_TRUE(is_like_machine<"(?:^a|\\b\\Ab)b*">("ab"));
  EXPECT_TRUE(is_like_machine<"(?:^a|c)b*">("abc"));
  EXPECT_TRUE(is_like_machine<"(?:c|^a)b*">("abc"));
  EXPECT_TRUE(is_like_machine<"b?^ab*">("ab"));
  EXPECT_TRUE(is_like_machine<"\\Gab?">("ab"));
  EXPECT_TRUE(is_like_machine<"(?:\\G|c)ab?">("abc"));
  EXPECT_TRUE(is_like_machine<"b(?!\\G)a|\\Ga">("ab"));
}

#ifdef NOTRE_ENABLE_UTF8_RANGE
// These texts are only partly right: the bytes of a character are in any order,
// and some of them are missing.
TEST(Searching, Utf8) {
  EXPECT_TRUE((is_like_machine<"abc", char8_t>("abc\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"(?i)abCa", char8_t>("abcABC\xE2\x82")));
  EXPECT_TRUE((is_like_machine<"a", char8_t>("a\xF0\x9F\x98")));
  EXPECT_TRUE((is_like_machine<"[ab]c", char8_t>("abc\xF0\xE2\xC3")));
  EXPECT_TRUE((is_like_machine<"[ab]+c", char8_t>("ababc\xE2\x82")));
  EXPECT_TRUE((is_like_machine<"x?[ab]{0,12}c", char8_t>("ababcx\xE2\x82")));
  EXPECT_TRUE((is_like_machine<"(c?)[ab]+c\\1", char8_t>("ababc\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"\\bab\\b", char8_t>("ab \xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"(?<!\\xE9)ab", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"ab(?!\\xE9)", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"a.b", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<".ab", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[^b]*ab", char8_t>("aab\xE2\x82")));
  EXPECT_TRUE((is_like_machine<"\\xE9ab|ba", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"a[b\\xE9]b", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"a[b\\x{100}]b", char8_t>("ab\xC4\x80")));
  EXPECT_TRUE((is_like_machine<"[\\x00a]*b", char8_t>("ab\xF0\x80")));
  EXPECT_TRUE((is_like_machine<"ab.|b.a", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"(?:ab.)+", char8_t>("ab\xC3\xA9")));
}

TEST(Searching, LettersBeyondAscii) {
  EXPECT_TRUE((is_like_machine<"\\xE9", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"\\xE9\\xC9", char8_t>("\xC3\xA9\x89")));
  EXPECT_TRUE((is_like_machine<"a\\xE9b", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[ab]+\\xE9", char8_t>("abc\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"\\xE9+a", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"\\xE9a|b\\xE9", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"(?<!a)\\xE9", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"\\x{20AC}", char8_t>("\xE2\x82\xAC")));
  EXPECT_TRUE((is_like_machine<"\\x{1F600}", char8_t>("\xF0\x9F\x98\x80")));
  EXPECT_TRUE((is_like_machine<"\\x{FFFD}a", char8_t>("a\xEF\xBF\xBD")));
}

TEST(Searching, SetsBeyondAscii) {
  EXPECT_TRUE((is_like_machine<"[\\xE0-\\xFF]a", char8_t>("a\xC3\xA9\x89")));
  EXPECT_TRUE((is_like_machine<"a[\\xE9]", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[\\xE9]+a", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"a?[\\xE9]", char8_t>("a\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[ab]+[\\xE9]", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[\\x00-\\x7F][\\xE9]", char8_t>("ab\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"[\\xE9]|qq", char8_t>("aq\xC3\xA9")));
  EXPECT_TRUE((is_like_machine<"([\\xC9-\\xE9])\\1", char8_t>("\xC3\xA9\x89")));
  EXPECT_TRUE((is_like_machine<"(?i)[\\xE9]a", char8_t>("aA\xC3\xA9\x89")));
  EXPECT_TRUE((is_like_machine<"[^\\x00-a]a", char8_t>("ab\xC3\xA9\xE2")));
  EXPECT_TRUE((is_like_machine<"[^\\x00-\\x7F]a", char8_t>("a\xC3\xA9\xE2")));
  EXPECT_TRUE(
      (is_like_machine<"[\\x{FFFC}-\\x{FFFE}]a", char8_t>("a\xC3\xE2")));
  EXPECT_TRUE(
      (is_like_machine<"[\\x{20AC}-\\x{1F600}]", char8_t>("\xE2\x82\xAC\xF0")));
}

/// Finds a part of a pattern that was written as a type.
template <typename Part>
std::u8string_view find_part(Part, std::u8string_view text) {
  constexpr notre::regular_expression<Part, notre::search_method,
                                      ctll::list<notre::singleline>>
      search{};
  return search(text).to_view();
}

TEST(Searching, SetsWrittenAsTypes) {
  using notre::char_range;
  EXPECT_TRUE(find_part(notre::set<char_range<0x10000, 0x400000>>{},
                        u8"ab\U0010FFFF") == u8"\U0010FFFF");
  EXPECT_TRUE(find_part(notre::set<notre::negate<char_range<0, 0x7F>>>{},
                        u8"ab\u00E9") == u8"\u00E9");
}

TEST(Searching, OtherCasesBeyondAscii) {
  EXPECT_TRUE((is_like_machine<"(?i)\\xE9a", char8_t>("aA\xC3\xA9\x89")));
  EXPECT_TRUE(
      (is_like_machine<"(?i)\\xE9(?-i)\\xC9", char8_t>("\xC3\xA9\x89")));
  EXPECT_TRUE((is_like_machine<"(?i)\\x{440}", char8_t>("\xD0\xD1\x80\xA0")));
  EXPECT_TRUE(
      (is_like_machine<"(?i)\\x{3C3}", char8_t>("\xCF\xCE\x82\x83\xA3")));
  EXPECT_TRUE((
      is_like_machine<"(?i)a\\xDF|\\xDFb", char8_t>("ab\xC3\x9F\xE1\xBA\x9E")));
}
#endif

TEST(Searching, WideTexts) {
  EXPECT_TRUE(notre::search<"Twain">(u"Mark Twain"));
  EXPECT_TRUE(notre::search<"Twain">(U"Mark Twain"));
}

#endif
