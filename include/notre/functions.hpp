#ifndef NOTRE_FUNCTIONS_HPP
#define NOTRE_FUNCTIONS_HPP

#include "flags_and_modes.hpp"
#include "regex_builder.hpp"
#include "regular_expression.hpp"
#include "replacing.hpp"

// What users call. Every function takes a pattern and, behind it, options such
// as case_insensitive. The subject can be a string or string_view of any kind
// of characters, a C string, a range of characters, or two iterators.

namespace notre {
namespace detail {

template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input, typename Method,
          typename... Modifiers>
using regex_for = regular_expression<typename regex_builder<input>::type,
                                     Method, ctll::list<Modifiers...>>;

template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input,
          NOTRE_REGEX_TEMPLATE_COPY_TYPE text, typename... Modifiers>
using replacer_for = replacer<typename regex_builder<input>::type, text,
                              ctll::list<Modifiers...>>;

} // namespace detail

/// Matches the whole subject: match<"[a-z]+">("abc") is true.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto match =
    detail::regex_for<input, match_method, singleline, Modifiers...>();

/// Finds the first match in the subject.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto search =
    detail::regex_for<input, search_method, singleline, Modifiers...>();

/// Finds a match that begins where the subject begins.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto starts_with =
    detail::regex_for<input, starts_with_method, singleline, Modifiers...>();

/// Gives a range of all matches. Each is found when a loop comes to it.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto search_all =
    detail::regex_for<input, range_method, singleline, Modifiers...>();

/// The old name of search_all.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
[[deprecated("use search_all")]] constexpr auto range =
    detail::regex_for<input, range_method, singleline, Modifiers...>();

/// Counts all matches: count<"an">("banana") is 2.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto count =
    detail::regex_for<input, count_method, singleline, Modifiers...>();

/// Gives a range of the pieces between the matches.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto split =
    detail::regex_for<input, split_method, singleline, Modifiers...>();

/// Gives a range of matches of which each begins where the one before it ends.
/// It stops at the first place where nothing matches.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto tokenize =
    detail::regex_for<input, tokenize_method, singleline, Modifiers...>();

/// Gives a std::string with a new text in the place of each match. The new text
/// can have groups: replace_all<"(.)(.)", "$2$1">("abcd") is "badc".
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input,
                       NOTRE_REGEX_INPUT_TYPE text, typename... Modifiers>
constexpr auto replace_all =
    detail::replacer_for<input, text, singleline, Modifiers...>();

/// Gives an iterator that goes from match to match, until it is equal to
/// sentinel.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto iterator =
    detail::regex_for<input, iterator_method, singleline, Modifiers...>();

/// The end of every iterator.
NOTRE_EXPORT inline constexpr auto sentinel = regex_end_iterator();

// The same functions for texts with lines: ^ and $ match at the begin and end
// of each line, and . doesn't match a line end.

/// Matches the whole subject, line by line.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_match =
    detail::regex_for<input, match_method, multiline, Modifiers...>();

/// Finds the first match in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_search =
    detail::regex_for<input, search_method, multiline, Modifiers...>();

/// Finds a match that begins where a subject with lines begins.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_starts_with =
    detail::regex_for<input, starts_with_method, multiline, Modifiers...>();

/// Gives a range of all matches in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_search_all =
    detail::regex_for<input, range_method, multiline, Modifiers...>();

/// The old name of multiline_search_all.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
[[deprecated("use multiline_search_all")]] constexpr auto multiline_range =
    detail::regex_for<input, range_method, multiline, Modifiers...>();

/// Counts all matches in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_count =
    detail::regex_for<input, count_method, multiline, Modifiers...>();

/// Gives a range of the pieces between the matches in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_split =
    detail::regex_for<input, split_method, multiline, Modifiers...>();

/// Gives a range of matches that follow each other in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_tokenize =
    detail::regex_for<input, tokenize_method, multiline, Modifiers...>();

/// Puts a new text in the place of each match in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input,
                       NOTRE_REGEX_INPUT_TYPE text, typename... Modifiers>
constexpr auto multiline_replace_all =
    detail::replacer_for<input, text, multiline, Modifiers...>();

/// Gives an iterator over the matches in a subject with lines.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename... Modifiers>
constexpr auto multiline_iterator =
    detail::regex_for<input, iterator_method, multiline, Modifiers...>();

/// The same as sentinel.
NOTRE_EXPORT inline constexpr auto multiline_sentinel = regex_end_iterator();

/// Gives a pattern as an object, which has all functions that need nothing but
/// a pattern as members: re<"[a-z]+">().match("abc").
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE input, typename Method = void>
constexpr auto re() noexcept {
  return regular_expression<typename regex_builder<input>::type, Method>();
}

#if !NOTRE_CNTTP_COMPILER_CHECK

/// The text of a pattern, for a variable that is given to a function:
/// static constexpr notre::pattern letters = "[a-z]+";
template <typename CharT, size_t N>
class pattern : public ctll::fixed_string<N> {
public:
  constexpr pattern(const CharT (&input)[N]) noexcept
      : ctll::fixed_string<N>(input) {}
};

template <typename CharT, size_t N>
pattern(const CharT (&)[N]) -> pattern<CharT, N>;

/// The same with another name.
template <typename CharT, size_t N>
class fixed_string : public ctll::fixed_string<N> {
public:
  constexpr fixed_string(const CharT (&input)[N]) noexcept
      : ctll::fixed_string<N>(input) {}
};

template <typename CharT, size_t N>
fixed_string(const CharT (&)[N]) -> fixed_string<CharT, N>;

#endif

} // namespace notre

#endif
