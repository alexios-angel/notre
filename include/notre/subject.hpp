#ifndef NOTRE_SUBJECT_HPP
#define NOTRE_SUBJECT_HPP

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
#ifdef __cpp_lib_ranges
    return std::contiguous_iterator<It>;
#else
    return false;
#endif
  }
}

/// The address of a place in a text that lies in one piece. The end of a text
/// has one too, but no character there.
template <typename It> constexpr auto address_of(const It &at) noexcept {
#ifdef __cpp_lib_ranges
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

// A std::deque has its text in many pieces of memory, so a pointer and a length
// can't say where a part of it is. In C++20 an iterator tells whether its text
// lies in one piece.
#ifdef __cpp_lib_concepts
/// Whether something can point to a part of a text.
template <typename It>
inline constexpr bool has_pointer = std::contiguous_iterator<It>;
template <typename T> inline constexpr bool has_pointer<T *> = true;

/// Whether a text is known to lie in one piece.
template <typename It>
inline constexpr bool is_one_piece = has_pointer<It> || is_utf8<It>;
#else
// C++17 can't tell a std::deque from a class of somebody's own that lies in one
// piece, so it has to believe both.
template <typename It>
inline constexpr bool has_pointer = is_random_access<It> && !is_reverse<It>;

// It knows what GCC's and clang's library have for a std::string or a
// std::vector.
template <typename It>
inline constexpr bool is_one_piece = std::is_pointer_v<It> || is_utf8<It>;
#if defined(__GLIBCXX__)
template <typename T, typename Container>
inline constexpr bool
    is_one_piece<__gnu_cxx::__normal_iterator<T *, Container>> = true;
#elif defined(_LIBCPP_VERSION)
template <typename T>
inline constexpr bool is_one_piece<std::__wrap_iter<T *>> = true;
#endif
#endif

/// Says which text comes first, as std::string_view::compare() does: less than
/// 0 if it is the one between two places, and 0 if both are the same.
template <typename It, typename Char>
constexpr int compare_text(It at, It end,
                           std::basic_string_view<Char> other) noexcept {
  for (const Char c : other) {
    if (at == end) {
      return -1;
    }
    if (*at != c) {
      return std::char_traits<Char>::lt(*at, c) ? -1 : 1;
    }
    ++at;
  }
  return at == end ? 0 : 1;
}

/// The byte at a place in a text that lies in memory byte by byte, or in UTF-8.
template <typename It>
NOTRE_FORCE_INLINE const unsigned char *byte_at(const It &at) noexcept {
  if constexpr (is_utf8<It>) {
    return reinterpret_cast<const unsigned char *>(at.ptr);
  } else {
    return reinterpret_cast<const unsigned char *>(address_of(at));
  }
}

/// The place in such a text where a byte is.
template <typename It>
NOTRE_FORCE_INLINE It place_at(const It &at, const unsigned char *byte) {
  if constexpr (is_utf8<It>) {
    return {reinterpret_cast<typename It::pointer>(byte), at.end};
  } else {
    return at + (byte - byte_at(at));
  }
}

template <typename It, typename End> struct NOTRE_PER_PROCESSOR subject {
  using iterator = It;

  It begin; ///< where the text begins
  It from;  ///< where the search begins
  End end;

  /// Whether it can go back, which then always undoes a step.
  static constexpr bool can_step_back = goes_back<It>;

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
  constexpr bool is_in_order(const It &first, const It &second) const {
    if constexpr (has_places) {
      return place_of(first) <= place_of(second);
    } else {
      // Both go on until one comes to where the other one began.
      It one = first;
      It other = second;
      while (one != second && other != first && one != end && other != end) {
        ++one;
        ++other;
      }
      return one == second || other == end;
    }
  }

  /// Goes one character back, but never beyond the begin of the text.
  constexpr void step_back(It &at) const {
    if constexpr (is_utf8<It>) {
      at.step_back(begin.ptr);
    } else if constexpr (goes_back<It>) {
      --at;
    }
  }
};

} // namespace detail
} // namespace notre

#endif
