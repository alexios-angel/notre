#ifndef NOTRE_NUMBERS_HPP
#define NOTRE_NUMBERS_HPP

#include "characters.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#if __has_include(<charconv>)
#include <charconv>
#endif
#endif

// The numbers that texts say. At run time std::from_chars reads them. C++ knows
// it as constexpr only since C++23, and only for whole numbers, so here is what
// takes its place while compiling.

namespace notre::detail {

/// Tells the compiler that it can't work out a number. This function isn't
/// constexpr, so the compiler stops and shows its name.
inline void error_by_notre_this_number_is_too_long_for_a_constant() {}

/// A text of which the first characters are taken one by one. Behind its end
/// there is a zero.
template <typename It> struct number_text {
  It at;
  It end;

  constexpr char32_t peek() const {
    return at == end ? U'\0' : static_cast<unsigned char>(*at);
  }

  constexpr bool take(char32_t c) {
    const bool is_there = at != end && peek() == c;
    if (is_there) {
      ++at;
    }
    return is_there;
  }
};
template <typename It> number_text(It, It) -> number_text<It>;

/// Reads a whole number. It is 0 if there is none, or if it doesn't fit.
template <typename R, typename Text>
constexpr R read_whole(const Text &text, int base = 10) {
  using number = decltype(std::make_unsigned_t<R>() + 0U);
  number_text in{text.begin(), text.end()};
  const bool is_negative = std::is_signed_v<R> && in.take(U'-');
  constexpr number all_bits = static_cast<std::make_unsigned_t<R>>(-1);
  const number most =
      std::is_signed_v<R> ? (all_bits / 2) + (is_negative ? 1U : 0U) : all_bits;
  const auto by = static_cast<number>(base);
  number value = 0;
  for (; digit_value(in.peek()) < by; ++in.at) {
    const auto digit = static_cast<number>(digit_value(in.peek()));
    if (value > (most - digit) / by) {
      return 0;
    }
    value = (value * by) + digit;
  }
  return static_cast<R>(is_negative ? 0U - value : value);
}

/// A number with a point or an exponent: digits times 10 to the power of
/// places.
struct decimal {
  std::uint64_t digits = 0;
  int places = 0;
  bool is_negative = false;
  bool is_complete = true; ///< digits has all that were there

  constexpr void add_digit(char32_t digit, bool is_behind_point) {
    is_complete = is_complete && digits < 1000000000000000000U;
    digits = is_complete ? (digits * 10) + digit : digits;
    places -= is_behind_point ? 1 : 0;
  }
};

/// Reads what is behind the e of 12e-3.
template <typename It> constexpr int read_exponent(number_text<It> in) {
  const bool is_negative = in.take(U'-');
  if (!is_negative) {
    in.take(U'+');
  }
  int value = 0;
  for (; is_digit(in.peek()) && value < 100000; ++in.at) {
    value = (value * 10) + static_cast<int>(digit_value(in.peek()));
  }
  return is_negative ? -value : value;
}

/// Takes a number such as -12.5e3 apart. For inf and nan it isn't complete.
template <typename Text> constexpr decimal read_decimal(const Text &text) {
  number_text in{text.begin(), text.end()};
  decimal number;
  number.is_negative = in.take(U'-');
  const char32_t letter = in.peek() | 0x20U;
  number.is_complete = letter != U'i' && letter != U'n';
  bool has_point = false;
  for (; is_digit(in.peek()) || (!has_point && in.peek() == U'.'); ++in.at) {
    if (in.peek() == U'.') {
      has_point = true;
    } else {
      number.add_digit(digit_value(in.peek()), has_point);
    }
  }
  if (in.take(U'e') || in.take(U'E')) {
    number.places += read_exponent(in);
  }
  return number;
}

/// How many bits the digits of a type have, or 0 for one that isn't known.
template <typename R> inline constexpr int precision_of = 0;
template <> inline constexpr int precision_of<float> = FLT_MANT_DIG;
template <> inline constexpr int precision_of<double> = DBL_MANT_DIG;
template <> inline constexpr int precision_of<long double> = LDBL_MANT_DIG;

/// Reads a number with a point or an exponent, and says whether it could. One
/// multiplication or division gives the right result as long as the digits and
/// the power of 10 both fit into the type: 15 digits and 22 places in a double.
template <typename R, typename Text>
constexpr bool read_exact(const Text &text, R &result) {
  constexpr int bits = precision_of<R>;
  const decimal number = read_decimal(text);
  const int places = number.places < 0 ? -number.places : number.places;
  const bool fits = (number.digits >> (bits < 63 ? bits : 63)) == 0 &&
                    places <= bits * 3 / 7; // 5^7 is less than 2^(49/3)
  if (!number.is_complete || (number.digits != 0 && !fits)) {
    return false;
  }
  R power = 1;
  for (int i = 0; number.digits != 0 && i < places; ++i) {
    power *= 10;
  }
  const auto digits = static_cast<R>(number.digits);
  const R size = number.places < 0 ? digits / power : digits * power;
  result = number.is_negative ? -size : size;
  return true;
}

/// The same, but more digits fit into a float when a double comes first. That
/// rounds twice, which is only wrong in the middle between two floats.
template <typename R, typename Text>
constexpr bool read_fraction(const Text &text, R &result) {
  static_assert(precision_of<R> != 0,
                "notre: a constant can be a float, double or "
                "long double");
  if constexpr (precision_of<R> < precision_of<double>) {
    double wide = 0;
    const bool is_right = read_exact(text, wide);
    result = static_cast<R>(wide);
    const double other = (2 * wide) - result;
    return is_right && (other == result || static_cast<R>(other) != other);
  } else {
    return read_exact(text, result);
  }
}

#if __has_include(<charconv>)
/// Reads a number while compiling.
template <typename R, typename Text, typename... Args>
constexpr R read_constant(const Text &text, const Args &...args) {
  R result{0};
  if constexpr (std::is_floating_point_v<R>) {
    if (sizeof...(Args) > 0 || !read_fraction(text, result)) {
      error_by_notre_this_number_is_too_long_for_a_constant();
    }
  } else {
    result = read_whole<R>(text, args...);
  }
  return result;
}

/// The number at the begin of a text, or 0. What std::from_chars takes behind
/// the number, such as its base, can be given.
template <typename R, typename... Args>
constexpr R read_number(std::string_view text, const Args &...args) {
  if (is_constant_evaluated()) {
    return read_constant<R>(text, args...);
  }
  R result{0};
  std::from_chars(text.data(), text.data() + text.size(), result, args...);
  return result;
}

/// The same when the program runs, for a text in pieces: std::from_chars wants
/// a copy in one piece.
template <typename R, typename Text, typename... Args>
R read_copied(const Text &text, const Args &...args) {
  using unit = typename Text::char_type; // other than char has no numbers
  const std::size_t size = text.size();
  unit *const copy = new unit[size];
  unit *end = copy;
  for (const unit c : text) {
    *end++ = c;
  }
  const R result = read_number<R>({copy, size}, args...);
  delete[] copy;
  return result;
}

/// The same for a text in pieces.
template <typename R, typename Text, typename... Args>
constexpr R read_number_in_pieces(const Text &text, const Args &...args) {
  return is_constant_evaluated() ? read_constant<R>(text, args...)
                                 : read_copied<R>(text, args...);
}
#endif

} // namespace notre::detail

#endif
