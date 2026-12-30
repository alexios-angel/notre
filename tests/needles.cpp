#include "check.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <notre/finder.hpp>
#include <notre/reader.hpp>
#include <string_view>
#include <vector>

// What a search looks for before it tries a pattern, and how it finds that. A
// bad choice only makes a search slow, so no other test would notice.

using namespace notre::detail;

/// Needles as text: the rarest characters of each one and their places. Before
/// them comes how many characters a match can have there, and behind a + how
/// many the loop has that is right before the needles.
struct needle_text {
  char text[200]{};
  std::size_t size{0};

  constexpr void put(char c) { text[size++] = c; }

  constexpr void put_number(int n) {
    if (n >= 10) {
      put_number(n / 10);
    }
    put(static_cast<char>('0' + n % 10));
  }

  constexpr void add(const byte_range &one, int offset) {
    if (one.bits != 0) {
      put('~'); // in both cases
    }
    put(static_cast<char>(one.low));
    if (one.high != one.low) {
      put('-');
      put(static_cast<char>(one.high));
    }
    put_number(offset);
  }

  constexpr void add(const length &before) {
    put_number(before.least);
    put(',');
    if (before.most != none) {
      put_number(before.most);
    }
  }

  friend constexpr bool operator==(const needle_text &one,
                                   std::string_view other) {
    return check::is_same_text({one.text, one.size}, other);
  }
};

template <std::size_t N>
constexpr needle_text needles_of(const char32_t (&what)[N],
                                 bool in_utf8 = false, unsigned char mode = 0) {
  const auto pattern = read<static_cast<int>(N) - 1>(what);
  const program code = pattern.view();
  part_plan plans[4 * N + 8]{};
  planner{code, plans, mode, false}.make();
  const needle_plan needles =
      needle_chooser{code, plans, mode, in_utf8}.choose();
  needle_text all;
  const int loop = needles.front.loop;
  if (needles.front.size.most != 0 || loop != none) {
    all.add(needles.front.size);
    if (loop != none) {
      all.put('+');
      all.add(plans[loop].size);
    }
    all.put(':');
  }
  for (int i = 0; i < needles.count; ++i) {
    if (i > 0) {
      all.put('|');
    }
    for (int k = 0; k < needles.size; ++k) {
      all.add(needles.tests[i][k], needles.offsets[k]);
    }
  }
  return all;
}

CHECK(frequency_of(U' ') > frequency_of(U'e'));
CHECK(frequency_of(U'e') > frequency_of(U'w'));
CHECK(frequency_of(U'w') > frequency_of(U'#'));
CHECK(frequency_of(U'\n') > frequency_of(U'#'));
CHECK(frequency_of(U'#') > frequency_of(U'\x01'));
CHECK(frequencies().of({case_bit, 'a', 'b'}) ==
      frequency_of(U'a') + frequency_of(U'b') + frequency_of(U'A') +
          frequency_of(U'B'));

// The rarest characters. One of them is enough when texts seldom have it.
CHECK(needles_of(U"Twain") == "T0w1");
CHECK(needles_of(U"[a-z]shing") == "g5s1");
CHECK(needles_of(U"[a-q][^u-z]{13}x") == "x14");
CHECK(needles_of(U"[0-9]+") == "0-90");
CHECK(needles_of(U"(?i)Zebra") == "~z0~b2");
CHECK(needles_of(U"\\bq(?=x)[ab]") == "q0");

// What the tests of these needles have to do: the simpler, the faster.
template <std::size_t N>
constexpr test_kind kind_for(const char32_t (&what)[N]) {
  const auto pattern = read<static_cast<int>(N) - 1>(what);
  const program code = pattern.view();
  part_plan plans[4 * N + 8]{};
  planner{code, plans, 0, false}.make();
  return kind_of(needle_chooser{code, plans, 0, false}.choose());
}

CHECK(kind_for(U"Twain") == test_kind::byte);
CHECK(kind_for(U"(?i)Zebra") == test_kind::letter);
CHECK(kind_for(U"[0-9]+") == test_kind::range);
CHECK(kind_for(U"(?i)[v-x]") == test_kind::letters);

// The letters of a word come together more often than by chance.
CHECK(needles_of(U"the") == "h1t0e2");

