#ifndef NOTRE_BYTE_TEST_HPP
#define NOTRE_BYTE_TEST_HPP

#include "characters.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstdint>
#include <utility>
#endif

// Tests at run time whether a byte is in a set that is known while compiling.
// Nearly every set, or all that is not in it, can be said with a few ranges
// and some of eight kinds of bytes, for which all patterns share a table.

namespace notre::detail {

constexpr byte_set all_others(byte_set set) {
  for (std::uint64_t &word : set.words) {
    word = ~word;
  }
  return set;
}

// These run very often while compiling, and there every turn of a loop costs.

/// Whether a set has all bytes of another one.
constexpr bool has_all(const byte_set &set, const byte_set &other) {
  return ((other.words[0] & ~set.words[0]) | (other.words[1] & ~set.words[1]) |
          (other.words[2] & ~set.words[2]) |
          (other.words[3] & ~set.words[3])) == 0;
}

constexpr void remove(byte_set &set, const byte_set &other) {
  set.words[0] &= ~other.words[0];
  set.words[1] &= ~other.words[1];
  set.words[2] &= ~other.words[2];
  set.words[3] &= ~other.words[3];
}

// Kinds of bytes

inline constexpr code_range byte_kinds[8][2]{
    {{U'0', U'9'}, {U'0', U'9'}}, {{U'a', U'f'}, {U'a', U'f'}},
    {{U'g', U'z'}, {U'g', U'z'}}, {{U'A', U'F'}, {U'A', U'F'}},
    {{U'G', U'Z'}, {U'G', U'Z'}}, {{U'_', U'_'}, {U'_', U'_'}},
    {{0x09, 0x0D}, {U' ', U' '}}, {{0x80, 0xFF}, {0x80, 0xFF}},
};

/// The bytes of each kind.
struct bytes_of_kinds {
  byte_set all[8];

  constexpr bytes_of_kinds() : all{} {
    for (int kind = 0; kind < 8; ++kind) {
      all[kind].add(byte_kinds[kind][0]);
      all[kind].add(byte_kinds[kind][1]);
    }
  }
};

inline constexpr bytes_of_kinds kind_sets;

/// The kind of each byte, as a bit. Only this table is there at run time, once
/// for all patterns.
struct kinds_of_bytes {
  unsigned char of[256];

  constexpr kinds_of_bytes() : of{} {
    for (int i = 0; i < 16; ++i) {
      const code_range &one = byte_kinds[i / 2][i % 2];
      for (char32_t c = one.low; c <= one.high; ++c) {
        of[c] = static_cast<unsigned char>(1U << (i / 2));
      }
    }
  }
};

inline constexpr kinds_of_bytes kinds_table;

// Ranges

/// The bit in which upper and lower case differ, and some other pairs, too.
inline constexpr unsigned char case_bit = 0x20;

/// A range of bytes, after some of their bits are set.
struct byte_range {
  unsigned char bits;
  unsigned char low;
  unsigned char high;

  NOTRE_PART constexpr bool has(unsigned char byte) const {
    return static_cast<unsigned char>((byte | bits) - low) <= high - low;
  }
};

/// The number of the lowest bit that is set. One has to be.
constexpr char32_t lowest_bit(std::uint64_t word) {
#ifdef __GNUC__
  return static_cast<char32_t>(__builtin_ctzll(word));
#else
  char32_t bit = 0;
  for (char32_t half = 32; half > 0; half /= 2) {
    if (word << (64 - half) == 0) {
      word >>= half;
      bit += half;
    }
  }
  return bit;
#endif
}

/// The first byte from a place on that is in the set, or not in it, or 256.
constexpr char32_t find_byte(const byte_set &set, char32_t from,
                             bool is_in = true) {
  const std::uint64_t others = is_in ? 0 : ~std::uint64_t{0};
  for (; from < 256; from = ((from / 64) + 1) * 64) {
    const std::uint64_t rest = (set.words[from / 64] ^ others) >> (from % 64);
    if (rest != 0) {
      return from + lowest_bit(rest);
    }
  }
  return 256;
}

/// Takes the range that begins with the byte low out of a set, and with it the
/// same range in the other case, if that is there.
constexpr byte_range take_range(byte_set &set, char32_t low) {
  const char32_t high = find_byte(set, low, false) - 1;
  byte_set all{};
  all.add({low, high});
  remove(set, all);
  byte_set other_case{};
  other_case.add({low | case_bit, high | case_bit});
  const bool has_both =
      low / case_bit == high / case_bit && has_all(set, other_case);
  if (has_both) {
    remove(set, other_case);
  }
  const unsigned char bits = has_both ? case_bit : 0;
  return {
      bits,
      static_cast<unsigned char>(low | bits),
      static_cast<unsigned char>(high | bits),
  };
}

/// A set as kinds of bytes and ranges. More than three ranges are too many.
struct simple_set {
  unsigned char kinds;
  int count;
  byte_range ranges[3];

  /// How many tests it takes.
  constexpr int cost() const { return count + (kinds != 0 ? 1 : 0); }
};

/// Stands for a set that would take too many tests.
inline constexpr simple_set all_sets{0, 4, {}};

constexpr simple_set simplify(byte_set set, bool with_kinds) {
  simple_set all{};
  for (int kind = 0; kind < 8 && with_kinds; ++kind) {
    if (has_all(set, kind_sets.all[kind])) {
      all.kinds = static_cast<unsigned char>(all.kinds | 1U << kind);
      remove(set, kind_sets.all[kind]);
    }
  }
  char32_t low = find_byte(set, 0);
  for (; low < 256 && all.count < 3; low = find_byte(set, low)) {
    all.ranges[all.count++] = take_range(set, low);
  }
  all.count += low < 256 ? 1 : 0;
  return all;
}

/// The simplest way to say a set.
constexpr simple_set simplify(const byte_set &set) {
  const simple_set ranges = simplify(set, false);
  if (ranges.count <= 1) {
    return ranges;
  }
  const simple_set kinds = simplify(set, true);
  return ranges.count < 4 && ranges.cost() <= kinds.cost() ? ranges : kinds;
}

// The test

/// Tests for the set of these four words. A character has to be below 256.
template <std::uint64_t A, std::uint64_t B, std::uint64_t C, std::uint64_t D>
struct NOTRE_PER_PROCESSOR byte_test {
  static constexpr byte_set set{{A, B, C, D}};
  static constexpr simple_set in = simplify(set);
  static constexpr simple_set out =
      in.cost() <= 1 ? all_sets : simplify(all_others(set));

  NOTRE_PART static constexpr bool has(char32_t c) {
    constexpr bool is_in = in.count < 4 && in.cost() <= out.cost();
    constexpr simple_set all = is_in ? in : out;
    if constexpr (all.count < 4) {
      const auto byte = static_cast<unsigned char>(c);
      return ((all.kinds != 0 && (kinds_table.of[byte] & all.kinds) != 0) ||
              (all.count > 0 && all.ranges[0].has(byte)) ||
              (all.count > 1 && all.ranges[1].has(byte)) ||
              (all.count > 2 && all.ranges[2].has(byte))) == is_in;
    } else {
      return ((set.words[c / 64] >> (c % 64)) & 1U) != 0;
    }
  }
};

} // namespace notre::detail

#endif
