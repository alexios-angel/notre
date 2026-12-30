#ifndef NOTRE_CURSOR_HPP
#define NOTRE_CURSOR_HPP

#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <climits>
#endif

// The small things that the text of a pattern is made of: numbers, names, and
// the escapes that stand for one character.

namespace notre::detail {

// CTRE takes some patterns that are wrong, such as [z-a]. Its header in compat/
// lets notre take them too, so that no program for CTRE stops to compile.
#ifdef NOTRE_READS_LIKE_CTRE
inline constexpr bool reads_like_ctre = true;
#else
inline constexpr bool reads_like_ctre = false;
#endif

/// A place in the text of a pattern.
struct cursor {
  const char32_t *text;
  int size;
  int at;
  int problem;        ///< where the first mistake is, or none
  const char *reason; ///< what is wrong there

  constexpr bool ended() const { return at >= size; }

  /// The character that is so far ahead, or NUL behind the end.
  constexpr char32_t peek(int ahead = 0) const {
    return at + ahead < size ? text[at + ahead] : U'\0';
  }

  /// Goes behind the next character if it is this one.
  constexpr bool take(char32_t c) {
    if (ended() || text[at] != c) {
      return false;
    }
    ++at;
    return true;
  }

  /// Goes behind a word if it comes next.
  constexpr bool take_word(const char *word) {
    int length = 0;
    for (; word[length] != '\0'; ++length) {
      if (peek(length) != static_cast<char32_t>(word[length])) {
        return false;
      }
    }
    at += length;
    return true;
  }

  /// Notes a mistake, which may be some characters back, and ends the text.
  constexpr void fail(const char *why, int back = 0) {
    if (problem == none) {
      problem = (at < size ? at : size) - back;
      reason = why;
    }
    at = size;
  }

  /// The same for a mistake that CTRE doesn't see.
  constexpr void object(const char *why, int back = 0) {
    if (!reads_like_ctre) {
      fail(why, back);
    }
  }

