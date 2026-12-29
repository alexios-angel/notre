#ifndef NOTRE__FINDER__HPP
#define NOTRE__FINDER__HPP

#include "needles.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <utility>
#endif

// Looks for needles in a text at run time, in a block of 16 places at once
// where the compiler has a way to say that.

namespace notre::detail {

#if defined(__GNUC__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
inline constexpr int block_size = 16;
using block = unsigned char __attribute__((vector_size(16)));

NOTRE_FORCE_INLINE block load(const unsigned char *from) {
  block all;
  __builtin_memcpy(&all, from, sizeof(all));
  return all;
}

NOTRE_FORCE_INLINE block spread(int byte) {
  block all;
  __builtin_memset(&all, byte, sizeof(all));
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

NOTRE_FORCE_INLINE block spread(int byte) { return static_cast<block>(byte); }

NOTRE_FORCE_INLINE int first_of(bool found) { return found ? 0 : 1; }
#endif

/// What the tests of some needles are like.
enum class test_kind {
  byte,   ///< each one is for one byte
  letter, ///< or for a letter in both cases
  range   ///< or for a range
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

/// The needles of a plan without the rest of it. They are so small that a call
/// can have them in registers: a table for each pattern would need a name with
/// the whole pattern in it, and object files are full of such names.
template <int Count, int Size, test_kind Kind> struct needle_set {
  needle_test tests[Count * Size];
  int longest; ///< the largest offset

  constexpr explicit needle_set(const needle_plan &plan) : tests{}, longest{} {
    for (int i = 0; i < Count * Size; ++i) {
      tests[i] = plan.tests[i / Size][i % Size];
      longest = longest > tests[i].offset ? longest : tests[i].offset;
    }
  }
};

/// A test for all places of a block.
template <test_kind Kind> struct block_test {
  block bits;
  block low;
  block span;
  std::ptrdiff_t offset;

  NOTRE_FORCE_INLINE explicit block_test(const needle_test &one)
      : bits(spread(one.range.bits)), low(spread(one.range.low)),
        span(spread(one.range.high - one.range.low)), offset(one.offset) {}

  NOTRE_FORCE_INLINE auto passes(const unsigned char *from) const {
    const block here = load(from + offset);
    if constexpr (Kind == test_kind::byte) {
      return here == low;
    } else if constexpr (Kind == test_kind::letter) {
      return (here | bits) == low;
    } else {
      return static_cast<block>((here | bits) - low) <= span;
    }
  }
};

/// Finds needles in a text.
template <int Count, int Size, test_kind Kind> class needle_finder {
  using each_needle = std::make_integer_sequence<int, Count>;
  using each_test = std::make_integer_sequence<int, Size>;

  block_test<Kind> tests[Count * Size];
  std::ptrdiff_t longest;

public:
  template <int... Is>
  NOTRE_FORCE_INLINE needle_finder(const needle_set<Count, Size, Kind> &needles,
                                   std::integer_sequence<int, Is...>)
      : tests{block_test<Kind>(needles.tests[Is])...},
        longest(needles.longest) {}

  /// The first place where a needle may begin, or the end. Behind the end this
  /// sees only NUL, so a needle may be too long for the place.
  NOTRE_FORCE_INLINE const unsigned char *find(const unsigned char *from,
                                               const unsigned char *end) const {
    for (; end - from >= block_size + longest; from += block_size) {
      const int first = first_in(from, each_needle());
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
      const int first = first_in(rest + at, each_needle());
      if (first < block_size) {
        return from + at + first;
      }
    }
    return end;
  }

private:
  template <int... Needles>
  NOTRE_FORCE_INLINE int
  first_in(const unsigned char *from,
           std::integer_sequence<int, Needles...>) const {
    return first_of((has_needle<Needles * Size>(from, each_test()) | ...));
  }

  template <int First, int... Tests>
  NOTRE_FORCE_INLINE auto
  has_needle(const unsigned char *from,
             std::integer_sequence<int, Tests...>) const {
    return (tests[First + Tests].passes(from) & ...);
  }
};

/// Finds the first place where a needle may begin, or the end of the text.
/// Patterns whose needles are alike in number and kind share this code.
template <int Count, int Size, test_kind Kind>
NOTRE_NEVER_INLINE const unsigned char *
find_needle(const unsigned char *from, const unsigned char *end,
            needle_set<Count, Size, Kind> needles) {
  return needle_finder<Count, Size, Kind>(
             needles, std::make_integer_sequence<int, Count * Size>())
      .find(from, end);
}

} // namespace notre::detail

#endif
