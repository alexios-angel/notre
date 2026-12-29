#ifndef NOTRE__MATCHING__HPP
#define NOTRE__MATCHING__HPP

#include "callouts.hpp"
#include "return_type.hpp"
#include "table.hpp"

// Finds a pattern in a subject, and makes the result that the user gets.

namespace notre {
namespace detail {

/// What a call looks for.
enum class goal {
  match,       ///< whether the pattern matches the whole subject
  starts_with, ///< a match that begins where the search begins
  search       ///< the first match from there on
};

/// The type of the result for a group of the table T.
template <const auto &T, int I> constexpr auto make_group_result() {
  constexpr node me = T.nodes[I];
  if constexpr (me.b == none) {
    return captured_content<static_cast<size_t>(me.a)>{};
  } else {
    return captured_content<static_cast<size_t>(me.a), name_of<T, me.b>>{};
  }
}

/// A pattern for matching, whether it was read or written as a type.
template <typename RE> struct matcher {
  static constexpr const auto &table = pattern_of<RE>::table;
  static constexpr auto groups = make_list<table, list_groups>();
  using group_indices = std::make_integer_sequence<int, groups.count>;

  template <typename ResultIterator, int... Is>
  static constexpr auto make_result(std::integer_sequence<int, Is...>) {
    return regex_results<
        ResultIterator,
        decltype(make_group_result<table, groups.at[Is]>())...>{};
  }

  /// Puts what the machine has found into a result.
  template <typename Result, typename It, int... Is>
  static constexpr void fill(Result &result, const slot<It> *found,
                             std::integer_sequence<int, Is...>) {
    result.set_start_mark(found[0].at).set_end_mark(found[1].at).matched();
    (fill_group<table.nodes[groups.at[Is]].a>(result, found), ...);
  }

  template <int Number, typename Result, typename It>
  static constexpr void fill_group(Result &result, const slot<It> *found) {
    if (found[2 * Number + 1].n != 0) {
      result.template start_capture<Number>(found[2 * Number].at);
      result.template end_capture<Number>(found[2 * Number + 1].at);
    }
  }

  /// Says what a pattern needs that the subject can't do.
  template <typename It> static constexpr void check_iterator() {
    static_assert(goes_back<It> || !has_part(table.view(), part::word_edge),
                  "To use boundary in regex you need to provide bidirectional "
                  "iterator or range.");
    static_assert(goes_back<It> || !has_part(table.view(), part::back),
                  "to use lookbehind you must provide bi-directional iterator");
  }
};

constexpr unsigned char get_mode(flags how) {
  return static_cast<unsigned char>((how.case_insensitive ? folds : 0) |
                                    (how.multiline ? lines | dot_line : 0));
}

/// The type of what a search for a pattern gives.
template <typename ResultIterator, typename RE>
using return_type = decltype(matcher<RE>::template make_result<ResultIterator>(
    typename matcher<RE>::group_indices()));

/// Looks for a pattern from a place of the subject on. Behind an empty match,
/// an empty match at that place would be the same again, so it doesn't count.
template <typename RE, typename Modifier, typename ResultIterator, typename It,
          typename End>
constexpr auto find(goal what, It begin, It from, End end,
                    bool is_behind_empty = false) {
  using pattern = matcher<RE>;
  using caller = callout_caller_for<pattern::table, Modifier>;
  pattern::template check_iterator<It>();
  slot<It> found[2 * pattern::table.count.groups + 2]{};
  return_type<ResultIterator, RE> result;
  const options how{get_mode(flags(Modifier())), what == goal::match,
                    is_behind_empty};
  if (run_machine<caller>(pattern::table.view(),
                          subject<It, End>{begin, from, end}, how,
                          what == goal::search, found)) {
    pattern::fill(result, found, typename pattern::group_indices());
  }
  return result;
}

} // namespace detail
} // namespace notre

#endif
