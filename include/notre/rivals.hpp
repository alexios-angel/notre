#ifndef NOTRE_RIVALS_HPP
#define NOTRE_RIVALS_HPP

#include "part_plan.hpp"

// Finds out whether a part that has matched may still be the wrong choice,
// because something else could have matched the same characters. To do so, it
// follows both ways through the pattern side by side, from one character that
// both can take to the next.
//
// Where it is easier, it takes a way for possible that isn't. Then a match only
// takes longer.

namespace notre::detail {

/// A character that a pattern can take next: a part, and which character of it
/// when it is a text.
struct next_char {
  int part;
  int unit;
};

/// Where a way through a pattern can go on.
struct way_ahead {
  next_char at[12];
  int count;
  bool is_through; ///< it can be complete, whatever comes next
  bool is_at_end;  ///< it can be complete if the subject ends here
  bool is_unknown; ///< it can go on in ways that aren't here

  constexpr void add(next_char one) {
    if (count == 12) {
      is_unknown = true;
      return;
    }
    at[count++] = one;
  }
};

/// Compares ways through a pattern.
struct rivals {
  const program &code;
  const part_plan *plans;
  unsigned char mode;
  bool to_end;
  int tests_left = 500; ///< so that no pattern takes long

  /// Whether a loop may have to leave out a round that has matched.
  constexpr bool round_may_be_wrong(int loop) {
    way_ahead round{};
    way_ahead rest{};
    begin_row(code.nodes[loop].first, round);
    go_behind(loop, none, rest);
    return meet(round, loop, rest);
  }

  /// Whether one branch may be right when another one before it has matched.
  constexpr bool branch_may_be_wrong(int branch, int other) {
    way_ahead first{};
    way_ahead second{};
    begin_row(code.nodes[branch].first, first);
    if (begin_row(code.nodes[other].first, second) < 0) {
      go_behind(code.nodes[other].a, none, second);
    }
    return meet(first, branch, second);
  }

  /// Whether it may help that a greedy loop gives a round back. Then what
  /// comes behind the loop has to begin with a character of the round.
  constexpr bool is_wanted_back(int loop, const next_set &round) const {
    bool can_fail = false;
    for (int i = loop;;) {
      const int end = pass_row(code.nodes[i].next, round, can_fail);
      if (end >= 0) {
        return plans[end].begins.meets(round);
      }
      i = marked(end);
      const node &outer = code.nodes[i];
      const bool is_whole = i == code.count.nodes - 1;
      if (outer.kind == part::loop && outer.b != 1 &&
          begins_again(i, loop, round)) {
        return true;
      }
      if (is_whole || keeps_first_way(outer)) {
        // This was complete before, if nothing on the way has failed.
        return can_fail && !(is_whole && to_end);
      }
      i = outer.kind == part::branch ? outer.a : i;
    }
  }

private:
  /// Passes over parts that take nothing where a round begins. Gives back the
  /// first other one, or ~ the part around them. Says whether one of them can
  /// fail.
  constexpr int pass_row(int i, const next_set &round, bool &can_fail) const {
    while (i >= 0 && plans[i].can_be_empty() && !plans[i].begins.meets(round)) {
      can_fail = can_fail || plans[i].can_fail;
      i = code.nodes[i].next;
    }
    return i;
  }

  /// Whether another round of a loop can begin like a round of the loop inside
  /// it. When that is the loop inside itself, as in (?:a+|b)+, then it takes
  /// again what it has given back, and gets to no new place. This counts only
  /// where it matters how many rounds there were.
  constexpr bool begins_again(int loop, int inside,
                              const next_set &round) const {
    const node &me = code.nodes[loop];
    const bool is_counted = me.a > 1 || me.b != none ||
                            code.nodes[inside].b != none ||
                            code.count.has(part::again);
    way_ahead next{};
    begin_row(me.first, next);
    bool found = next.is_unknown;
    for (int k = 0; k < next.count && !found; ++k) {
      const int first = next.at[k].part;
      const bool is_itself =
          first < inside && first >= first_inside(code.nodes, inside);
      found = (is_counted || !is_itself) && set_at(next.at[k]).meets(round);
    }
    return found;
  }

