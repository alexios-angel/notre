#ifndef NOTRE__BYTE_TEST__HPP
#define NOTRE__BYTE_TEST__HPP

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

/// Whether a set has all bytes of another one.
constexpr bool has_all(const byte_set &set, const byte_set &other) {
  bool all = true;
  for (int i = 0; i < 4; ++i) {
    all = all && (other.words[i] & ~set.words[i]) == 0;
  }
  return all;
}

constexpr void remove(byte_set &set, const byte_set &other) {
  for (int i = 0; i < 4; ++i) {
    set.words[i] &= ~other.words[i];
  }
}

// Kinds of bytes

inline constexpr code_range byte_kinds[8][2]{
    {{U'0', U'9'}, {U'0', U'9'}}, {{U'a', U'f'}, {U'a', U'f'}},
    {{U'g', U'z'}, {U'g', U'z'}}, {{U'A', U'F'}, {U'A', U'F'}},
    {{U'G', U'Z'}, {U'G', U'Z'}}, {{U'_', U'_'}, {U'_', U'_'}},
    {{0x09, 0x0D}, {U' ', U' '}}, {{0x80, 0xFF}, {0x80, 0xFF}}};

/// Tables that all patterns share.
struct kinds_of_bytes {
  byte_set all[8];       ///< the bytes of each kind
  unsigned char of[256]; ///< the kind of each byte, as a bit

  constexpr kinds_of_bytes() : all{}, of{} {
    for (int kind = 0; kind < 8; ++kind) {
      add(kind, byte_kinds[kind][0]);
      add(kind, byte_kinds[kind][1]);
    }
  }

private:
  constexpr void add(int kind, const code_range &more) {
    all[kind].add(more);
    for (char32_t c = more.low; c <= more.high; ++c) {
      of[c] = static_cast<unsigned char>(1U << kind);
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
  char32_t bit = 0;
  for (char32_t half = 32; half > 0; half /= 2) {
    if (word << (64 - half) == 0) {
      word >>= half;
      bit += half;
    }
  }
  return bit;
}

/// The first byte from a place on that is in the set, or 256.
constexpr char32_t find_byte(const byte_set &set, char32_t from) {
  for (; from < 256; from = (from / 64 + 1) * 64) {
    const std::uint64_t rest = set.words[from / 64] >> (from % 64);
    if (rest != 0) {
      return from + lowest_bit(rest);
    }
  }
  return 256;
}

/// Takes the first range out of a set, and with it the same range in the
/// other case, if that is there.
constexpr byte_range take_range(byte_set &set) {
  const char32_t low = find_byte(set, 0);
  const char32_t high = find_byte(all_others(set), low) - 1;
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
  return {bits, static_cast<unsigned char>(low | bits),
          static_cast<unsigned char>(high | bits)};
}

/// A set as kinds of bytes and ranges. More than three ranges are too many.
struct simple_set {
  unsigned char kinds;
  int count;
  byte_range ranges[3];

  /// How many tests it takes.
  constexpr int cost() const { return count + (kinds != 0 ? 1 : 0); }
};

constexpr simple_set simplify(byte_set set, bool with_kinds) {
  simple_set all{};
  for (int kind = 0; kind < 8 && with_kinds; ++kind) {
    if (has_all(set, kinds_table.all[kind])) {
      all.kinds = static_cast<unsigned char>(all.kinds | 1U << kind);
      remove(set, kinds_table.all[kind]);
    }
  }
  while (find_byte(set, 0) < 256 && all.count < 4) {
    const byte_range one = take_range(set);
    if (all.count < 3) {
      all.ranges[all.count] = one;
    }
    ++all.count;
  }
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

/// Tests for the set of these four words.
template <std::uint64_t A, std::uint64_t B, std::uint64_t C, std::uint64_t D>
struct byte_test {
  static constexpr byte_set set{{A, B, C, D}};
  static constexpr simple_set in = simplify(set);
  static constexpr simple_set out = simplify(all_others(set));

  /// Whether one comparison is enough.
  static constexpr bool is_easy =
      (in.kinds == 0 && in.count == 1) || (out.kinds == 0 && out.count == 1);

  NOTRE_PART static bool has(unsigned char byte) {
    if constexpr (in.count < 4 && in.cost() <= out.cost()) {
      return is_one_of<&byte_test::in>(
          byte, std::make_integer_sequence<int, in.count>());
    } else if constexpr (out.count < 4) {
      return !is_one_of<&byte_test::out>(
          byte, std::make_integer_sequence<int, out.count>());
    } else {
      return ((set.words[byte / 64] >> (byte % 64)) & 1U) != 0;
    }
  }

  /// A quick test, which misses some bytes of a set that isn't simple.
  NOTRE_PART static bool surely_has(unsigned char byte) {
    constexpr unsigned char kinds = simplify(set, true).kinds;
    return (kinds_table.of[byte] & kinds) != 0;
  }

private:
  template <const simple_set *Set, int... Is>
  NOTRE_PART static bool is_one_of(unsigned char byte,
                                   std::integer_sequence<int, Is...>) {
    return ((Set->kinds != 0 && (kinds_table.of[byte] & Set->kinds) != 0) ||
            ... || Set->ranges[Is].has(byte));
  }
};

} // namespace notre::detail

#endif
