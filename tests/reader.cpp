#include "check.hpp"
#include <notre.hpp>
#include <string_view>

// How the text of a pattern is read: where a mistake is, and the syntax that
// PCRE2 has and CTRE doesn't.

using namespace std::string_view_literals;

template <size_t N> constexpr int mistake_in(const char32_t (&pattern)[N]) {
  return notre::detail::read<static_cast<int>(N) - 1>(pattern).problem;
}

CHECK(mistake_in(U"") == notre::detail::none);
CHECK(mistake_in(U"(a|b)*c") == notre::detail::none);

// letters are one part, as long as nothing repeats the last one
template <size_t N> constexpr int parts_of(const char32_t (&pattern)[N]) {
  return notre::detail::read<static_cast<int>(N) - 1>(pattern).count.nodes;
}

CHECK(parts_of(U"abcdef") == parts_of(U"a"));
CHECK(parts_of(U"abcde+") == parts_of(U"ab+"));
CHECK(parts_of(U"ab(cde)fgh") == parts_of(U"a(b)c"));
MATCHES("abcd1_e", "abcd1_e"sv);
MATCHES("abc+d", "abcd"sv);
DIFFERS("abc+", "abcabc"sv);
MATCHES("a(?:bc)+d", "abcbcd"sv);

// the place of a mistake is where its character is, or the end of the text
CHECK(mistake_in(U"a)") == 1);
CHECK(mistake_in(U"a(b") == 3);
CHECK(mistake_in(U"a\\") == 2);
CHECK(mistake_in(U"a\\i") == 2);
CHECK(mistake_in(U"*a") == 0);
CHECK(mistake_in(U"a|+") == 2);
CHECK(mistake_in(U"a**") == 2);
CHECK(mistake_in(U"a{3,2}") == 5);
CHECK(mistake_in(U"(?<1a>x)") == 3);
CHECK(mistake_in(U"(?<a") == 4);
CHECK(mistake_in(U"(?y)") == 2);
CHECK(mistake_in(U"(?#x") == 4);
CHECK(mistake_in(U"(?=a\\K)") == 5);

// comments, which can come before a quantifier, but are no condition
CHECK(mistake_in(U"a(?#+)(?#)+(?#?)(?#)?(?#[)b") == notre::detail::none);
CHECK(mistake_in(U"(?(?#a)b)") == 7);
MATCHES("ab(?#1)(?#2)\\E+(?#3)?c", "abbc"sv);

// numbers of characters
CHECK(mistake_in(U"\\x") == 2);
CHECK(mistake_in(U"\\xg") == 2);
CHECK(mistake_in(U"\\x{}") == 3);
CHECK(mistake_in(U"\\x{41") == 5);
CHECK(mistake_in(U"\\u004") == 5);
CHECK(mistake_in(U"\\o{9}") == 3);

// sets
CHECK(mistake_in(U"[a") == 2);
CHECK(mistake_in(U"[]") == 1);
CHECK(mistake_in(U"[a-") == 3);
CHECK(mistake_in(U"[[:nope:]]") == 3);
CHECK(mistake_in(U"[[.a.]]") == 2);
CHECK(mistake_in(U"[a-\\d]") == 5);
CHECK(mistake_in(U"[\\w-a]") == 5);
CHECK(mistake_in(U"[\\p]") == 3);
CHECK(mistake_in(U"\\p{}") == 4);

