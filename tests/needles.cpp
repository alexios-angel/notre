#include "check.hpp"
#include <cstddef>
#include <notre/finder.hpp>
#include <notre/reader.hpp>
#include <string_view>
#include <vector>

// What a search looks for before it tries a pattern, and how it finds that. A
// bad choice only makes a search slow, so no other test would notice.

using namespace notre::detail;

/// Needles as text: the rarest characters of each one and their places, and
/// before them how many characters a match can have there.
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

  constexpr void add(const needle_test &one) {
    if (one.range.bits != 0) {
      put('~'); // in both cases
    }
    put(static_cast<char>(one.range.low));
    if (one.range.high != one.range.low) {
      put('-');
      put(static_cast<char>(one.range.high));
    }
    put_number(one.offset);
  }

  constexpr void add(const length &before) {
    put_number(before.least);
    put(',');
    if (before.most != none) {
      put_number(before.most);
    }
    put(':');
  }

  friend constexpr bool operator==(const needle_text &one,
                                   std::string_view other) {
    return std::string_view(one.text, one.size) == other;
  }
};

template <std::size_t N>
constexpr needle_text needles_of(const char32_t (&what)[N]) {
  const auto pattern = read<static_cast<int>(N) - 1>(what);
  const program code = pattern.view();
  part_plan plans[4 * N + 8]{};
  planner{code, plans, 0, false}.make();
  const needle_plan needles = needle_chooser{code, plans, 0}.choose();
  needle_text all;
  if (needles.before.most != 0) {
    all.add(needles.before);
  }
  for (int i = 0; i < needles.count; ++i) {
    if (i > 0) {
      all.put('|');
    }
    for (int k = 0; k < needles.size; ++k) {
      all.add(needles.tests[i][k]);
    }
  }
  return all;
}

// The rarest characters. One of them is enough when texts seldom have it.
CHECK(needles_of(U"Twain") == "T0w1");
CHECK(needles_of(U"[a-z]shing") == "g5s1");
CHECK(needles_of(U"[a-q][^u-z]{13}x") == "x14");
CHECK(needles_of(U"[0-9]+") == "0-90");
CHECK(needles_of(U"(?i)Zebra") == "~z0~b2");
CHECK(needles_of(U"\\bq(?=x)[ab]") == "q0");

// Each way through the pattern has a needle.
CHECK(needles_of(U"Huck[a-z]+|Saw") == "H0k3|S0w2");
CHECK(needles_of(U"(?:ab|cd)(?:x|y|z)") == "b1x-z2|x-z2c0");
CHECK(needles_of(U"(?:j|k(?:q|x))+") == "j0j0|k0q-x1");
CHECK(needles_of(U"j{2}(?:q|)") == "j0|j0");

// They can come behind something that has no fixed length.
CHECK(needles_of(U"[a-z]+ing") == "1,:g2i0");
CHECK(needles_of(U".{0,2}(Tom|Finn)") == "0,2:T0m2|F0i1");
CHECK(needles_of(U"\\s[a-z]{0,12}j") == "1,13:j0");
CHECK(needles_of(U"\\w+@\\w+") == "1,:@0");
CHECK(needles_of(U"(?i)\\w+@@") == "1,:@0@1");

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

/// Needles that a few letters are likely to have.
constexpr needle_plan some_needles(int count, int size, test_kind kind,
                                   unsigned &seed) {
  needle_plan all{};
  all.count = count;
  all.size = size;
  for (int i = 0; i < count * size; ++i) {
    const auto low = static_cast<unsigned char>('a' + next(seed) % 4);
    const bool is_range = kind == test_kind::range;
    all.tests[i / size][i % size] = {
        {kind == test_kind::byte ? static_cast<unsigned char>(0) : case_bit,
         low, static_cast<unsigned char>(low + (is_range ? i % 3 : 0))},
        static_cast<unsigned char>(next(seed) % 16)};
  }
  return all;
}

/// Whether one of the needles is at a place. Behind the end of the text there
/// is nothing but NUL.
bool is_needle(const std::vector<unsigned char> &text, std::size_t at,
               const needle_plan &needles) {
  bool found = false;
  for (int i = 0; i < needles.count; ++i) {
    bool fits = true;
    for (int k = 0; k < needles.size; ++k) {
      const std::size_t place = at + needles.tests[i][k].offset;
      const unsigned char c = place < text.size() ? text[place] : 0;
      fits = fits && needles.tests[i][k].range.has(c);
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

CHECK_RUNNING(finds_needles<1, 1, test_kind::byte>());
CHECK_RUNNING(finds_needles<1, 2, test_kind::byte>());
CHECK_RUNNING(finds_needles<4, 3, test_kind::byte>());
CHECK_RUNNING(finds_needles<1, 2, test_kind::letter>());
CHECK_RUNNING(finds_needles<3, 2, test_kind::letter>());
CHECK_RUNNING(finds_needles<1, 3, test_kind::range>());
CHECK_RUNNING(finds_needles<8, 3, test_kind::range>());
