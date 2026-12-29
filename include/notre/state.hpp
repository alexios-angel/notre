#ifndef NOTRE__STATE__HPP
#define NOTRE__STATE__HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#endif

// How far a match has come at run time, and the ways back.

namespace notre::detail {

/// What a group has matched.
template <typename It> struct group_state {
  It begin;
  It end;
  std::ptrdiff_t is_set; ///< not a bool, for a gap would slow compilers down
};

/// What each group has matched. The first one has the number 1.
template <typename It, int Groups> struct group_list {
  group_state<It> groups[Groups];
};
template <typename It> struct group_list<It, 0> {
  static constexpr group_state<It> *groups = nullptr;
};

/// How far a match has come. The place alone is enough to go back to where no
/// group has changed.
template <typename It, int Groups>
struct NOTRE_PER_PROCESSOR state : group_list<It, Groups> {
  It here;

  operator It() const { return here; }
  void go_back(It before) { here = before; }
  void go_back(const state &before) { *this = before; }
};

/// States to go back to.
template <typename State> class way_back {
  State first[8];
  State *all{first};
  std::ptrdiff_t size{0};
  std::ptrdiff_t room{8};

public:
  way_back() = default;
  way_back(const way_back &) = delete;
  way_back &operator=(const way_back &) = delete;
  ~way_back() { release(); }

  NOTRE_PART void push(const State &one) {
    if (size == room) {
      grow();
    }
    all[size++] = one;
  }

  /// Gives back the newest state, if there is one.
  bool pop(State &one) {
    if (size == 0) {
      return false;
    }
    one = all[--size];
    return true;
  }

private:
  NOTRE_NEVER_INLINE void grow() noexcept {
    room *= 2;
    auto *more = new State[static_cast<std::size_t>(room)];
    for (std::ptrdiff_t i = 0; i < size; ++i) {
      more[i] = all[i];
    }
    release();
    all = more;
  }

  void release() {
    if (all != first) {
      delete[] all;
    }
  }
};

} // namespace notre::detail

#endif
