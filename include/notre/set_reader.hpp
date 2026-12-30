#ifndef NOTRE_SET_READER_HPP
#define NOTRE_SET_READER_HPP

#include "builder.hpp"
#include "cursor.hpp"

// Reads sets of characters: [a-z], and the escapes that stand for a set.

namespace notre::detail {

/// Whether the letter of an escape names a class, as in \d, and which one.
constexpr bool find_class(char32_t letter, set_item &found) {
  char_class which = char_class::digit;
  switch (letter | 0x20U) {
  case U'd':
    break;
  case U'w':
    which = char_class::word;
    break;
  case U's':
    which = char_class::space;
    break;
  case U'h':
    which = char_class::horizontal;
    break;
  case U'v':
    which = char_class::vertical;
    break;
  default:
    return false;
  }
  const bool negative = (letter & 0x20U) == 0;
  found = {item_kind::escape, negative, static_cast<char32_t>(which), 0};
  return true;
}

/// Whether a character says nothing in the name of a property.
constexpr bool is_ignored(char32_t c) {
  return c == U' ' || c == U'_' || c == U'-' || (c >= U'\t' && c <= U'\r');
}

/// Whether the name of a property, or of its value, may have the character.
constexpr bool is_in_property(char32_t c) {
  return is_word(c) || is_ignored(c) || c == U'=' || c == U':' || c == U'&' ||
         c == U'.';
}

/// Reads the name of a property, as in \p{Greek} or \pL.
constexpr set_item read_property(cursor &in, parts &out, bool negative) {
  const int begin = in.at - 2;
  const int first = out.count.units;
  if (in.take(U'{')) {
    while (is_ignored(in.peek())) {
      ++in.at;
    }
    negative = in.take(U'^') != negative;
    for (; is_in_property(in.peek()); ++in.at) {
      out.add_unit(in.peek());
    }
    in.need(U'}', "the name of a property has to end here with a }");
  } else if (is_letter(in.peek())) {
    out.add_unit(in.peek());
    ++in.at;
  }
  if (first == out.count.units) {
    in.fail("a property needs a name");
  }
  out.add_unit(U'\0');
  return {
      item_kind::property,
      negative,
      static_cast<char32_t>(first),
      static_cast<char32_t>(begin),
  };
}

/// Whether [: has its :], so that it is more than a bracket. As in PCRE2, the
/// same goes for [. and [=, which it then refuses.
constexpr bool has_posix_end(const cursor &in) {
  const char32_t mark = in.peek();
  if (mark != U':' && mark != U'.' && mark != U'=') {
    return false;
  }
  for (int i = 1; in.at + i + 1 < in.size; ++i) {
    const char32_t c = in.peek(i);
    const char32_t next = in.peek(i + 1);
    if (c == U'\\' && (next == U']' || next == U'\\')) {
      ++i;
    } else if (c == U']' || (c == U'[' && next == mark)) {
      return false;
    } else if (c == mark && next == U']') {
      return true;
    }
  }
  return false;
}

/// Reads the rest of [:alpha:]. The first bracket has been read.
constexpr set_item read_posix_class(cursor &in) {
  const bool known_mark = in.take(U':');
  const bool negative = in.take(U'^');
  const int begin = in.at;
  for (const posix_class &one : posix_classes) {
    if (known_mark && in.take_word(one.name) && in.take_word(":]")) {
      return {item_kind::posix, negative, static_cast<char32_t>(one.which), 0};
    }
    in.at = begin;
  }
  in.fail("there is no such class of characters");
  return {};
}

/// Goes behind every \Q and \E in a set. Characters between the two are quoted:
/// they only stand for themselves. With (?xx), goes behind other blanks, too.
constexpr void skip_nothing(cursor &in, const builder &out, bool &quoted) {
  const bool spaced = (out.mode & spaced_sets) != 0;
  if (!spaced && in.peek() != U'\\') {
    return;
  }
  while (in.take_word("\\E") ||
         (!quoted && (in.take_word("\\Q") ||
                      (spaced && (in.take(U' ') || in.take(U'\t')))))) {
    quoted = in.text[in.at - 1] == U'Q';
  }
}

/// Reads a character or a class inside of brackets.
constexpr set_item read_set_item(cursor &in, parts &out, bool quoted) {
  char32_t c = in.peek();
  ++in.at;
  if (quoted) {
    return {item_kind::range, false, c, c};
  }
  if (c == U'[' && has_posix_end(in)) {
    return read_posix_class(in);
  }
  if (c == U'\\') {
    const char32_t letter = in.peek();
    ++in.at;
    set_item found{};
    if (find_class(letter, found)) {
      return found;
    }
    if (letter == U'p' || letter == U'P') {
      return read_property(in, out, letter == U'P');
    }
    if (letter == U'N' && !has_code_point(in)) {
      in.object("\\N can't be in a set", 1);
      return {item_kind::range, true, U'\n', U'\n'};
    }
    c = letter == U'b' ? U'\b' : read_code(in, letter);
  }
  return {item_kind::range, false, c, c};
}

constexpr bool is_character(const set_item &item) {
  return item.kind == item_kind::range && !item.negative;
}

/// Whether a set ends at once. A ] at its begin is a character of the set if
/// there is another one behind it.
constexpr bool ends_at_once(const cursor &in) {
  if (in.peek() != U']') {
    return false;
  }
  int i = in.at + 1;
  while (i < in.size && in.text[i] != U']') {
    ++i;
  }
  return i >= in.size;
}

/// Reads an item, or two characters with a hyphen between them.
constexpr set_item read_set_range(cursor &in, builder &out, bool &quoted) {
  set_item item = read_set_item(in, out, quoted);
  skip_nothing(in, out, quoted);
  const int hyphen = in.at;
  if (quoted || !in.take(U'-')) {
    return item;
  }
  skip_nothing(in, out, quoted);
  if (in.ended() || (!quoted && in.peek() == U']')) {
    in.at = hyphen;
    return item;
  }
  const set_item last = read_set_item(in, out, quoted);
  if (!is_character(item) || !is_character(last)) {
    in.fail("a class can't be the end of a range");
  }
  if (last.low < item.low) {
    in.object("this range ends before it begins", 1);
  }
  item.high = last.high;
  return item;
}

/// Reads a set and gives its number. The bracket that opens it has been read.
constexpr int read_set(cursor &in, builder &out) {
  const int first = out.count.items;
  if (has_posix_end(in)) {
    in.object("a class such as [:digit:] can only be in a set", 1);
  }
  bool quoted = false;
  skip_nothing(in, out, quoted);
  const bool negative = !quoted && in.take(U'^');
  skip_nothing(in, out, quoted);
  if (!quoted && ends_at_once(in)) {
    const char *const why = "this set has no ]";
    negative ? in.object(why) : in.fail(why);
    ++in.at;
    return out.add_set(first, negative, false); // To CTRE, [^] is all.
  }
  do {
    out.add_item(read_set_range(in, out, quoted));
    skip_nothing(in, out, quoted);
  } while (!in.ended() && (quoted || in.peek() != U']'));
  in.need(U']', "the ] of a set is missing");
  return out.add_set(first, negative, false);
}

} // namespace notre::detail

#endif
