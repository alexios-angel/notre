#ifndef NOTRE_READER_HPP
#define NOTRE_READER_HPP

#include "group_reader.hpp"
#include "lengths.hpp"
#include "set_reader.hpp"

// Reads a pattern. This is plain code that the compiler runs: it goes through
// the text once, from left to right, and puts the parts into arrays.
//
// The syntax is that of PCRE2, as far as notre knows it. It began as the
// grammar of CTRE by Hana Dusikova; see NOTICE.

namespace notre::detail {

struct reader : group_reader {
  constexpr void read() {
    out.begin(part::group, 0);
    while (!in.ended()) {
      began = in.at;
      if (is_word(in.text[began])) {
        read_word();
      } else if (!skip_space()) {
        ++in.at;
        step(in.text[began]);
      }
    }
    if (out.depth > 1) {
      in.fail("a ) is missing");
    }
    if (in.problem == none) {
      out.end();
    }
  }

  /// Looks for the groups that parts have named.
  constexpr void resolve() {
    const int missing = out.resolve();
    if (missing != none) {
      in.at = out.references[missing].at;
      in.fail("there is no such group");
    }
  }

private:
  /// Goes behind what stands for nothing. It may come between a quantifier and
  /// the ? or + that belongs to it, too.
  constexpr void skip_nothing() {
    bool found = true;
    while (found && may_be_nothing(in.peek())) {
      skip_ends(in);
      found = in.take_word("\\Q\\E") || skip_comment() || skip_space();
    }
  }

  /// Most characters aren't, and to know that soon saves much of the work.
  constexpr bool may_be_nothing(char32_t c) const {
    return c == U'\\' || c == U'(' || (out.mode & spaced) != 0;
  }

  constexpr bool skip_comment() {
    const bool found = in.take_word("(?#");
    if (found) {
      read_comment();
    }
    return found;
  }

  /// What Unicode calls Pattern_White_Space.
  static constexpr bool is_space(char32_t c) {
    return c == U' ' || (c >= U'\t' && c <= U'\r') || c == 0x85 ||
           c == 0x200E || c == 0x200F || c == 0x2028 || c == 0x2029;
  }

  /// With (?x), goes behind a space, or behind a # and the rest of its line.
  constexpr bool skip_space() {
    if ((out.mode & spaced) == 0) {
      return false;
    }
    if (in.take(U'#')) {
      while (!in.ended() && !in.take(U'\n')) {
        ++in.at;
      }
      return true;
    }
    const bool found = is_space(in.peek());
    in.at += found ? 1 : 0;
    return found;
  }

  /// Reads what a character begins.
  constexpr void step(char32_t c) {
    switch (c) {
    case U'(':
      read_parenthesis();
      return;
    case U')':
      close();
      return;
    case U'|':
      read_bar();
      return;
    case U'[':
      out.add(part::one_of, read_set(in, out));
      return;
    case U'\\':
      read_escape();
      return;
    case U'.':
      out.add(part::dot);
      return;
    case U'^':
      out.add(part::line_begin);
      return;
    case U'$':
      out.add(part::line_end);
      return;
    case U'*':
      repeat(0, none);
      return;
    case U'+':
      repeat(1, none);
      return;
    case U'?':
      repeat(0, 1);
      return;
    case U'{':
      read_brace();
      return;
    default:
      out.add_text(c);
      return;
    }
  }

  /// Reads letters and digits. Many patterns have more of these than of all
  /// else, so they take the shortest way.
  constexpr void read_word() {
    ++in.at;
    while (in.at < in.size && is_word(in.text[in.at])) {
      ++in.at;
    }
    out.add_text(in.text[began]);
    out.add_more(in.text + began + 1, in.at - began - 1);
  }

  constexpr void close() {
    if (out.depth == 1) {
      in.fail("this ) has no (", 1);
      return;
    }
    out.end();
  }

  constexpr void read_bar() {
    const open_group &here = out.top();
    if (here.kind == part::define ||
        (here.kind == part::test && here.bars > 0)) {
      in.fail("this group has too many branches", 1);
      return;
    }
    out.next_branch();
  }

  // Quantifiers

