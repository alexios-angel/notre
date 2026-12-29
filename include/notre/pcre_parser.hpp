#ifndef NOTRE__PCRE_PARSER__HPP
#define NOTRE__PCRE_PARSER__HPP

#include "ast.hpp"
#include "reader.hpp"

// What CTRE's parser gives, made by the reader of patterns. Programs that ask
// ctll::parser for the types of a pattern go on as before.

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

template <const auto &P, int I> constexpr bool is_known_item() {
  if constexpr (P.items[I].kind == item_kind::property) {
    constexpr int name = static_cast<int>(P.items[I].low);
    return !std::is_same_v<decltype(make_property_type<P, name>()), reject>;
  } else {
    return true;
  }
}

template <const auto &P, int... Is>
constexpr bool knows_items(std::integer_sequence<int, Is...>) {
  return (is_known_item<P, Is>() && ...);
}

/// The result of ctll::parser. Its types are made only when they are used.
template <const auto &P> struct parsed_types {
  using stack_type = ctll::list<ast<P>>;
  using parameters_type = pcre_parameters<static_cast<size_t>(P.count.groups)>;
  using mode_list = ctll::list<>;
};

template <const auto &P, bool HasActions> constexpr bool is_correct_pattern() {
  if constexpr (HasActions && P.problem == none) {
    return knows_items<P>(std::make_integer_sequence<int, P.count.items>());
  } else {
    return P.grammatical && !HasActions;
  }
}

template <const auto &P, bool HasActions> struct parse_result {
  static constexpr bool is_correct = is_correct_pattern<P, HasActions>();
  static constexpr size_t position =
      static_cast<size_t>(P.problem == none ? P.size : P.problem);
  using output_type = parsed_types<P>;
  static constexpr const auto &pattern = P;

  constexpr operator bool() const noexcept { return is_correct; }
};

} // namespace detail
} // namespace notre

namespace ctll {

#if CTLL_CNTTP_COMPILER_CHECK
template <ctll::fixed_string input, typename ActionSelector,
          bool IgnoreUnknownActions>
#else
template <const auto &input, typename ActionSelector, bool IgnoreUnknownActions>
#endif
struct parser<notre::pcre, input, ActionSelector, IgnoreUnknownActions> {
  static constexpr auto pattern =
      notre::detail::read<static_cast<int>(input.size())>(
          input.begin(), static_cast<int>(input.size()), input.correct());

  template <typename = empty_subject>
  using output = notre::detail::parse_result<
      pattern, !std::is_same_v<ActionSelector, empty_actions>>;
  template <typename Subject = empty_subject>
  static constexpr bool correct_with = output<Subject>::is_correct;
};

} // namespace ctll

#endif
