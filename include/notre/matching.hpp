#ifndef NOTRE__MATCHING__HPP
#define NOTRE__MATCHING__HPP

#include "callouts.hpp"
#include "return_type.hpp"
#include "searching.hpp"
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

  /// Puts what compiled code has found into a result.
  template <typename Result, typename It, int... Is>
  static constexpr void fill(Result &result, It start,
                             const state<It, table.count.groups> &found,
                             std::integer_sequence<int, Is...>) {
    result.set_start_mark(start).set_end_mark(found.here).matched();
    (fill_group<table.nodes[groups.at[Is]].a>(
         result, found.groups[table.nodes[groups.at[Is]].a - 1]),
     ...);
  }

  template <int Number, typename Result, typename It>
  static constexpr void fill_group(Result &result,
                                   const group_state<It> &found) {
    if (found.is_set != 0) {
      result.template start_capture<Number>(found.begin);
      result.template end_capture<Number>(found.end);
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

/// The plan for a whole pattern. A long one is left to the machine, for else
/// compilers would take long for it.
template <const auto &T, unsigned char Mode, bool ToEnd>
constexpr part_plan make_whole_plan() {
  if constexpr (T.count.nodes <= 300) {
    return plans_of<T, Mode, ToEnd>.at[T.count.nodes - 1];
  } else {
    part_plan whole = nothing_yet;
    whole.how = way::unknown;
    return whole;
  }
}

/// Matches with compiled code.
template <goal What, typename RE, unsigned char Mode, typename Result,
          typename Text>
NOTRE_FORCE_INLINE void find_compiled(Result &result, const Text &text) {
  using pattern = matcher<RE>;
  using code = compiled<pattern::table, Mode, What == goal::match, Text>;
  const code all{{text}};
  auto start = text.from;
  auto at = code::begin_at(start);
  bool found = false;
  if constexpr (What == goal::search) {
    found = searcher<pattern::table, Mode, Text>{all}.search(at, start);
  } else {
    found = all.match(at);
  }
  if (found) {
    pattern::fill(result, start, at, typename pattern::group_indices());
  }
}

/// Matches with the machine.
template <goal What, typename RE, typename Modifier, typename Result,
          typename It, typename End>
constexpr void find_with_machine(Result &result, const subject<It, End> &text,
                                 bool not_empty = false) {
  using pattern = matcher<RE>;
  using caller = callout_caller_for<pattern::table, Modifier>;
  slot<It> found[2 * pattern::table.count.groups + 2]{};
  const options how{get_mode(flags(Modifier())), What == goal::match,
                    not_empty};
  if (run_machine<caller>(pattern::table.view(), text, how,
                          What == goal::search, found)) {
    pattern::fill(result, found, typename pattern::group_indices());
  }
}

/// Looks for a pattern from a place of the subject on.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr NOTRE_FORCE_INLINE auto find(It begin, It from, End end) {
  using pattern = matcher<RE>;
  constexpr unsigned char mode = get_mode(flags(Modifier()));
  constexpr part_plan plan =
      make_whole_plan<pattern::table, mode, What == goal::match>();
  pattern::template check_iterator<It>();
  const subject<It, End> text{begin, from, end};
  return_type<ResultIterator, RE> result;
  if constexpr (plan.how != way::unknown) {
    if (!is_constant_evaluated()) {
      find_compiled<What, RE, mode>(result, text);
      return result;
    }
  }
  find_with_machine<What, RE, Modifier>(result, text);
  return result;
}

/// Looks for the match behind an empty one. An empty one at the same place
/// would be the same again, so it doesn't count.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr auto find_behind_empty(It begin, It from, End end) {
  return_type<ResultIterator, RE> result;
  const subject<It, End> text{begin, from, end};
  find_with_machine<goal::starts_with, RE, Modifier>(result, text, true);
  if (result || What != goal::search || from == end) {
    return result;
  }
  return find<What, RE, Modifier, ResultIterator>(begin, ++from, end);
}

/// Looks for the match behind another one.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr auto find_next(It begin, It from, End end,
                         [[maybe_unused]] bool is_behind_empty) {
  constexpr unsigned char mode = get_mode(flags(Modifier()));
  constexpr part_plan plan =
      make_whole_plan<matcher<RE>::table, mode, What == goal::match>();
  if constexpr (plan.can_be_empty()) {
    if (is_behind_empty) {
      return find_behind_empty<What, RE, Modifier, ResultIterator>(begin, from,
                                                                   end);
    }
  }
  return find<What, RE, Modifier, ResultIterator>(begin, from, end);
}

} // namespace detail
} // namespace notre

#endif
