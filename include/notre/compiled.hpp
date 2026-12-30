#ifndef NOTRE_COMPILED_HPP
#define NOTRE_COMPILED_HPP

#include "route.hpp"
#include "simple_parts.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <utility>
#endif

// Matches a pattern at run time, with a function for each of its parts. The
// compiler puts them together to one that knows only this pattern.
//
// The plan says how. A part with one way through it is a step: it matches or
// not, and is never tried again. A part with several ways calls everything
// that comes behind it for each way, until one is right.

namespace notre::detail {

/// Some characters of a text, or nothing.
template <typename It, bool IsThere> struct row_of {
  It begin;
  It end;
};

template <typename It> struct row_of<It, false> {};

/// Matches the pattern in the table T. A search knows already that some
/// characters are right for the loop Known, which can take all of them.
template <const auto &T, unsigned char Mode, bool ToEnd, typename Text,
          int Known = none>
struct compiled {
  using parts = simple_parts<T, Mode, ToEnd, Text>;
  using iterator = typename parts::iterator;
  using spot = typename parts::spot;

  static constexpr const auto &plans = parts::plans;
  static constexpr route path{T.nodes, plans.at};
  static constexpr int root = T.count.nodes - 1;

  parts simple;
  row_of<iterator, Known != none> known{};

  /// Matches where the state is. Moves it behind the match.
  NOTRE_WHOLE bool match(spot &at) const {
    constexpr int first = T.nodes[root].first;
    if constexpr (plans.at[root].how == way::first) {
      return run<first>(at);
    } else {
      return row<first, false>(at, steps_of<first>()) &&
             simple.template is_right_behind<root>(at.here);
    }
  }

  /// The same, with all that it calls in one function.
  NOTRE_FLATTEN bool match_flat(spot &at) const { return match(at); }

private:
  template <int I> using test_of = typename parts::template test_of<I>;

  // Steps: parts with one way through them

  template <int I>
  using steps_of = std::make_integer_sequence<int, path.count_steps(I)>;

  /// Matches the steps from the part on. They aren't inside of each other, for
  /// then a compiler would work on the last one again for each before it.
  /// HasRoom says that somebody has already looked for enough characters, or
  /// that the match has gone back over as many.
  template <int I, bool HasRoom, int... Is>
  NOTRE_PART bool row([[maybe_unused]] spot &at,
                      std::integer_sequence<int, Is...>) const {
    constexpr int next = path.go_to(I, static_cast<int>(sizeof...(Is)));
    [[maybe_unused]] constexpr bool is_there =
        HasRoom || (I >= 0 && T.nodes[I].kind == part::back);
    const bool found = (step<I, Is, is_there>(at) && ...);
    if constexpr (path.is_step(next)) {
      return found && row<next, is_there>(at, steps_of<next>());
    } else {
      return found;
    }
  }

  /// Takes the step that comes so many parts later than another one.
  template <int From, int Later, bool HasRoom>
  NOTRE_PART bool step(spot &at) const {
    constexpr int i = path.go_to(From, Later);
    constexpr node me = T.nodes[i];
    [[maybe_unused]] constexpr bool is_there = HasRoom || path.is_fixed(i);
    constexpr int room = path.room_for(From, Later, HasRoom);
    if (!simple.template has_room<room>(at.here)) {
      return false;
    }
    if constexpr (plans.at[i].is_single) {
      return simple.template take<test_of<i>, 1, 1>(at.here);
    } else if constexpr (i == Known) {
      return simple.template take<test_of<me.first>, me.a, me.a>(at.here) &&
             take_known(at.here);
    } else if constexpr (path.repeats_single(i)) {
      return simple.template take<test_of<me.first>, me.a, path.most_rounds(i)>(
          at.here);
    } else if constexpr (me.kind == part::look) {
      return step_look<i>(at);
    } else if constexpr (plans.at[i].how == way::first) {
      return run_inside<i>(at);
    } else if constexpr (me.kind == part::loop) {
      return step_loop<i, is_there>(at);
    } else if constexpr (me.kind == part::either) {
      return step_branches<me.first, is_there>(at);
    } else if constexpr (me.kind == part::group) {
      const iterator begin = at.here;
      if (!row<me.first, is_there>(at, steps_of<me.first>())) {
        return false;
      }
      at.groups[me.a - 1] = {begin, at.here, 1};
      return true;
    } else if constexpr (me.kind == part::atomic) {
      return row<me.first, is_there>(at, steps_of<me.first>());
    } else {
      return simple.template passes<i>(at);
    }
  }