  constexpr void repeat(int low, int high) {
    skip_nothing();
    int how = in.take(U'?') ? lazy : 0;
    if (how == 0 && in.take(U'+')) {
      how = possessive;
    }
    if ((out.mode & takes_few) != 0 && how != possessive) {
      how ^= lazy;
    }
    const char *const why = "there is nothing to repeat";
    if (out.ends_with_place()) {
      in.object(why, in.at - began);
    }
    const bool is_impossible = high != none && high < low;
    if (!out.repeat(low, is_impossible ? low : high, how)) {
      in.fail(why, in.at - began);
    }
    if (is_impossible) { // To CTRE, a{3,2} never matches, and nor does [b-a].
      out.add_bare_set({item_kind::range, false, U'b', U'a'});
    }
  }

  /// A brace that begins no quantifier is only text.
  constexpr void read_brace() {
    int low = 0;
    int high = 0;
    if (read_counts(in, low, high)) {
      repeat(low, high);
    } else {
      out.add_text(U'{');
    }
  }

  // What begins with a backslash

  /// Adds the place that an escape stands for, if it stands for one.
  constexpr bool add_place(char32_t letter) {
    switch (letter) {
    case U'A':
      out.add(part::subject_begin);
      return true;
    case U'z':
      out.add(part::subject_end);
      return true;
    case U'Z':
      out.add(part::last_line_end);
      return true;
    case U'G':
      out.add(part::search_begin);
      return true;
    case U'b':
      out.add(part::word_edge);
      return true;
    case U'B':
      out.add(part::word_edge, none, none, negative);
      return true;
    default:
      return false;
    }
  }

  constexpr void read_escape() {
    if (in.ended()) {
      in.fail("something is missing behind the \\");
      return;
    }
    const char32_t letter = in.text[in.at++];
    set_item found{};
    if (find_class(letter, found)) {
      out.add_bare_set(found);
      return;
    }
    if (add_place(letter)) {
      return;
    }
    switch (letter) {
    case U'E': // ends no quotes, so it stands for nothing
      return;
    case U'K':
      read_reset();
      return;
    case U'N':
      read_n();
      return;
    case U'Q':
      read_quotes();
      return;
    case U'R':
      add_line_break();
      return;
    case U'X':
      out.add(part::cluster);
      return;
    case U'p':
    case U'P':
      out.add_bare_set(read_property(in, out, letter == U'P'));
      return;
    case U'g':
      read_g();
      return;
    case U'k':
      read_k();
      return;
    default:
      read_plain_escape(letter);
      return;
    }
  }

  constexpr void read_reset() {
    if (out.looks > 0) {
      in.fail("\\K can't be inside of a look", 1);
    } else {
      out.add(part::reset);
    }
  }

  /// Reads the text up to \E, or to the end of the pattern. All of its
  /// characters only stand for themselves.
  constexpr void read_quotes() {
    while (!in.ended() && !in.take_word("\\E")) {
      out.add_text(in.text[in.at++]);
    }
  }

  /// Reads \N, which is all but a line end, or \N{U+41}, which is a character.
  constexpr void read_n() {
    cursor counts = in;
    int low = 0;
    int high = 0;
    if (!counts.take(U'{') || read_counts(counts, low, high)) {
      out.add_bare_set({item_kind::range, true, U'\n', U'\n'});
      return;
    }
    ++in.at;
    skip_spaces(in);
    in.need(U'U', "\\N{ needs the number of a character, as in \\N{U+41}");
    in.need(U'+', "\\N{U needs a + and the number of a character");
    if (digit_value(in.peek()) > 15) {
      in.fail("a digit is missing here");
    }
    out.add_text(read_braced_code(in, 16));
  }

  /// Reads an escape that stands for one character, or \1 and its like, which
  /// may be a reference or an octal number.
  constexpr void read_plain_escape(char32_t letter) {
    if (letter >= U'1' && letter <= U'9') {
      const int begin = --in.at;
      const int number = read_number(in);
      if (number < 10 || letter >= U'8' || number <= out.newest) {
        refer(part::again, number, none);
        return;
      }
      in.at = begin + 1;
    }
    out.add_text(read_code(in, letter));
  }

