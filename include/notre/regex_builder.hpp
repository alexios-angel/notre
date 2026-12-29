#ifndef NOTRE__REGEX_BUILDER__HPP
#define NOTRE__REGEX_BUILDER__HPP

#include "pcre_parser.hpp"
#include "source_position.hpp"
#include "utility.hpp"

// Turns the text of a pattern into a type. When the text has a mistake, the
// compiler says so, and where.

// How a pattern is given to a template: as itself, or before C++20 as a
// variable.
#if NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_REGEX_INPUT_TYPE ctll::fixed_string
#define NOTRE_REGEX_TEMPLATE_COPY_TYPE auto
#else
#define NOTRE_REGEX_INPUT_TYPE const auto &
#define NOTRE_REGEX_TEMPLATE_COPY_TYPE const auto &
#endif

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
  using result =
      typename ctll::parser<pcre, _input,
                            pcre_actions>::template output<pcre_context<>>;

  /// The place of a mistake.
  static constexpr size_t n =
      result::is_correct ? ~static_cast<size_t>(0) : result::position;
  static constexpr bool syntax_ok = result::is_correct;

  // The place comes first, for clang goes no further than the first assertion
  // that fails.
#ifdef NOTRE_VERBOSE_ERRORS
  static_assert(syntax_ok ||
                verbose_regex_error<
                    n, detail::find_position(_input, n).line,
                    detail::find_position(_input, n).column>::instantiated);
#endif
  static_assert(syntax_ok || problem_at_position<n>{});
  static_assert(syntax_ok,
                "notre: the regular expression has a syntax error. The N in "
                "problem_at_position<N> above is its place. "
                "notre::error_message<pattern>() shows it in the pattern, and "
                "with NOTRE_VERBOSE_ERRORS its line and column are shown "
                "here.");

  using type =
      ctll::conditional<syntax_ok, detail::parsed<result::pattern>, reject>;
};

} // namespace notre

#endif