// A range that most characters are in still keeps some places out.
CHECK(needles_of(U"e [a-z]") == "e0 1a-z2");

// Short words are in many longer ones, unless there is something around them.
CHECK(needles_of(U"(?: it| he|she) ") == "i1t2 0 3|h1e2 0 3|h1e2s0 3");

// Each way through the pattern has a needle, and all have their characters at
// the same places.
CHECK(needles_of(U"Huck[a-z]+|Saw") == "H0c2|S0w2");
CHECK(needles_of(U"(?:ab|cd)(?:x|y|z)") == "x-z2b1|x-z2d1");
CHECK(needles_of(U"(?:j|k(?:q|x))+") == "j0|k0");
CHECK(needles_of(U"j{2}(?:q|)") == "j0|j0");
CHECK(needles_of(U"jj|k(?:qq|xx)") == "j1|q1|j1|x1");

// They can come behind something that has no fixed length.
CHECK(needles_of(U"[a-z]+ing") == "0,0+1,:g2i0");
CHECK(needles_of(U".{0,2}(Tom|Finn)") == "0,2:T0m2|F0n2");
CHECK(needles_of(U"\\s[a-z]{0,12}j") == "1,1+0,12:j0");
CHECK(needles_of(U"\\w+@\\w+") == "0,0+1,:@0");
CHECK(needles_of(U"(?i)\\w+@@") == "0,0+1,:@0@1");

// In UTF-8, what comes behind a character of a set has its place only if that
// is ASCII.
CHECK(needles_of(U"Twain", true) == "T0w1");
CHECK(needles_of(U"[a-z]+ing", true) == "0,0+1,:g2i0");
CHECK(needles_of(U"w.jj", true) == "w0");
CHECK(needles_of(U"w[a\xA0]jj", true) == "w0");
CHECK(needles_of(U"w[a\xE4]jj", true) == "w0");
CHECK(needles_of(U"w[a\u0100]jj", true) == "w0");
CHECK(needles_of(U"Tom.river|river.Tom", true) == "m2T0|v2r0");
CHECK(needles_of(U"j[^a]*|(?:q.)+", true) == "j0|q0");
CHECK(needles_of(U".j", true) == "");
CHECK(needles_of(U"-*[^-]*j", true) == "");
CHECK(needles_of(U"w\xE4").text[1] == '1');

// A letter beyond ASCII has two to four units there. The first one says little,
// as all letters of an alphabet have it.
CHECK(needles_of(U"w\xE4jj", true) == "j3");
CHECK(needles_of(U"\u043F\u0440\u0438", true) == "\xBF"
                                                 "1\x80"
                                                 "3\xB8"
                                                 "5");
CHECK(needles_of(U"\u20AC", true) == "\x82"
                                     "1\xAC"
                                     "2");
CHECK(needles_of(U"\U0001F600w", true) == "w4\x9F"
                                          "1");
CHECK(needles_of(U"\xE4y|xy", true) == "\xA4"
                                       "1\xC3"
                                       "0|y1x0");

// Its other case may need no more than a test for both, or a longer row of
// units. And U+FFFD stands for all kinds of wrong units.
constexpr unsigned char any_case = folds | all_cases;
CHECK(needles_of(U"\u0440\u0438", true, any_case) == "~\xA0"
                                                     "1~\xB8"
                                                     "3");
CHECK(needles_of(U"\u0440", true, any_case) == "~\xA0"
                                               "1\xD0-\xD1"
                                               "0");
CHECK(needles_of(U"w\u00DFj", true) == "j3");
CHECK(needles_of(U"w\u00DFj", true, any_case) == "~w0");
CHECK(needles_of(U"w\uFFFDj", true) == "w0");

// The ranges of a set say with which units its letters begin. Classes and other
// cases can have letters of any alphabet, and nobody looks at all of them.
CHECK(needles_of(U"[\u0430-\u044F]x", true) == "\xD0-\xD1"
                                               "0");
CHECK(needles_of(U"e[\u00E9\u20AC]+", true) == "~\xE2-\xE3"
                                               "1e0");
CHECK(needles_of(U"[\u00E9\uFFFC\uFFFE]", true) == "~\xE3-\xEF"
                                                   "0");
