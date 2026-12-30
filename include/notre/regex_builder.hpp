#ifndef NOTRE_REGEX_BUILDER_HPP
#define NOTRE_REGEX_BUILDER_HPP

#include "diagnostics.hpp"

// Turns the text of a pattern into a type. When the text has a mistake, the
// compiler says so, and where.

namespace notre {

/// Shows the place of a mistake in the message of a compiler. That is why it
/// has no definition for any place.
template <size_t> struct problem_at_position;

/// There is no mistake.
template <> struct problem_at_position<~static_cast<size_t>(0)> {
  constexpr operator bool() const noexcept { return true; }
};

#ifdef NOTRE_VERBOSE_ERRORS
/// Shows the line and column, too.
template <size_t Position, size_t Line, size_t Column>
struct verbose_regex_error {
  static constexpr bool instantiated = true;
  static_assert(Position == ~static_cast<size_t>(0),
                "notre: the regular expression has a syntax error. Its "
                "position, line and column are the template arguments of "
                "verbose_regex_error<...> in this message.");
};
#endif

/// Reads a pattern. The type of what is read is `type`.
template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input> struct regex_builder {
  static constexpr auto _input = input;
  using result = detail::outcome<_input>;

  /// The place of a mistake.
  static constexpr size_t n =
      result::is_correct ? ~static_cast<size_t>(0) : result::position;
  static constexpr bool syntax_ok = result::is_correct;
  /// The same. It is short because clang shows this name in front of notre's
  /// own message.
  static constexpr bool valid = syntax_ok;

#if __cpp_static_assert >= 202306L || __GNUC__ >= 14 ||                        \
    (defined(__clang__) && __clang_major__ >= 20 &&                            \
     !defined(__apple_build_version__))
  // Before C++26, such a message is an extension of GCC and clang. Apple counts
  // the versions of its clang in another way.
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wc++26-extensions"
#endif
  static_assert(valid, error_message<input>());
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif
#else
#ifdef NOTRE_VERBOSE_ERRORS
  static_assert(valid ||
                verbose_regex_error<
                    n, detail::find_position(_input, n).line,
                    detail::find_position(_input, n).column>::instantiated);
#endif
  static_assert(valid || problem_at_position<n>{});
  static_assert(valid,
                "notre: the regular expression has a syntax error. The N in "
                "problem_at_position<N> above is its place. "
                "notre::error_message<pattern>() shows it in the pattern, and "
                "with NOTRE_VERBOSE_ERRORS its line and column are shown "
                "here.");
#endif

  using type =
      ctll::conditional<syntax_ok, detail::parsed<result::pattern>, reject>;
};

} // namespace notre

#endif
