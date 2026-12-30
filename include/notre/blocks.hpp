#ifndef NOTRE_BLOCKS_HPP
#define NOTRE_BLOCKS_HPP

#include "byte_test.hpp"

#if defined(_M_X64) && _MSVC_LANG >= 202002L && !defined(NOTRE_NO_SIMD)
#define NOTRE_HAS_INTRINSICS
#endif

#ifndef NOTRE_IN_A_MODULE
#include <cstdint>
#ifdef NOTRE_HAS_INTRINSICS
#include <bit>
#include <emmintrin.h>
#endif
#endif

// Blocks of bytes, which the processor works on at once when a program runs. A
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

#if defined(__AVX512BW__) && defined(__AVX512VL__)
#define NOTRE_HAS_MASKS

/// Loads the bytes of a block whose bits are set, and 0 for the others. Those
/// may be where the program can't read.
NOTRE_FORCE_INLINE block<32> load_some(const unsigned char *from,
                                       std::uint32_t which) {
  using chars = block_type<32, char>::type;
#ifdef __clang__
  const auto *source = reinterpret_cast<const chars *>(from);
#else
  const auto *source = reinterpret_cast<const char *>(from);
#endif
  return reinterpret_cast<block<32>>(
      __builtin_ia32_loaddquqi256_mask(source, chars{}, which));
}

/// A bit for each place that is 0, but only where the other bits are set.
NOTRE_FORCE_INLINE std::uint32_t zeros_of(block<32> here, std::uint32_t which) {
  using chars = block_type<32, char>::type;
  return __builtin_ia32_cmpb256_mask(reinterpret_cast<chars>(here), chars{}, 0,
                                     which);
}

/// Adds the bits in which two blocks differ, all in one step.
NOTRE_FORCE_INLINE block<32> add_difference(block<32> to, block<32> one,
                                            block<32> other) {
  using ints = block_type<32, int>::type;
  constexpr int how = 0xF0 | (0xCC ^ 0xAA); // to | (one ^ other)
  return reinterpret_cast<block<32>>(__builtin_ia32_pternlogd256_mask(
      reinterpret_cast<ints>(to), reinterpret_cast<ints>(one),
      reinterpret_cast<ints>(other), how, static_cast<unsigned char>(0xFF)));
}
#endif
#elif defined(NOTRE_HAS_INTRINSICS)
// MSVC has the instructions as functions, but no operators for blocks.
inline constexpr int widest_block = 16;

struct bytes_16 {
  __m128i all;

  friend NOTRE_FORCE_INLINE bytes_16 operator|(bytes_16 one, bytes_16 other) {
    return {_mm_or_si128(one.all, other.all)};
  }
  friend NOTRE_FORCE_INLINE bytes_16 operator&(bytes_16 one, bytes_16 other) {
    return {_mm_and_si128(one.all, other.all)};
  }
  friend NOTRE_FORCE_INLINE bytes_16 operator-(bytes_16 one, bytes_16 other) {
    return {_mm_sub_epi8(one.all, other.all)};
  }
  friend NOTRE_FORCE_INLINE bytes_16 operator==(bytes_16 one, bytes_16 other) {
    return {_mm_cmpeq_epi8(one.all, other.all)};
  }
  friend NOTRE_FORCE_INLINE bytes_16 operator<=(bytes_16 one, bytes_16 other) {
    return {_mm_cmpeq_epi8(_mm_min_epu8(one.all, other.all), one.all)};
  }
  NOTRE_FORCE_INLINE void operator|=(bytes_16 other) { *this = *this | other; }
};

template <int> using block = bytes_16;
template <int> using places = bytes_16;

template <int> NOTRE_FORCE_INLINE bytes_16 load(const unsigned char *from) {
  return {_mm_loadu_si128(reinterpret_cast<const __m128i *>(from))};
}

template <int> NOTRE_FORCE_INLINE bytes_16 spread(int byte) {
  return {_mm_set1_epi8(static_cast<char>(byte))};
}

template <int> NOTRE_FORCE_INLINE std::uint32_t bits_of(bytes_16 found) {
  return static_cast<std::uint32_t>(_mm_movemask_epi8(found.all));
}

template <int, typename... Blocks>
NOTRE_FORCE_INLINE bytes_16 least(bytes_16 one, Blocks... others) {
  ((one.all = _mm_min_epu8(one.all, others.all)), ...);
  return one;
}

NOTRE_FORCE_INLINE int first_of(std::uint32_t bits) {
  return std::countr_zero(bits);
}

NOTRE_FORCE_INLINE int zeros_after(std::uint32_t bits) {
  return std::countl_zero(bits);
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

#ifndef NOTRE_HAS_INTRINSICS
/// The least of the bytes that some blocks have at each place.
template <int Width, typename... Blocks>
NOTRE_FORCE_INLINE block<Width> least(block<Width> one, Blocks... others) {
  ((one = one < others ? one : others), ...);
  return one;
}
#endif

/// Says for each place of a block whether its byte is in a range.
template <int Width>
NOTRE_FORCE_INLINE places<Width> is_in(byte_range one, block<Width> here) {
  return static_cast<block<Width>>((here | spread<Width>(one.bits)) -
                                   spread<Width>(one.low)) <=
         spread<Width>(one.high - one.low);
}

} // namespace notre::detail

#endif