// groups that don't exist, which are named before the end of the pattern
CHECK(mistake_in(U"a(?1)") == 1);
CHECK(mistake_in(U"a(?+1)(b)") == notre::detail::none);
CHECK(mistake_in(U"(a)\\2") == 3);
CHECK(mistake_in(U"(a)\\g{-2}") == 3);
CHECK(mistake_in(U"(?<a>x)\\k<b>") == 7);
CHECK(mistake_in(U"(?<a>x)(?&ab)") == 7);
CHECK(mistake_in(U"(?(1)a)") == 0);
CHECK(mistake_in(U"(?(1)(a))") == notre::detail::none);
CHECK(mistake_in(U"(a)(?(1)b|c|d)") == 11);
CHECK(mistake_in(U"(?(DEFINE)a|b)") == 11);
CHECK(mistake_in(U"(?Rx)") == 3);
CHECK(mistake_in(U"(?+0)") == 0);
CHECK(mistake_in(U"(?-1)") == 0);
CHECK(mistake_in(U"(a)(?-2)") == 3);
CHECK(mistake_in(U"(a)\\g<-2>") == 3);
CHECK(mistake_in(U"\\g<R>") == 0);
CHECK(mistake_in(U"a\\g{0}") == 1);
CHECK(mistake_in(U"(?(0)a)") == 0);
CHECK(mistake_in(U"(?(R3)a|b)") == 0);
CHECK(mistake_in(U"(?(Rx)a|b)") == 0);
CHECK(mistake_in(U"(?(R1x)(a))") == 0);
CHECK(mistake_in(U"(?(<R>)a|b)") == 0);
CHECK(mistake_in(U"(?(R&x)a|b)") == 0);
CHECK(mistake_in(U"(?(R&)a|b)") == 5);
CHECK(mistake_in(U"(?(R-1)a|b)(c)") == 4);

// groups that share a number can't have two names, nor one name two numbers
CHECK(mistake_in(U"(?|(?<a>x)|(?<a>y)|(z))") == notre::detail::none);
CHECK(mistake_in(U"(?|(?<a>x)|(?<b>y))") == 14);
CHECK(mistake_in(U"(?|(x)(?<b>z)|(?<b>y))") == 17);
CHECK(mistake_in(U"(?|(a)|b\\g{-1})") == 8);
CHECK(mistake_in(U"(?|a") == 4);

// what CTRE takes although it is wrong
CHECK(mistake_in(U"[a-Z]+") == 3);
CHECK(mistake_in(U"[^]") == 2);
CHECK(mistake_in(U"[a\\N]") == 3);
CHECK(mistake_in(U"[\\N{2}]") == 2);
CHECK(mistake_in(U"[:digit:]") == 0);
CHECK(mistake_in(U"a[.b.]") == 1);
CHECK(mistake_in(U"[=a=]+") == 0);
CHECK(mistake_in(U"a{1,0}") == 5);
CHECK(mistake_in(U"\\x{110000}") == 8);
CHECK(mistake_in(U"\\N{LATIN SMALL LETTER A}") == 3);
CHECK(mistake_in(U"\\N{U+ 41}") == 5);
CHECK(mistake_in(U"(?<a>x)(?<b>y)|(?<a>z)") == 18);

// a place can't be repeated, except in a group
CHECK(mistake_in(U"^*") == 1);
CHECK(mistake_in(U"(?m)^+$") == 5);
CHECK(mistake_in(U"$?") == 1);
CHECK(mistake_in(U"(?m)a$*") == 6);
CHECK(mistake_in(U"\\A*") == 2);
CHECK(mistake_in(U"\\G?") == 2);
CHECK(mistake_in(U"\\z{2}") == 2);
CHECK(mistake_in(U"\\Z*?") == 2);
CHECK(mistake_in(U"a\\b?") == 3);
CHECK(mistake_in(U"a\\B+") == 3);
CHECK(mistake_in(U"a\\K*") == 3);
CHECK(mistake_in(U"a(?C1)*") == 6);
CHECK(mistake_in(U"(?:a)\\b+") == 7);
CHECK(mistake_in(U"(?:^)*(\\b)?(?:a|$)+(?=b)*()*a*") == notre::detail::none);

// A name isn't compared with all others: the compiler would give up long
// before the last of these.
template <int Count> constexpr int mistake_in_names(int last) {
  char32_t text[Count * 10]{};
  for (int i = 0; i < Count; ++i) {
    const int number = i + 1 < Count ? 1000 + i : last;
    const auto digit = [number](int unit) {
      return static_cast<char32_t>('0' + number / unit % 10);
    };
    const char32_t group[]{U'(',       U'?',      U'<',     U'n', digit(1000),
                           digit(100), digit(10), digit(1), U'>', U')'};
    for (int k = 0; k < 10; ++k) {
      text[i * 10 + k] = group[k];
    }
  }
  return notre::detail::read<Count * 10>(text, Count * 10).problem;
}

