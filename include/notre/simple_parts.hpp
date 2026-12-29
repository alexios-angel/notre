#ifndef NOTRE__SIMPLE_PARTS__HPP
#define NOTRE__SIMPLE_PARTS__HPP

#include "byte_test.hpp"
#include "machine.hpp"
#include "plan.hpp"
#include "state.hpp"
#include "table.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>
#endif

// Matches parts of a pattern that have nothing inside at run time: characters,
// runs of them, and places like the end of a word.

namespace notre::detail {

template <const auto &T, unsigned char Mode, bool ToEnd>
inline constexpr auto plans_of = make_plans<T>(Mode, ToEnd);

/// The simple parts of the pattern in the table T. I is always the number of a
/// part.
template <const auto &T, unsigned char Mode, bool ToEnd, typename Text>
struct simple_parts {
  using iterator = typename Text::iterator;
  using spot = state<iterator, T.count.groups>;

  static constexpr const auto &plans = plans_of<T, Mode, ToEnd>;

  /// Whether the length of the rest of the subject is known.
  static constexpr bool knows_length =
      std::is_same_v<iterator, decltype(Text::end)> &&
      std::is_base_of_v<
          std::random_access_iterator_tag,
          typename std::iterator_traits<iterator>::iterator_category>;

  static constexpr bool is_bytes = sizeof(*std::declval<iterator>()) == 1;

  const Text &text;

  // Characters

  /// Whether a character is in one of the sets of a plan.
  template <int I, next_set part_plan::*Set>
  NOTRE_PART static bool has(char32_t c) {
    if constexpr (!is_bytes) {
      if (c > 255) {
        return has_other<I, (plans.at[I].*Set).others>(c);
      }
    }
    return test_of<I, Set>::has(static_cast<unsigned char>(c));
  }

  template <int I, share Others>
  static bool has_other([[maybe_unused]] char32_t c) {
    constexpr node me = T.nodes[I];
    if constexpr (Others == share::some && me.kind == part::one_of) {
      return is_in_set(T.view(), me.a, c,
                       has_mode(me, Mode, folds, keeps_case));
    } else {
      return Others != share::nothing;
    }
  }

  /// Whether what comes next can come behind the part.
  template <int I>
  NOTRE_PART bool is_right_behind([[maybe_unused]] iterator here) const {
    if constexpr (is_anything(plans.at[I].behind)) {
      return true;
    } else {
      return here == text.end ? plans.at[I].behind.end
                              : has<I, &part_plan::behind>(code_of(*here));
    }
  }

  /// Whether the next character is right for the part.
  template <int I> NOTRE_PART bool is_next(iterator here) const {
    return here != text.end && has<I, &part_plan::begins>(code_of(*here));
  }

  /// Whether the subject has Count characters more, if its length is known.
  template <int Count>
  NOTRE_PART bool has_room([[maybe_unused]] iterator here) const {
    if constexpr (knows_length) {
      return text.end - here >= Count;
    } else {
      return true;
    }
  }

  /// Takes Count characters that are right for the part.
  template <int I, int Count> NOTRE_PART bool take(iterator &here) const {
    if constexpr (Count == 0) {
      return true;
    } else {
      int left = has_room<Count>(here) ? Count : -1;
      while (left > 0 && (knows_length || here != text.end) &&
             has<I, &part_plan::begins>(code_of(*here))) {
        ++here;
        --left;
      }
      return left == 0;
    }
  }

  /// Goes over characters that are right for the part, as far as that goes,
  /// but over no more than Most.
  template <int I, int Most> NOTRE_PART void skip(iterator &here) const {
    if constexpr (Most == none) {
      if constexpr (knows_length && is_bytes && !test_of<I>::is_easy) {
        skip_fours<test_of<I>>(here);
      }
      while (is_next<I>(here)) {
        ++here;
      }
    } else {
      for (int i = 0; i < Most && is_next<I>(here); ++i) {
        ++here;
      }
    }
  }

  template <int I, next_set part_plan::*Set = &part_plan::begins>
  using test_of = byte_test<
      (plans.at[I].*Set).bytes.words[0], (plans.at[I].*Set).bytes.words[1],
      (plans.at[I].*Set).bytes.words[2], (plans.at[I].*Set).bytes.words[3]>;

