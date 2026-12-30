#ifndef NOTRE_MATCHING_HPP
#define NOTRE_MATCHING_HPP

#include "callouts.hpp"
#include "return_type.hpp"
#include "searching.hpp"
#include "table.hpp"

// Finds a pattern in a subject, and makes the result that the user gets.

namespace notre {
namespace detail {

/// What a call looks for.
enum class goal : unsigned char {
  match,       ///< whether the pattern matches the whole subject
  starts_with, ///< a match that begins where the search begins
  search,      ///< the first match from there on
};

constexpr bool is_match(goal what) { return what == goal::match; }
constexpr bool is_search(goal what) { return what == goal::search; }

/// Whether a ^ also matches behind the ends of lines.
constexpr bool has_line_begin(const program &code, unsigned char mode) {
  for (int i = 0; i < code.count.nodes; ++i) {
    const node &me = code.nodes[i];
    if (me.kind == part::line_begin && has_mode(me, mode, lines, no_lines)) {
      return true;
    }
  }
  return false;
}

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

  /// Says what a pattern needs that the subject can't do.
  template <typename It, unsigned char Mode>
  static constexpr void check_iterator() {
    if constexpr (!goes_back<It>) {
      static_assert(!table.count.has(part::word_edge),
                    "To use boundary in regex you need to provide "
                    "bidirectional iterator or range.");
      static_assert(!table.count.has(part::back),
                    "to use lookbehind you must provide bi-directional "
                    "iterator");
      static_assert(!has_line_begin(table.view(), Mode),
                    "notre: ^ looks at the character before it in multiline "
                    "mode, which needs a bidirectional iterator or range");
    }
  }
};

/// Whether a pattern can ask for the case of a letter that isn't ASCII.
constexpr bool has_other_letters(const program &code) {
  bool found = code.count.has(part::again);
  for (int i = 0; i < code.count.units && !found; ++i) {
    found = code.units[i] > 127;
  }
  for (int i = 0; i < code.count.items && !found; ++i) {
    found = code.items[i].kind == item_kind::range && code.items[i].high > 127;
  }
  return found;
}

/// The mode of a call. Bytes may be of any alphabet, so only the letters of
/// ASCII have two cases there.
template <const auto &T, typename It>
constexpr unsigned char get_mode(flags how) {
  constexpr bool is_wide = sizeof(*std::declval<It>()) > 1;
  constexpr bool has_all_cases = is_wide && has_other_letters(T.view());
  return static_cast<unsigned char>((how.case_insensitive ? folds : 0) |
                                    (how.multiline ? lines | dot_line : 0) |
                                    (has_all_cases ? all_cases : 0));
}

/// The type of what a search for a pattern gives.
template <typename ResultIterator, typename RE>
using return_type = decltype(matcher<RE>::template make_result<ResultIterator>(
    typename matcher<RE>::group_indices()));

/// Makes a result, whose iterator may be another one than that of the search.
template <typename ResultIterator, typename Result, typename It, int Groups>
constexpr Result make_result(const group_state<It> &whole,
                             const group_list<It, Groups> &inside) {
  if constexpr (std::is_same_v<ResultIterator, It>) {
    return Result(captured_text<It>(whole), inside);
  } else {
    group_list<ResultIterator, Groups> all{};
    for (int i = 0; i < Groups; ++i) {
      all.groups[i] = {
          inside.groups[i].begin,
          inside.groups[i].end,
          inside.groups[i].is_set,
      };
    }
    return Result(captured_text<ResultIterator>({whole.begin, whole.end, 1}),
                  all);
  }
}

/// Whether a pattern has a plan. A long one is left to the machine, for else
/// compilers would take long for it.
template <const auto &T> inline constexpr bool has_plan = T.count.nodes <= 300;

/// The plan for a whole pattern.
template <const auto &T, unsigned char Mode, bool ToEnd>
constexpr part_plan make_whole_plan() {
  if constexpr (has_plan<T>) {
    return plans_of<T, Mode, ToEnd>.at[T.count.nodes - 1];
  } else {
    part_plan whole = nothing_yet;
    whole.how = way::unknown;
    return whole;
  }
}

/// Matches with compiled code.
template <goal What, typename RE, unsigned char Mode, typename ResultIterator,
          typename Text>
NOTRE_FORCE_INLINE auto find_compiled(const Text &text) {
  using pattern = matcher<RE>;
  using parts = simple_parts<pattern::table, Mode, is_match(What), Text>;
  using result = return_type<ResultIterator, RE>;
  const parts simple{{text}};
  auto start = text.from;
  typename parts::spot at{{}, start};
  bool found = false;
  if constexpr (is_search(What)) {
    found = searcher<pattern::table, Mode, Text>{simple}.search(at, start);
  } else {
    const compiled<pattern::table, Mode, is_match(What), Text> all{simple};
    if constexpr (pattern::table.count.nodes <= NOTRE_MOST_FLAT_PARTS) {
      found = all.match_flat(at);
    } else {
      found = all.match(at);
    }
  }
  if (found) {
    return make_result<ResultIterator, result>({start, at.here, 1}, at);
  }
  return result();
}

/// Lets the machine try only the places where a match can begin. While
/// compiling it tries all of them.
template <const auto &T, unsigned char Mode> struct likely_places {
  template <typename Machine, typename Text>
  static constexpr bool find(Machine &all, const Text &text) {
    if (is_constant_evaluated()) {
      return everywhere::find(all, text);
    }
    auto start = text.from;
    return searcher<T, Mode, Text, Machine>{{{text}}}.search(all, start);
  }
};

/// Matches with the machine.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename Places = everywhere, typename It, typename End>
constexpr auto find_with_machine(const subject<It, End> &text,
                                 bool not_empty = false) {
  using pattern = matcher<RE>;
  using caller = callout_caller_for<pattern::table, Modifier>;
  using result = return_type<ResultIterator, RE>;
  group_state<It> whole{};
  group_list<It, pattern::table.count.groups> groups{};
  const options how{
      get_mode<pattern::table, It>(flags(Modifier())),
      is_match(What),
      not_empty,
  };
  if (run_machine<caller, Places>(pattern::table.view(), text, how,
                                  is_search(What), whole, groups.groups)) {
    return make_result<ResultIterator, result>(whole, groups);
  }
  return result();
}

/// Looks for a pattern from a place of the subject on.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr NOTRE_FORCE_INLINE auto find(It begin, It from, End end) {
  using pattern = matcher<RE>;
  constexpr unsigned char mode =
      get_mode<pattern::table, It>(flags(Modifier()));
  constexpr part_plan plan =
      make_whole_plan<pattern::table, mode, is_match(What)>();
  pattern::template check_iterator<It, mode>();
  const subject<It, End> text{begin, from, end};
  if constexpr (!plan.is(way::unknown)) {
    if (!is_constant_evaluated()) {
      return find_compiled<What, RE, mode, ResultIterator>(text);
    }
  }
  // Somebody may count the callouts, so nothing may skip them.
  constexpr bool is_choosy = is_search(What) && plan.is(way::unknown) &&
                             has_plan<pattern::table> &&
                             !pattern::table.count.has(part::callout);
  using places =
      std::conditional_t<is_choosy, likely_places<pattern::table, mode>,
                         everywhere>;
  return find_with_machine<What, RE, Modifier, ResultIterator, places>(text);
}

/// Looks for the match behind an empty one. An empty one at the same place
/// would be the same again, so it doesn't count.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr auto find_behind_empty(It begin, It from, End end) {
  const subject<It, End> text{begin, from, end};
  const auto result =
      find_with_machine<goal::starts_with, RE, Modifier, ResultIterator>(text,
                                                                         true);
  if (result || !is_search(What) || from == end) {
    return result;
  }
  return find<What, RE, Modifier, ResultIterator>(begin, ++from, end);
}

/// Looks for the match behind another one. When it has to begin there, as a
/// token does, there is none at the end of the subject.
template <goal What, typename RE, typename Modifier, typename ResultIterator,
          typename It, typename End>
constexpr auto find_next(It begin, It from, End end,
                         [[maybe_unused]] bool is_behind_empty) {
  if constexpr (What == goal::starts_with) {
    if (from == end) {
      return return_type<ResultIterator, RE>();
    }
  }
  constexpr const auto &table = matcher<RE>::table;
  constexpr unsigned char mode = get_mode<table, It>(flags(Modifier()));
  constexpr part_plan plan = make_whole_plan<table, mode, is_match(What)>();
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