// Only while compiling: a stack of 1 MB, as in Windows, has no room for this.
static_assert(mistake_in_names<1000>(2000) == notre::detail::none);
static_assert(mistake_in_names<1000>(1500) == 999 * 10 + 3);

// a and F want the same place in the list of names for a text of this size
CHECK(mistake_in(U"(?<a>x)(?<F>y)\\k<F>") == notre::detail::none);
CHECK(mistake_in(U"(?<a>x)(?<F>y)\\k<b>") == 14);
MATCHES("(?<a>x)(?<F>y)\\k<F>", "xyy"sv);

/// Whether find_room() is right about a pattern that repeats something, so that
/// a single part that it doesn't count is one too many.
template <size_t N> constexpr bool has_room_for(const char32_t (&piece)[N]) {
  constexpr int size = 20 * (static_cast<int>(N) - 1);
  char32_t text[size + 1]{};
  for (int i = 0; i < size; ++i) {
    text[i] = piece[static_cast<size_t>(i) % (N - 1)];
  }
  const auto made = notre::detail::read<size>(text);
  const auto most = notre::detail::find_room(text, size);
  return made.problem == notre::detail::none &&
         made.count.nodes <= most.parts && made.count.groups < most.groups &&
         made.count.items <= most.items;
}

CHECK(has_room_for(U"a|") && has_room_for(U"(a|b)") && has_room_for(U"(|)"));
CHECK(has_room_for(U"(?<=a|b|c|d|e|f)") && has_room_for(U"(?(1)a|b)()"));
CHECK(has_room_for(U"ab*") && has_room_for(U"ab+") && has_room_for(U"ab?."));
CHECK(has_room_for(U"ab{2}") && has_room_for(U"(?:ab)++"));
CHECK(has_room_for(U"[a]b") && has_room_for(U".a") && has_room_for(U"\\da"));
CHECK(has_room_for(U"$a") && has_room_for(U"^a") && has_room_for(U"\\Ra"));
CHECK(has_room_for(U"(?cccccccccc)") && has_room_for(U"(?ims-ims)"));
CHECK(has_room_for(U"(?^cccccccccc)") && has_room_for(U"(?^ims:a|b)"));

/// Reads a pattern with no more room than it needs. In a constant, a compiler
/// refuses to write behind the end of an array.
template <const auto &Text> constexpr int mistake_with_room() {
  constexpr int size = static_cast<int>(std::size(Text)) - 1;
  constexpr auto most = notre::detail::find_room(Text, size);
  return notre::detail::read<size, most.parts, most.groups, most.items>(Text)
      .problem;
}

#define TEN_TIMES(TEXT) TEXT TEXT TEXT TEXT TEXT TEXT TEXT TEXT TEXT TEXT
static constexpr char32_t many_references[] =
    U"(a)" TEN_TIMES(TEN_TIMES(U"\\1(?1)"));
static constexpr char32_t many_open_groups[] =
    TEN_TIMES(TEN_TIMES(U"(?>")) U"\\R" TEN_TIMES(TEN_TIMES(U")"));
static constexpr char32_t many_sets[] = TEN_TIMES(U"\\d\\Dx\\R");
static constexpr char32_t many_items[] = TEN_TIMES(U"[abc^[]");
CHECK(mistake_with_room<many_references>() == notre::detail::none);
CHECK(mistake_with_room<many_sets>() == notre::detail::none);
CHECK(mistake_with_room<many_items>() == notre::detail::none);
CHECK(mistake_with_room<many_open_groups>() == notre::detail::none);