  // Where a part fails, others go on from the state before it. When there are
  // no groups inside of the part, that is only a place.

  template <int I>
  using state_before = std::conditional_t<path.has_groups(I), spot, iterator>;

  template <int I> NOTRE_PART bool step_look(spot &at) const {
    constexpr node me = T.nodes[I];
    constexpr bool is_behind = (me.traits & behind) != 0;
    const state_before<I> before = at;
    bool found = false;
    if constexpr (plans.at[I].how == way::first) {
      found = run_inside<I>(at);
    } else {
      found = row<me.first, is_behind>(at, steps_of<me.first>());
    }
    if constexpr (is_behind && !Text::can_step_back) {
      found = found && at.here == static_cast<iterator>(before);
    }
    if constexpr ((me.traits & negative) != 0) {
      at.go_back(before);
      return !found;
    } else {
      at.here = before;
      return found;
    }
  }

  template <int I, bool HasRoom> NOTRE_PART bool step_loop(spot &at) const {
    constexpr node me = T.nodes[I];
    for (std::ptrdiff_t rounds = 0; rounds != path.most_rounds(I); ++rounds) {
      const state_before<I> before = at;
      if (!row<me.first, HasRoom>(at, steps_of<me.first>())) {
        at.go_back(before);
        return rounds >= me.a;
      }
    }
    return true;
  }

  /// Takes the branch or one behind it. An empty branch matches everywhere, so
  /// there what comes next has to be right for it.
  template <int I, bool HasRoom> NOTRE_PART bool step_branches(spot &at) const {
    constexpr node me = T.nodes[I];
    [[maybe_unused]] const state_before<I> before = at;
    bool found = true;
    if constexpr (me.next >= 0 && plans.at[I].can_be_empty()) {
      found = simple.template is_right_behind<I>(at.here) ||
              simple.template is_next<test_of<I>>(at.here);
    }
    if constexpr (plans.at[I].how == way::first) {
      found = found && run<me.first>(at);
    } else {
      found = found && row<me.first, HasRoom>(at, steps_of<me.first>());
    }
    if constexpr (path.takes_many(I)) {
      found =
          found && simple.template take<test_of<me.first>, 0, none>(at.here);
    }
    if constexpr (me.next >= 0) {
      if (!found) {
        at.go_back(before);
        return step_branches<me.next, HasRoom>(at);
      }
    }
    return found;
  }

  // Runs: they match a part and everything that comes behind it, up to the end
  // of the part around them that keeps its first way.

  template <int I> NOTRE_PART bool run(spot &at) const {
    if constexpr (I < 0) {
      return leave<marked(I)>(at);
    } else if constexpr (plans.at[I].how == way::several) {
      return run_inside<I>(at);
    } else {
      return row<I, false>(at, steps_of<I>()) && run<path.behind_steps(I)>(at);
    }
  }

  /// Tries the ways through a part.
  template <int I> NOTRE_PART bool run_inside(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::loop) {
      return run_loop<I>(at);
    } else if constexpr (me.kind == part::either) {
      return run_branches<me.first>(at);
    } else {
      if constexpr (me.kind == part::group && me.a > 0) {
        at.groups[me.a - 1].begin = at.here;
      }
      return run<me.first>(at);
    }
  }

