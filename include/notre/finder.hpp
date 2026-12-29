#ifndef NOTRE__FINDER__HPP
#define NOTRE__FINDER__HPP

#include "needles.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#endif

// Looks for needles in a text at run time, at all places of a block at once. A
// block has 32 bytes where the compiler may use AVX2, else 16. NOTRE_NO_SIMD
// asks for blocks of one byte, which some compilers get anyway.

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

/// A bit for each place that is right.
template <int Width>
NOTRE_FORCE_INLINE std::uint32_t bits_of(places<Width> found) {
#ifdef __SSE2__
  using chars = typename block_type<Width, char>::type;
#ifdef __AVX2__
  if constexpr (Width == 32) {
    return static_cast<std::uint32_t>(
        __builtin_ia32_pmovmskb256(reinterpret_cast<chars>(found)));
  } else
#endif
  {
    return static_cast<std::uint32_t>(
        __builtin_ia32_pmovmskb128(reinterpret_cast<chars>(found)));
  }
#else
  // The product has the lowest bits of eight bytes in its highest byte.
  constexpr std::uint64_t ones = 0x0101010101010101;
  constexpr std::uint64_t gather = 0x0102040810204080;
  std::uint64_t halves[2];
  __builtin_memcpy(halves, &found, sizeof(halves));
  return static_cast<std::uint32_t>((halves[0] & ones) * gather >> 56 |
                                    (halves[1] & ones) * gather >> 56 << 8);
#endif
}

/// The number of the lowest bit that is set. One has to be.
NOTRE_FORCE_INLINE int first_of(std::uint32_t bits) {
  return __builtin_ctz(bits);
}

