#ifndef NOTRE_LENGTHS_HPP
#define NOTRE_LENGTHS_HPP

#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <climits>
#endif

// How many characters the parts of a pattern can match. A look at what comes
// before has to know how far it goes back.

namespace notre::detail {

/// How many characters something matches. Without a limit, most is none.
struct length {
  int least;
  int most;
};

inline constexpr length no_length{0, 0};
inline constexpr length any_length{0, none};
inline constexpr int longest = INT_MAX;

/// A row of two is as long as both. Sums that are too large stay at the limit.
constexpr length operator+(length one, length other) {
  return {
      one.least > longest - other.least ? longest : one.least + other.least,
      one.most == none || other.most == none || one.most > longest - other.most
          ? none
          : one.most + other.most,
  };
}

/// One of two is as short as the shorter one and as long as the longer one.
constexpr length operator|(length one, length other) {
  const bool is_endless = one.most == none || other.most == none;
  const int longer = one.most > other.most ? one.most : other.most;
  return {
      one.least < other.least ? one.least : other.least,
      is_endless ? none : longer,
  };
}

/// The length of low to high rounds.
constexpr length repeated(length round, int low, int high) {
  const bool too_long = round.least > 0 && low > longest / round.least;
  length all{too_long ? longest : round.least * low, none};
  if (round.most == 0 || high == 0) {
    all.most = 0;
  } else if (round.most != none && high != none &&
             high <= longest / round.most) {
    all.most = round.most * high;
  }
  return all;
}

/// Measures all parts of a pattern, and tells the parts that go back how far.
struct ruler {
  const parts &pattern;
  length *lengths; ///< one for every part

  constexpr void measure() {
    for (int i = 0; i < pattern.count.nodes; ++i) {
      lengths[i] = measure(i);
    }
  }

private:
  /// Measures a part. Those inside have smaller numbers, so they are done.
  constexpr length measure(int me) {
    const node &here = pattern.nodes[me];
    switch (here.kind) {
    case part::text:
      return {here.b, here.b};
    case part::dot:
    case part::one_of:
      return {1, 1};
    case part::cluster:
      return {1, none};
    case part::loop:
      return repeated(measure_row(here.first), here.a, here.b);
    case part::either:
    case part::test:
      return measure_branches(here.first);
    case part::branch:
    case part::group:
    case part::atomic:
      return measure_row(here.first);
    case part::look:
      measure_row(here.first);
      return no_length;
    case part::again:
      return any_length;
    case part::call:
      return here.b < me ? lengths[here.b] : any_length;
    default:
      return no_length;
    }
  }

  constexpr length measure_row(int first) const {
    length all = no_length;
    for (int i = first; i >= 0; i = pattern.nodes[i].next) {
      all = all + lengths[i];
    }
    if (first >= 0 && pattern.nodes[first].kind == part::back) {
      pattern.nodes[first].a = all.least;
      pattern.nodes[first].b = all.most;
    }
    return all;
  }

  /// A test with one branch may also match nothing.
  constexpr length measure_branches(int first) const {
    const node &around = pattern.nodes[pattern.nodes[first].a];
    length all = no_length;
    int count = 0;
    for (int i = first; i >= 0; i = pattern.nodes[i].next) {
      if (pattern.nodes[i].kind == part::branch) {
        all = count == 0 ? lengths[i] : all | lengths[i];
        ++count;
      }
    }
    return around.kind == part::test && count < 2 ? all | no_length : all;
  }
};

/// Tells the parts that go back how far they go. A pattern has fewer than
/// Nodes parts.
template <int Nodes> constexpr void measure_ways_back(const parts &pattern) {
  length lengths[Nodes]{};
  ruler{pattern, lengths}.measure();
}

} // namespace notre::detail

#endif
