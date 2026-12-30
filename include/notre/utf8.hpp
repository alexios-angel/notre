#ifndef NOTRE_UTF8_HPP
#define NOTRE_UTF8_HPP

#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811

#include "../ctll/fixed_string.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <string_view>
#endif

#if __cpp_lib_char8_t >= 201811L
#define NOTRE_ENABLE_UTF8_RANGE
#endif

namespace notre {

/// Goes over the characters of a text in UTF-8. What is wrong there reads as
/// U+FFFD, one for each piece, and the rest as always. Two of these compare as
/// the pointers that they convert to.
struct utf8_iterator {
  using self_type = utf8_iterator;
  using value_type = char8_t;
  using reference = char32_t; // which isn't a reference to anything
  using pointer = const char8_t *;
  using iterator_category = std::bidirectional_iterator_tag;
  using difference_type = std::ptrdiff_t;

  /// The end of any text, as each iterator knows its own.
  struct sentinel {
    using self_type = sentinel;
    using value_type = char8_t;
    using reference = char8_t &;
    using pointer = const char8_t *;
    using iterator_category = std::bidirectional_iterator_tag;
    using difference_type = std::ptrdiff_t;

    // Nobody calls these, but std::make_reverse_iterator() wants them to exist.
    self_type &operator++() noexcept;
    self_type operator++(int) noexcept;
    self_type &operator--() noexcept;
    self_type operator--(int) noexcept;
    reference operator*() noexcept;
    friend bool operator==(self_type, self_type) noexcept;

    // A bare pointer knows no end but a zero.
    friend constexpr bool operator==(self_type, const char8_t *at) noexcept {
      return *at == 0;
    }
    friend constexpr bool operator==(const char8_t *at, self_type) noexcept {
      return *at == 0;
    }
    friend constexpr bool operator!=(self_type, const char8_t *at) noexcept {
      return *at != 0;
    }
    friend constexpr bool operator!=(const char8_t *at, self_type) noexcept {
      return *at != 0;
    }

    friend constexpr bool operator==(self_type,
                                     const utf8_iterator &at) noexcept {
      return at.ptr >= at.end;
    }
    friend constexpr bool operator==(const utf8_iterator &at,
                                     self_type) noexcept {
      return at.ptr >= at.end;
    }
    friend constexpr bool operator!=(self_type,
                                     const utf8_iterator &at) noexcept {
      return at.ptr < at.end;
    }
    friend constexpr bool operator!=(const utf8_iterator &at,
                                     self_type) noexcept {
      return at.ptr < at.end;
    }
  };

  const char8_t *ptr = nullptr;
  const char8_t *end = nullptr;

  constexpr utf8_iterator &operator=(const char8_t *other) noexcept {
    ptr = other;
    return *this;
  }
  constexpr operator const char8_t *() const noexcept { return ptr; }

  constexpr NOTRE_FORCE_INLINE utf8_iterator &operator++() noexcept {
    if (*ptr < 0x80U) {
      ++ptr; // so that a processor can guess the next place
    } else {
      ptr += decode().units;
    }
    return *this;
  }
  constexpr utf8_iterator operator++(int) noexcept {
    const utf8_iterator before = *this;
    ++*this;
    return before;
  }

  /// Undoes a step. In a text that begins with wrong units, step_back() has to
  /// do that.
  constexpr utf8_iterator &operator--() noexcept {
    step_back(nullptr);
    return *this;
  }
  constexpr utf8_iterator operator--(int) noexcept {
    const utf8_iterator before = *this;
    --*this;
    return before;
  }

  constexpr utf8_iterator operator+(unsigned count) const noexcept {
    utf8_iterator result = *this;
    for (; count != 0; --count) {
      ++result;
    }
    return result;
  }
  constexpr utf8_iterator operator-(unsigned count) const noexcept {
    utf8_iterator result = *this;
    for (; count != 0; --count) {
      --result;
    }
    return result;
  }

  constexpr NOTRE_FORCE_INLINE char32_t operator*() const noexcept {
    return decode().character;
  }

  /// Goes back to where the character before this place begins, in a text that
  /// begins at the other one.
  constexpr void step_back(const char8_t *begin) noexcept {
    const char8_t *const behind = ptr;
    do {
      --ptr;
    } while (ptr != begin && behind - ptr < 4 && is_behind(*ptr));
    if (ptr + decode().units < behind) {
      ptr = behind - 1; // which is a wrong unit
    }
  }

private:
  static constexpr bool is_behind(char8_t unit) noexcept {
    return ctll::detail::goes_on(static_cast<unsigned char>(unit));
  }

  constexpr NOTRE_FORCE_INLINE ctll::detail::decoded decode() const noexcept {
    return ctll::detail::decode_utf8(ptr, static_cast<size_t>(end - ptr));
  }
};

#ifdef NOTRE_ENABLE_UTF8_RANGE

/// The characters of a text in UTF-8.
struct utf8_range {
  std::u8string_view range;

  constexpr utf8_range(std::u8string_view text) noexcept : range(text) {}

  constexpr utf8_iterator begin() const noexcept {
    return {range.data(), range.data() + range.size()};
  }
  static constexpr utf8_iterator::sentinel end() noexcept { return {}; }
};

#endif

} // namespace notre

#endif

#endif
