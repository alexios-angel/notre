#include "check.hpp"
#include "places.hpp"
#include <gtest/gtest.h>
#include <notre/reader.hpp>
#include <notre/run_machine.hpp>
#include <string>
#include <string_view>

// What a pattern means: the machine has to find what PCRE2 finds, when `.`
// matches line ends too and `$` only the very end.

using namespace notre::detail;

using iterator = std::string_view::const_iterator;
using text = subject<iterator, iterator>;

template <size_t N>
constexpr places look_for(const char32_t (&what)[N], std::string_view in,
                          options how = options(), bool searches = true,
                          int from = 0) {
  const auto code = read<static_cast<int>(N) - 1>(what);
  group_state<iterator> found[N + 1]{};
  places all{};
  if (!run_machine<no_callouts>(code.view(),
                                text{in.begin(), in.begin() + from, in.end()},
                                how, searches, found[0], found + 1)) {
    return all;
  }
  for (int i = 0; i <= code.count.groups; ++i) {
    const group_state<iterator> &one = found[i];
    const bool is_set = one.is_set != 0;
    all.add(is_set, is_set ? one.begin - in.begin() : 0,
            is_set ? one.end - in.begin() : 0);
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
CHECK(look_for(U"(ab)\\1", {"abab", 3}) == "");

// anchors
CHECK(look_for(U"^b", "ab") == "");
CHECK(look_for(U"^", "ab") == "0,0");
CHECK(look_for(U"(?m)^b", "a\nb") == "2,3");
CHECK(look_for(U"(?m)a$", "a\nb") == "0,1");
CHECK(look_for(U"(?m)^", "\n\n") == "0,0");
CHECK(look_for(U"a$", "a\n") == "");
CHECK(look_for(U"a*$", "ab") == "2,2");
CHECK(look_for(U"a\\Z", "a\n") == "0,1");
CHECK(look_for(U"a\\Z", "a\nb") == "");
CHECK(look_for(U"(?m)\\n^", "a\n") == "");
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
CHECK(look_for(U"(?:(?!(a))b|a)(?(1)b|c)", "ac") == "0,2 -");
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

// Without a second branch a condition can also be empty, and a look behind goes
// back wherever it stands. PCRE2 10.50 forgets both in a look behind.
CHECK(look_for(U"(?<=(?(?=q)abc))x", "x") == "0,1");
CHECK(look_for(U"((?(1)abc))(?<=\\1)x", "x") == "0,1 0,0");
CHECK(look_for(U"a(?1)b|(?<=x(?(DEFINE)((?<=a))))q", "ab") == "0,2 -");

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

// a group can call itself at the place where it began, as long as that finds
// something new
CHECK(look_for(U"^(\\d+|(?1)\\+\\d+)$", "1+23+4+5+6+78") == "0,13 0,13");
CHECK(look_for(U"(\\w|(?1),\\w);", "a,b,c,d;") == "0,8 0,7");
CHECK(look_for(U"^(|(?1)b)$", "bbb") == "0,3 0,3");
CHECK(look_for(U"^((?1)??.)a", "bbbba") == "0,5 0,4");
CHECK(look_for(U"^(\\d|(?1)\\+(?1))$", "1+2+3+4") == "0,7 0,7");
CHECK(look_for(U"^(\\d|(?1)\\+\\d|(?1)-\\d)$", "1+2+3-4") == "0,7 0,7");
CHECK(look_for(U"a|(?R)b", "abbb", {0, true, false}, false) == "0,4");
CHECK(look_for(U"^(?(DEFINE)(a|(?2)b)((?1)c))(?1)$", "acbcb") == "0,5 - -");
CHECK(look_for(U"^((?=(a))?(?(2)a|b)|(?1)c)$", "acc") == "0,3 0,3 -");
CHECK(look_for(U"(?(DEFINE)(?<sum>(?&product)|(?&sum)\\+(?&product))"
               "(?<product>\\d|\\((?&sum)\\)|(?&product)\\*\\d))"
               "^(?&sum)$",
               "1*2+(3+4*5)*6+7") == "0,15 - -");

// Without that it would go on for ever.
CHECK(look_for(U"^(\\d+|(?1)\\+\\d+)$", "1+2+") == "");
CHECK(look_for(U"^(a|(?1))b", "aab") == "");
CHECK(look_for(U"^((?1)b|a)$", "ab") == "0,2 0,2");
CHECK(look_for(U"^(?:a|(?R))b", "aab") == "");
CHECK(look_for(U"^((?2)|a)((?1)|b)$", "ab") == "0,2 0,1 1,2");
CHECK(look_for(U"^((?<=(?1))x|\\w(?1)|b)$", "aab") == "0,3 0,3");
CHECK(look_for(U"(^|(?<=(?1)a))$", "aaaa") == "4,4 4,4");

// or the whole pattern does
CHECK(look_for(U"a(?R)?b", "aab") == "1,3");
CHECK(look_for(U"\\w(?0)*\\w", "abc") == "0,2");
CHECK(look_for(U"a\\g<0>?b", "aabb") == "0,4");
CHECK(look_for(U"a\\K.(?R)*", "abcabc") == "1,2");
CHECK(look_for(U"\\((?:[^()]|(?R))*\\)", "((a)") == "1,4");
CHECK(look_for(U"(?:(.)(?R)\\1|.)", "abcba") == "0,5 0,1");
CHECK(look_for(U"(a)|b(?R)c", "bbacc") == "0,5 -");
CHECK(look_for(U"x(?:a|ab)(?:(?R)c)?", "xaxabc") == "0,6");
CHECK(look_for(U"(?:a(?R)?b)(?i)", "aAbB") == "");

// a condition can ask whether a group is being called, or any
CHECK(look_for(U"(?(R)a|b(?R)?c)", "bbacc") == "1,4");
CHECK(look_for(U"(?(R)a+|(?R)b)", "aaaabcde") == "0,5");
CHECK(look_for(U"((?(R1)a+|(?1)b))", "aaaabcde") == "0,5 0,5");
CHECK(look_for(U"(a(?2))((?(R1)c|d))", "add") == "0,3 0,2 2,3");
CHECK(look_for(U"(a(?2))((?(R2)c|d))", "acd") == "0,3 0,2 2,3");
CHECK(look_for(U"(?<n>a(?(R&n)x|(?&n))b)", "aaxbb") == "0,5 0,5");
CHECK(look_for(U"(?(DEFINE)(?<x>(?(R&x)a|b)))(?&x)", "ba") == "1,2 -");
CHECK(look_for(U"(?=(?(R)a|(?R)ab))", "aab") == "1,1");

// but first it looks for a group with such a name
CHECK(look_for(U"(?<R>a)?(?(R)b|c)", "ac") == "1,2 -");
CHECK(look_for(U"(?(R1)b|c)(?<R1>a)?", "ca") == "0,2 1,2");

// the begin of the match can move
CHECK(look_for(U"a\\Kb", "ab") == "1,2");
CHECK(look_for(U"(a\\K|b)+", "aab") == "2,3 2,3");
CHECK(look_for(U"a\\K", "aa") == "1,1");
CHECK(look_for(U"(?:a\\K)*b", "aab") == "2,3");
CHECK(look_for(U"a\\Kb|ac", "ac") == "0,2");

// even beyond the end of a look that calls such a group. PCRE2 gives an error
// where the match would end before it begins.
CHECK(look_for(U"(?(DEFINE)(\\K))x(?=(?1))ab", "xab") == "1,3 -");
CHECK(look_for(U"(?(DEFINE)(a\\K))(?=(?1))ab", "ab") == "1,2 -");
CHECK(look_for(U"(?(DEFINE)(a\\K))(?!(?1))b", "ab") == "1,2 -");
CHECK(look_for(U"(ab\\K)(?=(?1)|c)", "abc") == "2,2 0,2");
CHECK(look_for(U"(ab\\K)(?=(?1)|c)", "abab") == "");
CHECK(look_for(U"(?(DEFINE)(ab\\K))(?=(?1))a", "ab") == "");

// the branches of (?|...) give their groups the same numbers
CHECK(look_for(U"(?|(a)|(b))\\1", "abb") == "1,3 1,2");
CHECK(look_for(U"(?|(a)(b)|(c))(d)", "cd") == "0,2 0,1 - 1,2");
CHECK(look_for(U"(?|(a)|(?|(b)(c)|(d)))(e)", "de") == "0,2 0,1 - 1,2");
CHECK(look_for(U"(?|a(?|(b)|(c)(d))|(e))(f)", "acdf") == "0,4 1,2 2,3 3,4");
CHECK(look_for(U"(?|(a|b)|(c|d))(?1)", "cdcb") == "2,4 2,3");
CHECK(look_for(U"(?|(a)|(b)(?-1))", "bbba") == "2,4 2,3");
CHECK(look_for(U"(?|(a)|(b)(?+1))(c)", "bcbcc") == "2,5 2,3 4,5");
CHECK(look_for(U"(?|(a)|b)(?(1)c|d)", "adbd") == "2,4 -");
CHECK(look_for(U"(?|(x)|(?<a>y))\\k<a>", "xyy") == "1,3 1,2");
CHECK(look_for(U"(?|a)*b", "aab") == "0,3");

// modes hold up to the end of their group
CHECK(look_for(U"(?i)AB", "ab") == "0,2");
CHECK(look_for(U"a(?i)B|c", "C") == "0,1");
CHECK(look_for(U"(?:(?i)a)A", "aa") == "");
CHECK(look_for(U"(?i)(?c)a|A", "a") == "0,1");
CHECK(look_for(U"(?i)[^a]", "Ab") == "1,2");
CHECK(look_for(U"(?i)[a-c]+", "xABCd") == "1,4");
CHECK(look_for(U"(?i)[[:^lower:]]", "aA1") == "2,3");
CHECK(look_for(U"(?s).(?m).", "\n\n") == "0,2");

// a - puts off what comes behind it, and a ^ everything
inline constexpr options any_case{folds, false, false};
CHECK(look_for(U"(?i)a(?-i)b", "ABAb") == "2,4");
CHECK(look_for(U"(?-i)a", "Aa", any_case) == "1,2");
CHECK(look_for(U"a(?-s).", "a\nab") == "2,4");
CHECK(look_for(U"(?m)a(?-m)$", "a\na") == "2,3");
CHECK(look_for(U"(?m)a(?i-m)a$", "aa\naA") == "3,5");
CHECK(look_for(U"(?im)(?^)^a.", "A\nab") == "");
CHECK(look_for(U"(?^)a.", "A\na\nab", any_case) == "4,6");
CHECK(look_for(U"(?^s)a.", "a\n") == "0,2");

// options for groups without numbers, and for loops that take few
CHECK(look_for(U"(?n)(a)(?<b>b)(?-n)(c)", "abc") == "0,3 1,2 2,3");
CHECK(look_for(U"(?n)(?^)(a)", "a") == "0,1 0,1");
CHECK(look_for(U"(?U)a+", "aaa") == "0,1");
CHECK(look_for(U"(?U)a+?", "aaa") == "0,3");
CHECK(look_for(U"(?U)a{2,}+", "aaa") == "0,3");
CHECK(look_for(U"(?U)(?^)a+", "aaa") == "0,1");
CHECK(look_for(U"(?:(?U)a+)a*", "aaa") == "0,3");
CHECK(look_for(U"(?:(?U)a+)a*?", "aaa") == "0,1");

// what the call asks for
inline constexpr options to_end{0, true, false};
inline constexpr options not_empty{0, false, true};
CHECK(look_for(U"a|ab", "ab", to_end, false) == "0,2");
CHECK(look_for(U"(a+?)(b|)", "aa", to_end, false) == "0,2 0,2 2,2");
CHECK(look_for(U"b", "ab", {}, false) == "");
CHECK(look_for(U"a*", "ba", not_empty) == "1,2");
CHECK(look_for(U"a*", "bb", not_empty) == "1,1");
CHECK(look_for(U"\\b|a", "a", not_empty) == "0,1");
CHECK(look_for(U"^b", "ab", {}, true, 1) == "");
CHECK(look_for(U"\\bb", "ab", {}, true, 1) == "");
CHECK(look_for(U"(?<=a)b", "ab", {}, true, 1) == "1,2");
CHECK(look_for(U"\\Gb", "ab", {}, true, 1) == "1,2");
CHECK(look_for(U"\\Gb", "ab") == "");
CHECK(look_for(U"(?<=a)\\Gb", "ab") == "");
CHECK(look_for(U"(?:\\G|,)\\d", "a,2") == "1,3");
CHECK(look_for(U"(\\Ga|b)+", "aab") == "0,1 0,1");
CHECK(look_for(U"(?!\\G)a", "aa") == "1,2");
CHECK(look_for(U"A", "a", {folds, false, false}) == "0,1");
CHECK(look_for(U"^.*$", "a\nb", {lines | dot_line, false, false}) == "0,1");

// such a call that comes before another way out would never end, so it fails;
// PCRE2 gives up with an error
CHECK(look_for(U"((?1)a|b)", "ba") == "0,2 0,2");
CHECK(look_for(U"(?R)a|b", "ba") == "0,2");
CHECK(look_for(U"(?R)", "a") == "");
CHECK(look_for(U"^((?1)a|b)$", "baaaa") == "");

TEST(Machine, LongSubjects) {
  EXPECT_GT(
      look_for(U"(?:a|b)*b", std::string(1000000, 'b'), to_end, false).size,
      0U);
  EXPECT_GT(look_for(U"^(\\((?1)*\\))$",
                     std::string(20000, '(') + std::string(20000, ')'))
                .size,
            0U);
}

// Loops inside of loops can share the same characters out in endless ways, so
// after a while it is remembered from where they fail.
#define A20 "aaaaaaaaaaaaaaaaaaaa"
CHECK(look_for(U"(a+)*b", A20 A20 A20) == "");
CHECK(look_for(U"(a|aa)+$", A20 A20 "b") == "");
CHECK(look_for(U"(a|aa)+?$", A20 A20) == "0,40 39,40");
CHECK(look_for(U"((a*)*)*b", A20 A20) == "");
CHECK(look_for(U"(\\D{1,3})+?\\Z", A20 A20 "1a") == "41,42 41,42");
CHECK(look_for(U"(?:a|b|ab){3,}c", A20 "bababab") == "");
CHECK(look_for(U"(?=((?:a+)+)b|a)(?:a+)+$", A20 A20) == "0,40 -");
CHECK(look_for(U"(?>(?:a+)+b|a)+$", A20 A20) == "0,40");
CHECK(look_for(U"a*a*a*a*a*b", A20 A20) == "");
CHECK(look_for(U"(?<=(a))(?:a+)+$|b", A20 A20 "b", {}, true, 30) == "40,41 -");
// each start alone doesn't go back often
CHECK(look_for(U"a*a*b", A20 "-" A20 "-" A20 "-" A20 "-" A20 "-" A20 "-" A20
                             "-" A20 "-" A20 "-" A20 "-" A20 "-" A20) == "");

// A loop doesn't go again where it has failed before. Otherwise the work would
// grow with the square of the length, and here that is too much for a compiler.
#define A400                                                                   \
  A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20 A20  \
      A20
CHECK(look_for(U"(a+)+b", A400) == "");
CHECK(look_for(U"(a+a+)+b", A400) == "");
CHECK(look_for(U"(a{2,}c?)+b", A400) == "");
CHECK(look_for(U"a*a*a*a*b", A400) == "");
TEST(Machine, LongLoop) {
  EXPECT_EQ(look_for(U"(a+?)+b", std::string(200000, 'a')), "");
}

// The first branch goes back so often that this has begun in the second one,
// where a loop comes to the same place twice and fails only the first time:
#define A12 "aaaaaaaaaaaa"
#define THEN(pattern) U"(?:(?:a+)+!|a{12}" pattern U")"
// a loop that stops where it has failed still goes back from there
CHECK(look_for(THEN(U"(?:..)*(\\w+)yz"), A12 "xxyzxxxx") == "0,16 12,14");
CHECK(look_for(THEN(U"(?:..)*(\\w{2,})yz"), A12 "xxyzxxxx") == "0,16 12,14");
CHECK(look_for(THEN(U"(?:..)*(\\w+?)yz"), A12 "xxyzxxxx") == "0,16 12,14");
// but with a limit it may get further from another place
CHECK(look_for(THEN(U"(?:..){0,1}?(\\w{1,3})yz"), A12 "xxxxxyz") ==
      "0,19 14,17");
CHECK(look_for(THEN(U"(?:..){0,1}?(\\w{1,3}?)yz"), A12 "xxxxxyz") ==
      "0,19 14,17");
// a limit of the loop around it leaves more rounds
CHECK(look_for(THEN(U"(?:x|xx){1,3}y"), A12 "xxxxxxy") == "0,19");
CHECK(look_for(THEN(U"(?:(?:x|y)+?z?){1,2}!"), A12 "xyzx!") == "0,17");
// there have been enough rounds
CHECK(look_for(THEN(U"(?:x+){3,}y"), A12 "xxxy") == "0,16");
// there can be another round, because this one has taken something
CHECK(look_for(THEN(U"(?:bb|b)(?=(?:b?(?:x|y)*|c)*d)b"), A12 "bbcd") == "0,14");
// a look at what comes before ends at another place
CHECK(look_for(THEN(U"y(?:a(?<=ya{0,3}))+b"), A12 "yaaab") == "0,17");
// a group or a condition has changed, or something else comes behind a call
TEST(Machine, SomethingHasChanged) {
  EXPECT_EQ(look_for(THEN(U"(x|xx)x*(?:y|w)*\\1z"), A12 "xxyxxz"),
            "0,18 12,14");
  EXPECT_EQ(look_for(THEN(U"(?:(x)|x)(?:y|w)*(?(1)a|b)"), A12 "xyb"), "0,15 -");
  EXPECT_EQ(look_for(THEN(U"(?(DEFINE)((?:x|w)*))(?:(?1)z|x(?1)y)"), A12 "xxy"),
            "0,15 -");
}