CHECK(needles_of(U"[\u00E9\uFFFD]", true) == "\x80-\xFF"
                                             "0");
CHECK(needles_of(U"[^\\x00-\\x7F]", true) == "\x80-\xFF"
                                             "0");
CHECK(needles_of(U"[[:^ascii:]]", true) == "\x80-\xFF"
                                           "0");
CHECK(needles_of(U"[\u0430]", true, any_case) == "\x80-\xFF"
                                                 "0");
CHECK(needles_of(
          U"\u0430|\u0431|\u0432|\u0433|\u0434|\u0435|\u0436|\u0437|\u0438",
          true) == "\x80-\xFF"
                   "0");
CHECK(needles_of(U"[a\u0430]x", true) == "");

// Only a loop that can be long, and is right before them, is something special.
CHECK(needles_of(U"\\w{3,}[+-]?@") == "3,:@0");
CHECK(needles_of(U"-?\\w{2,11}@") == "0,1+2,11:@0");
CHECK(needles_of(U"-?\\w{2,10}@") == "2,11:@0");
CHECK(needles_of(U"(?:ab)*e\\d+@@") == "1,+1,:@0@1");

// The machine's patterns have some, too. A call is like its group, if that is
// known already, and a test with one branch may take nothing.
CHECK(needles_of(U"Tom\\K \\w+") == "T0m2");
CHECK(needles_of(U"\\((?:[^()]++|(?R))*\\)") == "(0");
CHECK(needles_of(U"(?(DEFINE)(q[ab]))(?1)c") == "q0");
CHECK(needles_of(U"(?1)x(ab)") == "0,:x0");
CHECK(needles_of(U"(a)?(?(1)b)q") == "0,2:q0");
CHECK(needles_of(U"(a)?(?(1)b|cc)q") == "1,3:q0");

// Nothing is rare, or a match can be anywhere.
CHECK(needles_of(U"\\w+") == "");
CHECK(needles_of(U"q*") == "");
CHECK(needles_of(U"[^a]q?") == "");
CHECK(needles_of(U"a|b|c|d|e|f|g|h|i|j") == "");

// Finding needles

constexpr unsigned next(unsigned &seed) {
  seed = seed * 1103515245U + 12345U;
  return seed >> 16;
}

/// Needles that a few letters are likely to have. The bytes of a letter in both
/// cases have the bit in which these differ.
constexpr needle_plan some_needles(int count, int size, test_kind kind,
                                   unsigned &seed) {
  needle_plan all{};
  all.count = count;
  all.size = size;
  for (int i = 0; i < count * size; ++i) {
    const auto low = static_cast<unsigned char>('a' + next(seed) % 4);
    const bool has_ranges =
        kind == test_kind::range || kind == test_kind::letters;
    const bool has_letters =
        kind == test_kind::letter || kind == test_kind::letters;
    all.tests[i / size][i % size] = {
        has_letters ? case_bit : static_cast<unsigned char>(0), low,
        static_cast<unsigned char>(low + (has_ranges ? i % 3 : 0))};
  }
  for (int k = 0; k < size; ++k) {
    all.offsets[k] = static_cast<unsigned char>(next(seed) % 16);
  }
  return all;
}

/// Whether one of the needles is at a place, and ends before the text does.
bool is_needle(const std::vector<unsigned char> &text, std::size_t at,
               const needle_plan &needles) {
  bool found = false;
  for (int i = 0; i < needles.count; ++i) {
    bool fits = true;
    for (int k = 0; k < needles.size; ++k) {
      const std::size_t place = at + needles.offsets[k];
      fits =
          fits && place < text.size() && needles.tests[i][k].has(text[place]);
    }
    found = found || fits;
  }
  return found;
}

/// Where the first needle is, when each place is looked at.
std::size_t find_slowly(const std::vector<unsigned char> &text,
                        const needle_plan &needles) {
  std::size_t at = 0;
  while (at < text.size() && !is_needle(text, at, needles)) {
    ++at;
  }
  return at;
}

template <int Count, int Size, test_kind Kind>
bool is_found_at(std::size_t place, const std::vector<unsigned char> &text,
                 std::size_t size, const needle_plan &needles) {
  const unsigned char *begin = text.data();
  return find_needle<widest_block>(begin, begin + size,
                                   needle_set<Count, Size, Kind>(needles)) ==
         begin + place;
}

