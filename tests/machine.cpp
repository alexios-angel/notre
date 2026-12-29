#include "check.hpp"
#include <notre/machine.hpp>
#include <notre/reader.hpp>
#include <string>
#include <string_view>

// What a pattern means: the machine has to find what PCRE2 finds, when `.`
// matches line ends too and `$` only the very end.

using namespace notre::detail;

/// Where a pattern was found, and then its groups, as in "0,3 1,2 -".
struct places {
  char text[80]{};
  size_t size{0};

  constexpr void put(char c) { text[size++] = c; }

  constexpr void put_number(std::ptrdiff_t n) {
    if (n >= 10) {
      put_number(n / 10);
    }
    put(static_cast<char>('0' + n % 10));
  }

  friend constexpr bool operator==(const places &one, std::string_view other) {
    return std::string_view(one.text, one.size) == other;
  }
};

using iterator = std::string_view::const_iterator;
using text = subject<iterator, iterator>;

template <size_t N>
constexpr places find(const char32_t (&pattern)[N], std::string_view in,
                      options how = {}, bool searches = true, int from = 0) {
  const auto code = read<static_cast<int>(N) - 1>(pattern);
  slot<iterator> groups[2 * N + 2]{};
  places all{};
  if (!run_machine<no_callouts>(code.view(),
                                text{in.begin(), in.begin() + from, in.end()},
                                how, searches, groups)) {
    return all;
  }
  for (int i = 0; i <= code.count.groups; ++i) {
    if (i > 0) {
      all.put(' ');
    }
    if (groups[2 * i + 1].n == 0) {
      all.put('-');
    } else {
      all.put_number(groups[2 * i].at - in.begin());
      all.put(',');
      all.put_number(groups[2 * i + 1].at - in.begin());
    }
  }
  return all;
}

// texts, sets and dots
CHECK(find(U"abc", "xabcx") == "1,4");
CHECK(find(U"a.c", "a\nc") == "0,3");
CHECK(find(U"\\N", "\n") == "");
CHECK(find(U"[^a]", "aab") == "2,3");
CHECK(find(U"[a-c]+", "xxabcabd") == "2,7");
CHECK(find(U"[^\\W\\d]+", "12ab_") == "2,5");
CHECK(find(U"[[:^upper:]]", "Aa") == "1,2");
CHECK(find(U"\\d\\D\\s\\S\\w\\W", "1a b_-") == "0,6");
CHECK(find(U"\\h\\v", "\t\n") == "0,2");

// choices: the first one that leads to a match wins
CHECK(find(U"a|ab", "ab") == "0,1");
CHECK(find(U"(a|ab)(c|bcd)(d*)", "abcd") == "0,4 0,1 1,4 4,4");
CHECK(find(U"(a|ab)(c|bcd)(d*)$", "abcd") == "0,4 0,1 1,4 4,4");
CHECK(find(U"a(b|)c", "ac") == "0,2 1,1");
CHECK(find(U"(?:a|b|c)+", "abcabcd") == "0,6");

// greedy, lazy and possessive loops
CHECK(find(U"a*", "aaa") == "0,3");
CHECK(find(U"a*?", "aaa") == "0,0");
CHECK(find(U"a+?b", "aaab") == "0,4");
CHECK(find(U"(a+)(a+)", "aaaa") == "0,4 0,3 3,4");
CHECK(find(U"(a+?)(a+)", "aaaa") == "0,4 0,1 1,4");
CHECK(find(U"(a*+)a", "aaaa") == "");
CHECK(find(U"(a{2,3})(a*)", "aaaaaa") == "0,6 0,3 3,6");
CHECK(find(U"(a{2,3}?)(a*)", "aaaaaa") == "0,6 0,2 2,6");
CHECK(find(U"a{3}", "aa") == "");
CHECK(find(U"a{0}b", "ab") == "1,2");
CHECK(find(U"(?:ab){2,}c", "abababc") == "0,7");
CHECK(find(U"(a|b)*", "abab") == "0,4 3,4");
CHECK(find(U"(a|b)*?b", "aabb") == "0,3 1,2");
CHECK(find(U"(a|b)*+b", "abab") == "");
CHECK(find(U"(?:a|ab)*+c", "aabc") == "3,4");

