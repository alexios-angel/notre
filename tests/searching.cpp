#include "check.hpp"
#include <notre.hpp>

#if NOTRE_CNTTP_COMPILER_CHECK

#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

// A search tries a pattern only where a match can begin. It has to find what
// the machine finds, which tries all places.

using iterator = std::string_view::const_iterator;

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

template <ctll::fixed_string Pattern>
auto ask_machine(std::string_view in, iterator from) {
  using namespace notre::detail;
  using pattern = typename notre::regex_builder<Pattern>::type;
  return find_with_machine<goal::search, pattern, ctll::list<notre::singleline>,
                           iterator>(
      subject<iterator, iterator>{in.begin(), from, in.end()});
}

/// Compares all matches in one text, and counts them. It says -1 when one is
/// wrong.
template <ctll::fixed_string Pattern> int compare(std::string_view in) {
  int matches = 0;
  auto from = in.begin();
  for (const auto &found : notre::search_all<Pattern>(in)) {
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
template <ctll::fixed_string Pattern>
testing::AssertionResult is_like_machine(std::string_view letters) {
  unsigned seed = 1;
  int all = 0;
  for (int i = 0; i < 500; ++i) {
    const std::vector<char> text = some_text(letters, seed);
    const int matches = compare<Pattern>({text.data(), text.size()});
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

TEST(Searching, WideTexts) {
  EXPECT_TRUE(notre::search<"Twain">(u"Mark Twain"));
  EXPECT_TRUE(notre::search<"Twain">(U"Mark Twain"));
}

#endif
