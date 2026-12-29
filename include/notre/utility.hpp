#ifndef NOTRE__UTILITY__HPP
#define NOTRE__UTILITY__HPP

#include "../ctll/utilities.hpp"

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

// How far a match may go while the compiler does it. Compilers have limits of
// their own, but their messages don't say what to do.
#ifndef NOTRE_MAX_CONSTEXPR_STEPS
#define NOTRE_MAX_CONSTEXPR_STEPS 50000
#endif

namespace notre {

/// std::is_constant_evaluated() for C++17 too.
constexpr bool is_constant_evaluated() noexcept {
  return __builtin_is_constant_evaluated();
}

} // namespace notre

#ifdef _MSC_VER
#define NOTRE_FORCE_INLINE __forceinline
#if __has_cpp_attribute(msvc::flatten)
#define NOTRE_FLATTEN [[msvc::flatten]]
#elif _MSC_VER >= 1930 && !defined(__clang__)
#define NOTRE_FLATTEN [[msvc::flatten]]
#else
#define NOTRE_FLATTEN
#endif
#else
#define NOTRE_FORCE_INLINE inline __attribute__((always_inline))
#define NOTRE_FLATTEN __attribute__((flatten))
#endif

#endif