// what looks like these mistakes, but is right
CHECK(mistake_in(U"[a-a][^]a][:x][[:x][a:]") == notre::detail::none);
CHECK(mistake_in(U"a{0,0}b{1,1}\\x{10FFFF}") == notre::detail::none);
CHECK(mistake_in(U"(?<a>x)(?<ab>y)(?<b>z)") == notre::detail::none);

// characters by their number
MATCHES("\\x4\\x41", "\x04"
                     "A"sv);
MATCHES("\\x{41}\\x{ 42 }\\u{43}\\u0044", "ABCD"sv);
MATCHES("\\o{101}\\101\\0\\012", "AA\0\n"sv);
MATCHES("\\11\\e\\a", "\t\x1B\a"sv);
MATCHES("\\cA\\ca\\c5\\c?", "\x01\x01u\x7F"sv);
MATCHES("\\N{U+41}\\N{ U+42 }+", "ABB"sv);
MATCHES("[\\N{U+41}-\\N{ U+43 }_]+", "ABC_"sv);
DIFFERS("[\\N{U+41}]", "N"sv);
MATCHES("\\N\\N{2}\\N{ 1, }", "abcd"sv);
DIFFERS("\\N", "\n"sv);

// a brace that begins no quantifier is a character
MATCHES("a{,2}", "aa"sv);
DIFFERS("a{,2}", "aaa"sv);
MATCHES("a{ 1 , 2 }", "aa"sv);
MATCHES("a{x}{,}{", "a{x}{,}{"sv);
MATCHES("a}", "a}"sv);

// brackets and hyphens that need no backslash
MATCHES("[]a]+", "]a"sv);
MATCHES("[^]a]+", "bc"sv);
DIFFERS("[^]a]", "]"sv);
MATCHES("[a-]+", "a-"sv);
MATCHES("[\\w-]+", "a-b"sv);
MATCHES("[\\d-]+", "1-2"sv);
MATCHES("[[:b]+", "[:b"sv);
MATCHES("[\\b]", "\b"sv);

// \B is at every place that is not the begin or the end of a word
MATCHES("a\\Bb", "ab"sv);
DIFFERS("a\\B", "a"sv);
MATCHES(" \\B ", "  "sv);
MATCHES("\\B", ""sv);

// Comments and a \E without a \Q stand for nothing, also between a part, its
// quantifier and what comes behind that.
MATCHES("a(?#comment)+b", "aab"sv);
MATCHES("a\\E{2}\\E(?#x)\\E(?#y)", "aa"sv);
DIFFERS("a+(?#x)+a", "aaa"sv);
DIFFERS("a+\\E+a", "aaa"sv);
CHECK(mistake_in(U"a*(?#x)?b+\\E\\E?(?#)") == notre::detail::none);
CHECK(mistake_in(U"\\E*a") == 2);
CHECK(mistake_in(U"(?#x)+a") == 5);
MATCHES("a{\\E2}", "a{2}"sv);
MATCHES("[\\E^a]", "b"sv);
DIFFERS("[^\\Ea]", "a"sv);
MATCHES("[a\\E-\\Ec]", "b"sv);
MATCHES("[a\\E-\\E]+", "a-"sv);
MATCHES("[\\E]a\\E]+", "]a"sv);
DIFFERS("[^\\E]a]", "]"sv);

