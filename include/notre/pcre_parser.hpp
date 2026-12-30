#ifndef NOTRE_PCRE_PARSER_HPP
#define NOTRE_PCRE_PARSER_HPP

#include "ast.hpp"
#include "reader.hpp"

// What CTRE's parser gives, made by the reader of patterns. Programs that ask
// ctll::parser for the types of a pattern go on as before.

// How a function takes a pattern: as itself, or before C++20 as a variable. It
// hands it on to templates that take a copy.
#if NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_REGEX_INPUT_TYPE ctll::fixed_string
#define NOTRE_REGEX_TEMPLATE_COPY_TYPE auto
#else
#define NOTRE_REGEX_INPUT_TYPE const auto &
#define NOTRE_REGEX_TEMPLATE_COPY_TYPE const auto &
#endif

namespace notre {

/// Tells ctll::parser to check the meaning of a pattern too, and not only its
/// syntax: whether it has the groups and properties that it names.
struct pcre_actions {};

template <size_t Counter> struct pcre_parameters {
  static constexpr size_t current_counter = Counter;
};

template <typename Stack = ctll::list<>,
          typename Parameters = pcre_parameters<0>,
          typename Mode = ctll::list<>>
struct pcre_context {
  using stack_type = Stack;
  using parameters_type = Parameters;
  using mode_list = Mode;
};

namespace detail {

template <const auto &P, int I> constexpr bool is_unknown_property() {
  if constexpr (P.items[I].kind == item_kind::property) {
    constexpr int name = static_cast<int>(P.items[I].low);
    return std::is_same_v<decltype(make_property_type<P, name>()), reject>;
  } else {
    return false;
  }
}

/// The place of the first property that doesn't exist, or none.
template <const auto &P, int... Is>
constexpr int find_unknown_property(std::integer_sequence<int, Is...>) {
  int found = none;
  static_cast<void>(((is_unknown_property<P, Is>() &&
                      (found = static_cast<int>(P.items[Is].high), true)) ||
                     ...));
  return found;
}

/// The result of ctll::parser. Its types are made only when they are used.
template <const auto &P> struct parsed_types {
  using stack_type = ctll::list<ast<P>>;
  using parameters_type = pcre_parameters<static_cast<size_t>(P.count.groups)>;
  using mode_list = ctll::list<>;
};

/// The place of the first mistake, or none. Without actions, a pattern may name
/// groups and properties that don't exist.
template <const auto &P, bool HasActions> constexpr int find_problem() {
  if constexpr (!HasActions && P.grammatical) {
    return none;
  } else if constexpr (P.problem == none && P.count.properties > 0) {
    return find_unknown_property<P>(
        std::make_integer_sequence<int, P.count.items>());
  } else {
    return P.problem;
  }
}

template <const auto &P, bool HasActions> struct parse_result {
  static constexpr int problem = find_problem<P, HasActions>();
  static constexpr bool is_correct = problem == none;
  static constexpr size_t position =
      static_cast<size_t>(is_correct ? P.size : problem);
  /// What is wrong at this position.
  static constexpr const char *reason =
      P.problem == none ? "there is no such property" : P.reason;
  using output_type = parsed_types<P>;
  static constexpr const auto &pattern = P;

  constexpr operator bool() const noexcept { return is_correct; }
};

/// How much room a pattern needs. MSVC takes kilobytes for each element of an
/// array, so with it a long text is worth a look. Others would only lose time.
template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input> constexpr room find_room() {
  constexpr auto size = static_cast<int>(input.size());
#if defined(_MSC_VER) && !defined(__clang__)
  constexpr bool is_worth_it = size > 200;
#else
  constexpr bool is_worth_it = false;
#endif
  if constexpr (is_worth_it) {
    const auto text = input;
    return find_room(text.begin(), size);
  } else {
    return {most_parts<size>, size + 8};
  }
}

/// Reads a pattern.
template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input> constexpr auto read_text() {
  const auto text = input;
  constexpr auto size = static_cast<int>(input.size());
  constexpr room needed = find_room<input>();
  return read<size, needed.parts, needed.groups>(text.begin(), size,
                                                 text.correct());
}

template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input> struct text_reader {
  static constexpr auto pattern = read_text<input>();
};

/// What the reader has found in a pattern.
template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input, bool HasActions = true>
using outcome = parse_result<text_reader<input>::pattern, HasActions>;

} // namespace detail
} // namespace notre

namespace ctll {

template <CTLL_PARSER_INPUT_TYPE input, typename ActionSelector,
          bool IgnoreUnknownActions>
struct parser<notre::pcre, input, ActionSelector, IgnoreUnknownActions> {
  template <typename = empty_subject>
  using output =
      notre::detail::outcome<input,
                             !std::is_same_v<ActionSelector, empty_actions>>;
  template <typename Subject = empty_subject>
  static constexpr bool correct_with = output<Subject>::is_correct;
};

} // namespace ctll

#endif
