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

  /// The part that a pattern can repeat without limit where a match begins, or
  /// behind something optional that begins with other characters. When the
  /// rest of the pattern isn't right behind these characters, then it is no
  /// use to begin at a later one of them.
  constexpr int leading_run() const {
    return code.count.has(part::again)
               ? none
               : find_run(code.nodes[code.count.nodes - 1].first);
  }

private:
  constexpr int find_run(int first) const {
    int i = first;
    next_set before{};
    for (; is_optional(i) && !is_run(i); i = code.nodes[i].next) {
      before.add(plans[i].begins);
    }
    const int run = i < 0 ? none : find_run_in(i);
    return run != none && before.meets(plans[run].begins) ? none : run;
  }

  constexpr bool is_optional(int i) const {
    return i >= 0 &&
           (code.nodes[i].kind == part::mode ||
            (code.nodes[i].kind == part::loop && code.nodes[i].a == 0));
  }

  constexpr bool is_run(int i) const {
    return code.nodes[i].b == none &&
           is_over_single(code.nodes[i], code.nodes, plans);
  }

  constexpr int find_run_in(int i) const {
    const node &me = code.nodes[i];
    if (me.kind == part::group) {
      return find_run(me.first);
    }
    if (me.kind == part::either) {
      return find_run_of_each(me.first);
    }
    return is_run(i) ? me.first : none;
  }

  /// The run with which all branches begin. One that matches only where the
  /// subject begins never matches at a later character.
  constexpr int find_run_of_each(int branch) const {
    int found = none;
    for (; branch >= 0; branch = code.nodes[branch].next) {
      const int first = code.nodes[branch].first;
      if (is_at_begin(first)) {
        continue;
      }
      const int run = find_run(first);
      if (run == none ||
          (found != none && !plans[run].begins.equals(plans[found].begins))) {
        return none;
      }
      found = run;
    }
    return found;
  }

  constexpr bool is_each_at_begin(int branch) const {
    bool all = true;
    for (; branch >= 0; branch = code.nodes[branch].next) {
      all = all && is_at_begin(code.nodes[branch].first);
    }
    return all;
  }
};

/// Searches for the pattern in the table T. What matches it at a place is
/// compiled code, or else a Machine.
template <const auto &T, unsigned char Mode, typename Text,
          typename Machine = void>
struct searcher {
  using parts = simple_parts<T, Mode, false, Text>;
  using iterator = typename parts::iterator;
  using spot = std::conditional_t<std::is_void_v<Machine>, typename parts::spot,
                                  Machine>;

  static constexpr const auto &plans = parts::plans;
  static constexpr int root = T.count.nodes - 1;
  static constexpr program code = T.view();
  static constexpr start_finder starts{code, plans.at, Mode};
  static constexpr bool is_anchored = starts.is_at_begin(T.nodes[root].first);
  static constexpr bool in_utf8 = is_utf8<iterator>;
  static constexpr needle_plan needles =
      is_anchored ||
              !(in_utf8 || is_row_of_bytes<iterator, decltype(Text::end)>())
          ? no_needles
          : needle_chooser{code, plans.at, Mode, in_utf8}.choose();
  static constexpr int run = starts.leading_run();

  /// Whether there is only the first unit of a letter to look for. In a text of
  /// its alphabet that is nearly everywhere.
  static constexpr bool is_frequent =
      in_utf8 && needles.count == 1 && needles.size == 1 &&
      needles.offsets[0] == 0 && needles.tests[0][0].low > 127 &&
      needles.front.size.most == 0 && needles.front.loop == none;

  parts simple;

  /// Looks for the first match. It begins at start and ends where the state
  /// is, or the machine knows it. GCC makes a copy without the last parameter,
  /// which nothing uses, and it always puts such a copy into its only caller.
  /// So no name with the whole pattern in it is left in the object file.
  NOTRE_WHOLE bool search(spot &at, iterator &start, int = 0) const {
    const Text &text = simple.text;
    start = text.from;
    if constexpr (is_anchored) {
      return matches(at, start);
    } else if constexpr (is_frequent) {
      return search_letters(at, start);
    } else if constexpr (needles.count > 0) {
      return text.from != text.end && search_from_needles(at, start);
    } else {
      return search_everywhere(at, start);
    }
  }

private:
  using row = row_of<iterator, needles.front.loop != none>;
  using bytes = const unsigned char *;