// between \Q and \E every character only stands for itself
MATCHES("\\Qa.b*(c)?\\E", "a.b*(c)?"sv);
MATCHES("\\Q\\d\\\\E", "\\d\\"sv);
MATCHES("\\Qab\\E+", "abb"sv);
MATCHES("x\\Q$1", "x$1"sv);
MATCHES("a\\Q\\E{2}\\Q\\E", "aa"sv);
DIFFERS("a+\\Q\\E+a", "aaa"sv);
MATCHES("a+\\Q+\\Ea", "aa+a"sv);
MATCHES("\\Q(?#\\E(?#\\Q)x", "(?#x"sv);
CHECK(mistake_in(U"a\\Q") == notre::detail::none);
CHECK(mistake_in(U"\\Q\\E*") == 4);
MATCHES("[\\Qa-c]\\E]+", "-ca]"sv);
DIFFERS("[\\Qa-c]\\E]", "b"sv);
MATCHES("[\\Q^\\E]+", "^"sv);
DIFFERS("[^\\Q^\\E]", "^"sv);
DIFFERS("[\\Q\\E^\\Q\\Ea]", "a"sv);
MATCHES("[\\Q[:digit:]\\w\\E]+", "[:tigd]\\w"sv);
MATCHES("[\\Qab\\E-\\Qdx\\E]+", "abcdx"sv);
MATCHES("[a\\Q-\\Ec]+", "a-c"sv);
DIFFERS("[a\\Q-\\Ec]", "b"sv);
MATCHES("[a-\\Q\\E]+", "a-"sv);
CHECK(mistake_in(U"[\\Qa]") == 5);
CHECK(mistake_in(U"[\\Qb\\E-a]") == 7);

// \R is a line end of any kind, and \r\n is a single one
MATCHES("\\R", "\r\n"sv);
DIFFERS("\\R", "\n\r"sv);
DIFFERS("\\R\\n", "\r\n"sv);
MATCHES("\\R\\R", "\n\r"sv);
MATCHES("\\R{5}", "\r\n\v\f\r\x85"sv);
DIFFERS("\\R", "\t"sv);
MATCHES("a\\R?b\\R*+", "ab\n\r\n"sv);
MATCHES("(\\R)\\1", "\r\n\r\n"sv);
MATCHES(U"\\R+", U"\u2028\u2029\u0085"sv);
CHECK(mistake_in(U"[\\R]") == 2);
CHECK(mistake_in(U"\\R\\R\\R\\R\\R\\R\\R\\R\\R\\R") == notre::detail::none);
CHECK(mistake_in(U"(?<=\\R|\\R|\\R|\\R|\\R|\\R|\\R|\\R)") ==
      notre::detail::none);

// only a group or a look can be a condition, and no other condition
CHECK(mistake_in(U"(?(?=a)b|c)(?(?<!a)b)(?(?!a)|c)") == notre::detail::none);
CHECK(mistake_in(U"(?(?:a)b|c)") == 5);
CHECK(mistake_in(U"(?(?i)b|c)") == 6);
CHECK(mistake_in(U"(?(?(1)b|c)d|e)") == 7);
CHECK(mistake_in(U"(?(?(?=a)b|c)d|e)") == 7);
CHECK(mistake_in(U"(?(?=(?(?=a)b|c))d|e)") == notre::detail::none);

// options
CHECK(mistake_in(U"(?)(?-)(?^)(?-i)(?^s)(?aDi)(?a-ir)(?JU-n)a") ==
      notre::detail::none);
CHECK(mistake_in(U"(?i-m-s)") == 5);
CHECK(mistake_in(U"(?^-i)") == 3);
CHECK(mistake_in(U"(?i^)") == 3);
CHECK(mistake_in(U"(?aX)") == 3);
CHECK(mistake_in(U"(?-c)") == 3);
CHECK(mistake_in(U"(?i") == 3);
CHECK(mistake_in(U"a(?-i)*") == 6);
CHECK(mistake_in(U"a(?U)+") == 5);
MATCHES("(?i)a(?-i)b", "Ab"sv);
DIFFERS("(?i)a(?-i)b", "AB"sv);
MATCHES("(?-s)a.(?s).", "ab\n"sv);
DIFFERS("(?-s)a.(?s).", "a\n\n"sv);
MATCHES("(?n)(a)(?<b>b)\\1", "abb"sv);
MATCHES("(?U)(?>(a+))a++b\\1", "aaba"sv);
MATCHES("(?U)(?^)(?>(a+))a++b\\1", "aaba"sv);
MATCHES("(?im)a", "A"sv);

// options for a group only
CHECK(mistake_in(U"(?i:a)(?im-s:a)(?-i:a)(?-:a)(?^:a)(?^s:a)(?aD:a)(?i:)*") ==
      notre::detail::none);
