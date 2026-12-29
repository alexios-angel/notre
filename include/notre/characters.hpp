#ifndef NOTRE_CHARACTERS_HPP
#define NOTRE_CHARACTERS_HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstdint>
#endif

// The classes of characters that have a name, such as \w and [:alpha:]. As in
// PCRE2 without its option UCP, only \h and \v know more than ASCII.

namespace notre::detail {

/// The classes of characters that have a name.
enum class char_class : unsigned char {
  digit,
  word,
  space,
  horizontal, // \h
  vertical,   // \v
  alnum,
  alpha,
  ascii,
  blank,
  cntrl,
  graph,
  lower,
  print,
  punct,
  upper,
  xdigit,
};

/// All characters from the first to the last one.
struct code_range {
  char32_t low;
  char32_t high;
};

/// The characters of a class, as up to nine ranges.
struct class_ranges {
  int count;
  code_range ranges[9];
};

/// All spaces but those that end a line.
inline constexpr class_ranges horizontal_spaces{
    9,
    {
        {0x09, 0x09},
        {0x20, 0x20},
        {0xA0, 0xA0},
        {0x1680, 0x1680},
        {0x180E, 0x180E},
        {0x2000, 0x200A},
        {0x202F, 0x202F},
        {0x205F, 0x205F},
        {0x3000, 0x3000},
    },
};

/// Gives the characters of a class.
NOTRE_PER_PROCESSOR constexpr class_ranges ranges_of(char_class which) {
  switch (which) {
  case char_class::digit:
    return {1, {{U'0', U'9'}}};
  case char_class::word:
    return {4, {{U'0', U'9'}, {U'A', U'Z'}, {U'_', U'_'}, {U'a', U'z'}}};
  case char_class::space:
    return {2, {{0x09, 0x0D}, {U' ', U' '}}};
  case char_class::horizontal:
    return horizontal_spaces;
  case char_class::vertical:
    return {3, {{0x0A, 0x0D}, {0x85, 0x85}, {0x2028, 0x2029}}};
  case char_class::alnum:
    return {3, {{U'0', U'9'}, {U'A', U'Z'}, {U'a', U'z'}}};
  case char_class::alpha:
    return {2, {{U'A', U'Z'}, {U'a', U'z'}}};
  case char_class::ascii:
    return {1, {{0x00, 0x7F}}};
  case char_class::blank:
    return {2, {{U'\t', U'\t'}, {U' ', U' '}}};
  case char_class::cntrl:
    return {2, {{0x00, 0x1F}, {0x7F, 0x7F}}};
  case char_class::graph:
    return {1, {{0x21, 0x7E}}};
  case char_class::lower:
    return {1, {{U'a', U'z'}}};
  case char_class::print:
    return {1, {{0x20, 0x7E}}};
  case char_class::punct:
    return {4, {{0x21, 0x2F}, {0x3A, 0x40}, {0x5B, 0x60}, {0x7B, 0x7E}}};
  case char_class::upper:
    return {1, {{U'A', U'Z'}}};
  case char_class::xdigit:
    return {3, {{U'0', U'9'}, {U'A', U'F'}, {U'a', U'f'}}};
  }
  return {};
}

/// A class and how [:...:] calls it.
struct posix_class {
  const char *name;
  char_class which;
};

/// The names between [: and :].
inline constexpr posix_class posix_classes[]{
    {"alnum", char_class::alnum}, {"alpha", char_class::alpha},
    {"ascii", char_class::ascii}, {"blank", char_class::blank},
    {"cntrl", char_class::cntrl}, {"digit", char_class::digit},
    {"graph", char_class::graph}, {"lower", char_class::lower},
    {"print", char_class::print}, {"punct", char_class::punct},
    {"space", char_class::space}, {"upper", char_class::upper},
    {"word", char_class::word},   {"xdigit", char_class::xdigit},
};

/// A set of the characters below 256, as bits.
struct byte_set {
  std::uint64_t words[4];

  /// Adds every character from low to high that is below 256.
  constexpr void add(code_range more) {
    if (more.low > more.high) {
      return;
    }
    for (char32_t i = more.low / 64; i <= more.high / 64 && i < 4; ++i) {
      const char32_t from = i == more.low / 64 ? more.low % 64 : 0;
      const char32_t to = i == more.high / 64 ? more.high % 64 : 63;
      words[i] |= (~std::uint64_t{0} >> (63 - to + from)) << from;
    }
  }

  /// Whether the character is in the set. It has to be below 256.
  constexpr bool has(char32_t c) const {
    return ((words[c / 64] >> (c % 64)) & 1U) != 0;
  }
};

constexpr bool is_digit(char32_t c) { return c >= U'0' && c <= U'9'; }

constexpr bool is_letter(char32_t c) {
  return (c | 0x20U) >= U'a' && (c | 0x20U) <= U'z';
}

constexpr bool is_word(char32_t c) {
  return is_letter(c) || is_digit(c) || c == U'_';
}

/// The value of a digit up to base 36, or 36 if it is none.
constexpr char32_t digit_value(char32_t c) {
  if (is_digit(c)) {
    return c - U'0';
  }
  return is_letter(c) ? (c | 0x20U) - U'a' + 10 : 36;
}

} // namespace notre::detail

#endif
