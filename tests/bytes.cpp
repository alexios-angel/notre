#include "check.hpp"
#include <gmock/gmock.h>
#include <notre/byte_test.hpp>
#include <utility>

// When a pattern runs, sets of bytes are tested with comparisons and with a
// table of kinds. That has to say the same as the set itself.

using namespace notre::detail;

/// Another set for every seed: some ranges, some whole kinds of bytes, or all
/// that isn't in those.
constexpr byte_set some_set(unsigned seed) {
  byte_set all{};
  const unsigned ranges = seed % 6;
  for (unsigned i = 0; i < ranges; ++i) {
    seed = seed * 1103515245U + 12345U;
    const char32_t low = (seed >> 16) % 256;
    const char32_t high = low + (seed >> 8) % 32;
    all.add({low, high > 255 ? 255 : high});
    if (seed % 4 == 1) {
      all.add({low | 0x20, (high > 255 ? 255 : high) | 0x20});
    }
    if (seed % 4 == 3) {
      all.add(byte_kinds[(seed >> 24) % 8][0]);
      all.add(byte_kinds[(seed >> 24) % 8][1]);
    }
  }
  return seed % 8 < 4 ? all : all_others(all);
}

/// The first byte that a test says something else about than its set, or 256.
template <unsigned Seed> unsigned find_mistake() {
  constexpr byte_set set = some_set(Seed);
  using test =
      byte_test<set.words[0], set.words[1], set.words[2], set.words[3]>;
  unsigned byte = 0;
  while (byte < 256 &&
         test::has(byte) == set.has(static_cast<unsigned char>(byte))) {
    ++byte;
  }
  return byte;
}

template <unsigned... Seeds>
void find_mistakes(std::integer_sequence<unsigned, Seeds...>) {
  const unsigned mistakes[]{find_mistake<Seeds>()...};
  EXPECT_THAT(mistakes, testing::Each(256U));
}

TEST(Bytes, AreInTheirSets) {
  find_mistakes(std::make_integer_sequence<unsigned, 200>());
}

/// Sets that patterns have often need no table with a word for each.
constexpr bool is_simple(byte_set set) {
  return simplify(set).count < 4 || simplify(all_others(set)).count < 4;
}

constexpr byte_set make(code_range one, code_range two = {1, 0},
                        code_range three = {1, 0}) {
  byte_set all{};
  all.add(one);
  all.add(two);
  all.add(three);
  return all;
}

CHECK(is_simple(make({'a', 'z'}, {'A', 'Z'}, {'0', '9'})));
CHECK(is_simple(make({'a', 'f'}, {'A', 'F'}, {'0', '9'})));
CHECK(is_simple(all_others(make({'"', '"'}, {'\\', '\\'}))));
CHECK(simplify(make({'a', 'z'}, {'A', 'Z'})).cost() == 1);
CHECK(simplify(make({'+', '+'}, {'-', '-'})).cost() == 2);
CHECK(simplify(make({0xC0, 0xCF}, {0xE0, 0xE3})).cost() == 2);

// Without the blank it isn't white space.
CHECK(simplify(make({'\t', '\r'}, {'a', 'z'})).cost() == 2);
