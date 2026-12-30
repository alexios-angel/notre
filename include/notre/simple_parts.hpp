#ifndef NOTRE_SIMPLE_PARTS_HPP
#define NOTRE_SIMPLE_PARTS_HPP

#include "clusters.hpp"
#include "plan.hpp"
#include "scanner.hpp"
#include "table.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#include <utility>
#endif

// Matches parts of a pattern that have nothing inside at run time: texts, and
// places like the end of a word. It also has the tests for the sets of a
// pattern.

namespace notre::detail {

template <const auto &T, unsigned char Mode, bool ToEnd>
inline constexpr auto plans_of = make_plans<T>(Mode, ToEnd);

/// The simple parts of the pattern in the table T. I is always the number of a
/// part.
template <const auto &T, unsigned char Mode, bool ToEnd, typename Text>
struct simple_parts : scanner<Text> {
  using chars = scanner<Text>;
  using iterator = typename chars::iterator;
  using spot = state<iterator, T.count.groups>;
  using chars::text;

  static constexpr const auto &plans = plans_of<T, Mode, ToEnd>;

  static constexpr bool folds_case(const node &me) {
    return has_mode(me, Mode, folds, keeps_case);
  }

  static constexpr bool knows_lines(const node &me) {
    return has_mode(me, Mode, lines, no_lines);
  }

  /// Tests for the set of a part, or for any character if it has none.
  template <int I> struct set_test {
    static constexpr bool has([[maybe_unused]] char32_t c) {
      constexpr node me = T.nodes[I];
      if constexpr (me.kind == part::one_of || me.kind == part::word_edge) {
        return is_in_set(T.view(), me.a, c, folds_case(me));
      } else {
        return true;
      }
    }
  };

  template <typename Bytes, share Others, typename Some>
  using test_for_text = std::conditional_t<chars::is_bytes, Bytes,
                                           wide_test<Bytes, Others, Some>>;

  /// The test for one of the sets in the plan of a part.
  template <int I, next_set part_plan::*Set, typename Some = any_test>
  using plan_test = test_for_text<
      byte_test<
          (plans.at[I].*Set).bytes.words[0], (plans.at[I].*Set).bytes.words[1],
          (plans.at[I].*Set).bytes.words[2], (plans.at[I].*Set).bytes.words[3]>,
      (plans.at[I].*Set).others, Some>;

  /// The test for what the part can begin with.
  template <int I>
  using test_of = plan_test<I, &part_plan::begins, set_test<I>>;

  /// Whether what comes next can come behind the part.
  template <int I>
  NOTRE_PART bool is_right_behind([[maybe_unused]] iterator here) const {
    if constexpr (is_anything(plans.at[I].behind)) {
      return true;
    } else {
      return here == text.end
                 ? plans.at[I].behind.end
                 : plan_test<I, &part_plan::behind>::has(code_of(*here));
    }
  }

  /// Matches a part that has nothing inside.
  template <int I> NOTRE_PART bool passes(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::text) {
      return passes_text<I>(at.here);
    } else if constexpr (me.kind == part::cluster) {
      return take_cluster(text, at.here, T.joins);
    } else if constexpr (me.kind == part::again) {
      return this->take_again(at.here, at.groups[me.a - 1], folds_case(me));
    } else if constexpr (me.kind == part::back) {
      return this->go_back(at.here, me.a);
    } else {
      return is_right_at<I>(at.here);
    }
  }

private:
  /// Whether a part that takes no character can be at this place.
  template <int I>
  NOTRE_PART bool is_right_at([[maybe_unused]] iterator here) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::word_edge) {
      return this->template is_word_edge<edge_test<I>>(here) !=
             ((me.traits & negative) != 0);
    } else if constexpr (me.kind == part::subject_begin) {
      return here == text.begin;
    } else if constexpr (me.kind == part::subject_end) {
      return here == text.end;
    } else if constexpr (me.kind == part::search_begin) {
      return here == text.from;
    } else if constexpr (me.kind == part::last_line_end) {
      return this->is_at_last_line_end(here);
    } else if constexpr (me.kind == part::line_begin) {
      return here == text.begin || (knows_lines(me) && here != text.end &&
                                    this->is_behind_line_end(here));
    } else if constexpr (me.kind == part::line_end) {
      return here == text.end || (knows_lines(me) && code_of(*here) == U'\n');
    } else {
      return true;
    }
  }

  /// The test for the characters of a word at its edge.
  template <int I>
  using edge_test =
      std::conditional_t<T.nodes[I].a == none, word_test, set_test<I>>;

  static constexpr packed_text pack(const node &me) {
    return {&T.units[me.a], me.b, folds_case(me)};
  }

  template <int I> NOTRE_PART bool passes_text(iterator &here) const {
    constexpr node me = T.nodes[I];
#if defined(_MSC_VER) || __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    if constexpr (is_row_of_bytes<iterator, decltype(Text::end)>() &&
                  pack(me).is_bytes()) {
      return passes_packs<I>(
          here, std::make_integer_sequence<int, pack(me).pack_count()>());
    } else
#endif
    {
      return passes_letters<I>(here, std::make_integer_sequence<int, me.b>());
    }
  }

  template <int I, int... Is>
  NOTRE_PART bool passes_packs(iterator &here,
                               std::integer_sequence<int, Is...>) const {
    constexpr packed_text all = pack(T.nodes[I]);
    constexpr letter_pack packs[]{all.get(Is)...};
    using word = word_of_size<all.pack_size()>;
    const iterator from = here;
    here += all.count;
    return (chars::template has_pack<word>(from, packs[Is]) && ...);
  }

  template <int I, int... Is>
  NOTRE_PART bool passes_letters(iterator &here,
                                 std::integer_sequence<int, Is...>) const {
    constexpr node me = T.nodes[I];
    constexpr bool any_case = folds_case(me);
    constexpr char32_t letters[]{T.units[me.a + Is]...};
    return (this->take_letter(here, letters[Is], any_case) && ...);
  }
};

} // namespace notre::detail

#endif
