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
constexpr places look_for(const char32_t (&what)[N], std::string_view in,
                          options how = options(), bool searches = true,
                          int from = 0) {
  const auto code = read<static_cast<int>(N) - 1>(what);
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
CHECK(look_for(U"abc", "xabcx") == "1,4");
CHECK(look_for(U"a.c", "a\nc") == "0,3");
CHECK(look_for(U"\\N", "\n") == "");
CHECK(look_for(U"[^a]", "aab") == "2,3");
CHECK(look_for(U"[a-c]+", "xxabcabd") == "2,7");
CHECK(look_for(U"[^\\W\\d]+", "12ab_") == "2,5");
CHECK(look_for(U"[[:^upper:]]", "Aa") == "1,2");
CHECK(look_for(U"\\d\\D\\s\\S\\w\\W", "1a b_-") == "0,6");
CHECK(look_for(U"\\h\\v", "\t\n") == "0,2");

// choices: the first one that leads to a match wins
CHECK(look_for(U"a|ab", "ab") == "0,1");
CHECK(look_for(U"(a|ab)(c|bcd)(d*)", "abcd") == "0,4 0,1 1,4 4,4");
CHECK(look_for(U"(a|ab)(c|bcd)(d*)$", "abcd") == "0,4 0,1 1,4 4,4");
CHECK(look_for(U"a(b|)c", "ac") == "0,2 1,1");
CHECK(look_for(U"(?:a|b|c)+", "abcabcd") == "0,6");

// greedy, lazy and possessive loops
CHECK(look_for(U"a*", "aaa") == "0,3");
CHECK(look_for(U"a*?", "aaa") == "0,0");
CHECK(look_for(U"a+?b", "aaab") == "0,4");
CHECK(look_for(U"(a+)(a+)", "aaaa") == "0,4 0,3 3,4");
CHECK(look_for(U"(a+?)(a+)", "aaaa") == "0,4 0,1 1,4");
CHECK(look_for(U"(a*+)a", "aaaa") == "");
CHECK(look_for(U"(a{2,3})(a*)", "aaaaaa") == "0,6 0,3 3,6");
CHECK(look_for(U"(a{2,3}?)(a*)", "aaaaaa") == "0,6 0,2 2,6");
CHECK(look_for(U"a{3}", "aa") == "");
CHECK(look_for(U"a{0}b", "ab") == "1,2");
CHECK(look_for(U"(?:ab){2,}c", "abababc") == "0,7");
CHECK(look_for(U"(a|b)*", "abab") == "0,4 3,4");
CHECK(look_for(U"(a|b)*?b", "aabb") == "0,3 1,2");
CHECK(look_for(U"(a|b)*+b", "abab") == "");
CHECK(look_for(U"(?:a|ab)*+c", "aabc") == "3,4");

// an empty round ends a loop, and counts as a round
CHECK(look_for(U"(a*)*", "aab") == "0,2 2,2");
CHECK(look_for(U"(a*)+", "b") == "0,0 0,0");
CHECK(look_for(U"(a*|b)*", "aabb") == "0,2 2,2");
CHECK(look_for(U"(?:a?){3}b", "ab") == "0,2");
CHECK(look_for(U"(a?)*?b", "aab") == "0,3 1,2");
CHECK(look_for(U"(|a)+", "aaa") == "0,0 0,0");
CHECK(look_for(U"(|a)+b", "aaab") == "0,4 3,3");
CHECK(look_for(U"(a|\\b)*", "aa b") == "0,2 2,2");

// a group keeps what it matched last, and forgets it on the way back
CHECK(look_for(U"(?:(a)|b)*", "ab") == "0,2 0,1");
CHECK(look_for(U"(?:(a)|(b))+", "ab") == "0,2 0,1 1,2");
CHECK(look_for(U"(a)?(b)?c", "bc") == "0,2 - 0,1");
CHECK(look_for(U"(?:(a)x|ab)", "ab") == "0,2 -");
CHECK(look_for(U"(?:(a)|b)+c|ab", "abd") == "0,2 -");

// what a group has matched
CHECK(look_for(U"(a|b)\\1", "aabb") == "0,2 0,1");
CHECK(look_for(U"(a*)b\\1", "aabaa") == "0,5 0,2");
CHECK(look_for(U"\\1(a)", "aa") == "");
CHECK(look_for(U"(?:(a)|b\\1)+", "aba") == "0,3 0,1");
CHECK(look_for(U"(?:(a)|b)\\1", "ba") == "");
CHECK(look_for(U"(?i)(a)\\1", "aA") == "0,2 0,1");
CHECK(look_for(U"(a)(?i)\\1", "aA") == "0,2 0,1");

// anchors
CHECK(look_for(U"^b", "ab") == "");
CHECK(look_for(U"^", "ab") == "0,0");
CHECK(look_for(U"(?m)^b", "a\nb") == "2,3");
CHECK(look_for(U"(?m)a$", "a\nb") == "0,1");
CHECK(look_for(U"(?m)^", "\n\n") == "0,0");
CHECK(look_for(U"a$", "a\n") == "");
CHECK(look_for(U"a\\Z", "a\n") == "0,1");
CHECK(look_for(U"a\\z", "a\n") == "");
CHECK(look_for(U"\\Ab", "ab") == "");
CHECK(look_for(U"\\bb", "ab b") == "3,4");
CHECK(look_for(U"\\Bb", "b ab") == "3,4");
CHECK(look_for(U"\\b", " ") == "");
CHECK(look_for(U"\\B", " ") == "0,0");

// looks
CHECK(look_for(U"a(?=b)", "acab") == "2,3");
CHECK(look_for(U"a(?!b)", "abac") == "2,3");
CHECK(look_for(U"(?=(a+))a*b", "aaab") == "0,4 0,3");
CHECK(look_for(U"(?=(a+))ab", "aab") == "1,3 1,2");
CHECK(look_for(U"(?!(a)b)a", "ac") == "0,1 -");
CHECK(look_for(U"(?<=a)b", "bab") == "2,3");
CHECK(look_for(U"(?<!a)b", "abb") == "2,3");
CHECK(look_for(U"(?<=a|bc)d", "bcd") == "2,3");
CHECK(look_for(U"(?<=(a|ba))c", "bac") == "2,3 0,2");
CHECK(look_for(U"(?<=^|x)a", "xa") == "1,2");
CHECK(look_for(U"(?<=a{1,3})b", "aaab") == "3,4");
CHECK(look_for(U"(?<=(?<=a)b)c", "abc") == "2,3");
CHECK(look_for(U"(?<=(?=ab)a)b", "ab") == "1,2");
CHECK(look_for(U"(?<!^)a", "aa") == "1,2");

// atomic groups
CHECK(look_for(U"(?>a+)a", "aaa") == "");
CHECK(look_for(U"(?>a|ab)c", "abc") == "");
CHECK(look_for(U"(?>(a+))b", "aab") == "0,3 0,2");

// conditions
CHECK(look_for(U"(a)?(?(1)b|c)", "ab") == "0,2 0,1");
CHECK(look_for(U"(a)?(?(1)b|c)", "c") == "0,1 -");
CHECK(look_for(U"(a)?(?(1)b)", "x") == "0,0 -");
CHECK(look_for(U"(?(?=a)ab|c)", "abc") == "0,2");
CHECK(look_for(U"(?(?!a)c|ab)", "abc") == "0,2");
CHECK(look_for(U"(?(?!(a))c|ab)", "ab") == "0,2 0,1");
CHECK(look_for(U"(?(?<=x)a|b)", "xa") == "1,2");
CHECK(look_for(U"(?<n>a)?(?(<n>)b|c)", "ab") == "0,2 0,1");

// calls match again, and can go another way when it is needed
CHECK(look_for(U"(a|b)(?1)", "ab") == "0,2 0,1");
CHECK(look_for(U"(a|ab)(?1)c", "aabc") == "0,4 0,1");
CHECK(look_for(U"(a+)(?1)", "aaa") == "0,3 0,2");
CHECK(look_for(U"(\\((?:[^()]|(?1))*\\))", "x(a(b)c)") == "1,8 1,8");
CHECK(look_for(U"(?(DEFINE)(?<d>\\d\\d))(?&d)-(?&d)", "12-34") == "0,5 -");
CHECK(look_for(U"(?1)(a|(b))", "ba") == "0,2 1,2 -");
CHECK(look_for(U"\\b(?:(a|b)(?1)?)+", "abab") == "0,4 2,3");
CHECK(look_for(U"^((.)(?1)\\2|.?)$", "abcba") == "0,5 0,5 0,1");
CHECK(look_for(U"(a(?1)?b)", "aabb") == "0,4 0,4");

// the begin of the match can move
CHECK(look_for(U"a\\Kb", "ab") == "1,2");
CHECK(look_for(U"(a\\K|b)+", "aab") == "2,3 2,3");
CHECK(look_for(U"a\\K", "aa") == "1,1");
CHECK(look_for(U"(?:a\\K)*b", "aab") == "2,3");

// modes hold up to the end of their group
CHECK(look_for(U"(?i)AB", "ab") == "0,2");
CHECK(look_for(U"a(?i)B|c", "C") == "0,1");
CHECK(look_for(U"(?:(?i)a)A", "aa") == "");
CHECK(look_for(U"(?i)(?c)a|A", "a") == "0,1");
CHECK(look_for(U"(?i)[^a]", "Ab") == "1,2");
CHECK(look_for(U"(?i)[a-c]+", "xABCd") == "1,4");
CHECK(look_for(U"(?i)[[:^lower:]]", "aA1") == "2,3");
CHECK(look_for(U"(?s).(?m).", "\n\n") == "0,2");

// what the call asks for
inline constexpr options to_end{0, true, false};
inline constexpr options not_empty{0, false, true};
CHECK(look_for(U"a|ab", "ab", to_end, false) == "0,2");
CHECK(look_for(U"(a+?)(b|)", "aa", to_end, false) == "0,2 0,2 2,2");
CHECK(look_for(U"b", "ab", {}, false) == "");
CHECK(look_for(U"a*", "ba", not_empty) == "1,2");
CHECK(look_for(U"\\b|a", "a", not_empty) == "0,1");
CHECK(look_for(U"^b", "ab", {}, true, 1) == "");
CHECK(look_for(U"(?<=a)b", "ab", {}, true, 1) == "1,2");
CHECK(look_for(U"A", "a", {folds, false, false}) == "0,1");
CHECK(look_for(U"^.*$", "a\nb", {lines | dot_line, false, false}) == "0,1");

// a group that calls itself again at the same place would never end, so that
// call fails; PCRE2 gives up with an error
CHECK(look_for(U"^(a|(?1)b)$", "ab") == "0,2 0,2");
CHECK(look_for(U"((?1)a|b)", "ba") == "0,2 0,2");
CHECK(look_for(U"^((?1)a|b)$", "baa") == "");

// neither long subjects nor deep nesting are a problem
CHECK_RUNNING(
    look_for(U"(?:a|b)*b", std::string(1000000, 'b'), to_end, false).size > 0);
CHECK_RUNNING(look_for(U"^(\\((?1)*\\))$",
                       std::string(20000, '(') + std::string(20000, ')'))
                  .size > 0);
