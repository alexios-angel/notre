#ifndef NOTRE__SEARCHING__HPP
#define NOTRE__SEARCHING__HPP

#include "compiled.hpp"
#include "finder.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <iterator>
#include <type_traits>
#endif

// Searches a subject for a pattern at run time. It tries the pattern only at
// places where a match can begin.

namespace notre::detail {

/// Whether a text lies in memory byte by byte, so that needles can be found.
template <typename It, typename End> constexpr bool is_row_of_bytes() {
  using unit = typename std::iterator_traits<It>::value_type;
  if constexpr (!std::is_same_v<It, End> || !std::is_integral_v<unit> ||
                sizeof(unit) != 1) {
    return false;
  } else if constexpr (std::is_pointer_v<It>) {
    return std::is_convertible_v<It, const void *>;
  } else {
#if defined(__cpp_lib_ranges)
    return std::contiguous_iterator<It>;
#else
    return false;
#endif
  }
}

/// Finds out where matches of a pattern can begin.
struct start_finder {
  const program &code;
  const part_plan *plans;
  unsigned char mode;

  /// Whether a row of parts matches only where the subject begins.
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
  using matcher_type = compiled<T, Mode, false, Text>;
  using parts = typename matcher_type::parts;
  using iterator = typename parts::iterator;
  using spot = typename parts::spot;

  static constexpr const auto &plans = parts::plans;
  static constexpr int root = T.count.nodes - 1;
  static constexpr program code = T.view();
  static constexpr start_finder starts{code, plans.at, Mode};
  static constexpr needle_plan needles =
      needle_chooser{code, plans.at, Mode}.choose();
  static constexpr int run = starts.leading_run();

  matcher_type pattern;

  /// Looks for the first match. It begins at start and ends where the state
  /// is.
  NOTRE_WHOLE bool search(spot &at, iterator &start) const {
    const Text &text = pattern.simple.text;
    start = text.from;
    if constexpr (starts.is_at_begin(T.nodes[root].first)) {
      return matches(at, start);
    } else if constexpr (needles.count > 0 &&
                         is_row_of_bytes<iterator, decltype(Text::end)>()) {
      return text.from != text.end && search_from_needles(at, start);
    } else {
      return search_everywhere(at, start);
    }
  }

private:
  /// Whether a match begins at start. A pattern that takes something is only
  /// tried where the first character is right.
  NOTRE_PART bool matches(spot &at, iterator start) const {
    if (!plans.at[root].can_be_empty() &&
        !pattern.simple.template is_next<root>(start)) {
      return false;
    }
    at = matcher_type::begin_at(start);
    return pattern.match(at);
  }

  NOTRE_PART bool search_everywhere(spot &at, iterator &start) const {
    while (!matches(at, start)) {
      if (start == pattern.simple.text.end) {
        return false;
      }
      ++start;
    }
    return true;
  }

  NOTRE_PART bool search_from_needles(spot &at, iterator &start) const {
    constexpr needle_set<needles.count, needles.size, kind_of(needles)> wanted{
        needles};
    const Text &text = pattern.simple.text;
    const auto *end =
        reinterpret_cast<const unsigned char *>(&*start) + (text.end - start);
    while (text.end - start > needles.before.least) {
      const auto *from = end - (text.end - start) + needles.before.least;
      const iterator needle = text.end - (end - find_needle(from, end, wanted));
      if (needle == text.end) {
        return false;
      }
      start = go_back(needle, start);
      if (search_up_to(needle - needles.before.least, at, start)) {
        return true;
      }
    }
    return false;
  }

  /// The first place, but not before next, where a match with this needle can
  /// begin.
  NOTRE_PART static iterator go_back(iterator needle, iterator next) {
    using head = byte_test<needles.head.words[0], needles.head.words[1],
                           needles.head.words[2], needles.head.words[3]>;
    constexpr int most = needles.before.most;
    iterator first = needle;
    while (first != next && (most == none || needle - first < most) &&
           head::has(static_cast<unsigned char>(*(first - 1)))) {
      --first;
    }
    return first;
  }

  /// Tries all places from start to the last one, but not those in a leading
  /// run.
  NOTRE_PART bool search_up_to(iterator last, spot &at, iterator &start) const {
    while (start <= last) {
      if (matches(at, start)) {
        return true;
      }
      if constexpr (run != none) {
        pattern.simple.template skip<run, none>(start);
      }
      if (start != pattern.simple.text.end) {
        ++start;
      }
    }
    return false;
  }
};

} // namespace notre::detail

#endif