  /// Adds what part i can begin with. Says whether it can take nothing.
  constexpr bool begin(int i, way_ahead &all) const {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::text:
    case part::dot:
    case part::one_of:
      if (plans[i].can_be_empty()) {
        return true;
      }
      all.add({i, 0});
      return false;
    case part::group:
    case part::atomic:
      return begin_row(me.first, all) < 0;
    case part::loop:
      return me.b == 0 || begin_row(me.first, all) < 0 || me.a == 0;
    case part::either:
      return begin_branches(me.first, all);
    case part::subject_end:
      all.is_at_end = true;
      return false;
    case part::cluster:
    case part::again:
    case part::call:
    case part::test:
    case part::back:
      all.is_unknown = true;
      return false;
    default:
      return true;
    }
  }

  constexpr bool begin_branches(int i, way_ahead &all) const {
    bool can_be_empty = false;
    for (; i >= 0; i = code.nodes[i].next) {
      can_be_empty = begin_row(code.nodes[i].first, all) < 0 || can_be_empty;
    }
    return can_be_empty;
  }

  /// Adds what the parts from i on can begin with. Gives back the part that
  /// has to take something, or ~ the part around them.
  constexpr int begin_row(int i, way_ahead &all) const {
    while (i >= 0 && begin(i, all)) {
      i = code.nodes[i].next;
    }
    return i;
  }

  /// Adds what can come behind part i, up to the end of the part last. Behind a
  /// branch are the other ones, but they take nothing here.
  constexpr void go_behind(int i, int last, way_ahead &all) const {
    for (;;) {
      const int end = begin_row(code.nodes[i].next, all);
      if (end >= 0) {
        return;
      }
      i = marked(end);
      const node &outer = code.nodes[i];
      if (i == last || keeps_first_way(outer)) {
        all.is_through = true;
        return;
      }
      if (i == code.count.nodes - 1) {
        all.is_through = all.is_through || !to_end;
        all.is_at_end = true;
        return;
      }
      if (outer.kind == part::loop && outer.b != 1) {
        begin_row(outer.first, all);
      }
    }
  }

  constexpr way_ahead behind(next_char c, int last) const {
    way_ahead all{};
    if (code.nodes[c.part].kind == part::text &&
        c.unit + 1 < code.nodes[c.part].b) {
      all.add({c.part, c.unit + 1});
    } else {
      go_behind(c.part, last, all);
    }
    return all;
  }

  constexpr next_set set_at(next_char c) const {
    const node &me = code.nodes[c.part];
    return me.kind == part::text ? set_of(code.units[me.a + c.unit],
                                          has_mode(me, mode, folds, keeps_case))
                                 : plans[c.part].begins;
  }

  /// Two characters that can be the same one of a subject.
  struct pair {
    next_char one;
    next_char other;

    constexpr bool operator==(const pair &that) const {
      return one.part == that.one.part && one.unit == that.one.unit &&
             other.part == that.other.part && other.unit == that.other.unit;
    }
  };

  struct pairs {
    pair at[32];
    int count;

    /// Adds a pair if it isn't there yet. Says whether there was room.
    constexpr bool add(const pair &more) {
      for (int i = 0; i < count; ++i) {
        if (at[i] == more) {
          return true;
        }
      }
      if (count == 32) {
        return false;
      }
      at[count++] = more;
      return true;
    }
  };

  /// Adds what both ways can take next. Says whether that was possible.
  constexpr bool add_pairs(const way_ahead &one, const way_ahead &other,
                           pairs &all) {
    bool is_known = !one.is_unknown && !other.is_unknown;
    for (int i = 0; i < one.count * other.count && is_known; ++i) {
      const pair both{one.at[i / other.count], other.at[i % other.count]};
      is_known = --tests_left >= 0 &&
                 (!set_at(both.one).meets(set_at(both.other)) || all.add(both));
    }
    return is_known;
  }

  /// Whether one way can be complete while the other one is still possible.
  /// The first one ends with the part last.
  constexpr bool meet(const way_ahead &one, int last, const way_ahead &other) {
    pairs all{};
    bool found = other.is_through || !add_pairs(one, other, all);
    for (int i = 0; i < all.count && !found; ++i) {
      const way_ahead mine = behind(all.at[i].one, last);
      const way_ahead its = behind(all.at[i].other, none);
      found = mine.is_through || mine.is_at_end || its.is_through ||
              !add_pairs(mine, its, all);
    }
    return found;
  }
};

} // namespace notre::detail

#endif