  /// The end of what is inside of the part.
  template <int I> NOTRE_PART bool leave(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.kind == part::branch) {
      return plans.at[I].how == way::first
                 ? simple.template is_right_behind<I>(at.here)
                 : share<me.a>(at);
    } else if constexpr (me.kind == part::loop) {
      return share<I>(at);
    } else {
      if constexpr (me.kind == part::group && me.a > 0) {
        at.groups[me.a - 1].end = at.here;
        at.groups[me.a - 1].is_set = 1;
      }
      return go_on<I>(at);
    }
  }

  /// Goes on behind the part, which has matched.
  template <int I> NOTRE_PART bool go_on(spot &at) const {
    constexpr part kind = T.nodes[I].kind;
    if constexpr (plans.at[I].how != way::first) {
      return run<T.nodes[I].next>(at);
    } else {
      return kind == part::atomic || kind == part::look ||
             simple.template is_right_behind<I>(at.here);
    }
  }

  /// The same for parts that have several ways to their end. What comes behind
  /// them isn't there once for each way, unless it is little.
  template <int I> NOTRE_PART bool share(spot &at) const {
    if constexpr (path.count_behind(I) < 8) {
      return go_on<I>(at);
    } else {
      return go_on_once<I>(at);
    }
  }

  template <int I>
  NOTRE_NEVER_INLINE NOTRE_FLATTEN bool go_on_once(spot &at) const {
    return go_on<I>(at);
  }

  template <int I> NOTRE_PART bool run_branches(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.next < 0) {
      return run_branch<I>(at);
    } else {
      const spot before = at;
      if (run_branch<I>(at)) {
        return true;
      }
      at = before;
      return run_branches<me.next>(at);
    }
  }

  template <int I> NOTRE_PART bool run_branch(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (plans.at[I].how == way::first) {
      return run<me.first>(at) && share<me.a>(at);
    } else {
      return run<me.first>(at);
    }
  }

  template <int I> NOTRE_PART bool run_loop(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.a == 1 && me.b == 1) {
      return run<me.first>(at);
    } else if constexpr (me.b == 1) {
      return run_once<I>(at);
    } else if constexpr ((me.traits & lazy) != 0) {
      return run_lazy<I>(at);
    } else if constexpr (path.repeats_single(I) && Text::can_step_back) {
      return run_characters<I>(at);
    } else {
      return run_rounds<I>(at);
    }
  }

  /// Takes one round or none.
  template <int I> NOTRE_PART bool run_once(spot &at) const {
    constexpr node me = T.nodes[I];
    constexpr bool is_lazy = (me.traits & lazy) != 0;
    const spot before = at;
    if (is_lazy ? share<I>(at) : run<me.first>(at)) {
      return true;
    }
    at = before;
    return is_lazy ? run<me.first>(at) : share<I>(at);
  }

  /// Takes one round more each time.
  template <int I> NOTRE_PART bool run_lazy(spot &at) const {
    constexpr node me = T.nodes[I];
    for (std::ptrdiff_t rounds = 0;; ++rounds) {
      spot next = at;
      if (rounds >= me.a && go_on<I>(next)) {
        at = next;
        return true;
      }
      if (rounds == me.b || !row<me.first, false>(at, steps_of<me.first>())) {
        return false;
      }
    }
  }

  /// Takes all that the loop Known can take behind its least characters. When
  /// it began before those that are known, then it goes there step by step.
  NOTRE_PART bool take_known(iterator &here) const {
    constexpr node me = T.nodes[Known];
    using test = test_of<me.first>;
    std::ptrdiff_t left = path.most_rounds(Known) - me.a;
    if (here - known.begin >= me.a && here < known.end)
      NOTRE_LIKELY {
        left -= known.end - here;
        here = known.end;
      }
    if constexpr (me.b == none) {
      return simple.template take<test, 0, none>(here);
    } else {
      for (; left > 0 && simple.template is_next<test>(here); --left) {
        ++here;
      }
      return true;
    }
  }

  /// Goes as far as it can, and then back by one character each time.
  template <int I> NOTRE_PART bool run_characters(spot &at) const {
    constexpr node me = T.nodes[I];
    using test = test_of<me.first>;
    if (!simple.template has_room<me.a>(at.here) ||
        !simple.template take<test, me.a, me.a>(at.here)) {
      return false;
    }
    const iterator least = at.here;
    if constexpr (I == Known) {
      take_known(at.here);
    } else {
      simple.template take<test, 0, me.b == none ? none : me.b - me.a>(at.here);
    }
    for (;; simple.text.step_back(at.here)) {
      spot next = at;
      if (go_on<I>(next)) {
        at = next;
        return true;
      }
      if (at.here == least) {
        return false;
      }
    }
  }

  /// Goes as far as it can, and then back to the places where what comes next
  /// can come behind the loop.
  template <int I> NOTRE_PART bool run_rounds(spot &at) const {
    constexpr node me = T.nodes[I];
    way_back<spot> before;
    std::ptrdiff_t rounds = 0;
    for (spot next = at;
         rounds != me.b && row<me.first, false>(next, steps_of<me.first>());
         ++rounds) {
      if (rounds >= me.a && simple.template is_right_behind<I>(at.here)) {
        before.push(at);
      }
      at = next;
    }
    bool is_left = rounds >= me.a;
    while (is_left && !go_on<I>(at)) {
      is_left = before.pop(at);
    }
    return is_left;
  }
};

} // namespace notre::detail

#endif