// an empty round ends a loop, and counts as a round
CHECK(find(U"(a*)*", "aab") == "0,2 2,2");
CHECK(find(U"(a*)+", "b") == "0,0 0,0");
CHECK(find(U"(a*|b)*", "aabb") == "0,2 2,2");
CHECK(find(U"(?:a?){3}b", "ab") == "0,2");
CHECK(find(U"(a?)*?b", "aab") == "0,3 1,2");
CHECK(find(U"(|a)+", "aaa") == "0,0 0,0");
CHECK(find(U"(|a)+b", "aaab") == "0,4 3,3");
CHECK(find(U"(a|\\b)*", "aa b") == "0,2 2,2");

// a group keeps what it matched last, and forgets it on the way back
CHECK(find(U"(?:(a)|b)*", "ab") == "0,2 0,1");
CHECK(find(U"(?:(a)|(b))+", "ab") == "0,2 0,1 1,2");
CHECK(find(U"(a)?(b)?c", "bc") == "0,2 - 0,1");
CHECK(find(U"(?:(a)x|ab)", "ab") == "0,2 -");
CHECK(find(U"(?:(a)|b)+c|ab", "abd") == "0,2 -");

// what a group has matched
CHECK(find(U"(a|b)\\1", "aabb") == "0,2 0,1");
CHECK(find(U"(a*)b\\1", "aabaa") == "0,5 0,2");
CHECK(find(U"\\1(a)", "aa") == "");
CHECK(find(U"(?:(a)|b\\1)+", "aba") == "0,3 0,1");
CHECK(find(U"(?:(a)|b)\\1", "ba") == "");
CHECK(find(U"(?i)(a)\\1", "aA") == "0,2 0,1");
CHECK(find(U"(a)(?i)\\1", "aA") == "0,2 0,1");

// anchors
CHECK(find(U"^b", "ab") == "");
CHECK(find(U"^", "ab") == "0,0");
CHECK(find(U"(?m)^b", "a\nb") == "2,3");
CHECK(find(U"(?m)a$", "a\nb") == "0,1");
CHECK(find(U"(?m)^", "\n\n") == "0,0");
CHECK(find(U"a$", "a\n") == "");
CHECK(find(U"a\\Z", "a\n") == "0,1");
CHECK(find(U"a\\z", "a\n") == "");
CHECK(find(U"\\Ab", "ab") == "");
CHECK(find(U"\\bb", "ab b") == "3,4");
CHECK(find(U"\\Bb", "b ab") == "3,4");
CHECK(find(U"\\b", " ") == "");
CHECK(find(U"\\B", " ") == "0,0");

// looks
CHECK(find(U"a(?=b)", "acab") == "2,3");
CHECK(find(U"a(?!b)", "abac") == "2,3");
CHECK(find(U"(?=(a+))a*b", "aaab") == "0,4 0,3");
CHECK(find(U"(?=(a+))ab", "aab") == "1,3 1,2");
CHECK(find(U"(?!(a)b)a", "ac") == "0,1 -");
CHECK(find(U"(?<=a)b", "bab") == "2,3");
CHECK(find(U"(?<!a)b", "abb") == "2,3");
CHECK(find(U"(?<=a|bc)d", "bcd") == "2,3");
CHECK(find(U"(?<=(a|ba))c", "bac") == "2,3 0,2");
CHECK(find(U"(?<=^|x)a", "xa") == "1,2");
CHECK(find(U"(?<=a{1,3})b", "aaab") == "3,4");
CHECK(find(U"(?<=(?<=a)b)c", "abc") == "2,3");
CHECK(find(U"(?<=(?=ab)a)b", "ab") == "1,2");
CHECK(find(U"(?<!^)a", "aa") == "1,2");

// atomic groups
CHECK(find(U"(?>a+)a", "aaa") == "");
CHECK(find(U"(?>a|ab)c", "abc") == "");
CHECK(find(U"(?>(a+))b", "aab") == "0,3 0,2");

