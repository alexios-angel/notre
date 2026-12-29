#ifndef NOTRE__REGISTERS__HPP
#define NOTRE__REGISTERS__HPP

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

  constexpr void begin_call(int i, It here) {
    const int to = nodes[i].b;
    const number height = size;
    save(frame, caller);
    save(first_inside(nodes, to), to);
    save(groups + 1, frame - 1);
    all[frame] = {frame, height + 1, here};
    all[caller] = {caller, i, here};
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
  constexpr int end_call(int group) {
    const auto call = static_cast<int>(all[caller].n);
    const number first = all[frame].n - 1;
    const int inside = group - first_inside(nodes, group) + 1;
    const number last = first + 2 + inside + (frame - 1 - groups);
    for (number i = first; i < last; ++i) {
      const slot<It> old = all[i];
      note(old);
    }
    return call;
  }

  /// Whether the newest call of a group began here too. Then it would only
  /// call itself again and again.
  constexpr bool is_endless(int group, It here) const {
    slot<It> newest = all[frame];
    number call = all[caller].n;
    while (newest.n != 0) {
      if (nodes[call].b == group) {
        return newest.at == here;
      }
      call = all[newest.n].n;
      newest = all[newest.n - 1];
    }
    return false;
  }

private:
  /// Keeps the values of all registers from one to another.
  constexpr void save(int from, int last) {
    for (int i = from; i <= last; ++i) {
      this->push(all[i]);
    }
  }
};

} // namespace notre::detail

#endif
