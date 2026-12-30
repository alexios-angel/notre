#ifndef NOTRE_FINDER_HPP
#define NOTRE_FINDER_HPP

#include "blocks.hpp"
#include "needles.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#endif

// Looks for needles in a text at run time, at all places of a block at once.

namespace notre::detail {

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
enum class test_kind : unsigned char {
  byte,    ///< each one is for one byte
  letter,  ///< or for a letter in both cases
  range,   ///< or for a range
  letters, ///< or for a range of letters in both cases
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
  static constexpr int bytes_of_test = 1 + (Kind == test_kind::range ? 1 : 0) +
                                       (Kind == test_kind::letters ? 2 : 0);

  /// Where the offsets are, with the largest one behind them.
  static constexpr int offsets = bytes_of_test * tests;

  /// How far behind a place the last byte is that a test looks at.
  NOTRE_FORCE_INLINE int reach() const {
    return get_byte(words, offsets + Size);
  }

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
    int largest = 0;
    for (int i = 0; i < Size; ++i) {
      largest = largest > plan.offsets[i] ? largest : plan.offsets[i];
      put(offsets + i, plan.offsets[i]);
    }
    put(offsets + Size, largest);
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
  NOTRE_FORCE_INLINE explicit needle_finder(const needles &all)
      : needle_finder(all, std::make_integer_sequence<int, needles::offsets>(),
                      each_test()) {}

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

#ifdef NOTRE_HAS_MASKS
  /// A bit for each of 1 to 32 places where a needle is.
  NOTRE_FORCE_INLINE std::uint32_t look_at_few(const unsigned char *from,
                                               std::ptrdiff_t places) const {
    return look_at_some(from, ~0U >> (32 - places), each_needle(), each_test());
  }
#endif

private:
  template <int... Is, int... Tests>
  NOTRE_FORCE_INLINE needle_finder(const needles &all,
                                   std::integer_sequence<int, Is...>,
                                   std::integer_sequence<int, Tests...>)
      : bytes{spread<Width>(get_byte(all.words, Is))...},
        offsets{get_byte(all.words, needles::offsets + Tests)...} {}

  /// Goes on step by step up to the last one. Returns the first place where a
  /// needle is, or none, and at is then behind the last step.
  NOTRE_FORCE_INLINE std::ptrdiff_t
  look_until(const unsigned char *text, std::ptrdiff_t &at, std::ptrdiff_t last,
             [[maybe_unused]] std::ptrdiff_t second) const {
    do {
      if (const std::uint32_t found = look_at(text + at); found != 0) {
        return at + first_of(found);
      }
      if constexpr (Width == 16) {
        const std::uint32_t found = look_at(text + at + second);
        if (found != 0) {
          return at + second + first_of(found);
        }
      }
      at += step;
    } while (at < last);
    return none;
  }

  /// A bit for each place of a block where a needle is. Comparisons that give
  /// masks are slow, so many tests share one.
  NOTRE_FORCE_INLINE std::uint32_t look_at(const unsigned char *from) const {
#ifdef NOTRE_HAS_MASKS
    if constexpr (needles::tests > 3) {
      return look_at_some(from, ~0U, each_needle(), each_test());
    } else
#endif
    {
      return bits_of<Width>(find_in(from, each_needle(), each_test()));
    }
  }

  template <int... Needles, int... Tests>
  NOTRE_FORCE_INLINE places<Width>
  find_in(const unsigned char *from, std::integer_sequence<int, Needles...>,
          std::integer_sequence<int, Tests...> tests) const {
    const block<Width> here[]{
        load_for_test(load<Width>(from + offsets[Tests]))...,
    };
    return (has_needle(here, Needles * Size, tests) | ...);
  }

  NOTRE_FORCE_INLINE static block<Width> load_for_test(block<Width> here) {
    if constexpr (Kind == test_kind::letter) {
      return here | spread<Width>(case_bit);
    } else {
      return here;
    }
  }

  /// Says for each place whether the needle is there that has its tests from
  /// number i on.
  template <int... Tests>
  NOTRE_FORCE_INLINE places<Width>
  has_needle(const block<Width> *here, int i,
             std::integer_sequence<int, Tests...>) const {
    return (passes(prepare(here[Tests], i + Tests)) & ...);
  }

  /// What a test compares: a place is right where both blocks are the same.
  struct sides {
    block<Width> here;
    block<Width> right;
  };

  NOTRE_FORCE_INLINE static places<Width> passes(const sides &test) {
    return test.here == test.right;
  }

  NOTRE_FORCE_INLINE sides prepare(block<Width> here, int i) const {
    if constexpr (Kind == test_kind::letters) {
      here |= bytes[2 * needles::tests + i];
    }
    if constexpr (needles::bytes_of_test > 1) {
      here = static_cast<block<Width>>(here - bytes[i]);
      return {here, least<Width>(here, bytes[needles::tests + i])};
    } else {
      return {here, bytes[i]};
    }
  }

#ifdef NOTRE_HAS_MASKS
  /// The same as look_at(), but only for places whose bits are set. It collects
  /// what is wrong at each place, and compares that with 0 at the end.
  template <int... Needles, int... Tests>
  NOTRE_FORCE_INLINE std::uint32_t
  look_at_some(const unsigned char *from, std::uint32_t which,
               std::integer_sequence<int, Needles...>,
               std::integer_sequence<int, Tests...> tests) const {
    const block<Width> here[]{
        load_for_test(load_some(from + offsets[Tests], which))...,
    };
    return zeros_of(least<Width>(what_is_wrong(here, Needles * Size, tests)...),
                    which);
  }

  template <int First, int... Tests>
  NOTRE_FORCE_INLINE block<Width>
  what_is_wrong(const block<Width> *here, int i,
                std::integer_sequence<int, First, Tests...>) const {
    const sides first = prepare(here[First], i + First);
    block<Width> wrong = first.here ^ first.right;
    ((wrong = add_test(wrong, prepare(here[Tests], i + Tests))), ...);
    return wrong;
  }

  NOTRE_FORCE_INLINE static block<Width> add_test(block<Width> wrong,
                                                  const sides &test) {
    return add_difference(wrong, test.here, test.right);
  }
#endif
};

#ifdef NOTRE_HAS_MASKS
/// Finds the first place where a needle is in a text that has less than 32.
template <int Count, int Size, test_kind Kind>
NOTRE_NEVER_INLINE const unsigned char *
find_needle_in_few(const unsigned char *from, const unsigned char *end,
                   needle_set<Count, Size, Kind> needles) {
  const std::ptrdiff_t places = end - from - needles.reach();
  if (places <= 0) {
    return end;
  }
  const needle_finder<32, Count, Size, Kind> finder(needles);
  const std::uint32_t found = finder.look_at_few(from, places);
  return found != 0 ? from + first_of(found) : end;
}
#endif

/// Finds the first place where a needle is, or the end of the text. Patterns
/// whose needles are alike in number and kind share this code.
template <int Width, int Count, int Size, test_kind Kind>
NOTRE_NEVER_INLINE const unsigned char *
find_needle(const unsigned char *from, const unsigned char *end,
            needle_set<Count, Size, Kind> needles) {
  const std::ptrdiff_t places = end - from - needles.reach();
  if constexpr (Width > 16) {
    if (places < Width) {
#ifdef NOTRE_HAS_MASKS
      return find_needle_in_few(from, end, needles);
#else
      return find_needle<16>(from, end, needles);
#endif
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
  const needle_finder<Width, Count, Size, Kind> finder(needles);
  const std::ptrdiff_t at = finder.find(text, places);
  return at < places ? from + at : end;
}

} // namespace notre::detail

#endif