  /// Goes behind a character that has to come next.
  constexpr void need(char32_t c, const char *otherwise) {
    if (!take(c)) {
      fail(otherwise);
    }
  }
};

/// Reads digits. Gives the largest int for what is too large, and none when
/// there is no digit.
constexpr int read_number(cursor &in, int base = 10, int digits = 0x1000000) {
  constexpr int most = INT_MAX;
  int value = none;
  for (; digits > 0; --digits) {
    const int digit = static_cast<int>(digit_value(in.peek()));
    if (digit >= base) {
      break;
    }
    if (value == none) {
      value = 0;
    }
    value = value > (most - digit) / base ? most : (value * base) + digit;
    ++in.at;
  }
  return value;
}

constexpr void skip_spaces(cursor &in) {
  while (in.take(U' ') || in.take(U'\t')) {
  }
}

/// Goes behind every \E that ends no quotes, for it stands for nothing.
constexpr void skip_ends(cursor &in) {
  while (in.take_word("\\E")) {
  }
}

/// Says that a number is too large for a character.
constexpr void check_code(cursor &in, int code) {
  if (code > 0x10FFFF) {
    in.object("there is no character with this number", 1);
  }
}

/// Goes behind the character that ends a number or a name. As in PCRE2, there
/// may be spaces before a brace.
constexpr void need_end(cursor &in, char32_t end) {
  if (end == U'}') {
    skip_spaces(in);
  }
  in.need(end, "the number or the name has to end here");
}

/// Reads the number of a character between braces.
constexpr char32_t read_braced_code(cursor &in, int base) {
  skip_spaces(in);
  const int code = read_number(in, base);
  if (code == none) {
    in.fail("a digit is missing here");
  }
  check_code(in, code);
  need_end(in, U'}');
  return static_cast<char32_t>(code);
}

/// Reads the number behind \x or \u, which has two or four digits when it has
/// no braces. As in PCRE2, \x may also have only one.
constexpr char32_t read_hex_code(cursor &in, char32_t letter) {
  if (in.take(U'{')) {
    return read_braced_code(in, 16);
  }
  const int digits = letter == U'u' ? 4 : 2;
  const int begin = in.at;
  const int code = read_number(in, 16, digits);
  if (code == none || (letter == U'u' && in.at != begin + digits)) {
    in.fail("some digits are missing here");
  }
  return static_cast<char32_t>(code);
}

/// Reads the key behind \c and gives what it is together with Ctrl.
constexpr char32_t read_control(cursor &in) {
  const char32_t key = in.peek();
  if (key < 0x20 || key > 0x7E) {
    in.fail("\\c needs a printable character behind it");
  }
  ++in.at;
  return (key >= U'a' && key <= U'z' ? key - 0x20 : key) ^ 0x40U;
}

/// Whether \N is \N{U+41}, which stands for one character. The letter has been
/// read.
constexpr bool has_code_point(cursor in) {
  const bool has_brace = in.take(U'{');
  skip_spaces(in);
  return has_brace && in.peek() == U'U';
}

/// Reads the rest of \N{U+41}.
constexpr char32_t read_code_point(cursor &in) {
  ++in.at;
  skip_spaces(in);
  in.need(U'U', "\\N{ needs the number of a character, as in \\N{U+41}");
  in.need(U'+', "\\N{U needs a + and the number of a character");
  if (digit_value(in.peek()) > 15) {
    in.fail("a digit is missing here");
  }
  return read_braced_code(in, 16);
}

/// Reads the rest of an escape that stands for one character. The letter
/// behind the backslash has been read.
constexpr char32_t read_code(cursor &in, char32_t letter) {
  switch (letter) {
  case U'a':
    return 0x07;
  case U'e':
    return 0x1B;
  case U'f':
    return U'\f';
  case U'n':
    return U'\n';
  case U'r':
    return U'\r';
  case U't':
    return U'\t';
  case U'c':
    return read_control(in);
  case U'N':
    return read_code_point(in);
  case U'o':
    in.need(U'{', "\\o needs a number in braces");
    return read_braced_code(in, 8);
  case U'u':
  case U'x':
    return read_hex_code(in, letter);
  default:
    break;
  }
  if (letter >= U'0' && letter <= U'7') {
    --in.at;
    return static_cast<char32_t>(read_number(in, 8, 3));
  }
  if (is_letter(letter)) {
    in.fail("there is no such escape", 1);
  }
  return letter;
}

/// Reads a name up to the character that ends it. Gives its first unit.
constexpr int read_name(cursor &in, parts &out, char32_t end) {
  const int first = out.count.units;
  if (is_digit(in.peek())) {
    in.fail("a name can't begin with a digit");
  }
  for (; is_word(in.peek()); ++in.at) {
    out.add_unit(in.peek());
  }
  if (first == out.count.units) {
    in.fail("a name is missing here");
  }
  need_end(in, end);
  out.add_unit(U'\0');
  return first;
}

/// Reads a text in quotes and gives its length. A quote inside is doubled.
constexpr int read_quoted(cursor &in, parts &out) {
  const int first = out.count.units;
  const char32_t quote = in.peek();
  ++in.at;
  while (!in.ended() && (in.peek() != quote || in.peek(1) == quote)) {
    in.take(quote);
    out.add_unit(in.peek());
    ++in.at;
  }
  const int length = out.count.units - first;
  if (length == 0) {
    in.fail("something is missing between the quotes");
  }
  in.need(quote, "the second quote is missing");
  out.add_unit(U'\0');
  return length;
}

/// Reads the rest of {n}, {n,}, {n,m} or {,m}. When it is something else, this
/// gives false and stays behind the brace.
constexpr bool read_counts(cursor &in, int &low, int &high) {
  const int begin = in.at;
  skip_spaces(in);
  low = read_number(in);
  high = low;
  skip_spaces(in);
  if (in.take(U',')) {
    skip_spaces(in);
    high = read_number(in);
    skip_spaces(in);
  }
  if ((low == none && high == none) || !in.take(U'}')) {
    in.at = begin;
    return false;
  }
  if (high != none && high < low) {
    in.object("the second number is less than the first", 1);
    high = high == 0 ? none : high; // To CTRE, {1,0} has no limit.
  }
  low = low == none ? 0 : low;
  return true;
}

} // namespace notre::detail

#endif