// conditions
CHECK(find(U"(a)?(?(1)b|c)", "ab") == "0,2 0,1");
CHECK(find(U"(a)?(?(1)b|c)", "c") == "0,1 -");
CHECK(find(U"(a)?(?(1)b)", "x") == "0,0 -");
CHECK(find(U"(?(?=a)ab|c)", "abc") == "0,2");
CHECK(find(U"(?(?!a)c|ab)", "abc") == "0,2");
CHECK(find(U"(?(?!(a))c|ab)", "ab") == "0,2 0,1");
CHECK(find(U"(?(?<=x)a|b)", "xa") == "1,2");
CHECK(find(U"(?<n>a)?(?(<n>)b|c)", "ab") == "0,2 0,1");

// calls match again, and can go another way when it is needed
CHECK(find(U"(a|b)(?1)", "ab") == "0,2 0,1");
CHECK(find(U"(a|ab)(?1)c", "aabc") == "0,4 0,1");
CHECK(find(U"(a+)(?1)", "aaa") == "0,3 0,2");
CHECK(find(U"(\\((?:[^()]|(?1))*\\))", "x(a(b)c)") == "1,8 1,8");
CHECK(find(U"(?(DEFINE)(?<d>\\d\\d))(?&d)-(?&d)", "12-34") == "0,5 -");
CHECK(find(U"(?1)(a|(b))", "ba") == "0,2 1,2 -");
CHECK(find(U"\\b(?:(a|b)(?1)?)+", "abab") == "0,4 2,3");
CHECK(find(U"^((.)(?1)\\2|.?)$", "abcba") == "0,5 0,5 0,1");
CHECK(find(U"(a(?1)?b)", "aabb") == "0,4 0,4");

// the begin of the match can move
CHECK(find(U"a\\Kb", "ab") == "1,2");
CHECK(find(U"(a\\K|b)+", "aab") == "2,3 2,3");
CHECK(find(U"a\\K", "aa") == "1,1");
CHECK(find(U"(?:a\\K)*b", "aab") == "2,3");

// modes hold up to the end of their group
CHECK(find(U"(?i)AB", "ab") == "0,2");
CHECK(find(U"a(?i)B|c", "C") == "0,1");
CHECK(find(U"(?:(?i)a)A", "aa") == "");
CHECK(find(U"(?i)(?c)a|A", "a") == "0,1");
CHECK(find(U"(?i)[^a]", "Ab") == "1,2");
CHECK(find(U"(?i)[a-c]+", "xABCd") == "1,4");
CHECK(find(U"(?i)[[:^lower:]]", "aA1") == "2,3");
CHECK(find(U"(?s).(?m).", "\n\n") == "0,2");

// what the call asks for
inline constexpr options to_end{0, true, false};
inline constexpr options not_empty{0, false, true};
CHECK(find(U"a|ab", "ab", to_end, false) == "0,2");
CHECK(find(U"(a+?)(b|)", "aa", to_end, false) == "0,2 0,2 2,2");
CHECK(find(U"b", "ab", {}, false) == "");
CHECK(find(U"a*", "ba", not_empty) == "1,2");
CHECK(find(U"\\b|a", "a", not_empty) == "0,1");
CHECK(find(U"^b", "ab", {}, true, 1) == "");
CHECK(find(U"(?<=a)b", "ab", {}, true, 1) == "1,2");
CHECK(find(U"A", "a", {folds, false, false}) == "0,1");
CHECK(find(U"^.*$", "a\nb", {lines | dot_line, false, false}) == "0,1");

// a group that calls itself again at the same place would never end, so that
// call fails; PCRE2 gives up with an error
CHECK(find(U"^(a|(?1)b)$", "ab") == "0,2 0,2");
CHECK(find(U"((?1)a|b)", "ba") == "0,2 0,2");
CHECK(find(U"^((?1)a|b)$", "baa") == "");

// neither long subjects nor deep nesting are a problem
CHECK_RUNNING(
    find(U"(?:a|b)*b", std::string(1000000, 'b'), to_end, false).size > 0);
CHECK_RUNNING(find(U"^(\\((?1)*\\))$",
                   std::string(20000, '(') + std::string(20000, ')'))
                  .size > 0);