/// How many bits come after the highest one that is set. One has to be.
NOTRE_FORCE_INLINE int zeros_after(std::uint32_t bits) {
  return __builtin_clz(bits);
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

template <int> NOTRE_FORCE_INLINE std::uint32_t bits_of(int found) {
  return found != 0 ? 1 : 0;
}

NOTRE_FORCE_INLINE int first_of(std::uint32_t) { return 0; }
NOTRE_FORCE_INLINE int zeros_after(std::uint32_t) { return 0; }
#endif

/// Copies the first and the last bytes of a text, so many of each.
template <int Bytes>
NOTRE_FORCE_INLINE void copy_ends(unsigned char *to, const unsigned char *from,
                                  std::ptrdiff_t size) {
  std::memcpy(to, from, Bytes);
  std::memcpy(to + size - Bytes, from + size - Bytes, Bytes);
}

/// Copies 1 to 31 bytes. A call of memcpy would take longer than the search.
NOTRE_NEVER_INLINE NOTRE_PER_PROCESSOR inline void
copy_few(unsigned char *to, const unsigned char *from, std::ptrdiff_t size) {
  if (size >= 16) {
    copy_ends<16>(to, from, size);
  } else if (size >= 8) {
    copy_ends<8>(to, from, size);
  } else if (size >= 4) {
    copy_ends<4>(to, from, size);
  } else {
    to[size / 2] = from[size / 2];
    copy_ends<1>(to, from, size);
  }
}

/// Says for each place of a block whether its byte is in a range.
template <int Width>
NOTRE_FORCE_INLINE places<Width> is_in(byte_range one, block<Width> here) {
  return static_cast<block<Width>>((here | spread<Width>(one.bits)) -
                                   spread<Width>(one.low)) <=
         spread<Width>(one.high - one.low);
}

/// How many of the 16 bytes before a place are in a set of one to three ranges,
/// counted from there back to the first one that isn't.
template <typename Test>
NOTRE_FORCE_INLINE int count_before(const unsigned char *from) {
  constexpr simple_set right = simplify(Test::set, false);
  const block<16> here = load<16>(from - 16);
  places<16> found = is_in<16>(right.ranges[0], here);
  if constexpr (right.count > 1) {
    found |= is_in<16>(right.ranges[1], here);
  }
  if constexpr (right.count > 2) {
    found |= is_in<16>(right.ranges[2], here);
  }
  const std::uint32_t wrong = bits_of<16>(found) ^ 0xFFFFU;
  return wrong == 0 ? 16 : zeros_after(wrong) - 16;
}

/// Goes back over the bytes that a test finds right, but not beyond first. The
/// text goes back to begin at least.
template <int Width, typename Test>
NOTRE_FORCE_INLINE const unsigned char *
go_back_over(const unsigned char *from, const unsigned char *first,
             [[maybe_unused]] const unsigned char *begin) {
  if (from == first || !Test::has(from[-1])) {
    return from;
  }
  constexpr int ranges = simplify(Test::set, false).count;
  if constexpr (Width > 1 && ranges < 4) {
    int right = 16;
    while (right == 16 && from > first && from - begin >= 16) {
      right = count_before<Test>(from);
      from -= right;
    }
  }
  while (from > first && Test::has(from[-1])) {
    --from;
  }
  return from > first ? from : first;
}

/// What the tests of some needles are like.
enum class test_kind {
  byte,   ///< each one is for one byte
  letter, ///< or for a letter in both cases
  range,  ///< or for a range
  letters ///< or for a range of letters in both cases
};

constexpr test_kind kind_of(const needle_plan &plan) {
  bool has_ranges = false;
  bool has_letters = false;
  for (int i = 0; i < plan.count * plan.size; ++i) {
    const byte_range one = plan.tests[i / plan.size][i % plan.size];
    has_ranges = has_ranges || one.low != one.high;
    has_letters = has_letters || one.bits != 0;
  }
  if (has_ranges) {
    return has_letters ? test_kind::letters : test_kind::range;
  }
  return has_letters ? test_kind::letter : test_kind::byte;
}

/// One of the bytes in a row of words.
NOTRE_FORCE_INLINE int get_byte(const std::uint64_t *words, unsigned i) {
  return static_cast<unsigned char>(words[i / 8] >> (i % 8 * 8));
}

/// The needles of a plan without the rest of it. They are so small that a call
/// can have them in registers: a table for each pattern would need a name with
/// the whole pattern in it, and object files are full of such names.
template <int Count, int Size, test_kind Kind>
struct NOTRE_PER_PROCESSOR needle_set {
  static constexpr int tests = Count * Size;

  /// How many bytes a test has: the lowest one that is right, for ranges also
  /// how much higher the last one is, and then which bits are set first.
  static constexpr int bytes_of_test = Kind == test_kind::letters ? 3
                                       : Kind == test_kind::range ? 2
                                                                  : 1;

  /// Where the offsets are, with the largest one behind them.
  static constexpr int offsets = bytes_of_test * tests;

  std::uint64_t words[(offsets + Size + 8) / 8]{};

  constexpr explicit needle_set(const needle_plan &plan) {
    constexpr unsigned char bits = Kind == test_kind::letter ? case_bit : 0;
    for (int i = 0; i < tests; ++i) {
      const byte_range one = plan.tests[i / Size][i % Size];
      put(i, one.low | bits);
      if constexpr (bytes_of_test > 1) {
        put(tests + i, one.high - one.low);
      }
      if constexpr (bytes_of_test > 2) {
        put((2 * tests) + i, one.bits);
      }
    }
    int longest = 0;
    for (int i = 0; i < Size; ++i) {
      longest = longest > plan.offsets[i] ? longest : plan.offsets[i];
      put(offsets + i, plan.offsets[i]);
    }
    put(offsets + Size, longest);
  }

private:
  constexpr void put(int i, int byte) {
    words[i / 8] |= static_cast<std::uint64_t>(byte)
                    << (static_cast<unsigned>(i) % 8 * 8);
  }
};

/// Looks for needles with blocks of one width.
template <int Width, int Count, int Size, test_kind Kind> class needle_finder {
  using needles = needle_set<Count, Size, Kind>;
  using each_needle = std::make_integer_sequence<int, Count>;
  using each_test = std::make_integer_sequence<int, Size>;

  /// How many places it looks at in a step.
  static constexpr int step = Width == 16 ? 32 : Width;

  block<Width> bytes[needles::offsets];
  std::ptrdiff_t offsets[Size];

public:
  template <int... Is, int... Tests>
  NOTRE_FORCE_INLINE needle_finder(const needles &all,
                                   std::integer_sequence<int, Is...>,
                                   std::integer_sequence<int, Tests...>)
      : bytes{spread<Width>(get_byte(all.words, Is))...},
        offsets{get_byte(all.words, needles::offsets + Tests)...} {}

  /// The first of some places where a needle is, or else their number. A block
  /// of 16 bytes comes with a second one, which is as far behind it as there
  /// are places left.
  NOTRE_FORCE_INLINE std::ptrdiff_t find(const unsigned char *text,
                                         std::ptrdiff_t places) const {
    const std::ptrdiff_t rest = places < 16 ? 0 : places - 16;
    const std::ptrdiff_t second = rest < 16 ? rest : 16;
    const std::ptrdiff_t last = places - step;
    std::ptrdiff_t at = 0;
    while (true) {
      const std::ptrdiff_t place = look_until(text, at, last, second);
      if (place != none) {
        return place;
      }
      if (at - last >= step) {
        return places;
      }
      at = last;
    }
  }

private:
  /// Goes on step by step up to the last one. Returns the first place where a
  /// needle is, or none, and at is then behind the last step.
  NOTRE_FORCE_INLINE std::ptrdiff_t
  look_until(const unsigned char *text, std::ptrdiff_t &at, std::ptrdiff_t last,
             [[maybe_unused]] std::ptrdiff_t second) const {
    do {
      if (const std::uint32_t found = look_at(text + at); found != 0) {
        return at + first_of(found);
      }
      if (const std::uint32_t found =
              Width == 16 ? look_at(text + at + second) : 0;
          found != 0) {
        return at + second + first_of(found);
      }
      at += step;
    } while (at < last);
    return none;
  }

  /// A bit for each place of a block where a needle is.
  NOTRE_FORCE_INLINE std::uint32_t look_at(const unsigned char *from) const {
    return bits_of<Width>(find_in(from, each_needle(), each_test()));
  }

  template <int... Needles, int... Tests>
  NOTRE_FORCE_INLINE places<Width>
  find_in(const unsigned char *from, std::integer_sequence<int, Needles...>,
          std::integer_sequence<int, Tests...> tests) const {
    const block<Width> here[]{load_for_test(from + offsets[Tests])...};
    return (has_needle(here, Needles * Size, tests) | ...);
  }

  NOTRE_FORCE_INLINE static block<Width>
  load_for_test(const unsigned char *from) {
    if constexpr (Kind == test_kind::letter) {
      return load<Width>(from) | spread<Width>(case_bit);
    } else {
      return load<Width>(from);
    }
  }

  /// Says for each place whether the needle is there that has its tests from
  /// number i on.
  template <int... Tests>
  NOTRE_FORCE_INLINE places<Width>
  has_needle(const block<Width> *here, int i,
             std::integer_sequence<int, Tests...>) const {
    return (passes(here[Tests], i + Tests) & ...);
  }

  NOTRE_FORCE_INLINE places<Width> passes(block<Width> here, int i) const {
    if constexpr (Kind == test_kind::letters) {
      here |= bytes[2 * needles::tests + i];
    }
    if constexpr (needles::bytes_of_test > 1) {
      return static_cast<block<Width>>(here - bytes[i]) <=
             bytes[needles::tests + i];
    } else {
      return here == bytes[i];
    }
  }
};

/// Finds the first place where a needle is, or the end of the text. Patterns
/// whose needles are alike in number and kind share this code.
template <int Width, int Count, int Size, test_kind Kind>
NOTRE_NEVER_INLINE const unsigned char *
find_needle(const unsigned char *from, const unsigned char *end,
            needle_set<Count, Size, Kind> needles) {
  constexpr int offsets = needle_set<Count, Size, Kind>::offsets;
  constexpr std::make_integer_sequence<int, offsets> each_byte;
  constexpr std::make_integer_sequence<int, Size> each_test;
  const std::ptrdiff_t places =
      end - from - get_byte(needles.words, offsets + Size);
  if constexpr (Width > 16) {
    if (places < Width) {
      return find_needle<16>(from, end, needles);
    }
  }
  if (places <= 0) {
    return end;
  }
  const unsigned char *text = from;
  [[maybe_unused]] unsigned char copy[32]{};
  if constexpr (Width == 16) {
    if (places < 16) {
      copy_few(copy, from, end - from);
      text = copy;
    }
  }
  const needle_finder<Width, Count, Size, Kind> finder(needles, each_byte,
                                                       each_test);
  const std::ptrdiff_t at = finder.find(text, places);
  return at < places ? from + at : end;
}

} // namespace notre::detail

#endif
