#ifndef NOTRE__OPERATORS__HPP
#define NOTRE__OPERATORS__HPP

#include "atoms.hpp"
#include "regular_expression.hpp"

// Patterns that are made of two others.

namespace notre {

/// Matches what one pattern matches, or else what the other does.
template <typename A, typename B>
constexpr regular_expression<select<A, B>>
operator|(regular_expression<A>, regular_expression<B>) noexcept {
  return {};
}

/// Matches one pattern, and behind it the other.
template <typename A, typename B>
constexpr regular_expression<sequence<A, B>>
operator>>(regular_expression<A>, regular_expression<B>) noexcept {
  return {};
}

} // namespace notre

#endif
