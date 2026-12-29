#ifndef NOTRE__MEMORY__HPP
#define NOTRE__MEMORY__HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#endif

// Where the machine keeps its registers, with its stack behind them, and what
// it remembers.

namespace notre::detail {

/// A register, or an entry of the stack. Only an entry has to say what it is:
/// the register whose old value this is, or ~the part that has another way.
template <typename It> struct slot {
  int what;
  std::ptrdiff_t n;
  It at;
};

/// While compiling, C++17 can't get any more memory than the first elements.
#if defined(__cpp_constexpr_dynamic_alloc)
#define NOTRE_CONSTEXPR_NEW constexpr
inline constexpr int slots_at_first = 64;
#else
#define NOTRE_CONSTEXPR_NEW inline
inline constexpr int slots_at_first = 1024;
#endif

/// Elements that become more when they are needed. They have to be released at
/// the end, because C++17 allows no destructor while compiling.
template <typename T, int First> class memory {
  T first[First]{};
  T *all{first};
  std::ptrdiff_t room{First};

public:
  std::ptrdiff_t size{0};

  constexpr memory() = default;
  memory(const memory &) = delete;
  memory &operator=(const memory &) = delete;

  constexpr T &operator[](std::ptrdiff_t i) { return all[i]; }
  constexpr const T &operator[](std::ptrdiff_t i) const { return all[i]; }

  constexpr void push(T one) {
    if (size == room) {
      grow();
    }
    all[size++] = one;
  }

  constexpr T pop() { return all[--size]; }

  /// Whether there may be so many elements.
  constexpr bool can_have(std::ptrdiff_t count) const {
#if defined(__cpp_constexpr_dynamic_alloc)
    return count >= 0;
#else
    return count <= room || !is_constant_evaluated();
#endif
  }

  /// Makes a number of elements. New ones are empty.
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
    T *more = get(room);
    for (std::ptrdiff_t i = 0; i < size; ++i) {
      more[i] = all[i];
    }
    release();
    all = more;
  }

  static NOTRE_CONSTEXPR_NEW T *get(std::ptrdiff_t count) {
    return new T[static_cast<std::size_t>(count)]{};
  }

  static NOTRE_CONSTEXPR_NEW void give_back(T *old) { delete[] old; }
};

} // namespace notre::detail

#endif
