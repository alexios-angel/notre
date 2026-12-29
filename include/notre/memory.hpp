#ifndef NOTRE__MEMORY__HPP
#define NOTRE__MEMORY__HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#endif

// Where the machine keeps its registers, and its stack behind them.

namespace notre::detail {

/// A register, or an entry of the stack. Only an entry has to say what it is:
/// the register whose old value this is, or ~the part that has another way.
template <typename It> struct slot {
  int what;
  std::ptrdiff_t n;
  It at;
};

/// While compiling, C++17 can't get any more slots than the first ones.
#if defined(__cpp_constexpr_dynamic_alloc)
#define NOTRE_CONSTEXPR_NEW constexpr
inline constexpr int slots_at_first = 64;
#else
#define NOTRE_CONSTEXPR_NEW inline
inline constexpr int slots_at_first = 1024;
#endif

/// Slots that become more when they are needed. They have to be released at
/// the end, because C++17 allows no destructor while compiling.
template <typename It> class memory {
  slot<It> first[slots_at_first]{};
  slot<It> *all{first};
  std::ptrdiff_t room{slots_at_first};

public:
  std::ptrdiff_t size{0};

  constexpr memory() = default;
  memory(const memory &) = delete;
  memory &operator=(const memory &) = delete;

  constexpr slot<It> &operator[](std::ptrdiff_t i) { return all[i]; }
  constexpr const slot<It> &operator[](std::ptrdiff_t i) const {
    return all[i];
  }

  constexpr void push(slot<It> one) {
    if (size == room) {
      grow();
    }
    all[size++] = one;
  }

  constexpr slot<It> pop() { return all[--size]; }

  /// Makes a number of empty slots.
  constexpr void reserve(std::ptrdiff_t count) {
    while (room < count) {
      grow();
    }
    size = count;
  }

  constexpr void release() {
    if (all != first) {
      give_back(all);
    }
  }

private:
  constexpr void grow() {
    room *= 2;
    slot<It> *more = get_slots(room);
    for (std::ptrdiff_t i = 0; i < size; ++i) {
      more[i] = all[i];
    }
    release();
    all = more;
  }

  static NOTRE_CONSTEXPR_NEW slot<It> *get_slots(std::ptrdiff_t count) {
    return new slot<It>[static_cast<std::size_t>(count)] {};
  }

  static NOTRE_CONSTEXPR_NEW void give_back(slot<It> *slots) { delete[] slots; }
};

} // namespace notre::detail

#endif
