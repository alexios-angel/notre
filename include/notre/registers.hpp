#ifndef NOTRE_REGISTERS_HPP
#define NOTRE_REGISTERS_HPP

#include "memory.hpp"
#include "pattern.hpp"
#include "state.hpp"

// The registers of the machine. Behind them is its stack, which has the old
// values of registers that have changed and the parts that have another way.

namespace notre::detail {

/// A register, or an entry of the stack: the old value of a register, or a part
/// that has another way.
template <typename It> struct slot {
  int what; ///< the number of the register, or ~that of the part
  std::ptrdiff_t n;
  It at;
  It end{}; ///< only groups have one
};

/// There is a register for each part of the pattern, then one for the whole
/// match and one for each group, and two for calls. How many slots come first
/// differs between C++17 and C++20. A program may have files of both, so the
/// number belongs to the type.
template <typename It, int First = slots_at_first>
class NOTRE_PER_PROCESSOR registers : public memory<slot<It>, First> {
  using memory<slot<It>, First>::all;
  using number = std::ptrdiff_t;

  const node *nodes;
  int frame;  ///< where the newest call began, and where the stack was
  int caller; ///< the part that called
  int base;   ///< where the stack begins

public:
  using memory<slot<It>, First>::size;

  const int groups; ///< the whole match, which is group 0

  constexpr explicit registers(const program &code)
      : nodes(code.nodes), frame(code.count.nodes + code.count.groups + 1),
        caller(frame + 1), base(caller + 1), groups(code.count.nodes) {
    this->reserve(base);
    for (int i = 0; i < base; ++i) {
      all[i].what = i;
    }
  }

  constexpr bool has_stack() const { return size > base; }

  /// Gives a register a new value and keeps the old one for the way back.
  constexpr void note(const slot<It> &value) {
    if (size == base || all[size - 1].what != value.what) {
      this->push(all[value.what]);
    }
    all[value.what] = value;
  }

  /// Forgets the other ways above a height, but not the old values.
  constexpr void forget_ways(number height) {
    number kept = height;
    for (number i = height; i < size; ++i) {
      if (all[i].what >= 0) {
        all[kept++] = all[i];
      }
    }
    size = kept;
  }

  /// Gives all registers the values that they had at a height.
  constexpr void undo(number height) {
    while (size > height) {
      const slot<It> last = this->pop();
      if (last.what >= 0) {
        all[last.what] = last;
      }
    }
  }

  /// What a group has matched. The whole match has the number 0.
  constexpr group_state<It> group(int which) const {
    const slot<It> &found = all[groups + which];
    return {found.at, found.end, found.n};
  }

  // Calls. What the group changes is saved, and comes back at its end.
  //
  // A group may call itself at the place where it began: (\d+|(?1)\+\d+) takes
  // 1+2+3 like that. A call inside of others at the same place can only find
  // something new when the outermost of them has come to its end, and further
  // than when the newest one began. Without that, they would go on for ever.

  /// Begins a call, unless it can't find anything new.
  template <typename Text>
  constexpr bool begin_call(int i, const It &here, const Text &text) {
    const int to = nodes[i].b;
    const number height = size;
    const number newest = find_call(frame, to, here, text);
    It reached = here;
    if (newest != none) {
      number outermost = newest;
      while (known_of(outermost, to).n == is_inner) {
        outermost = find_call(all[outermost].n - 1, to, here, text);
      }
      reached = known_of(outermost, to).end;
      if (known_of(outermost, to).n == is_new ||
          (outermost != newest && known_of(newest, to).end == reached)) {
        return false;
      }
    }
    save(frame, caller);
    save(first_inside(nodes, to), to);
    save(groups + 1, frame - 1);
    all[frame] = {frame, height + 1, here};
    all[caller] = {caller, i, here};
    slot<It> &mine = known_of(frame, to);
    mine.n = newest == none ? is_new : is_inner;
    mine.end = reached;
    return true;
  }

  /// Whether the newest call is one of this group. 0 stands for any group.
  constexpr bool is_called(int group) const {
    return all[frame].n != 0 &&
           (group == 0 || nodes[nodes[all[caller].n].b].a == group);
  }

  /// Whether the end of a group is the end of the newest call.
  constexpr bool ends_call(int group) const {
    return all[frame].n != 0 && nodes[all[caller].n].b == group;
  }

  /// Gives the part that called.
  template <typename Text>
  constexpr int end_call(int group, const It &here, const Text &text) {
    slot<It> &mine = known_of(frame, group);
    if (mine.n == is_new ||
        (mine.n == has_ended && !text.is_in_order(here, mine.end))) {
      mine.n = has_ended;
      mine.end = here;
    }
    const auto call = static_cast<int>(all[caller].n);
    const number from = all[frame].n - 1;
    const int inside = group - first_inside(nodes, group) + 1;
    const number to = from + 2 + inside + (frame - 1 - groups);
    for (number i = from; i < to; ++i) {
      const slot<It> old = all[i];
      note(old);
    }
    return call;
  }

private:
  // What else is known about a call.
  static constexpr number is_new = 0;    ///< it hasn't come to its end yet
  static constexpr number has_ended = 1; ///< it has, and the furthest is known
  static constexpr number is_inner = 2;  ///< it is inside of others at the same
                                         ///< place, and how far the outermost
                                         ///< had come before is known

  /// This lies where the old value of the group's register is kept, for that
  /// one has neither a number nor an end.
  constexpr slot<It> &known_of(number call, int group) {
    return all[all[call].n + 1 + group - first_inside(nodes, group)];
  }

  /// Finds the newest call of a group that began here, from a call on outwards.
  /// The calls around one that began before this place did so, too. Only a look
  /// at what comes before can go back, and when calls go there and back for
  /// ever, this notices it at the first of their places.
  template <typename Text>
  constexpr number find_call(number call, int group, const It &here,
                             const Text &text) const {
    while (all[call].n != 0) {
      const bool is_here = all[call].at == here;
      if (is_here && nodes[all[call + 1].n].b == group) {
        return call;
      }
      if (!is_here &&
          !(Text::has_places && text.is_in_order(here, all[call].at))) {
        return none;
      }
      call = all[call].n - 1;
    }
    return none;
  }

  /// Keeps the values of all registers from one to another.
  constexpr void save(int from, int last) {
    for (int i = from; i <= last; ++i) {
      this->push(all[i]);
    }
  }
};

} // namespace notre::detail

#endif
