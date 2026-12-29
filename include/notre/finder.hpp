#ifndef NOTRE__FINDER__HPP
#define NOTRE__FINDER__HPP

#include "needles.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <utility>
#endif

// Looks for needles in a text at run time, at all places of a block at once. A
// block has 32 bytes where the compiler may use AVX2, else 16. NOTRE_NO_SIMD
// asks for blocks of one byte, which some compilers get anyway.
//
// A program can have files that were compiled with different flags, but all of
// its functions with one name have to be alike. So the width of a block is part
// of their names.

namespace notre::detail {

#if defined(__GNUC__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ &&          \
    !defined(NOTRE_NO_SIMD)
#ifdef __AVX2__
inline constexpr int widest_block = 32;
#else
inline constexpr int widest_block = 16;
#endif

template <int Width, typename Byte = unsigned char> struct block_type {
  using type __attribute__((vector_size(Width))) = Byte;
};

template <int Width> using block = typename block_type<Width>::type;

/// Says for each place of a block whether it is right.
template <int Width>
using places = typename block_type<Width, signed char>::type;

template <int Width>
NOTRE_FORCE_INLINE block<Width> load(const unsigned char *from) {
  block<Width> all;
  __builtin_memcpy(&all, from, sizeof(all));
  return all;
}

template <int Width> NOTRE_FORCE_INLINE block<Width> spread(int byte) {
  block<Width> all;
  __builtin_memset(&all, byte, sizeof(all));
  return all;
}

/// The number of the first place that is right, or Width.
template <int Width> NOTRE_FORCE_INLINE int first_of(places<Width> found) {
#ifdef __SSE2__
  using chars = typename block_type<Width, char>::type;
  int bits = 0;
#ifdef __AVX2__
  if constexpr (Width == 32) {
    bits = __builtin_ia32_pmovmskb256(reinterpret_cast<chars>(found));
  } else
#endif
  {
    bits = __builtin_ia32_pmovmskb128(reinterpret_cast<chars>(found));
  }
  return bits == 0 ? Width : __builtin_ctz(static_cast<unsigned>(bits));
#else
  std::uint64_t halves[2];
  __builtin_memcpy(halves, &found, sizeof(halves));
  return halves[0] != 0   ? __builtin_ctzll(halves[0]) / 8
         : halves[1] != 0 ? 8 + __builtin_ctzll(halves[1]) / 8
                          : 16;
#endif
}
#else
inline constexpr int widest_block = 1;

template <int> using block = unsigned char;
template <int> using places = int;

template <int>
NOTRE_FORCE_INLINE unsigned char load(const unsigned char *from) {
  return *from;
}

template <int> NOTRE_FORCE_INLINE unsigned char spread(int byte) {
  return static_cast<unsigned char>(byte);
}

template <int> NOTRE_FORCE_INLINE int first_of(int found) {
  return found != 0 ? 0 : 1;
}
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
template <int Width, test_kind Kind> struct block_test {
  block<Width> bits;
  block<Width> low;
  block<Width> span;
  std::ptrdiff_t offset;

  NOTRE_FORCE_INLINE explicit block_test(const needle_test &one)
      : bits(spread<Width>(one.range.bits)), low(spread<Width>(one.range.low)),
        span(spread<Width>(one.range.high - one.range.low)),
        offset(one.offset) {}

  NOTRE_FORCE_INLINE places<Width> passes(const unsigned char *from) const {
    const block<Width> here = load<Width>(from + offset);
    if constexpr (Kind == test_kind::byte) {
      return here == low;
    } else if constexpr (Kind == test_kind::letter) {
      return (here | bits) == low;
    } else {
      return static_cast<block<Width>>((here | bits) - low) <= span;
    }
  }
};

/// Finds needles in a text.
template <int Width, int Count, int Size, test_kind Kind> class needle_finder {
  using each_needle = std::make_integer_sequence<int, Count>;
  using each_test = std::make_integer_sequence<int, Size>;

  block_test<Width, Kind> tests[Count * Size];
  std::ptrdiff_t longest;

public:
  template <int... Is>
  NOTRE_FORCE_INLINE needle_finder(const needle_set<Count, Size, Kind> &needles,
                                   std::integer_sequence<int, Is...>)
      : tests{block_test<Width, Kind>(needles.tests[Is])...},
        longest(needles.longest) {}

  /// Goes over the text in whole blocks. Says whether it has come to a needle.
  NOTRE_FORCE_INLINE bool find(const unsigned char *&from,
                               const unsigned char *end) const {
    for (; end - from >= Width + longest; from += Width) {
      const int first = first_in(from, each_needle());
      if (first < Width) {
        from += first;
        return true;
      }
    }
    return false;
  }

  /// Goes over the rest, which is too short for that. Behind the end this sees
  /// only NUL, so a needle may be too long for the place.
  NOTRE_FORCE_INLINE const unsigned char *
  find_in_rest(const unsigned char *from, const unsigned char *end) const {
    unsigned char rest[4 * 16]{};
    const std::ptrdiff_t left = end - from;
    for (std::ptrdiff_t i = 0; i < left; ++i) {
      rest[i] = from[i];
    }
    for (std::ptrdiff_t at = 0; at < left; at += Width) {
      const int first = first_in(rest + at, each_needle());
      if (first < Width) {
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
    return first_of<Width>(
        (has_needle<Needles * Size>(from, each_test()) | ...));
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
template <int Width, int Count, int Size, test_kind Kind>
NOTRE_NEVER_INLINE const unsigned char *
find_needle(const unsigned char *from, const unsigned char *end,
            needle_set<Count, Size, Kind> needles) {
  constexpr std::make_integer_sequence<int, Count * Size> all;
  if constexpr (Width > 16) {
    if (needle_finder<Width, Count, Size, Kind>(needles, all).find(from, end)) {
      return from;
    }
  }
  const needle_finder<(Width < 16 ? Width : 16), Count, Size, Kind> narrow(
      needles, all);
  return narrow.find(from, end) ? from : narrow.find_in_rest(from, end);
}

} // namespace notre::detail

#endif
