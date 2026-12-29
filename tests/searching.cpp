#include "check.hpp"
#include <notre.hpp>

#if NOTRE_CNTTP_COMPILER_CHECK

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

template <ctll::fixed_string Pattern>
bool is_like_machine(std::string_view letters) {
  unsigned seed = 1;
  int all = 0;
  bool is_right = true;
  for (int i = 0; i < 500 && is_right; ++i) {
    const std::vector<char> text = some_text(letters, seed);
    const int matches = compare<Pattern>({text.data(), text.size()});
    is_right = matches >= 0;
    all += matches;
  }
  return is_right && all > 20;
}

/// The first match in a text whose end is known. Only there a search looks for
/// needles.
template <ctll::fixed_string Pattern>
std::string_view first_match(std::string_view in) {
  return notre::search<Pattern>(in).to_view();
}

// one needle
CHECK_RUNNING(is_like_machine<"abcab">("abc"));
CHECK_RUNNING(is_like_machine<"(?i)abCa">("abcABC"));
CHECK_RUNNING(is_like_machine<"(?i)x@">("xX@`"));
CHECK_RUNNING(is_like_machine<"(?i)[ab]x">("aBcxX"));
CHECK_RUNNING(is_like_machine<"[a-c]ada">("abcd"));
CHECK_RUNNING(is_like_machine<"[ab][^c]{5}c">("abcd"));
CHECK_RUNNING(is_like_machine<"[0-9]+">("ab1"));
CHECK_RUNNING(is_like_machine<"(?<=a)bc(?!d)">("abcd"));
CHECK_RUNNING(is_like_machine<"a\\x00">({"ab\0", 3}));
CHECK_RUNNING(is_like_machine<"[\\x80-\\xFF]a">("a\x80\xFF-"));
CHECK_RUNNING(is_like_machine<U"[\u0100-\u0200]a|bab">("ab"));

// more of them
CHECK_RUNNING(is_like_machine<"ab[b-d]+|ca[a-c]+">("abcd"));
CHECK_RUNNING(is_like_machine<"aab|bba|cdd|dc">("abcd."));
CHECK_RUNNING(is_like_machine<"ab.{3,6}cd|cd.{3,6}ab">("abcd"));
CHECK_RUNNING(is_like_machine<"([ab]cda|[ab]dd)\\s">("abcd "));
CHECK_RUNNING(is_like_machine<"(?:ab|cd)(?:e|f|g)">("abcdefg"));
CHECK_RUNNING(is_like_machine<"(?:ab|ca)(?:bc|dd)">("abcd"));
CHECK_RUNNING(is_like_machine<"aa|ab|ac|ad|ba|bb|bc|bd|cad">("abcd.."));
CHECK_RUNNING(is_like_machine<"(?:jj|jkk|jq|jx|jz|kj|kk|kq|kx)q">("jkqxz"));
CHECK_RUNNING(is_like_machine<"(?:jj|jkk|jq|jx|jz|kj|kk|kq|kx|)e">("jkqxze"));
CHECK_RUNNING(is_like_machine<"([jq])\\1x">("jqx"));

// something in front of them
CHECK_RUNNING(is_like_machine<"[ab]+cd">("abcd"));
CHECK_RUNNING(is_like_machine<"[ab]*cd">("abcd"));
CHECK_RUNNING(is_like_machine<"[ab]+?cd">("abcd"));
CHECK_RUNNING(is_like_machine<"[ab]++cd">("abcd"));
CHECK_RUNNING(is_like_machine<"([ab]+)cd">("abcd"));
CHECK_RUNNING(is_like_machine<"([ab]+)c\\1">("abbc"));
CHECK_RUNNING(is_like_machine<"[ab]{3,}cd">("abcd"));
CHECK_RUNNING(is_like_machine<"[ab]{2,4}cd">("abcd"));
CHECK_RUNNING(is_like_machine<"[a-c]+cd">("abcd"));
CHECK_RUNNING(is_like_machine<"\\b\\w+aa\\b">("aab "));
CHECK_RUNNING(is_like_machine<".{0,2}(abc|bcd|dda)">("abcd"));
CHECK_RUNNING(is_like_machine<".{2,4}(abc|bcd|dda)">("abcd"));
CHECK_RUNNING(is_like_machine<"\\s[ab]{0,4}cd\\s">("abcd  "));
CHECK_RUNNING(is_like_machine<"\\s[a-d]{0,9}cd\\s">("cd "));
CHECK_RUNNING(is_like_machine<"[a-d]+cdb">("bcd "));
CHECK_RUNNING(is_like_machine<"[ab]+[bc]{1,3}[cd]{0,2}cda">("abcd"));
CHECK_RUNNING(is_like_machine<"['\"][^'\"]{0,5}[?!.][\"']">("a'\"?."));
CHECK_RUNNING(is_like_machine<"(?:[ab]c)+dd">("abcd"));
CHECK_RUNNING(is_like_machine<"(?:[ab][^a])+j">("abj"));

