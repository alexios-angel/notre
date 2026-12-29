#ifndef NOTRE__SUBJECT__HPP
#define NOTRE__SUBJECT__HPP

#include "utf8.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <iterator>
#include <type_traits>
#endif

// The text in which a pattern is searched.

namespace notre::detail {

template <typename It>
inline constexpr bool goes_back =
    std::is_base_of_v<std::bidirectional_iterator_tag,
                      typename std::iterator_traits<It>::iterator_category>;

template <typename It>
inline constexpr bool is_random_access =
    std::is_base_of_v<std::random_access_iterator_tag,
                      typename std::iterator_traits<It>::iterator_category>;

template <typename It> inline constexpr bool is_reverse = false;
template <typename It>
inline constexpr bool is_reverse<std::reverse_iterator<It>> = true;

#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811
template <typename It>
inline constexpr bool is_utf8 = std::is_same_v<It, utf8_iterator>;
#else
template <typename It> inline constexpr bool is_utf8 = false;
#endif

template <typename It, typename End> struct subject {
  using iterator = It;

  It begin; ///< where the text begins
  It from;  ///< where the search begins
  End end;

  /// Whether a step back always undoes a step. In text that isn't quite UTF-8
  /// it may lead to another place.
  static constexpr bool can_step_back = goes_back<It> && !is_utf8<It>;

  /// Goes one character back, but never beyond the begin of the text.
  constexpr void step_back(It &at) const {
    if constexpr (is_utf8<It>) {
      do {
        --at.ptr;
      } while (at.ptr != begin.ptr && (*at.ptr & 0xC0U) == 0x80U);
    } else if constexpr (goes_back<It>) {
      --at;
    }
  }
};

} // namespace notre::detail

#endif
