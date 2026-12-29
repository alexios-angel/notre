#ifndef NOTRE__COMPILED__HPP
#define NOTRE__COMPILED__HPP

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

/// Matches the pattern in the table T.
template <const auto &T, unsigned char Mode, bool ToEnd, typename Text>
struct compiled {
  using parts = simple_parts<T, Mode, ToEnd, Text>;
  using iterator = typename parts::iterator;
  using spot = typename parts::spot;

  static constexpr const auto &plans = parts::plans;
  static constexpr int root = T.count.nodes - 1;

  parts simple;

  /// The state in which a match begins.
  static spot begin_at(iterator start) {
    spot at{};
    at.here = start;
    return at;
  }

  /// Matches where the state is. Moves it behind the match.
  NOTRE_FLATTEN bool match(spot &at) const {
    if constexpr (plans.at[root].how == way::first) {
      return step<root>(at);
    } else {
      return row<T.nodes[root].first>(at) &&
             simple.template is_right_behind<root>(at.here);
    }
  }

  /// Looks for a place that matches. Gives it back in start.
  NOTRE_FLATTEN bool search(spot &at, iterator &start) const {
    for (start = simple.text.from;; ++start) {
      at = begin_at(start);
      if (match(at)) {
        return true;
      }
      if (start == simple.text.end) {
        return false;
      }
    }
  }

private:
  // Steps: parts with one way through them

  /// Some parts behind each other that are steps.
  struct steps_ahead {
    int count;
    int next; ///< the part behind them, or ~ the one around them
  };

  /// The steps from a part on. A compiler takes only so many at once.
  static constexpr steps_ahead steps_from(int i) {
    int count = 0;
    while (i >= 0 && plans.at[i].how != way::several && count < 32) {
      i = T.nodes[i].next;
      ++count;
    }
    return {count, i};
  }

  static constexpr int go_to(int i, int count) {
    for (; count > 0; --count) {
      i = T.nodes[i].next;
    }
    return i;
  }

  /// Matches the steps from the part on. They aren't inside of each other, for
  /// then a compiler would work on the last one again for each before it.
  template <int I, int... Is>
  NOTRE_PART bool steps([[maybe_unused]] spot &at,
                        std::integer_sequence<int, Is...>) const {
    return (step<go_to(I, Is)>(at) && ...);
  }

  /// Matches parts that come behind each other, from this one on.
  template <int I> NOTRE_PART bool row(spot &at) const {
    constexpr steps_ahead mine = steps_from(I);
    const bool found =
        steps<I>(at, std::make_integer_sequence<int, mine.count>());
    if constexpr (mine.next < 0) {
      return found;
    } else {
      return found && row<mine.next>(at);
    }
  }

  template <int I> NOTRE_PART bool step(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (plans.at[I].is_single) {
      return simple.template take<I, 1>(at.here);
    } else if constexpr (me.kind == part::look) {
      return step_look<I>(at);
    } else if constexpr (plans.at[I].how == way::first) {
      return run_inside<I>(at);
    } else if constexpr (me.kind == part::loop) {
      return step_loop<I>(at);
    } else if constexpr (me.kind == part::either) {
      return step_branches<me.first>(at);
    } else if constexpr (me.kind == part::group) {
      const iterator begin = at.here;
      const bool found = row<me.first>(at);
      at.groups[me.a - 1] = {begin, at.here, 1};
      return found;
    } else if constexpr (me.kind == part::atomic) {
      return row<me.first>(at);
    } else {
      return simple.template passes<I>(at);
    }
  }

  template <int I> NOTRE_PART bool step_look(spot &at) const {
    constexpr node me = T.nodes[I];
    spot inside = at;
    bool found = false;
    if constexpr (plans.at[I].how == way::first) {
      found = run_inside<I>(inside);
    } else {
      found = row<me.first>(inside);
    }
    if constexpr ((me.traits & behind) != 0 && !Text::can_step_back) {
      found = found && inside.here == at.here;
    }
    if constexpr ((me.traits & negative) != 0) {
      return !found;
    } else {
      inside.here = at.here;
      at = inside;
      return found;
    }
  }

  template <int I> NOTRE_PART bool step_loop(spot &at) const {
    constexpr node me = T.nodes[I];
    constexpr bool takes_least = plans.at[I].is_sure && (me.traits & lazy) != 0;
    constexpr int most = takes_least ? me.a : me.b;
    if constexpr (is_over_single(me)) {
      if (!simple.template take<me.first, me.a>(at.here)) {
        return false;
      }
      simple.template skip<me.first, most == none ? none : most - me.a>(
          at.here);
      return true;
    } else {
      std::ptrdiff_t rounds = 0;
      for (spot next = at; rounds != most && row<me.first>(next); ++rounds) {
        at = next;
      }
      return rounds >= me.a;
    }
  }

  /// Whether all that a loop repeats is one character.
  static constexpr bool is_over_single(const node &loop) {
    return loop.first >= 0 && T.nodes[loop.first].next < 0 &&
           plans.at[loop.first].is_single;
  }

  /// Takes the branch or one behind it. An empty branch matches everywhere, so
  /// there what comes next has to be right for it.
  template <int I> NOTRE_PART bool step_branches(spot &at) const {
    constexpr node me = T.nodes[I];
    if constexpr (me.next < 0) {
      return step_branch<I>(at);
    } else {
      spot end = at;
      if (simple.template can_begin<I>(at.here) && step_branch<I>(end)) {
        at = end;
        return true;
      }
      return step_branches<me.next>(at);
    }
  }

  template <int I> NOTRE_PART bool step_branch(spot &at) const {
    if constexpr (plans.at[I].how == way::first) {
      return run<T.nodes[I].first>(at);
    } else {
      return row<T.nodes[I].first>(at);
    }
  }

  // Runs: they match a part and everything that comes behind it, up to the end
  // of the part around them that keeps its first way.

  template <int I> NOTRE_PART bool run(spot &at) const {
    if constexpr (I < 0) {
      return leave<~I>(at);
    } else if constexpr (plans.at[I].how == way::several) {
      return run_inside<I>(at);
    } else {
      constexpr steps_ahead mine = steps_from(I);
      return steps<I>(at, std::make_integer_sequence<int, mine.count>()) &&
             run<mine.next>(at);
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
  /// them isn't there once for each way, unless it is little. The parts inside
  /// have the lower numbers.
  template <int I> NOTRE_PART bool share(spot &at) const {
    if constexpr (root - I < 8) {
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
    } else if constexpr (is_over_single(me) && Text::can_step_back) {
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
      if (rounds == me.b || !row<me.first>(at)) {
        return false;
      }
    }
  }

  /// Goes as far as it can, and then back by one character each time.
  template <int I> NOTRE_PART bool run_characters(spot &at) const {
    constexpr node me = T.nodes[I];
    if (!simple.template take<me.first, me.a>(at.here)) {
      return false;
    }
    const iterator least = at.here;
    simple.template skip<me.first, me.b == none ? none : me.b - me.a>(at.here);
    for (;; --at.here) {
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
    for (spot next = at; rounds != me.b && row<me.first>(next); ++rounds) {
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