// a loop in front of them that is longer than a block
CHECK_RUNNING(is_like_machine<"[a-y]+z">("abcdefgxyabcdefgxy.z"));
CHECK_RUNNING(is_like_machine<"[ax]+b">("axaxaxaxaxaxaxaxaxbc"));
CHECK_RUNNING(is_like_machine<"[acx]+b">("acxacxacxacxacxacxbd"));
CHECK_RUNNING(is_like_machine<"[acxz]+b">("acxzacxzacxzacxzacxzbd"));
CHECK_RUNNING(is_like_machine<"[^b]+b">("aaaaaaaaaaaaaaaaaaab"));
CHECK_RUNNING(is_like_machine<"(?i)[a-c]+d">("abcABCabcABCabcABCdD."));
CHECK_RUNNING(is_like_machine<"\\x00?[^\\s\\S]*b">(
    {"\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0b", 19}));
CHECK_RUNNING(is_like_machine<"[ax]{0,20}b">("axaxaxaxaxaxaxaxaxbc"));
CHECK_RUNNING(is_like_machine<"[ax]{3,18}b">("axaxaxaxaxaxaxaxaxbc"));
CHECK_RUNNING(is_like_machine<"c[ax]{0,30}b">("axaxaxaxaxaxaxaxaxbc"));
CHECK_RUNNING(is_like_machine<"[ax]+?b">("axaxaxaxaxaxaxaxaxbc"));
CHECK_RUNNING(is_like_machine<"[ax]++b">("axaxaxaxaxaxaxaxaxbc"));

// what the search knows about this loop, when a match begins behind its start
CHECK_RUNNING(first_match<"[a-z]{0,10}ing">("abcingdefghijing") == "abcing");
CHECK_RUNNING(first_match<"[a-z]{0,12}ing">("abcdefghijklmnoping") ==
              "efghijklmnoping");
CHECK_RUNNING(first_match<"(x?)[a-z]{2,11}ing\\1">("xabcdefghijking") ==
              "abcdefghijking");
CHECK_RUNNING(is_like_machine<"(c?)[a-c]{2,11}d\\1">("abcabcabcabcabcabcd"));
CHECK_RUNNING(is_like_machine<"[a-c]{0,10}ca">("abcabcabcabcd"));
CHECK_RUNNING(is_like_machine<"[a-c]{0,10}ca(?!a)">("abcabcabcabcd"));
CHECK_RUNNING(is_like_machine<"(c?)[a-c]{0,9}ab\\1">("abc"));
CHECK_RUNNING(is_like_machine<"(c*)[a-c]+ab\\1d">("abcd"));
CHECK_RUNNING(is_like_machine<"d?[a-c]{2,}bd">("abcd"));

// nothing to look for
CHECK_RUNNING(is_like_machine<"\\w+">("ab "));
CHECK_RUNNING(is_like_machine<"[ab]+c*">("abcd"));
CHECK_RUNNING(is_like_machine<"(?m)^ab">("ab\n"));

// only where the text begins
CHECK_RUNNING(is_like_machine<"^ab?">("ab"));
CHECK_RUNNING(is_like_machine<"(?:^a|\\b\\Ab)b*">("ab"));
CHECK_RUNNING(is_like_machine<"(?:^a|c)b*">("abc"));
CHECK_RUNNING(is_like_machine<"(?:c|^a)b*">("abc"));
CHECK_RUNNING(is_like_machine<"b?^ab*">("ab"));
CHECK_RUNNING(is_like_machine<"\\Gab?">("ab"));
CHECK_RUNNING(is_like_machine<"(?:\\G|c)ab?">("abc"));
CHECK_RUNNING(is_like_machine<"b(?!\\G)a|\\Ga">("ab"));

// in texts that aren't bytes
CHECK_RUNNING(notre::search<"Twain">(u"Mark Twain"));
CHECK_RUNNING(notre::search<"Twain">(U"Mark Twain"));

#endif
