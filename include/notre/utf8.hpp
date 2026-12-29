#ifndef NOTRE_UTF8_HPP
#define NOTRE_UTF8_HPP

#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <string_view>
#endif

#if __cpp_lib_char8_t >= 201811L
#define NOTRE_ENABLE_UTF8_RANGE
#endif

namespace notre {

/// Goes over the characters of a text in UTF-8. What is wrong there reads as
/// U+FFFD. Two of these compare as the pointers that they convert to.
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

  /// Goes to the next character, or to the end when a character is cut off
  /// there.
  constexpr utf8_iterator &operator++() noexcept {
    if (is_ascii(*ptr)) {
      ++ptr;
    } else {
      const std::ptrdiff_t behind = count_behind(*ptr);
      ptr = behind < end - ptr ? ptr + behind + 1 : end;
    }
    return *this;
  }
  constexpr utf8_iterator operator++(int) noexcept {
    const utf8_iterator before = *this;
    ++*this;
    return before;
  }

  constexpr utf8_iterator &operator--() noexcept {
    do {
      --ptr;
    } while (is_behind(*ptr));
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

  constexpr char32_t operator*() const noexcept {
    constexpr char32_t wrong = 0xFFFD;
    if (is_ascii(*ptr)) {
      return static_cast<char32_t>(*ptr);
    }
    const int behind = count_behind(*ptr);
    if (behind == 0 || end - ptr <= behind) {
      return wrong;
    }
    char32_t code = *ptr & (0x3FU >> static_cast<unsigned>(behind));
    const auto add = [&](int i) {
      code = (code << 6U) | (ptr[i] & 0x3FU);
      return is_behind(ptr[i]);
    };
    const bool is_right =
        add(1) && (behind < 2 || add(2)) && (behind < 3 || add(3));
    return is_right ? code : wrong;
  }

private:
  static constexpr bool is_ascii(char8_t unit) noexcept { return unit < 0x80U; }

  /// Whether a unit isn't the first one of a character.
  static constexpr bool is_behind(char8_t unit) noexcept {
    return (unit & 0xC0U) == 0x80U;
  }

  /// How many units follow the first one of a character. The number has two
  /// bits for each value of the first unit's upper five.
  static constexpr int count_behind(char8_t first) noexcept {
    return static_cast<int>((0x3A55000000000000ULL >> ((first >> 2U) & 0x3EU)) &
                            3U);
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
