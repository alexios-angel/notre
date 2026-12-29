#ifndef NOTRE__LITERALS__HPP
#define NOTRE__LITERALS__HPP

#include "id.hpp"
#include "regex_builder.hpp"
#include "regular_expression.hpp"

// Patterns as literals, as in "[a-z]+"_notre.match(text).

// In C++20 the operator of a literal gets the whole text as one argument.
// Before that, clang and GCC can give it character by character, but the
// standard doesn't know this. GCC warns about it, so there a program has to ask
// for literals with NOTRE_ENABLE_LITERALS.
#if !defined(NOTRE_ENABLE_LITERALS) && !defined(__EDG__) &&                    \
    (NOTRE_CNTTP_COMPILER_CHECK || defined(__clang__))
#define NOTRE_ENABLE_LITERALS
#endif

#if defined(NOTRE_ENABLE_LITERALS) && !defined(__EDG__)

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-string-literal-operator-template"
#endif

#if NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_LITERAL template <ctll::fixed_string input>
#define NOTRE_LITERAL_TEXT input
#else
#define NOTRE_LITERAL template <typename CharT, CharT... units>
#define NOTRE_LITERAL_TEXT _fixed_string_reference<CharT, units...>
#endif

namespace notre {

#if !NOTRE_CNTTP_COMPILER_CHECK
template <typename CharT, CharT... units>
inline constexpr auto _fixed_string_reference =
    ctll::fixed_string<sizeof...(units)>({units...});
#endif

namespace literals {

/// A pattern as an object, which has all functions as members.
NOTRE_LITERAL constexpr auto operator""_notre() noexcept {
  return regular_expression<typename regex_builder<NOTRE_LITERAL_TEXT>::type>();
}

#if !NOTRE_CNTTP_COMPILER_CHECK
/// The name of a group.
NOTRE_LITERAL constexpr auto operator""_notre_id() noexcept {
  return id<units...>();
}
#endif

} // namespace literals

// What tests ask about a pattern.
namespace test_literals {

/// Whether the text is a pattern. It can still name groups and properties that
/// don't exist.
NOTRE_LITERAL constexpr auto operator""_notre_test() noexcept {
  return ctll::parser<pcre, NOTRE_LITERAL_TEXT>::template correct_with<>;
}

/// Whether the text is a pattern without any mistake.
NOTRE_LITERAL constexpr auto operator""_notre_syntax() noexcept {
  return ctll::parser<pcre, NOTRE_LITERAL_TEXT,
                      pcre_actions>::template correct_with<pcre_context<>>;
}

/// What a pattern is made of, as a list of types.
NOTRE_LITERAL constexpr auto operator""_notre_gen() noexcept {
  using result = typename regex_builder<NOTRE_LITERAL_TEXT>::result;
  return typename result::output_type::stack_type();
}

} // namespace test_literals
} // namespace notre

#undef NOTRE_LITERAL
#undef NOTRE_LITERAL_TEXT

#ifdef __clang__
#pragma clang diagnostic pop
#endif

#endif

#endif
