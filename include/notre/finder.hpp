#ifndef NOTRE__FINDER__HPP
#define NOTRE__FINDER__HPP

#include "needles.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <utility>
#endif

// Looks for needles in a text at run time, in a block of 16 places at once
// where the compiler has a way to say that. Patterns whose needles are alike in
// number and kind share this code.

namespace notre::detail {

#if defined(__GNUC__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
inline constexpr int block_size = 16;
using block = unsigned char __attribute__((vector_size(16)));

NOTRE_FORCE_INLINE block load(const unsigned char *from) {
  block all;
  __builtin_memcpy(&all, from, sizeof(all));
  return all;
}

/// The number of the first place that was found, or 16.
template <typename Found> NOTRE_FORCE_INLINE int first_of(Found found) {
#ifdef __SSE2__
  using chars = char __attribute__((vector_size(16)));
  const int bits = __builtin_ia32_pmovmskb128(reinterpret_cast<chars>(found));
  return bits == 0 ? 16 : __builtin_ctz(static_cast<unsigned>(bits));
#else
  std::uint64_t halves[2];
  __builtin_memcpy(halves, &found, sizeof(halves));
  return halves[0] != 0   ? __builtin_ctzll(halves[0]) / 8
         : halves[1] != 0 ? 8 + __builtin_ctzll(halves[1]) / 8
                          : 16;
#endif
}
#else
inline constexpr int block_size = 1;
using block = unsigned char;

NOTRE_FORCE_INLINE block load(const unsigned char *from) { return *from; }

NOTRE_FORCE_INLINE int first_of(bool found) { return found ? 0 : 1; }
#endif

/// What the tests of some needles are like.
enum class test_kind {
  byte,   ///< each one is for one byte
  letter, ///< or for a letter in both cases
  range   ///< or for a range
};

/// Needles that are ready to be compared with blocks.
template <int Count, int Size, test_kind Kind> struct needle_set {
  struct alignas(block_size) spread {
    unsigned char bytes[block_size];

    constexpr void fill(int byte) {
      for (unsigned char &one : bytes) {
        one = static_cast<unsigned char>(byte);
      }
    }
  };

  struct test {
    spread bits;
    spread low;
    spread span;
    std::ptrdiff_t offset;
  };

  test tests[Count * Size];
  std::ptrdiff_t longest; ///< the largest offset

  constexpr explicit needle_set(const needle_plan &plan) : tests{}, longest{} {
    for (int i = 0; i < Count * Size; ++i) {
      const needle_test &one = plan.tests[i / Size][i % Size];
      tests[i].bits.fill(one.range.bits);
      tests[i].low.fill(one.range.low);
      tests[i].span.fill(one.range.high - one.range.low);
      tests[i].offset = one.offset;
      longest = longest > one.offset ? longest : one.offset;
    }
  }

  /// Says at which places of a block a needle begins.
  NOTRE_FORCE_INLINE int first_in(const unsigned char *from) const {
    return first_in(from, std::make_integer_sequence<int, Count>(),
                    std::make_integer_sequence<int, Size>());
  }

private:
  template <int... Needles, int... Tests>
  NOTRE_FORCE_INLINE int
  first_in(const unsigned char *from, std::integer_sequence<int, Needles...>,
           std::integer_sequence<int, Tests...> each) const {
    return first_of((has_needle<Needles * Size>(from, each) | ...));
  }

  template <int First, int... Tests>
  NOTRE_FORCE_INLINE auto
  has_needle(const unsigned char *from,
             std::integer_sequence<int, Tests...>) const {
    return (passes(from, tests[First + Tests]) & ...);
  }

  NOTRE_FORCE_INLINE static auto passes(const unsigned char *from,
                                        const test &one) {
    const block here = load(from + one.offset);
    if constexpr (Kind == test_kind::byte) {
      return here == load(one.low.bytes);
    } else if constexpr (Kind == test_kind::letter) {
      return (here | load(one.bits.bytes)) == load(one.low.bytes);
    } else {
      const auto moved = static_cast<block>((here | load(one.bits.bytes)) -
                                            load(one.low.bytes));
      return moved <= load(one.span.bytes);
    }
  }
};

constexpr test_kind kind_of(const needle_plan &plan) {
  test_kind kind = test_kind::byte;
  for (int i = 0; i < plan.count * plan.size; ++i) {
    const byte_range one = plan.tests[i / plan.size][i % plan.size].range;
    if (one.low != one.high) {
      kind = test_kind::range;
    } else if (one.bits != 0 && kind == test_kind::byte) {
      kind = test_kind::letter;
    }
  }
  return kind;
}

/// Finds the first place where a needle may begin, or the end. Behind the end
/// it sees only NUL, so a needle may be too long for the place.
template <typename Needles>
NOTRE_NEVER_INLINE const unsigned char *find_needle(const unsigned char *from,
                                                    const unsigned char *end,
                                                    const Needles &needles) {
  for (; end - from >= block_size + needles.longest; from += block_size) {
    const int first = needles.first_in(from);
    if (first < block_size) {
      return from + first;
    }
  }
  unsigned char rest[4 * 16]{};
  const std::ptrdiff_t left = end - from;
  for (std::ptrdiff_t i = 0; i < left; ++i) {
    rest[i] = from[i];
  }
  for (std::ptrdiff_t at = 0; at < left; at += block_size) {
    const int first = needles.first_in(rest + at);
    if (first < block_size) {
      return from + at + first;
    }
  }
  return end;
}

} // namespace notre::detail

#endif
