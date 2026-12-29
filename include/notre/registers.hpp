#ifndef NOTRE__REGISTERS__HPP
#define NOTRE__REGISTERS__HPP

#include "memory.hpp"

// The registers of the machine. Behind them is its stack, which has the old
// values of registers that have changed and the parts that have another way.

namespace notre::detail {

/// A register, or an entry of the stack. Only an entry has to say what it is:
/// the register whose old value this is, or ~the part that has another way.
template <typename It> struct slot {
  int what;
  std::ptrdiff_t n;
  It at;
};

template <typename It>
class registers : public memory<slot<It>, slots_at_first> {
  using memory<slot<It>, slots_at_first>::all;

  std::ptrdiff_t base; ///< where the stack begins

public:
  using memory<slot<It>, slots_at_first>::size;

  constexpr explicit registers(std::ptrdiff_t count) : base(count) {
    this->reserve(count);
  }

  constexpr bool has_stack() const { return size > base; }

  /// Gives a register a new value and keeps the old one for the way back.
  constexpr void note(int which, It at, std::ptrdiff_t n) {
    if (size == base || all[size - 1].what != which) {
      save(which);
    }
    all[which] = {which, n, at};
  }

  constexpr void save(int which) {
    this->push({which, all[which].n, all[which].at});
  }

  /// Remembers that a part has another way to go on from a place.
  constexpr void remember(int part, It at, std::ptrdiff_t n) {
    this->push({~part, n, at});
  }

  /// Forgets the other ways above a height, but not the old values.
  constexpr void forget_ways(std::ptrdiff_t height) {
    std::ptrdiff_t kept = height;
    for (std::ptrdiff_t i = height; i < size; ++i) {
      if (all[i].what >= 0) {
        all[kept++] = all[i];
      }
    }
    size = kept;
  }

  /// Gives all registers the values that they had at a height.
  constexpr void undo(std::ptrdiff_t height) {
    while (size > height) {
      const slot<It> last = this->pop();
      if (last.what >= 0) {
        all[last.what] = last;
      }
    }
  }
};

} // namespace notre::detail

#endif