  /// Whether a match begins at start. A pattern that takes something is only
  /// tried where the first character is right.
  NOTRE_PART bool matches(spot &at, iterator start,
                          [[maybe_unused]] row known = {}) const {
    using first = typename parts::template test_of<root>;
    if (!plans.at[root].can_be_empty() &&
        !simple.template is_next<first>(start)) {
      return false;
    }
    if constexpr (std::is_void_v<Machine>) {
      at = {{}, start};
      return compiled<T, Mode, false, Text, needles.front.loop>{simple, known}
          .match(at);
    } else {
      return at.match_at(start);
    }
  }

  NOTRE_PART bool search_everywhere(spot &at, iterator &start) const {
    while (!matches(at, start)) {
      if (start == simple.text.end) {
        return false;
      }
      go_on(start);
    }
    return true;
  }

  /// Goes from a character where no match begins to the next one where that is
  /// possible.
  NOTRE_PART void go_on(iterator &start) const {
    if constexpr (run != none) {
      using test = typename parts::template test_of<run>;
      if (simple.template is_next<test>(start)) {
        simple.template take<test, 1, none>(start);
        return;
      }
    }
    ++start;
  }

  /// The first place, but not before from, with the first unit of a letter that
  /// is looked for, or the end. For a single space between two words, a whole
  /// block isn't worth its time.
  NOTRE_PART static bytes next_letter(bytes from, bytes end) {
    constexpr needle_set<1, 1, kind_of(needles)> wanted{needles};
    constexpr byte_range first = needles.tests[0][0];
    if (from == end || first.has(*from)) {
      return from;
    }
    ++from;
    if (from == end || first.has(*from)) {
      return from;
    }
    return find_needle<widest_block>(from, end, wanted);
  }

  /// Tries every letter that begins with the right unit.
  NOTRE_PART bool search_letters(spot &at, iterator &start) const {
    const bytes end = end_of_text(start);
    for (bytes next = next_letter(byte_at(start), end); next != end;
         next = next_letter(byte_at(start), end)) {
      start = place_at(start, next);
      if (matches(at, start)) {
        return true;
      }
      go_on(start);
    }
    return false;
  }

  NOTRE_PART bool search_from_needles(spot &at, iterator &start) const {
    constexpr needle_set<needles.count, needles.size, kind_of(needles)> wanted{
        needles,
    };
    constexpr int loop = needles.front.loop;
    constexpr int least = needles.front.size.least +
                          (loop == none ? 0 : plans.at[loop].size.least);
    const bytes end = end_of_text(start);
    for (bytes from = byte_at(start); end - from > least;
         from = byte_at(start)) {
      const bytes needle = find_needle<widest_block>(from + least, end, wanted);
      if (needle == end) {
        return false;
      }
      const bytes behind_front = go_back_in_loop(needle, from);
      row known{};
      if constexpr (loop != none) {
        known = {place_at(start, behind_front), place_at(start, needle)};
      }
      const iterator last = place_at(start, needle - least);
      start = place_at(start, go_back(behind_front, from));
      if (search_up_to(last, known, at, start)) {
        return true;
      }
    }
    return false;
  }

  NOTRE_PART bytes end_of_text(const iterator &start) const {
    if constexpr (in_utf8) {
      return reinterpret_cast<bytes>(start.end);
    } else {
      return byte_at(start) + (simple.text.end - start);
    }
  }

  /// Goes back over the characters of the loop in front of a needle, but not
  /// beyond next.
  NOTRE_PART bytes go_back_in_loop(bytes needle,
                                   [[maybe_unused]] bytes next) const {
    constexpr int loop = needles.front.loop;
    if constexpr (loop == none) {
      return needle;
    } else {
      constexpr byte_set right = plans.at[loop].inside.bytes;
      using test = byte_test<right.words[0], right.words[1], right.words[2],
                             right.words[3]>;
      constexpr int most = plans.at[loop].size.most;
      const std::ptrdiff_t room = needle - next;
      return go_back_over<widest_block, test>(
          needle, needle - (most == none || room < most ? room : most),
          byte_at(simple.text.from));
    }
  }

  /// The first place, but not before next, where a match can begin that has
  /// its loop, or else its needle, at last.
  NOTRE_PART static bytes go_back(bytes last, bytes next) {
    using head =
        byte_test<needles.front.head.words[0], needles.front.head.words[1],
                  needles.front.head.words[2], needles.front.head.words[3]>;
    constexpr int most = needles.front.size.most;
    bytes first = last;
    while (first != next && (most == none || last - first < most) &&
           head::has(first[-1])) {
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
      go_on(start);
    }
    return false;
  }
};

} // namespace notre::detail

#endif
