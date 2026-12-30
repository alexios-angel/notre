#ifndef NOTRE_UTILITY_HPP
#define NOTRE_UTILITY_HPP

#include "../ctll/utilities.hpp"

#ifndef NOTRE_IN_A_MODULE
// This has all that is needed for iterators in every standard library. The
// header <iterator> has streams, too, which cost a compiler a twelfth of all
// the time that it needs for this library.
#include <string_view>
// Without this, what notre knows about iterators would depend on what else was
// included before.
#if __has_include(<version>)
#include <version>
#endif
#endif

#define NOTRE_CNTTP_COMPILER_CHECK CTLL_CNTTP_COMPILER_CHECK

#ifdef NOTRE_IN_A_MODULE
#define NOTRE_EXPORT export
#else
#define NOTRE_EXPORT
#endif

#if __GNUC__ > 9
#if __has_cpp_attribute(likely)
#define NOTRE_LIKELY [[likely]]
#else
#define NOTRE_LIKELY
#endif

#if __has_cpp_attribute(unlikely)
#define NOTRE_UNLIKELY [[unlikely]]
#else
#define NOTRE_UNLIKELY
#endif
#else
#define NOTRE_LIKELY
#define NOTRE_UNLIKELY
#endif

// How many steps a match may take while the compiler does it. Compilers have
// limits of their own, but their messages don't say which pattern it was. Clang
// and MSVC would stop after about 20,000 steps, unless -fconstexpr-steps or
// /constexpr:steps allows more.
#ifndef NOTRE_MAX_CONSTEXPR_STEPS
#if defined(__clang__) || defined(_MSC_VER)
#define NOTRE_MAX_CONSTEXPR_STEPS 15000
#else
#define NOTRE_MAX_CONSTEXPR_STEPS 50000
#endif
#endif

namespace notre {

/// std::is_constant_evaluated() for C++17 too.
constexpr bool is_constant_evaluated() noexcept {
  return __builtin_is_constant_evaluated();
}

} // namespace notre

#ifdef _MSC_VER
#define NOTRE_FORCE_INLINE __forceinline
#define NOTRE_NEVER_INLINE __declspec(noinline)
#if __has_cpp_attribute(msvc::flatten)
#define NOTRE_FLATTEN [[msvc::flatten]]
#elif _MSC_VER >= 1930 && !defined(__clang__)
#define NOTRE_FLATTEN [[msvc::flatten]]
#else
#define NOTRE_FLATTEN
#endif
#else
#define NOTRE_FORCE_INLINE inline __attribute__((always_inline))
#define NOTRE_NEVER_INLINE __attribute__((noinline))
#define NOTRE_FLATTEN __attribute__((flatten))
#endif

// Functions that are parts of a whole. GCC would work on each part again
// wherever it puts it, so it has to put all of them together at once. Other
// compilers put the whole into its caller, too, so that no name with the whole
// pattern in it is left in the object file. MSVC has to choose by itself, for
// else a pattern of 400 characters takes it a minute instead of four seconds.
// Only short patterns are put together for it, up to so many parts.
#if defined(__GNUC__) && !defined(__clang__)
#define NOTRE_PART inline
#define NOTRE_WHOLE NOTRE_FLATTEN
#define NOTRE_MOST_FLAT_PARTS 0
#elif defined(_MSC_VER) && !defined(__clang__)
#define NOTRE_PART inline
#define NOTRE_WHOLE
#define NOTRE_MOST_FLAT_PARTS 40
#else
#define NOTRE_PART NOTRE_FORCE_INLINE
#define NOTRE_WHOLE NOTRE_FORCE_INLINE
#define NOTRE_MOST_FLAT_PARTS 0
#endif

// A program can have files that were compiled with different flags. Where two
// of them have a function of one name, the linker keeps only one. So a file for
// every processor could get code from a file for AVX2. That is why the flags
// are in the names of all functions that match, or of a type in them. They are
// not in the types of results, which files may want to give to each other.
#ifdef NOTRE_NO_SIMD
#define NOTRE_BLOCKS "no_simd"
#else
#define NOTRE_BLOCKS "simd"
#endif

// NOTRE_HAS(macro) is "1" when the macro is defined as 1, else "0": only then
// NOTRE_COMMA_1 puts the "1" where NOTRE_SECOND looks.
#define NOTRE_COMMA_1 ,
#define NOTRE_SECOND(a, b, ...) b
#define NOTRE_PICK(comma) NOTRE_SECOND(comma "1", "0", )
#define NOTRE_LOOK_UP(value) NOTRE_PICK(NOTRE_COMMA_##value)
#define NOTRE_HAS(macro) NOTRE_LOOK_UP(macro)

// The sets of instructions that compilers use for code like this. Names get
// longer only when there is one that not every x86-64 has.
#define NOTRE_SSE                                                              \
  NOTRE_HAS(__SSE3__)                                                          \
  NOTRE_HAS(__SSSE3__) NOTRE_HAS(__SSE4_1__) NOTRE_HAS(__SSE4_2__)
#define NOTRE_BITS                                                             \
  NOTRE_HAS(__POPCNT__)                                                        \
  NOTRE_HAS(__LZCNT__) NOTRE_HAS(__BMI__) NOTRE_HAS(__BMI2__)
#define NOTRE_AVX NOTRE_HAS(__AVX__) NOTRE_HAS(__AVX2__) NOTRE_HAS(__APX_F__)
#define NOTRE_AVX512                                                           \
  NOTRE_HAS(__AVX512F__)                                                       \
  NOTRE_HAS(__AVX512DQ__) NOTRE_HAS(__AVX512BW__) NOTRE_HAS(__AVX512VL__)
#define NOTRE_NEWER                                                            \
  NOTRE_HAS(__AVX512VBMI__) NOTRE_HAS(__AVX512VBMI2__) NOTRE_HAS(__GFNI__)

#if defined(__GNUC__) &&                                                       \
    (defined(NOTRE_NO_SIMD) || defined(__SSE3__) || defined(__POPCNT__) ||     \
     defined(__LZCNT__) || defined(__BMI__) || defined(__BMI2__) ||            \
     defined(__GFNI__))
#define NOTRE_PER_PROCESSOR                                                    \
  __attribute__((abi_tag(                                                      \
      NOTRE_BLOCKS NOTRE_SSE NOTRE_BITS NOTRE_AVX NOTRE_AVX512 NOTRE_NEWER)))
#else
#define NOTRE_PER_PROCESSOR
#endif

#endif