CHECK(mistake_in(U"(?i|a)") == 3);
CHECK(mistake_in(U"(?|i:a)(?i|a:)") == 10);
CHECK(mistake_in(U"(?i:a") == 5);
CHECK(mistake_in(U"(?i:+)") == 4);
CHECK(mistake_in(U"(?^-i:a)") == 3);
CHECK(mistake_in(U"(?(?i:a)b|c)") == 6);
MATCHES("(?i:a)b", "Ab"sv);
DIFFERS("(?i:a)b", "AB"sv);
MATCHES("(?i:a(?-i:b)c)d", "AbCd"sv);
DIFFERS("(?i:a(?-i:b)c)d", "ABCd"sv);
MATCHES("(?i)a(?^:b)c", "AbC"sv);
DIFFERS("(?i)a(?^:b)c", "ABC"sv);
MATCHES("(?i:a|b)+c", "aBAbc"sv);
MATCHES("(?-s:.)(?s-i:.)", "a\n"sv);
DIFFERS("(?-s:.)(?s-i:.)", "\na"sv);
MATCHES("(?n:(a))(b)\\1", "abb"sv);
MATCHES("(?U:(?>(a+)))(?>(a+))b\\1-\\2", "aaaba-aa"sv);

// (?x) lets a pattern have space and comments for its readers
MATCHES("(?x) a b\\ c # what is here [(*\n d # and here", "ab cd"sv);
MATCHES("(?x)\t\n\v\f\r a", "a"sv);
MATCHES(U"(?x)a\u0085\u200E\u200F\u2028\u2029b", U"ab"sv);
MATCHES(U"(?x)a\u00A0b", U"a\u00A0b"sv);
MATCHES("(?x)[ #]{2} \\# \\Q #\\E", " ## #"sv);
MATCHES("(?x) a {2} # twice\n ? b", "aab"sv);
DIFFERS("(?x) a + + a", "aa"sv);
MATCHES("(?x: a b ) c", "ab c"sv);
MATCHES("(?x) a (?-x) b", "a b"sv);
MATCHES("(?x) a (?^) b", "a b"sv);
MATCHES("(?x) a (?# b\n c ) d | e", "ad"sv);
CHECK(mistake_in(U"(?x) +") == 5);
CHECK(mistake_in(U"(?x) a + *") == 9);
CHECK(mistake_in(U"(?x)( ?:a)") == 6);
CHECK(mistake_in(U"(?x)(a # b)") == 11);

// Behind (?xx), blanks in sets mean nothing, either
MATCHES("(?xx) [ a - c ] [ ^ a ] [ b - ]", "b -"sv);
MATCHES("(?xx) [ ] a ] [ ^ ] a ] [\\ta]", "]b\t"sv);
MATCHES("(?xx) [a\\ b] [\\Q \\E\ta] [#\n]", "  \n"sv);
DIFFERS("(?xx)[ \t a - c ]", " "sv);
DIFFERS("(?xx)[\ta]", "\t"sv);
DIFFERS("(?xx)[ ^ \t a]", "a"sv);
MATCHES("(?xx)[ [:digit:] ][[ :digit: ] ]", "1:]"sv);
MATCHES("(?xx)(?x)[ a](?xx-x)[ a](?xx)(?-x)[ a](?xix)[ a]", "    "sv);
DIFFERS("(?x)(?xx)[ a]", " "sv);
DIFFERS("(?xxix)[ a]", " "sv);
DIFFERS("(?xx)(?-i)[ a]", " "sv);
MATCHES("(?xx:[ a])[ a](?xx)(?^)[ a]", "a  "sv);
CHECK(mistake_in(U"(?xx)[ ]") == 7);
CHECK(mistake_in(U"(?xx)[ ^ ]") == 9);
CHECK(mistake_in(U"(?xx)[a - \\d]") == 12);

MATCHES("(?<n>a)\\k{ n }\\g{ 1 }", "aaa"sv);
