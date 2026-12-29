#ifndef NOTRE__SUBJECT__HPP
#define NOTRE__SUBJECT__HPP

#include "utf8.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <type_traits>
#ifdef _MSC_VER
#include <memory> // for std::to_address()
#endif
#endif

// The text in which a pattern is searched.

namespace notre {

/// The end of a C string, which is where its first zero is.
struct zero_terminated_string_end_iterator {
  using self_type = zero_terminated_string_end_iterator;
  using value_type = char;
  using reference = char &;
  using pointer = const char *;
  using iterator_category = std::bidirectional_iterator_tag;
  using difference_type = std::ptrdiff_t;

  // Nobody calls these, but std::make_reverse_iterator() wants them to exist.
  self_type &operator++() noexcept;
  self_type operator++(int) noexcept;
  self_type &operator--() noexcept;
  self_type operator--(int) noexcept;
  reference operator*() noexcept;
  friend bool operator==(self_type, self_type) noexcept;

  template <typename CharT>
  friend constexpr NOTRE_FORCE_INLINE bool operator==(const CharT *at,
                                                      self_type) noexcept {
    return *at == CharT();
  }
  template <typename CharT>
  friend constexpr NOTRE_FORCE_INLINE bool
  operator==(self_type, const CharT *at) noexcept {
    return *at == CharT();
  }
  template <typename CharT>
  friend constexpr NOTRE_FORCE_INLINE bool operator!=(const CharT *at,
                                                      self_type) noexcept {
    return *at != CharT();
  }
  template <typename CharT>
  friend constexpr NOTRE_FORCE_INLINE bool
  operator!=(self_type, const CharT *at) noexcept {
    return *at != CharT();
  }
};

namespace detail {

template <typename It>
inline constexpr bool goes_back =
    std::is_base_of_v<std::bidirectional_iterator_tag,
                      typename std::iterator_traits<It>::iterator_category>;

template <typename It>
inline constexpr bool is_random_access =
    std::is_base_of_v<std::random_access_iterator_tag,
                      typename std::iterator_traits<It>::iterator_category>;

/// Whether a text lies in memory byte by byte.
template <typename It, typename End> constexpr bool is_row_of_bytes() {
  using unit = typename std::iterator_traits<It>::value_type;
  if constexpr (!std::is_same_v<It, End> || !std::is_integral_v<unit> ||
                sizeof(unit) != 1) {
    return false;
  } else if constexpr (std::is_pointer_v<It>) {
    return std::is_convertible_v<It, const void *>;
  } else {
#if defined(__cpp_lib_ranges)
    return std::contiguous_iterator<It>;
#else
    return false;
#endif
  }
}

/// The address of a place in a text that lies in one piece. The end of a text
/// has one too, but no character there.
template <typename It> constexpr auto address_of(const It &at) noexcept {
#if defined(__cpp_lib_ranges)
  if constexpr (std::contiguous_iterator<It>) {
    return std::to_address(at);
  } else {
    return &*at;
  }
#else
  return &*at;
#endif
}

template <typename It> inline constexpr bool is_reverse = false;
template <typename It>
inline constexpr bool is_reverse<std::reverse_iterator<It>> = true;

#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811
template <typename It>
inline constexpr bool is_utf8 = std::is_same_v<It, utf8_iterator>;
#else
template <typename It> inline constexpr bool is_utf8 = false;
#endif

template <typename It, typename End> struct NOTRE_PER_PROCESSOR subject {
  using iterator = It;

  It begin; ///< where the text begins
  It from;  ///< where the search begins
  End end;

  /// Whether a step back always undoes a step. In text that isn't quite UTF-8
  /// it may lead to another place.
  static constexpr bool can_step_back = goes_back<It> && !is_utf8<It>;

  /// Whether it is known at once how far a place is from where the search
  /// begins.
  static constexpr bool has_places = is_random_access<It> || is_utf8<It>;

  constexpr std::ptrdiff_t place_of(It at) const {
    if constexpr (is_utf8<It>) {
      return at.ptr - from.ptr;
    } else {
      return at - from;
    }
  }

  /// Whether the second place is the first one or comes behind it.
  constexpr bool is_in_order(It first, const It &second) const {
    if constexpr (has_places) {
      return place_of(first) <= place_of(second);
    } else {
      while (first != second && first != end) {
        ++first;
      }
      return first == second;
    }
  }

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

} // namespace detail
} // namespace notre

#endif
