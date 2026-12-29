#ifndef NOTRE_ROUTE_HPP
#define NOTRE_ROUTE_HPP

#include "part_plan.hpp"

// Answers what the code for a pattern has to know about the plan: how far it
// can go without asking, and where it comes to.

namespace notre::detail {

struct route {
  const node *nodes;
  const part_plan *plans;

  // Steps are parts with one way through them. Several of them follow each
  // other, and then comes ~the part around them or one with several ways.

  constexpr bool is_step(int i) const {
    return i >= 0 && plans[i].how != way::several;
  }

  /// The part that comes so many steps later.
  constexpr int go_to(int i, int count) const {
    for (; count > 0; --count) {
      i = nodes[i].next;
    }
    return i;
  }

  /// How many steps there are from a part on. A compiler takes only so many at
  /// once.
  constexpr int count_steps(int i) const {
    int count = 0;
    for (; is_step(i) && count < 32; i = nodes[i].next) {
      ++count;
    }
    return count;
  }

  /// What comes behind the last step.
  constexpr int behind_steps(int i) const {
    while (is_step(i)) {
      i = nodes[i].next;
    }
    return i;
  }

  // Room: the characters that a part takes in any case

  constexpr bool is_fixed(int i) const {
    return plans[i].size.least == plans[i].size.most;
  }

  constexpr bool repeats_single(int i) const {
    return is_over_single(nodes[i], nodes, plans);
  }

  /// How many characters to look for before a step, so that the parts from
  /// there on don't have to do it one by one. They reach up to the first one
  /// that can take more or fewer. The step before may have looked already, or
  /// somebody else.
  constexpr int room_for(int first, int steps_before, bool has_room) const {
    if (has_room ||
        (steps_before > 0 && is_fixed(go_to(first, steps_before - 1)))) {
      return 0;
    }
    length room = no_length;
    for (int i = go_to(first, steps_before); is_step(i); i = nodes[i].next) {
      if (!is_fixed(i)) {
        return repeats_single(i) ? (room + plans[i].size).least : room.least;
      }
      room = room + plans[i].size;
    }
    return room.least;
  }

  // Loops and branches

  /// A loop takes only as many rounds as it has to when nothing can fail
  /// behind it.
  constexpr int most_rounds(int i) const {
    const node &me = nodes[i];
    return plans[i].is_sure && (me.traits & lazy) != 0 ? me.a : me.b;
  }

  /// Whether a branch can take all characters that fit at once, because the
  /// loop around it would come back to it for each.
  constexpr bool takes_many(int branch) const {
    const int either = nodes[branch].a;
    const int loop = marked(nodes[either].next);
    return plans[branch].is_single && nodes[either].first == branch &&
           loop >= 0 && nodes[loop].kind == part::loop &&
           nodes[loop].first == either && nodes[loop].a <= 1 &&
           plans[loop].how == way::only && most_rounds(loop) == none;
  }

  // Ways back

  /// Whether a part may change a group. If not, a place is enough to go back
  /// to where it began.
  constexpr bool has_groups(int i) const {
    bool found = false;
    for (int k = first_inside(nodes, i); k < i; ++k) {
      found = found || nodes[k].kind == part::group;
    }
    return found;
  }

  /// How many parts come behind a part, up to the end of the one around them
  /// that keeps its first way. The parts inside have the lower numbers.
  constexpr int count_behind(int i) const {
    int last = part_around(nodes, i);
    while (part_around(nodes, last) != last && plans[last].how != way::first) {
      last = part_around(nodes, last);
    }
    return last - i;
  }
};

} // namespace notre::detail

#endif