  /// Adds \R: a line end of any kind. \r\n is one, and never only its \r.
  constexpr void add_line_break() {
    out.begin(part::atomic);
    out.add_text(U'\r');
    out.add_text(U'\n');
    out.next_branch();
    out.add_bare_set({
        item_kind::escape,
        false,
        static_cast<char32_t>(char_class::vertical),
        0,
    });
    out.end();
  }
};

/// How large the arrays for a pattern have to be.
struct room {
  int parts;
  int groups; ///< open ones as well, and what refers to them
  int items;  ///< of all sets, and so many sets
};

/// The most room that a character can need. One that can go on with the text
/// before it has none as its parts.
constexpr room room_of(char32_t c) {
  switch (c) {
  case U')':
    return {0, 0, 0};
  case U'[':
  case U'.':
  case U'$':
  case U'^':
    return {1, 0, 0};
  case U'\\':
    return {1, 1, 1};
  case U'(': // Only with a |, a group also has a choice and one more branch.
    return {2, 1, 0};
  case U'|':
  case U'*': // the last letter of a text, and a loop
  case U'+':
  case U'?':
    return {2, 0, 0};
  case U'{': // and what never matches, for {3,2}
    return {3, 0, 1};
  default:
    return {none, 0, 0};
  }
}

/// Looks through a text for how much room its parts can need, which is less
/// work than to read it.
constexpr room find_room(const char32_t *text, int size) {
  room all{8, 8, 8};
  bool goes_on = false;     // with the text before
  bool has_options = false; // of which each letter can be a part
  bool has_sets = false;    // of which each letter can be an item
  for (int i = 0; i < size; ++i) {
    const char32_t c = text[i];
    if (goes_on && is_word(c)) {
      continue;
    }
    const room more = room_of(c);
    if (more.parts == none) {
      all.parts += goes_on ? 0 : 1;
      all.parts += c == U'R' ? 5 : 0; // for \R, which makes six
      goes_on = !has_options;
      continue;
    }
    all.parts += more.parts;
    all.groups += more.groups;
    all.items += more.items;
    goes_on = false;
    has_options = c == U'?' || c == U'^';
    has_sets = has_sets || c == U'[';
  }
  all.items = has_sets ? size + 8 : all.items;
  return all;
}

/// How many parts a pattern of this size can have: \R makes six of two
/// characters, and nothing makes more.
template <int Size> inline constexpr int most_parts = (3 * Size) + 8;

/// A pattern that was read, in arrays that are large enough for every pattern
/// up to this size that needs no more room.
template <int Size, int Parts = most_parts<Size>, int Groups = Size + 8,
          int Items = Size + 8>
struct reading {
  node nodes[Parts];
  char32_t units[Size + 8];
  set_item items[Items];
  char_set sets[Items];
  int groups[Groups];
  part_counts count;
  int size;           ///< how long the text is
  bool grammatical;   ///< has no mistake, but may name groups that it lacks
  int problem;        ///< where the first mistake is, or none
  const char *reason; ///< what is wrong there

  constexpr program view() const { return {nodes, units, items, sets, count}; }
};

/// Everything that is needed to make a pattern up to this size.
template <int Size, int Parts = most_parts<Size>, int Groups = Size + 8,
          int Items = Size + 8>
struct workshop {
  reading<Size, Parts, Groups, Items> result;
  open_group open[Groups];
  reference references[Groups];
  known_name names[Size + 8]; ///< so many that most stay empty

  constexpr builder begin(bool fills) {
    const parts arrays{
        result.nodes, result.units,  result.items,
        result.sets,  result.groups, {},
    };
    return {
        arrays, open,  references, names, 0,     Size + 8, 0, 0,
        0,      false, false,      fills, false, false,    0,
    };
  }

  constexpr void end(const builder &out) {
    result.count = out.count;
    if (result.problem == none && out.goes_back) {
      measure_ways_back<Parts>(out);
    }
  }
};

/// Reads a pattern up to this size. When it isn't whole, a character that
/// can't be decoded comes behind it.
template <int Size, int Parts = most_parts<Size>, int Groups = Size + 8,
          int Items = Size + 8>
constexpr auto read(const char32_t *text, int size = Size,
                    bool is_whole = true) {
  workshop<Size, Parts, Groups, Items> here{};
  reader all{{{text, size, 0, none, nullptr}, here.begin(false), 0}};
  all.read();
  if (!is_whole) {
    all.in.fail("this is wrong in UTF-8 or UTF-16");
  }
  here.result.grammatical = all.in.problem == none;
  if (here.result.grammatical) {
    all.resolve();
  }
  here.result.size = size;
  here.result.problem = all.in.problem;
  here.result.reason = all.in.reason;
  here.end(all.out);
  return here.result;
}

} // namespace notre::detail

#endif