  /// Goes over some characters by fours, as far as that is simple. Most runs
  /// of a set that one comparison can test are too short for that.
  template <typename Test> NOTRE_PART void skip_fours(iterator &here) const {
    const auto fits = [&](int i) {
      return Test::surely_has(static_cast<unsigned char>(here[i]));
    };
    while (text.end - here >= 4 && fits(0) && fits(1) && fits(2) && fits(3)) {
      here += 4;
    }
  }

  /// Whether a part that can be empty may match here, or must leave this to
  /// others.
  template <int I> NOTRE_PART bool can_begin(iterator here) const {
    return !plans.at[I].can_be_empty() || is_right_behind<I>(here) ||
           is_next<I>(here);
  }

  // Parts that are no characters

  /// Matches a part that has nothing inside.
  template <int I> NOTRE_PART bool passes(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::text) {
      return passes_text<I>(at.here, std::make_integer_sequence<int, me.b>());
    } else if constexpr (me.kind == part::again) {
      return passes_again<I>(at);
    } else if constexpr (me.kind == part::back) {
      return passes_back<me.a>(at.here);
    } else {
      return is_here<I>(at.here);
    }
  }

  template <int I> bool passes_again(spot &at) const {
    constexpr node me = T.nodes[I];
    constexpr bool any_case = has_mode(me, Mode, folds, keeps_case);
    const group_state<iterator> &group = at.groups[me.a - 1];
    for (iterator i = group.begin; group.is_set != 0 && i != group.end; ++i) {
      if (at.here == text.end ||
          !is_same(code_of(*at.here), code_of(*i), any_case)) {
        return false;
      }
      ++at.here;
    }
    return group.is_set != 0;
  }

  template <int Count> NOTRE_PART bool passes_back(iterator &here) const {
    int count = 0;
    while (count != Count && here != text.begin) {
      text.step_back(here);
      ++count;
    }
    return count == Count;
  }

  /// Whether a part that looks at one place, and takes nothing, matches here.
  template <int I>
  NOTRE_PART bool is_here([[maybe_unused]] iterator here) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::word_edge) {
      return is_word_edge<I>(here);
    } else if constexpr (me.kind == part::subject_begin) {
      return here == text.begin;
    } else if constexpr (me.kind == part::subject_end) {
      return here == text.end;
    } else if constexpr (me.kind == part::last_line_end) {
      return here == text.end ||
             (code_of(*here) == U'\n' && ++here == text.end);
    } else if constexpr (me.kind == part::line_begin) {
      return here == text.begin ||
             (has_mode(me, Mode, lines, no_lines) && here != text.end &&
              is_behind_line_end(here));
    } else if constexpr (me.kind == part::line_end) {
      return here == text.end ||
             (has_mode(me, Mode, lines, no_lines) && code_of(*here) == U'\n');
    } else {
      return true;
    }
  }

  bool is_behind_line_end(iterator here) const {
    text.step_back(here);
    return code_of(*here) == U'\n';
  }

  template <int I> NOTRE_PART bool is_word_edge(iterator here) const {
    const bool is_after = here != text.end && is_in_word<I>(code_of(*here));
    bool is_before = here != text.begin;
    if (is_before) {
      text.step_back(here);
      is_before = is_in_word<I>(code_of(*here));
    }
    return (is_before != is_after) != ((T.nodes[I].traits & negative) != 0);
  }

  template <int I> NOTRE_PART static bool is_in_word(char32_t c) {
    constexpr node me = T.nodes[I];
    if constexpr (me.a == none) {
      return is_word(c);
    } else {
      return is_in_set(T.view(), me.a, c,
                       has_mode(me, Mode, folds, keeps_case));
    }
  }

  template <int I, int... Is>
  NOTRE_PART bool passes_text(iterator &here,
                              std::integer_sequence<int, Is...>) const {
    constexpr node me = T.nodes[I];
    constexpr bool any_case = has_mode(me, Mode, folds, keeps_case);
    const char32_t letters[]{T.units[me.a + Is]...};
    return has_room<me.b>(here) &&
           (((knows_length || here != text.end) &&
             is_same(code_of(*here), letters[Is], any_case) &&
             (static_cast<void>(++here), true)) &&
            ...);
  }
};

} // namespace notre::detail

#endif
