#ifndef NOTRE__AST_ROWS__HPP
#define NOTRE__AST_ROWS__HPP

#include "atoms.hpp"
#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#endif

// Puts the types of parts in a row, as CTRE's parser does.

namespace notre::detail {

template <typename T> struct made_as {
  using type = T;
};

template <int Count> struct part_numbers {
  int at[Count + 1];
};

constexpr int count_inside(const node *nodes, int around) {
  int count = 0;
  for (int i = nodes[around].first; i >= 0; i = nodes[i].next) {
    ++count;
  }
  return count;
}

template <int Count>
constexpr part_numbers<Count> list_inside(const node *nodes, int around,
                                          bool back) {
  part_numbers<Count> found{};
  int count = 0;
  for (int i = nodes[around].first; i >= 0; i = nodes[i].next) {
    found.at[back ? Count - 1 - count : count] = i;
    ++count;
  }
  return found;
}

/// Gives the parts of a row to a template.
template <template <typename...> class Of, typename... Content>
Of<Content...> spread(sequence<Content...>);
template <template <typename...> class Of, typename One> Of<One> spread(One);

/// CTRE makes one part of two texts, and of two equal loops.
void fuse(...);
template <auto A, auto B> string<A, B> fuse(character<A>, character<B>);
template <auto A, auto... B> string<A, B...> fuse(character<A>, string<B...>);
template <auto... A, auto B> string<A..., B> fuse(string<A...>, character<B>);
template <auto... A, auto... B>
string<A..., B...> fuse(string<A...>, string<B...>);

constexpr size_t add_limits(size_t one, size_t other) {
  return one == 0 || other == 0 ? 0 : one + other;
}

template <size_t A, size_t B, size_t C, size_t D, typename... Content>
repeat<A + C, add_limits(B, D), Content...> fuse(repeat<A, B, Content...>,
                                                 repeat<C, D, Content...>);
template <size_t A, size_t B, size_t C, size_t D, typename... Content>
lazy_repeat<A + C, add_limits(B, D), Content...>
    fuse(lazy_repeat<A, B, Content...>, lazy_repeat<C, D, Content...>);
/// The first loop gives nothing back, so the second one gets what is left.
template <size_t A, size_t B, size_t C, size_t D, typename... Content>
std::conditional_t<
    B == 0 && (C > 0), sequence<reject, Content...>,
    possessive_repeat<(C > 0 ? B + C : A), add_limits(B, D), Content...>>
    fuse(possessive_repeat<A, B, Content...>,
         possessive_repeat<C, D, Content...>);

template <typename First, typename Second>
constexpr auto put_before(First, Second) {
  using both = decltype(fuse(First{}, Second{}));
  if constexpr (std::is_void_v<both>) {
    return sequence<First, Second>{};
  } else {
    return both{};
  }
}

template <typename First, typename Second, typename... Rest>
constexpr auto put_before(First, sequence<Second, Rest...>) {
  using both = decltype(fuse(First{}, Second{}));
  if constexpr (std::is_void_v<both>) {
    return sequence<First, Second, Rest...>{};
  } else {
    return sequence<both, Rest...>{};
  }
}

/// Puts a part before the rest of its row.
template <typename First, typename Rest>
constexpr auto operator+(made_as<First>, made_as<Rest>) {
  if constexpr (std::is_same_v<Rest, empty>) {
    return made_as<First>{};
  } else if constexpr (std::is_same_v<First, empty>) {
    return made_as<Rest>{};
  } else {
    return made_as<decltype(put_before(First{}, Rest{}))>{};
  }
}

} // namespace notre::detail

#endif
