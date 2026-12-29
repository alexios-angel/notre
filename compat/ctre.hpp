// The header, namespace, macros and literals of CTRE, made of notre's. With
// this folder in front, a program that was written for CTRE needs no change.
#ifndef NOTRE_COMPAT_CTRE_HPP
#define NOTRE_COMPAT_CTRE_HPP

#ifdef CTRE_ENABLE_LITERALS
#define NOTRE_ENABLE_LITERALS
#endif
#ifdef CTRE_STRING_IS_UTF8
#define NOTRE_STRING_IS_UTF8
#endif
// Some patterns have mistakes that CTRE doesn't see, and notre does.
#define NOTRE_READS_LIKE_CTRE

#include <notre.hpp>

// These come with CTRE's header, but not with notre's.
#include <iterator>
#include <limits>
#include <string>
#include <tuple>

#define CTRE_CNTTP_COMPILER_CHECK NOTRE_CNTTP_COMPILER_CHECK
#define CTRE_REGEX_INPUT_TYPE NOTRE_REGEX_INPUT_TYPE
#define CTRE_REGEX_TEMPLATE_COPY_TYPE NOTRE_REGEX_TEMPLATE_COPY_TYPE
#define CTRE_EXPORT NOTRE_EXPORT
#define CTRE_FORCE_INLINE NOTRE_FORCE_INLINE
#define CTRE_FLATTEN NOTRE_FLATTEN
#define CTRE_LIKELY NOTRE_LIKELY
#define CTRE_UNLIKELY NOTRE_UNLIKELY
#ifdef NOTRE_ENABLE_UTF8_RANGE
#define CTRE_ENABLE_UTF8_RANGE
#endif

namespace ctre = notre;

#ifdef NOTRE_ENABLE_LITERALS
#ifndef CTRE_ENABLE_LITERALS
#define CTRE_ENABLE_LITERALS
#endif

#if NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_COMPAT_LITERAL(ctre_name, notre_name)                            \
  template <ctll::fixed_string input>                                          \
  constexpr auto operator""##ctre_name() noexcept {                            \
    return operator""##notre_name<input>();                                    \
  }
#else
#define NOTRE_COMPAT_LITERAL(ctre_name, notre_name)                            \
  template <typename CharT, CharT... units>                                    \
  constexpr auto operator""##ctre_name() noexcept {                            \
    return operator""##notre_name<CharT, units...>();                          \
  }
#endif

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-string-literal-operator-template"
#endif

namespace notre::literals {
NOTRE_COMPAT_LITERAL(_ctre, _notre)
#if !NOTRE_CNTTP_COMPILER_CHECK
NOTRE_COMPAT_LITERAL(_ctre_id, _notre_id)
#endif
} // namespace notre::literals

namespace notre::test_literals {
NOTRE_COMPAT_LITERAL(_ctre_test, _notre_test)
NOTRE_COMPAT_LITERAL(_ctre_gen, _notre_gen)
NOTRE_COMPAT_LITERAL(_ctre_syntax, _notre_syntax)
} // namespace notre::test_literals

#ifdef __clang__
#pragma clang diagnostic pop
#endif

#undef NOTRE_COMPAT_LITERAL
#endif // NOTRE_ENABLE_LITERALS

#endif
