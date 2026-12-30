#ifndef CTLL_FIXED_STRING_HPP
#define CTLL_FIXED_STRING_HPP

#include "utilities.hpp"

#ifndef CTLL_IN_A_MODULE
#include <array>
#include <cstddef>
#include <iosfwd>
#include <string_view>
#endif

// Text that is known while compiling.

namespace ctll {

struct construct_from_pointer_t {};
inline constexpr construct_from_pointer_t construct_from_pointer{};

namespace detail {

// Characters that have several units

/// Whether text of this type is in UTF-8.
template <typename CharT> inline constexpr bool is_utf8 = false;
#ifdef __cpp_char8_t
template <> inline constexpr bool is_utf8<char8_t> = true;
#endif
#ifdef NOTRE_STRING_IS_UTF8
template <> inline constexpr bool is_utf8<char> = true;
#endif

template <typename CharT>
inline constexpr bool is_utf16 = std::is_same_v<CharT, char16_t>;

template <typename CharT>
inline constexpr bool is_character =
    std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t> ||
    std::is_same_v<CharT, char32_t> || is_utf8<CharT> || is_utf16<CharT>;

/// A character and how many units it has. What is wrong reads as U+FFFD, and
/// ends before the first unit that can't belong to it.
struct decoded {
  char32_t character;
  size_t units;
  bool is_right = true;
};

constexpr decoded wrong_units(size_t units) noexcept {
  return {0xFFFD, units, false};
}

/// Whether a unit isn't the first one of a character in UTF-8.
constexpr bool goes_on(char32_t unit) noexcept {
  return (unit & ~0x3FU) == 0x80U;
}

template <typename CharT>
constexpr char32_t unit_at(const CharT *text, int i) noexcept {
  return static_cast<std::make_unsigned_t<CharT>>(text[i]);
}

/// Reads a character in UTF-8 that isn't right, up to the first unit with which
/// no right one goes on.
template <typename CharT>
constexpr decoded decode_wrong_utf8(const CharT *text, size_t left) noexcept {
  const char32_t two = left < 2 ? 0 : unit_at(text, 0) << 8U | unit_at(text, 1);
  const bool can_begin =
      goes_on(two & 0xFFU) &&
      ((two >= 0xE0A0U && two < 0xEDA0U) || (two >= 0xEE00U && two < 0xF000U) ||
       (two >= 0xF090U && two < 0xF490U));
  if (!can_begin) {
    return wrong_units(1);
  }
  return wrong_units(left < 3 || !goes_on(unit_at(text, 2)) ? 2 : 3);
}

/// Whether the first unit of a text has so many others behind it that go on.
template <typename CharT>
CTLL_FORCE_INLINE constexpr bool has_more(const CharT *text, size_t left,
                                          int count) noexcept {
  bool all = left > static_cast<size_t>(count);
  for (int i = 1; i <= count; ++i) {
    all = all && goes_on(unit_at(text, i));
  }
  return all;
}

/// Reads the first character of a text of which so many units are left. Right
/// ones have no more units than they need. They aren't a half of a pair in
/// UTF-16, and not too large.
template <typename CharT>
CTLL_FORCE_INLINE constexpr decoded decode_utf8(const CharT *text,
                                                size_t left) noexcept {
  const char32_t first = unit_at(text, 0);
  const auto add = [text](char32_t upper, int i) {
    return (upper << 6U) | (unit_at(text, i) & 0x3FU);
  };
  if (first < 0x80U) {
    return {first, 1};
  }
  if (first < 0xE0U) {
    if (first >= 0xC2U && has_more(text, left, 1)) {
      return {add(first & 0x1FU, 1), 2};
    }
  } else if (first < 0xF0U && has_more(text, left, 2)) {
    const char32_t c = add(add(first & 0xFU, 1), 2);
    if (c >= 0x800U && (c & 0xF800U) != 0xD800U) {
      return {c, 3};
    }
  } else if (first >= 0xF0U && has_more(text, left, 3)) {
    const char32_t c = add(add(add(first & 0xFU, 1), 2), 3);
    if (c >= 0x10000U && c < 0x110000U) {
      return {c, 4};
    }
  }
  return decode_wrong_utf8(text, left);
}

constexpr decoded decode_utf16(const char16_t *text, size_t left) noexcept {
  const char32_t first = text[0];
  if ((first & 0xFC00U) != 0xD800U) {
    return {first, 1};
  }
  if (left < 2 || (text[1] & 0xFC00U) != 0xDC00U) {
    return wrong_units(1);
  }
  return {0x10000U + ((first & 0x3FFU) << 10U) + (text[1] & 0x3FFU), 2};
}

/// Writes a character in UTF-8 and gives the place behind it.
constexpr char *encode_utf8(char32_t character, char *to) noexcept {
  char32_t head = 0;
  unsigned rest = 0; // bits that aren't in the first unit
  if (character >= 0x10000U) {
    head = 0xF0U;
    rest = 18;
  } else if (character >= 0x800U) {
    head = 0xE0U;
    rest = 12;
  } else if (character >= 0x80U) {
    head = 0xC0U;
    rest = 6;
  }
  *to = static_cast<char>(head | (character >> rest));
  for (; rest != 0; rest -= 6) {
    ++to;
    *to = static_cast<char>(0x80U | ((character >> (rest - 6)) & 0x3FU));
  }
  return to + 1;
}

} // namespace detail

/// A text that can be a template argument from C++20 on, as a pattern is.
///
/// Its characters are code points, no matter how they were written: u8"..." and
/// u"..." are decoded, and so is "..." with NOTRE_STRING_IS_UTF8. N is how many
/// units were written, so there may be fewer characters than that. A text with
/// a mistake in its units ends before it, and correct() says so.
CTLL_EXPORT template <size_t N> struct fixed_string {
  using value_type = char32_t;
  using size_type = size_t;
  using const_reference = const char32_t &;
  using const_iterator = const char32_t *;
  using iterator = const_iterator;

  static constexpr size_t npos = static_cast<size_t>(-1);

  // Compilers want all members of a template argument to be public.
  char32_t content[N == 0 ? 1 : N] = {};
  size_t real_size = 0;
  bool correct_flag = true;

  constexpr fixed_string() noexcept = default;

  template <typename CharT>
  constexpr fixed_string(construct_from_pointer_t, const CharT *text) noexcept {
    static_assert(detail::is_character<CharT>,
                  "ctll::fixed_string needs characters: char, char8_t, "
                  "char16_t, char32_t or wchar_t");
    if constexpr (detail::is_utf8<CharT>) {
      decode(text, detail::decode_utf8<CharT>);
    } else if constexpr (detail::is_utf16<CharT>) {
      decode(text, detail::decode_utf16);
    } else {
      for (; real_size < N; ++real_size) {
        content[real_size] = static_cast<char32_t>(
            static_cast<std::make_unsigned_t<CharT>>(text[real_size]));
      }
    }
  }
  template <typename CharT>
  constexpr fixed_string(const std::array<CharT, N> &text) noexcept
      : fixed_string(construct_from_pointer, text.data()) {}
  template <typename CharT>
  constexpr fixed_string(const CharT (&text)[N + 1]) noexcept
      : fixed_string(construct_from_pointer, text) {}

  constexpr bool correct() const noexcept { return correct_flag; }
  constexpr size_t size() const noexcept { return real_size; }
  constexpr size_t length() const noexcept { return real_size; }
  static constexpr size_t max_size() noexcept { return N; }
  static constexpr size_t capacity() noexcept { return N; }
  constexpr bool empty() const noexcept { return real_size == 0; }

  constexpr const char32_t *data() const noexcept { return content; }
  constexpr const char32_t *begin() const noexcept { return content; }
  constexpr const char32_t *end() const noexcept { return content + real_size; }
  constexpr const char32_t *cbegin() const noexcept { return begin(); }
  constexpr const char32_t *cend() const noexcept { return end(); }
  constexpr char32_t operator[](size_t i) const noexcept { return content[i]; }
  constexpr char32_t front() const noexcept { return content[0]; }
  constexpr char32_t back() const noexcept { return content[real_size - 1]; }

  constexpr std::u32string_view view() const noexcept {
    return {content, real_size};
  }
  constexpr operator std::u32string_view() const noexcept { return view(); }

  template <size_t M>
  constexpr bool is_same_as(const fixed_string<M> &other) const noexcept {
    return view() == other.view();
  }
  /// Gives less than 0 when this text comes before the other one, and more when
  /// it comes behind it.
  template <size_t M>
  constexpr int compare(const fixed_string<M> &other) const noexcept {
    return view().compare(other.view());
  }

  /// Finds a text or a character, or gives npos.
  template <size_t M>
  constexpr size_t find(const fixed_string<M> &text,
                        size_t from = 0) const noexcept {
    return view().find(text.view(), from);
  }
  constexpr size_t find(char32_t character, size_t from = 0) const noexcept {
    size_t i = from;
    while (i < real_size && content[i] != character) {
      ++i;
    }
    return i < real_size ? i : npos;
  }

  template <typename What>
  constexpr bool contains(const What &what) const noexcept {
    return find(what) != npos;
  }

  template <size_t M>
  constexpr bool starts_with(const fixed_string<M> &text) const noexcept {
    return view().substr(0, text.size()) == text.view();
  }
  constexpr bool starts_with(char32_t character) const noexcept {
    return !empty() && front() == character;
  }

  template <size_t M>
  constexpr bool ends_with(const fixed_string<M> &text) const noexcept {
    return size() >= text.size() &&
           view().substr(size() - text.size()) == text.view();
  }
  constexpr bool ends_with(char32_t character) const noexcept {
    return !empty() && back() == character;
  }

  /// A part of the text, which ends where the text does.
  template <size_t From, size_t Count = npos>
  constexpr auto substr() const noexcept {
    constexpr size_t rest = From < N ? N - From : 0;
    fixed_string<(Count < rest ? Count : rest)> result;
    result.append(view().substr(From < real_size ? From : real_size, Count));
    result.correct_flag = correct_flag;
    return result;
  }

  /// Adds characters for which there has to be room.
  constexpr void append(std::u32string_view more) noexcept {
    for (const char32_t character : more) {
      content[real_size] = character;
      ++real_size;
    }
  }

private:
  template <typename CharT, typename Decode>
  constexpr void decode(const CharT *text, Decode decode_one) noexcept {
    for (size_t at = 0; at < N && correct_flag;) {
      const detail::decoded one = decode_one(text + at, N - at);
      if (one.is_right) {
        content[real_size] = one.character;
        ++real_size;
      }
      at += one.units;
      correct_flag = one.is_right;
    }
  }
};

template <typename CharT, size_t N>
fixed_string(const CharT (&)[N]) -> fixed_string<N - 1>;
template <typename CharT, size_t N>
fixed_string(const std::array<CharT, N> &) -> fixed_string<N>;
template <size_t N> fixed_string(fixed_string<N>) -> fixed_string<N>;

// Texts of any size can be compared and put together, with string literals,
// too.

CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator==(const fixed_string<A> &one,
                          const fixed_string<B> &other) noexcept {
  return one.is_same_as(other);
}
CTLL_EXPORT template <size_t A, typename CharT, size_t B>
constexpr bool operator==(const fixed_string<A> &one,
                          const CharT (&other)[B]) noexcept {
  return one.is_same_as(fixed_string(other));
}
CTLL_EXPORT template <typename CharT, size_t A, size_t B>
constexpr bool operator==(const CharT (&one)[A],
                          const fixed_string<B> &other) noexcept {
  return other.is_same_as(fixed_string(one));
}

CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator!=(const fixed_string<A> &one,
                          const fixed_string<B> &other) noexcept {
  return !(one == other);
}
CTLL_EXPORT template <size_t A, typename CharT, size_t B>
constexpr bool operator!=(const fixed_string<A> &one,
                          const CharT (&other)[B]) noexcept {
  return !(one == other);
}
CTLL_EXPORT template <typename CharT, size_t A, size_t B>
constexpr bool operator!=(const CharT (&one)[A],
                          const fixed_string<B> &other) noexcept {
  return !(one == other);
}

CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator<(const fixed_string<A> &one,
                         const fixed_string<B> &other) noexcept {
  return one.compare(other) < 0;
}
CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator<=(const fixed_string<A> &one,
                          const fixed_string<B> &other) noexcept {
  return one.compare(other) <= 0;
}
CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator>(const fixed_string<A> &one,
                         const fixed_string<B> &other) noexcept {
  return one.compare(other) > 0;
}
CTLL_EXPORT template <size_t A, size_t B>
constexpr bool operator>=(const fixed_string<A> &one,
                          const fixed_string<B> &other) noexcept {
  return one.compare(other) >= 0;
}

CTLL_EXPORT template <size_t A, size_t B>
constexpr auto operator+(const fixed_string<A> &one,
                         const fixed_string<B> &other) noexcept {
  fixed_string<A + B> result;
  result.append(one.view());
  result.append(other.view());
  result.correct_flag = one.correct() && other.correct();
  return result;
}
CTLL_EXPORT template <size_t A, typename CharT, size_t B>
constexpr auto operator+(const fixed_string<A> &one,
                         const CharT (&other)[B]) noexcept {
  return one + fixed_string(other);
}
CTLL_EXPORT template <typename CharT, size_t A, size_t B>
constexpr auto operator+(const CharT (&one)[A],
                         const fixed_string<B> &other) noexcept {
  return fixed_string(one) + other;
}

/// Writes a text in UTF-8. The width of the stream is for all of it.
CTLL_EXPORT template <typename Traits, size_t N>
std::basic_ostream<char, Traits> &
operator<<(std::basic_ostream<char, Traits> &stream,
           const fixed_string<N> &text) {
  char all[(4 * N) + 1]{};
  char *end = all;
  for (const char32_t character : text) {
    end = detail::encode_utf8(character, end);
  }
  return stream << std::basic_string_view<char, Traits>(
             all, static_cast<size_t>(end - all));
}

} // namespace ctll

#endif