/// Looks for needles in texts with letters behind the end, which it may not
/// find, and with none, so that a sanitizer sees whether it reads them.
template <int Count, int Size, test_kind Kind> bool finds_needles() {
  bool all = true;
  unsigned seed = Count * 100 + Size * 10 + static_cast<unsigned>(Kind);
  for (int i = 0; i < 3000 && all; ++i) {
    const needle_plan needles = some_needles(Count, Size, Kind, seed);
    std::vector<unsigned char> text(232);
    for (unsigned char &c : text) {
      c = static_cast<unsigned char>("abcdefABC-"[next(seed) % 10]);
    }
    const std::size_t size = next(seed) % 180;
    const std::vector<unsigned char> alone(
        text.begin(), text.begin() + static_cast<std::ptrdiff_t>(size));
    const std::size_t place = find_slowly(alone, needles);
    all = is_found_at<Count, Size, Kind>(place, text, size, needles) &&
          is_found_at<Count, Size, Kind>(place, alone, size, needles);
  }
  return all;
}

TEST(Needles, FindsTheFirst) {
  EXPECT_TRUE((finds_needles<1, 1, test_kind::byte>()));
  EXPECT_TRUE((finds_needles<1, 2, test_kind::byte>()));
  EXPECT_TRUE((finds_needles<4, 3, test_kind::byte>()));
  EXPECT_TRUE((finds_needles<1, 2, test_kind::letter>()));
  EXPECT_TRUE((finds_needles<3, 2, test_kind::letter>()));
  EXPECT_TRUE((finds_needles<1, 3, test_kind::range>()));
  EXPECT_TRUE((finds_needles<8, 3, test_kind::range>()));
  EXPECT_TRUE((finds_needles<1, 3, test_kind::letters>()));
  EXPECT_TRUE((finds_needles<8, 3, test_kind::letters>()));
}

/// A step over the last places has zeros for the bytes behind them.
TEST(Needles, FindsNoZerosBehindTheEnd) {
  needle_plan zeros{};
  zeros.count = 1;
  zeros.size = 2;
  zeros.offsets[1] = 3;
  const std::vector<unsigned char> text(20, 'a');
  EXPECT_TRUE((is_found_at<1, 2, test_kind::byte>(text.size(), text,
                                                  text.size(), zeros)));
}

// Going back over a loop

/// A block of letters that a test may find right or not.
std::vector<unsigned char> some_letters(unsigned &seed) {
  std::vector<unsigned char> text(16);
  for (unsigned char &c : text) {
    c = static_cast<unsigned char>("abcxaBCaacb"[next(seed) % 11]);
  }
  return text;
}

/// Whether the bytes before a place that a test finds right are counted as if
/// one looked at each. In a block of one byte nothing is counted.
template <typename Test> bool counts_before() {
  bool all = true;
  if constexpr (widest_block > 1) {
    unsigned seed = 1;
    for (int i = 0; i < 1000 && all; ++i) {
      const std::vector<unsigned char> text = some_letters(seed);
      const auto wrong =
          std::find_if_not(text.rbegin(), text.rend(), Test::has);
      all = count_before<Test>(text.data() + 16) == wrong - text.rbegin();
    }
  }
  return all;
}

/// The bit of a letter in the second word of a set.
constexpr std::uint64_t bit(char letter) {
  return std::uint64_t{1} << (letter - '@');
}

using one_range = byte_test<0, bit('a') | bit('b') | bit('c'), 0, 0>;
using two_ranges = byte_test<0, bit('a') | bit('c'), 0, 0>;
using three_ranges = byte_test<0, bit('a') | bit('c') | bit('x'), 0, 0>;
using both_cases = byte_test<
    0, bit('a') | bit('A') | bit('b') | bit('B') | bit('c') | bit('C'), 0, 0>;
TEST(Needles, CountsBackOverALoop) {
  EXPECT_TRUE(counts_before<one_range>());
  EXPECT_TRUE(counts_before<two_ranges>());
  EXPECT_TRUE(counts_before<three_ranges>());
  EXPECT_TRUE(counts_before<both_cases>());
}
