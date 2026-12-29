#ifndef NOTRE_SEARCHING_HPP
#define NOTRE_SEARCHING_HPP

#include "compiled.hpp"
#include "finder.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <type_traits>
#endif

// Searches a subject for a pattern at run time. It tries the pattern only at
// places where a match can begin.

namespace notre::detail {

/// Finds out where matches of a pattern can begin.
struct start_finder {
  const program &code;
  const part_plan *plans;
  unsigned char mode;

  /// Whether a row of parts matches only where the subject or the search
  /// begins, so that there is only one place to try.
  constexpr bool is_at_begin(int first) const {
    bool found = false;
    for (int i = first; i >= 0 && !found; i = code.nodes[i].next) {
      const node &me = code.nodes[i];
      if (me.kind == part::group || me.kind == part::atomic) {
        found = is_at_begin(me.first);
      } else if (me.kind == part::either) {
        found = is_each_at_begin(me.first);
      } else {
        found = me.kind == part::subject_begin ||
                me.kind == part::search_begin ||
                (me.kind == part::line_begin &&
                 !has_mode(me, mode, lines, no_lines));
      }
    }
    return found;
  }

  /// The part that a pattern can repeat without limit where a match begins.
  /// When the rest of the pattern isn't right behind these characters, then
  /// it is no use to begin at a later one of them.
  constexpr int leading_run() const {
    int i = code.nodes[code.count.nodes - 1].first;
    while (i >= 0 && (code.nodes[i].kind == part::mode ||
                      code.nodes[i].kind == part::group)) {
      i = code.nodes[i].kind == part::mode ? code.nodes[i].next
                                           : code.nodes[i].first;
    }
    for (int k = 0; k < code.count.nodes; ++k) {
      i = code.nodes[k].kind == part::again ? none : i;
    }
    if (i < 0 || code.nodes[i].kind != part::loop || code.nodes[i].b != none) {
      return none;
    }
    const int inside = code.nodes[i].first;
    return inside >= 0 && plans[inside].is_single && code.nodes[inside].next < 0
               ? inside
               : none;
  }

private:
  constexpr bool is_each_at_begin(int branch) const {
    bool all = true;
    for (; branch >= 0; branch = code.nodes[branch].next) {
      all = all && is_at_begin(code.nodes[branch].first);
    }
    return all;
  }
};

/// Searches for the pattern in the table T.
template <const auto &T, unsigned char Mode, typename Text> struct searcher {
  using parts = simple_parts<T, Mode, false, Text>;
  using iterator = typename parts::iterator;
  using spot = typename parts::spot;

  static constexpr const auto &plans = parts::plans;
  static constexpr int root = T.count.nodes - 1;
  static constexpr program code = T.view();
  static constexpr start_finder starts{code, plans.at, Mode};
  static constexpr bool is_anchored = starts.is_at_begin(T.nodes[root].first);
  static constexpr needle_plan needles =
      is_anchored || !is_row_of_bytes<iterator, decltype(Text::end)>()
          ? no_needles
          : needle_chooser{code, plans.at, Mode}.choose();
  static constexpr int run = starts.leading_run();

  parts simple;

  /// Looks for the first match. It begins at start and ends where the state
  /// is. GCC makes a copy without the last parameter, which nothing uses, and
  /// it always puts such a copy into its only caller. So no name with the
  /// whole pattern in it is left in the object file.
  NOTRE_WHOLE bool search(spot &at, iterator &start, int = 0) const {
    const Text &text = simple.text;
    start = text.from;
    if constexpr (is_anchored) {
      return matches(at, start);
    } else if constexpr (needles.count > 0) {
      return text.from != text.end && search_from_needles(at, start);
    } else {
      return search_everywhere(at, start);
    }
  }

private:
  using row = row_of<iterator, needles.front.loop != none>;

  /// Whether a match begins at start. A pattern that takes something is only
  /// tried where the first character is right.
  NOTRE_PART bool matches(spot &at, iterator start, row known = {}) const {
    using first = typename parts::template test_of<root>;
    if (!plans.at[root].can_be_empty() &&
        !simple.template is_next<first>(start)) {
      return false;
    }
    at = {{}, start};
    return compiled<T, Mode, false, Text, needles.front.loop>{simple, known}
        .match(at);
  }

  NOTRE_PART bool search_everywhere(spot &at, iterator &start) const {
    while (!matches(at, start)) {
      if (start == simple.text.end) {
        return false;
      }
      ++start;
    }
    return true;
  }

  NOTRE_PART bool search_from_needles(spot &at, iterator &start) const {
    constexpr needle_set<needles.count, needles.size, kind_of(needles)> wanted{
        needles,
    };
    constexpr int loop = needles.front.loop;
    constexpr int least = needles.front.size.least +
                          (loop == none ? 0 : plans.at[loop].size.least);
    const Text &text = simple.text;
    const auto *end =
        reinterpret_cast<const unsigned char *>(&*start) + (text.end - start);
    while (text.end - start > least) {
      const auto *from = end - (text.end - start) + least;
      const iterator needle =
          text.end - (end - find_needle<widest_block>(from, end, wanted));
      if (needle == text.end) {
        return false;
      }
      row known{};
      start = go_back(go_back_in_loop(needle, start, known), start);
      if (search_up_to(needle - least, known, at, start)) {
        return true;
      }
    }
    return false;
  }

  /// Goes back over the characters of the loop in front of a needle, but not
  /// beyond next. These are then known.
  NOTRE_PART iterator go_back_in_loop(iterator needle,
                                      [[maybe_unused]] iterator next,
                                      [[maybe_unused]] row &known) const {
    constexpr int loop = needles.front.loop;
    if constexpr (loop == none) {
      return needle;
    } else {
      using test = typename parts::template test_of<T.nodes[loop].first>;
      constexpr int most = plans.at[loop].size.most;
      const std::ptrdiff_t room = needle - next;
      const auto *here = reinterpret_cast<const unsigned char *>(&*needle);
      const auto *first = go_back_over<widest_block, test>(
          here, here - (most == none || room < most ? room : most),
          here - (needle - simple.text.from));
      known = {needle - (here - first), needle};
      return known.begin;
    }
  }

  /// The first place, but not before next, where a match can begin that has
  /// its loop, or else its needle, at last.
  NOTRE_PART static iterator go_back(iterator last, iterator next) {
    using head =
        byte_test<needles.front.head.words[0], needles.front.head.words[1],
                  needles.front.head.words[2], needles.front.head.words[3]>;
    constexpr int most = needles.front.size.most;
    iterator first = last;
    while (first != next && (most == none || last - first < most) &&
           head::has(code_of(*(first - 1)))) {
      --first;
    }
    return first;
  }

  /// Tries all places from start to the last one, but not those in a leading
  /// run.
  NOTRE_PART bool search_up_to(iterator last, row known, spot &at,
                               iterator &start) const {
    while (start <= last) {
      if (matches(at, start, known)) {
        return true;
      }
      if constexpr (run != none) {
        simple.template take<typename parts::template test_of<run>, 0, none>(
            start);
      }
      if (start != simple.text.end) {
        ++start;
      }
    }
    return false;
  }
};

} // namespace notre::detail

#endif
