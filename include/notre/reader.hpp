#ifndef NOTRE__READER__HPP
#define NOTRE__READER__HPP

#include "builder.hpp"
#include "set_reader.hpp"

// Reads a pattern. This is plain code that the compiler runs: it goes through
// the text once, from left to right, and puts the parts into arrays.
//
// The syntax is that of PCRE2, as far as notre knows it. It began as the
// grammar of CTRE by Hana Dusikova; see NOTICE.

namespace notre::detail {

/// A part that names a group, which may come later.
struct reference {
  int node;
  int at;
};

/// Stands for a group that can't exist.
inline constexpr int no_group = (std::numeric_limits<int>::max)();

/// A letter as in (?i): what it switches on, and what that switches off.
struct mode_letter {
  char32_t letter;
  unsigned char on;
  unsigned char off;
};

inline constexpr mode_letter mode_letters[]{{U'i', folds, keeps_case},
                                            {U'c', keeps_case, folds},
                                            {U'm', lines, no_lines},
                                            {U's', dot_all, dot_line}};

struct reader {
  cursor in;
  builder out;
  reference *references;
  int reference_count;
  int began; ///< where the thing that is being read begins

  constexpr void read() {
    out.begin(part::group, 0);
    while (!in.ended()) {
      began = in.at++;
      step(in.text[began]);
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
    for (int i = 0; i < reference_count; ++i) {
      node &who = out.nodes[references[i].node];
      if (who.b != none) {
        who.a = find_group(who.b);
      }
      if (who.a < 1 || who.a > out.count.groups) {
        in.at = references[i].at;
        return in.fail("there is no such group");
      }
    }
  }

private:
  /// Reads what a character begins.
  constexpr void step(char32_t c) {
    switch (c) {
    case U'(':
      return read_parenthesis();
    case U')':
      return close();
    case U'|':
      return read_bar();
    case U'[':
      return out.add(part::one_of, read_set(in, out));
    case U'\\':
      return read_escape();
    case U'.':
      return out.add(part::dot);
    case U'^':
      return out.add(part::line_begin);
    case U'$':
      return out.add(part::line_end);
    case U'*':
      return repeat(0, none);
    case U'+':
      return repeat(1, none);
    case U'?':
      return repeat(0, 1);
    case U'{':
      return read_brace();
    default:
      return out.add_text(c);
    }
  }

  constexpr void close() {
    if (out.depth == 1) {
      return in.fail("this ) has no (", 1);
    }
    const open_group group = out.top();
    const int me = out.end();
    if (group.kind == part::test && (group.a != none || group.b != none)) {
      references[reference_count++] = {me, group.at};
    }
  }

  constexpr void read_bar() {
    const open_group &here = out.top();
    if (here.kind == part::define ||
        (here.kind == part::test && here.bars > 0)) {
      return in.fail("this group has too many branches", 1);
    }
    out.next_branch();
  }

  // Quantifiers

  constexpr void repeat(int low, int high) {
    const int how = in.take(U'?') ? lazy : in.take(U'+') ? possessive : 0;
    if (!out.repeat(low, high, how)) {
      in.at = began;
      in.fail("there is nothing to repeat");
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

  constexpr void read_escape() {
    if (in.ended()) {
      return in.fail("something is missing behind the \\");
    }
    const char32_t letter = in.text[in.at++];
    set_item found{};
    if (find_class(letter, found)) {
      return out.add_bare_set(found);
    }
    switch (letter) {
    case U'A':
      return out.add(part::subject_begin);
    case U'z':
      return out.add(part::subject_end);
    case U'Z':
      return out.add(part::last_line_end);
    case U'b':
      return out.add(part::word_edge);
    case U'B':
      return out.add(part::word_edge, none, none, negative);
    case U'K':
      return out.looks > 0 ? in.fail("\\K can't be inside of a look", 1)
                           : out.add(part::reset);
    case U'N':
      return out.add_bare_set({item_kind::range, true, U'\n', U'\n'});
    case U'X':
      return add_grapheme();
    case U'p':
    case U'P':
      return out.add_bare_set(read_property(in, out, letter == U'P'));
    case U'g':
      return read_g();
    case U'k':
      return read_k();
    default:
      return read_plain_escape(letter);
    }
  }

  /// Reads an escape that stands for one character, or \1 and its like, which
  /// may be a reference or an octal number.
  constexpr void read_plain_escape(char32_t letter) {
    if (letter >= U'1' && letter <= U'9') {
      const int begin = --in.at;
      const int number = read_number(in);
      if (number < 10 || letter >= U'8' || number <= out.count.groups) {
        return refer(part::again, number, none);
      }
      in.at = begin + 1;
    }
    out.add_text(read_code(in, letter));
  }

  /// Adds \X: a character that is no mark, and all marks behind it.
  constexpr void add_grapheme() {
    const int name = out.add_unit(U'M');
    out.add_unit(U'\0');
    out.begin(part::atomic);
    const set_item mark{item_kind::property, true, static_cast<char32_t>(name),
                        0};
    out.add_bare_set(mark);
    out.add_bare_set({mark.kind, false, mark.low, mark.high});
    out.repeat(0, none, 0);
    out.end();
  }

  // References to groups

  constexpr void refer(part kind, int number, int name) {
    out.add(kind, number, name);
    references[reference_count++] = {out.top().last.first, began};
  }

  /// Reads the number of a group. With a sign it counts from here: -1 is the
  /// group that began last. Gives none when there is no number.
  constexpr int read_group_number() {
    const char32_t sign = in.peek();
    if (sign != U'-' && sign != U'+') {
      return read_number(in);
    }
    if (!is_digit(in.peek(1))) {
      return none;
    }
    ++in.at;
    const int distance = read_number(in);
    const int here = out.count.groups;
    if (distance == 0 || distance >= no_group - here) {
      return no_group;
    }
    return sign == U'+' ? here + distance : here + 1 - distance;
  }

  /// Reads the number or the name of a group, up to the character behind it.
  constexpr void read_target(part kind, char32_t last) {
    const int number = read_group_number();
    if (number == none) {
      return refer(kind, none, read_name(in, out, last));
    }
    need_end(in, last);
    refer(kind, number, none);
  }

  /// \g{1} and \g1 are what a group has matched, \g<1> and \g'1' match again.
  constexpr void read_g() {
    if (in.take(U'<')) {
      return read_target(part::call, U'>');
    }
    if (in.take(U'\'')) {
      return read_target(part::call, U'\'');
    }
    if (in.take(U'{')) {
      skip_spaces(in);
      return read_target(part::again, U'}');
    }
    const int number = read_group_number();
    if (number == none) {
      return in.fail("\\g needs the number or the name of a group");
    }
    refer(part::again, number, none);
  }

  constexpr void read_k() {
    const char32_t first = in.peek();
    if (first != U'{' && first != U'<' && first != U'\'') {
      return in.fail("\\k needs the name of a group");
    }
    ++in.at;
    if (first == U'{') {
      skip_spaces(in);
    }
    const char32_t last = first == U'{' ? U'}' : first == U'<' ? U'>' : first;
    refer(part::again, none, read_name(in, out, last));
  }

  /// The number of the group with a name, or no_group.
  constexpr int find_group(int name) const {
    for (int number = 1; number <= out.count.groups; ++number) {
      const int other = out.nodes[out.groups[number]].b;
      if (other != none && is_named(other, out.units + name)) {
        return number;
      }
    }
    return no_group;
  }

  constexpr bool is_named(int name, const char32_t *word) const {
    const char32_t *unit = out.units + name;
    while (*unit == *word && *word != U'\0') {
      ++unit;
      ++word;
    }
    return *unit == *word;
  }

  // What begins with a parenthesis

  constexpr void read_parenthesis() {
    if (in.peek() == U'*') {
      return in.fail("notre has no verbs such as (*FAIL)");
    }
    if (!in.take(U'?')) {
      return out.begin(part::group, ++out.count.groups);
    }
    const char32_t kind = in.peek();
    ++in.at;
    switch (kind) {
    case U':':
      return out.begin(part::branch);
    case U'>':
      return out.begin(part::atomic);
    case U'=':
      return out.begin(part::look);
    case U'!':
      return out.begin(part::look, none, none, negative);
    case U'<':
      return read_angle();
    case U'\'':
      return begin_named(U'\'');
    case U'P':
      return read_python();
    case U'&':
      return refer(part::call, none, read_name(in, out, U')'));
    case U'(':
      return read_condition();
    case U'C':
      return read_callout();
    case U'#':
      return skip_comment();
    default:
      --in.at;
      return read_call_or_mode();
    }
  }

  constexpr void read_angle() {
    if (in.take(U'=')) {
      return out.begin(part::look, none, none, behind);
    }
    if (in.take(U'!')) {
      return out.begin(part::look, none, none, behind | negative);
    }
    begin_named(U'>');
  }

  constexpr void begin_named(char32_t last) {
    const int name = read_name(in, out, last);
    out.begin(part::group, ++out.count.groups, name);
  }

  /// (?P<name>...), (?P>name) and (?P=name) come from Python.
  constexpr void read_python() {
    if (in.take(U'<')) {
      return begin_named(U'>');
    }
    if (in.take(U'>')) {
      return refer(part::call, none, read_name(in, out, U')'));
    }
    in.need(U'=', "(?P needs <, > or = behind it");
    refer(part::again, none, read_name(in, out, U')'));
  }

  constexpr void skip_comment() {
    while (!in.ended() && in.peek() != U')') {
      ++in.at;
    }
    in.need(U')', "the ) of a comment is missing");
  }

  constexpr void read_call_or_mode() {
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      return refer(part::call, number, none);
    }
    do {
      const char32_t letter = in.peek();
      const mode_letter *found = nullptr;
      for (const mode_letter &one : mode_letters) {
        found = one.letter == letter ? &one : found;
      }
      if (found == nullptr) {
        return in.fail("there is no such group or option");
      }
      ++in.at;
      out.mode =
          static_cast<unsigned char>((out.mode & ~found->off) | found->on);
      out.add_fixed(part::mode, static_cast<int>(letter), none);
    } while (!in.take(U')'));
  }

  /// Reads the rest of (?C), (?C7) or (?C'name').
  constexpr void read_callout() {
    const char32_t quote = in.peek();
    const bool named = quote == U'\'' || quote == U'"';
    const int name = named ? out.count.units : none;
    const int number = named ? read_quoted(in, out) : read_number(in);
    in.need(U')', "the callout has to end here");
    out.add(part::callout, number == none ? 0 : number, name);
  }

  // Conditions

  constexpr void read_condition() {
    if (in.peek() == U'?') {
      out.begin(part::test);
      read_parenthesis();
      if (out.top().kind != part::look) {
        in.fail("only a group or a look can be a condition");
      }
      return;
    }
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      return begin_test(number, none);
    }
    const char32_t quote = in.peek();
    if (quote == U'<' || quote == U'\'') {
      ++in.at;
      const int name = read_name(in, out, quote == U'<' ? U'>' : quote);
      in.need(U')', "the condition has to end here");
      return begin_test(none, name);
    }
    const int name = read_name(in, out, U')');
    if (is_named(name, U"DEFINE")) {
      return out.begin(part::define);
    }
    if (out.units[name] == U'R' && !is_letter(out.units[name + 1])) {
      return in.fail("notre can't ask whether this is a recursion", 1);
    }
    begin_test(none, name);
  }

  constexpr void begin_test(int number, int name) {
    out.begin(part::test, number, name);
    out.top().at = began;
  }
};

/// A pattern that was read, in arrays that are large enough for every pattern
/// up to this size.
template <int Size> struct reading {
  node nodes[2 * Size + 8];
  char32_t units[Size + 8];
  set_item items[Size + 8];
  char_set sets[Size + 8];
  int groups[Size + 8];
  part_counts count;
  int size;           ///< how long the text is
  bool grammatical;   ///< has no mistake, but may name groups that it lacks
  int problem;        ///< where the first mistake is, or none
  const char *reason; ///< what is wrong there
};

/// Reads a pattern up to this size.
template <int Size>
constexpr reading<Size> read(const char32_t *text, int size = Size) {
  reading<Size> result{};
  open_group open[Size + 8]{};
  reference references[Size + 8]{};
  const parts arrays{result.nodes, result.units,  result.items,
                     result.sets,  result.groups, {}};
  reader all{{text, size, 0, none, nullptr},
             {arrays, open, 0, 0, 0},
             references,
             0,
             0};
  all.read();
  result.grammatical = all.in.problem == none;
  if (result.grammatical) {
    all.resolve();
  }
  result.count = all.out.count;
  result.size = size;
  result.problem = all.in.problem;
  result.reason = all.in.reason;
  return result;
}

} // namespace notre::detail

#endif
